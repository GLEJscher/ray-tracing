#include "renderer.h"

#include <algorithm>
#include <cstring>

#include "neon_signs.h"
#include "shaders.h"  // CMake가 shaders/ 폴더로 만들어 주는 파일

namespace {
#ifdef __EMSCRIPTEN__
const char* HEADER =
    "#version 300 es\nprecision highp float;\nprecision highp int;\nprecision highp sampler2D;\n";
#else
const char* HEADER = "#version 330 core\n";
#endif

// 화면을 덮는 삼각형 하나. 모든 단계가 이 삼각형 위에서 픽셀 단위로 계산됩니다.
const char* VERTEX = "void main() { gl_Position = vec4(gl_VertexID == 1 ? 3.0 : -1.0, gl_VertexID == 2 ? 3.0 : -1.0, 0.0, 1.0); }\n";

// 일부 그래픽 드라이버는 주석의 한글도 오류로 처리하므로 주석을 지웁니다.
std::string stripComments(const std::string& src) {
    std::string out;
    for (size_t i = 0; i < src.size(); i++) {
        if (src.compare(i, 2, "//") == 0) i = std::min(src.find('\n', i), src.size() - 1);
        out += src[i];
    }
    return out;
}

bool same(Vec3 a, Vec3 b) { return a.x == b.x && a.y == b.y && a.z == b.z; }
}  // namespace

GLuint Renderer::compile(const std::string& fragment) {
    GLuint prog = glCreateProgram();
    const std::string sources[2] = {std::string(HEADER) + VERTEX, HEADER + stripComments(fragment)};
    const GLenum types[2] = {GL_VERTEX_SHADER, GL_FRAGMENT_SHADER};
    char log[2048];
    GLint ok = 0;
    for (int i = 0; i < 2; i++) {
        GLuint sh = glCreateShader(types[i]);
        const char* text = sources[i].c_str();
        glShaderSource(sh, 1, &text, nullptr);
        glCompileShader(sh);
        glGetShaderiv(sh, GL_COMPILE_STATUS, &ok);
        if (!ok) {
            glGetShaderInfoLog(sh, sizeof log, nullptr, log);
            error_ = std::string("셰이더 컴파일 실패: ") + log;
            return 0;
        }
        glAttachShader(prog, sh);
        glDeleteShader(sh);
    }
    glLinkProgram(prog);
    glGetProgramiv(prog, GL_LINK_STATUS, &ok);
    if (!ok) {
        glGetProgramInfoLog(prog, sizeof log, nullptr, log);
        error_ = std::string("셰이더 링크 실패: ") + log;
        return 0;
    }
    return prog;
}

// 장면을 4xN 텍스처에 담아 셰이더로 보냅니다. 줄 순서: 상자, 캡슐, 구, 조명, 묶음, 칸별 조명 표
void Renderer::load(const Scene& s) {
    std::vector<float> d;
    auto put = [&](Vec3 v, float w) { d.insert(d.end(), {v.x, v.y, v.z, w}); };
    auto rows = [&] { return (int)d.size() / 16; };

    for (const Box& b : s.boxes) {
        put(b.center, (float)b.material);
        put(b.half, b.param);
        put(b.color, b.rough);
        put({(float)b.light, 0, 0}, 0);
    }
    start_[0] = rows();
    count_[0] = (int)s.capsules.size();
    for (const Capsule& c : s.capsules) {
        put(c.a, (float)c.material);
        put(c.b, c.radius);
        put(c.color, 0.35f);
        put({-1, 0, 0}, 0);
    }
    start_[1] = rows();
    count_[1] = (int)s.spheres.size();
    for (const Sphere& p : s.spheres) {
        put(p.center, (float)p.material);
        put({p.radius, p.radius, p.radius}, 0);
        put(p.color, 0);
        put({(float)p.light, 0, 0}, 0);
    }
    // 조명마다 그 빛을 내는 물체의 줄 번호를 찾아 둡니다.
    std::vector<int> owner(s.lights.size(), 0);
    for (size_t i = 0; i < s.boxes.size(); i++)
        if (s.boxes[i].light >= 0) owner[s.boxes[i].light] = (int)i;
    for (size_t i = 0; i < s.spheres.size(); i++)
        if (s.spheres[i].light >= 0) owner[s.spheres[i].light] = start_[1] + (int)i;
    start_[2] = rows();
    count_[2] = (int)s.lights.size();
    for (size_t i = 0; i < s.lights.size(); i++) {
        const Light& l = s.lights[i];
        put(l.center, (float)l.shape);
        put(l.half, (float)owner[i]);
        put(l.radiance, lightPower(l));
        put({}, 0);
    }
    start_[3] = rows();
    count_[3] = (int)s.groups.size();
    const int firstRow[3] = {0, start_[0], start_[1]};
    for (const Group& g : s.groups) {
        put(g.lo, (float)(g.count ? firstRow[g.kind] + g.start : g.skip));
        put(g.hi, (float)(g.count * 4 + g.kind));
        put({}, 0);
        put({}, 0);
    }

    gridStart_ = rows();
    for (int light : s.grid.lights) d.push_back((float)light);
    grid_ = s.grid;
    env_ = s.env;
    moonSize_ = 0;
    for (const Light& l : s.lights)
        if (l.shape == 4) moon_ = l.center, moonSize_ = l.half.x;
    reset_ = true;

    if (sceneTex_) glDeleteTextures(1, &sceneTex_);
    glGenTextures(1, &sceneTex_);
    glBindTexture(GL_TEXTURE_2D, sceneTex_);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA32F, 4, rows(), 0, GL_RGBA, GL_FLOAT, d.data());
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
}

bool Renderer::init() {
    glGenVertexArrays(1, &vao_);
    glBindVertexArray(vao_);
    const std::string common = SHADER_common_glsl, world = common + SHADER_scene_glsl + SHADER_haze_glsl;
    if (!(trace_ = compile(world + SHADER_materials_glsl + SHADER_trace_frag))) return false;
    if (!(accumulate_ = compile(common + SHADER_accumulate_frag))) return false;
    if (!(denoise_ = compile(common + SHADER_denoise_frag))) return false;
    if (!(composite_ = compile(world + SHADER_composite_frag))) return false;
    if (!(resolve_ = compile(common + SHADER_resolve_frag))) return false;
    if (!(bloom_ = compile(SHADER_bloom_frag))) return false;
    if (!(present_ = compile(SHADER_present_frag))) return false;

    std::vector<uint8_t> atlas = buildSignAtlas();
    glGenTextures(1, &signTex_);
    glBindTexture(GL_TEXTURE_2D, signTex_);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, SIGN_CELL * SIGN_COLUMNS, SIGN_CELL * SIGN_ROWS, 0, GL_RED,
                 GL_UNSIGNED_BYTE, atlas.data());
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    return true;
}

// 색 버퍼가 count개 달린 그림판을 만듭니다. (WebGL2에서 보장되는 최대는 4개)
bool Renderer::makeTarget(Target& t, int w, int h, int count, bool linear) {
    if (t.fbo) {
        glDeleteFramebuffers(1, &t.fbo);
        glDeleteTextures(4, t.tex);
    }
    t = Target{};
    t.w = w;
    t.h = h;
    glGenFramebuffers(1, &t.fbo);
    glBindFramebuffer(GL_FRAMEBUFFER, t.fbo);
    GLenum buffers[4];
    for (int i = 0; i < count; i++) {
        buffers[i] = GL_COLOR_ATTACHMENT0 + i;
        glGenTextures(1, &t.tex[i]);
        glBindTexture(GL_TEXTURE_2D, t.tex[i]);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, w, h, 0, GL_RGBA, GL_FLOAT, nullptr);
        GLint filter = linear ? GL_LINEAR : GL_NEAREST;
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, filter);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, filter);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glFramebufferTexture2D(GL_FRAMEBUFFER, buffers[i], GL_TEXTURE_2D, t.tex[i], 0);
    }
    glDrawBuffers(count, buffers);
    return glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
}

bool Renderer::resize(int w, int h, int outW, int outH) {
    w_ = w;
    h_ = h;
    outW_ = outW;
    outH_ = outH;
    reset_ = true;
    bool ok = makeTarget(merged_, w, h, 1, false);
    for (int i = 0; i < 2; i++) {
        ok = makeTarget(raw_[i], w, h, 4, false) && ok;
        ok = makeTarget(light_[i], w, h, 2, false) && ok;
        ok = makeTarget(filtered_[i], w, h, 2, false) && ok;
        ok = makeTarget(resolved_[i], outW, outH, 1, true) && ok;
    }
    for (Target& t : blur_) {
        outW = std::max(1, outW / 2);
        outH = std::max(1, outH / 2);
        ok = makeTarget(t, outW, outH, 1, true) && ok;
    }
    if (!ok) error_ = "이 그래픽카드는 실수형 화면 버퍼를 지원하지 않습니다.";
    return ok;
}

void Renderer::begin(GLuint program, const Target* t, int w, int h) {
    program_ = program;
    glBindFramebuffer(GL_FRAMEBUFFER, t ? t->fbo : 0);
    glViewport(0, 0, w, h);
    glUseProgram(program);
    glUniform2f(glGetUniformLocation(program, "uSize"), (float)w, (float)h);
}
void Renderer::bind(const char* name, int unit, GLuint tex) {
    glActiveTexture(GL_TEXTURE0 + unit);
    glBindTexture(GL_TEXTURE_2D, tex);
    glUniform1i(glGetUniformLocation(program_, name), unit);
}
void Renderer::uniform(const char* name, Vec3 v) { glUniform3f(glGetUniformLocation(program_, name), v.x, v.y, v.z); }
void Renderer::uniform(const char* name, int v) { glUniform1i(glGetUniformLocation(program_, name), v); }
void Renderer::uniform(const char* name, float v) { glUniform1f(glGetUniformLocation(program_, name), v); }
void Renderer::draw() { glDrawArrays(GL_TRIANGLES, 0, 3); }

void Renderer::setBounces(int n) { bounces_ = n; }

void Renderer::bindScene() {
    bind("uScene", 0, sceneTex_);
    glUniform4i(glGetUniformLocation(program_, "uStart"), start_[0], start_[1], start_[2], start_[3]);
    glUniform4i(glGetUniformLocation(program_, "uCount"), count_[0], count_[1], count_[2], count_[3]);
    glUniform3i(glGetUniformLocation(program_, "uGridSize"), grid_.nx, grid_.nz, gridStart_);
    glUniform2f(glGetUniformLocation(program_, "uGridOrigin"), grid_.x, grid_.z);
    uniform("uFloor", env_.floor);
    uniform("uHaze", env_.haze);
}
void Renderer::setCamera(const Camera& cam) {
    uniform("uCamPos", cam.pos);
    uniform("uCamRight", cam.right);
    uniform("uCamUp", cam.up);
    uniform("uCamForward", cam.forward);
    uniform("uPrevPos", prev_.pos);
    uniform("uPrevRight", prev_.right);
    uniform("uPrevUp", prev_.up);
    uniform("uPrevForward", prev_.forward);
    uniform("uTanFov", cam.tanHalfFov);
    glUniform2f(glGetUniformLocation(program_, "uJitter"), jitter_[0], jitter_[1]);
    glUniform2f(glGetUniformLocation(program_, "uPrevJitter"), prevJitter_[0], prevJitter_[1]);
}

void Renderer::render(const Camera& cam, int outW, int outH, float scale) {
    if (failed_ || outW <= 0 || outH <= 0) return;
    int w = std::max(16, (int)(outW * scale)), h = std::max(16, (int)(outH * scale));
    if ((w != w_ || h != h_ || outW != outW_ || outH != outH_) && !resize(w, h, outW, outH)) {
        failed_ = true;
        return;
    }
    glDisable(GL_BLEND);
    bool moving = !same(cam.pos, prev_.pos) || !same(cam.forward, prev_.forward);
    if (reset_ || moving) samples_ = 0;

    if (samples_ < MAX_SAMPLES) {
        int old = cur_;
        cur_ = 1 - cur_;
        if (reset_) prev_ = cam;
        // 픽셀 안에서 표본을 찍을 위치를 매 프레임 고르게 옮깁니다. (Halton 수열)
        const int bases[2] = {2, 3};
        for (int i = 0; i < 2; i++) {
            float f = 1, v = 0;
            for (int n = frame_ % 64 + 1; n > 0; n /= bases[i]) v += (f /= bases[i]) * (n % bases[i]);
            prevJitter_[i] = jitter_[i];
            jitter_[i] = v - 0.5f;
        }

        // 1) 광선 추적
        const Target& raw = raw_[cur_];
        begin(trace_, &raw, w, h);
        bindScene();
        setCamera(cam);
        bind("uSigns", 1, signTex_);
        uniform("uSkyLow", env_.skyLow);
        uniform("uSkyHigh", env_.skyHigh);
        uniform("uStars", env_.stars);
        glUniform4f(glGetUniformLocation(program_, "uMoon"), moon_.x, moon_.y, moon_.z, moonSize_);
        uniform("uFrame", frame_++);
        uniform("uBounces", bounces_);
        draw();

        // 2) 이전 프레임의 빛과 누적
        begin(accumulate_, &light_[cur_], w, h);
        setCamera(cam);
        bind("uDiffuse", 0, raw.tex[0]);
        bind("uSpecular", 1, raw.tex[1]);
        bind("uGuide", 2, raw.tex[2]);
        bind("uPrevDiffuse", 3, light_[old].tex[0]);
        bind("uPrevSpecular", 4, light_[old].tex[1]);
        bind("uPrevGuide", 5, raw_[old].tex[2]);
        uniform("uMoving", (int)moving);
        uniform("uReset", (int)reset_);
        draw();

        // 3) 잡음 제거: 간격을 1, 2, 4로 넓혀 가며 세 번
        const Target* light = &light_[cur_];
        for (int i = 0; i < 3; i++) {
            begin(denoise_, &filtered_[i % 2], w, h);
            bind("uDiffuse", 0, light->tex[0]);
            bind("uSpecular", 1, light->tex[1]);
            bind("uGuide", 2, raw.tex[2]);
            uniform("uStep", 1 << i);
            draw();
            light = &filtered_[i % 2];
        }

        // 4) 빛 x 무늬 + 안개
        begin(composite_, &merged_, w, h);
        bindScene();
        setCamera(cam);
        bind("uDiffuse", 1, light->tex[0]);
        bind("uSpecular", 2, light->tex[1]);
        bind("uGuide", 3, raw.tex[2]);
        bind("uSurface", 4, raw.tex[3]);
        bind("uRawDiffuse", 5, raw.tex[0]);
        bind("uRawSpecular", 6, raw.tex[1]);
        draw();

        // 5) 여러 프레임을 모아 화면 해상도로 복원
        begin(resolve_, &resolved_[cur_], outW, outH);
        setCamera(cam);
        bind("uColor", 0, merged_.tex[0]);
        bind("uGuide", 1, raw.tex[2]);
        bind("uHistory", 2, resolved_[old].tex[0]);
        glUniform2f(glGetUniformLocation(program_, "uRender"), (float)w, (float)h);
        uniform("uMoving", (int)moving);
        uniform("uReset", (int)reset_);
        draw();
        prev_ = cam;
        reset_ = false;
        samples_++;

        // 6) 빛 번짐: 줄이면서 흐리고, 키우면서 더하기
        for (int i = 0; i < BLOOM_LEVELS; i++) {
            begin(bloom_, &blur_[i], blur_[i].w, blur_[i].h);
            bind("uColor", 0, i == 0 ? resolved_[cur_].tex[0] : blur_[i - 1].tex[0]);
            uniform("uUp", 0);
            draw();
        }
        glEnable(GL_BLEND);
        glBlendFunc(GL_ONE, GL_ONE);
        for (int i = BLOOM_LEVELS - 2; i >= 0; i--) {
            begin(bloom_, &blur_[i], blur_[i].w, blur_[i].h);
            bind("uColor", 0, blur_[i + 1].tex[0]);
            uniform("uUp", 1);
            draw();
        }
        glDisable(GL_BLEND);
    }

    // 7) 화면 출력
    begin(present_, nullptr, outW, outH);
    bind("uColor", 0, resolved_[cur_].tex[0]);
    bind("uBloom", 1, blur_[0].tex[0]);
    uniform("uExposure", env_.exposure);
    draw();
}
