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

// 장면을 4xN 텍스처에 담아 셰이더로 보냅니다. 줄 순서: 상자, 캡슐, 구, 조명, 묶음
void Renderer::uploadScene(const Scene& s) {
    std::vector<float> d;
    auto put = [&](Vec3 v, float w) { d.insert(d.end(), {v.x, v.y, v.z, w}); };
    auto rows = [&] { return (int)d.size() / 16; };

    for (const Box& b : s.boxes) {
        put(b.center, (float)b.material);
        put(b.half, b.param);
        put(b.color, b.rough);
        put({}, 0);
    }
    start_[0] = rows();
    count_[0] = (int)s.capsules.size();
    for (const Capsule& c : s.capsules) {
        put(c.a, (float)c.material);
        put(c.b, c.radius);
        put(c.color, 0.35f);
        put({}, 0);
    }
    start_[1] = rows();
    count_[1] = (int)s.spheres.size();
    for (const Sphere& p : s.spheres) {
        put(p.center, (float)p.material);
        put({p.radius, p.radius, p.radius}, 0);
        put(p.color, 0);
        put({}, 0);
    }
    start_[2] = rows();
    count_[2] = (int)s.lights.size();
    for (const Light& l : s.lights) {
        float area = l.shape == 0   ? l.half.y * l.half.z * 4
                     : l.shape == 1 ? l.half.x * l.half.z * 4
                     : l.shape == 2 ? l.half.x * l.half.y * 4
                                    : l.half.x * l.half.x * 3.14f;
        put(l.center, (float)l.shape);
        put(l.half, 0);
        put(l.radiance, area * std::max({l.radiance.x, l.radiance.y, l.radiance.z}));
        put({}, 0);
    }
    start_[3] = rows();
    count_[3] = (int)s.groups.size();
    for (const BoxGroup& g : s.groups) {
        put(g.lo, (float)g.start);
        put(g.hi, (float)g.count);
        put({}, 0);
        put({}, 0);
    }

    glGenTextures(1, &sceneTex_);
    glBindTexture(GL_TEXTURE_2D, sceneTex_);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA32F, 4, rows(), 0, GL_RGBA, GL_FLOAT, d.data());
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);

    std::vector<uint8_t> atlas = buildSignAtlas();
    glGenTextures(1, &signTex_);
    glBindTexture(GL_TEXTURE_2D, signTex_);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, SIGN_CELL * SIGN_COLUMNS, SIGN_CELL * SIGN_ROWS, 0, GL_RED,
                 GL_UNSIGNED_BYTE, atlas.data());
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
}

bool Renderer::init(const Scene& scene) {
    glGenVertexArrays(1, &vao_);
    glBindVertexArray(vao_);
    trace_ = compile(std::string(SHADER_scene_glsl) + SHADER_materials_glsl + SHADER_trace_frag);
    if (!trace_) return false;
    if (!(accumulate_ = compile(SHADER_accumulate_frag))) return false;
    if (!(denoise_ = compile(SHADER_denoise_frag))) return false;
    if (!(bloom_ = compile(SHADER_bloom_frag))) return false;
    if (!(present_ = compile(SHADER_present_frag))) return false;
    uploadScene(scene);
    return true;
}

bool Renderer::makeTarget(Target& t, int w, int h, GLenum f0, GLenum f1, bool linear) {
    if (t.fbo) {
        glDeleteFramebuffers(1, &t.fbo);
        glDeleteTextures(2, t.tex);
    }
    t = Target{};
    t.w = w;
    t.h = h;
    glGenFramebuffers(1, &t.fbo);
    glBindFramebuffer(GL_FRAMEBUFFER, t.fbo);
    const GLenum formats[2] = {f0, f1};
    const GLenum buffers[2] = {GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT0 + 1};
    int n = f1 ? 2 : 1;
    for (int i = 0; i < n; i++) {
        glGenTextures(1, &t.tex[i]);
        glBindTexture(GL_TEXTURE_2D, t.tex[i]);
        glTexImage2D(GL_TEXTURE_2D, 0, (GLint)formats[i], w, h, 0, GL_RGBA, GL_FLOAT, nullptr);
        GLint filter = linear ? GL_LINEAR : GL_NEAREST;
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, filter);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, filter);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glFramebufferTexture2D(GL_FRAMEBUFFER, buffers[i], GL_TEXTURE_2D, t.tex[i], 0);
    }
    glDrawBuffers(n, buffers);
    return glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
}

bool Renderer::resize(int w, int h) {
    w_ = w;
    h_ = h;
    reset_ = true;
    bool ok = true;
    for (int i = 0; i < 2; i++) {
        ok = makeTarget(raw_[i], w, h, GL_RGBA16F, GL_RGBA16F, false) && ok;
        ok = makeTarget(history_[i], w, h, GL_RGBA32F, 0, false) && ok;
        ok = makeTarget(filtered_[i], w, h, GL_RGBA16F, 0, true) && ok;
    }
    for (Target& t : blur_) {
        w = std::max(1, w / 2);
        h = std::max(1, h / 2);
        ok = makeTarget(t, w, h, GL_RGBA16F, 0, true) && ok;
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

void Renderer::setBounces(int n) {
    if (n != bounces_) reset_ = true;
    bounces_ = n;
}

void Renderer::render(const Camera& cam, int outW, int outH, float scale) {
    if (failed_ || outW <= 0 || outH <= 0) return;
    int w = std::max(16, (int)(outW * scale)), h = std::max(16, (int)(outH * scale));
    if ((w != w_ || h != h_) && !resize(w, h)) {
        failed_ = true;
        return;
    }
    glDisable(GL_BLEND);
    bool moving = !same(cam.pos, prev_.pos) || !same(cam.forward, prev_.forward);
    if (reset_ || moving) samples_ = 0;

    if (samples_ < MAX_SAMPLES) {
        int old = cur_;
        cur_ = 1 - cur_;
        // 1) 광선 추적
        begin(trace_, &raw_[cur_], w, h);
        bind("uScene", 0, sceneTex_);
        bind("uSigns", 1, signTex_);
        glUniform4i(glGetUniformLocation(program_, "uStart"), start_[0], start_[1], start_[2], start_[3]);
        glUniform4i(glGetUniformLocation(program_, "uCount"), count_[0], count_[1], count_[2], count_[3]);
        uniform("uCamPos", cam.pos);
        uniform("uCamRight", cam.right);
        uniform("uCamUp", cam.up);
        uniform("uCamForward", cam.forward);
        uniform("uTanFov", cam.tanHalfFov);
        uniform("uFrame", frame_++);
        uniform("uBounces", bounces_);
        draw();

        // 2) 이전 프레임과 누적
        begin(accumulate_, &history_[cur_], w, h);
        bind("uColor", 0, raw_[cur_].tex[0]);
        bind("uGuide", 1, raw_[cur_].tex[1]);
        bind("uHistory", 2, history_[old].tex[0]);
        bind("uPrevGuide", 3, raw_[old].tex[1]);
        uniform("uCamPos", cam.pos);
        uniform("uCamRight", cam.right);
        uniform("uCamUp", cam.up);
        uniform("uCamForward", cam.forward);
        uniform("uPrevPos", prev_.pos);
        uniform("uPrevRight", prev_.right);
        uniform("uPrevUp", prev_.up);
        uniform("uPrevForward", prev_.forward);
        uniform("uTanFov", cam.tanHalfFov);
        uniform("uMoving", (int)moving);
        uniform("uReset", (int)reset_);
        draw();
        prev_ = cam;
        reset_ = false;
        samples_++;

        // 3) 잡음 제거: 간격을 1, 2, 4로 넓혀 가며 세 번
        GLuint src = history_[cur_].tex[0];
        for (int i = 0; i < 3; i++) {
            begin(denoise_, &filtered_[i % 2], w, h);
            bind("uColor", 0, src);
            bind("uGuide", 1, raw_[cur_].tex[1]);
            uniform("uStep", 1 << i);
            draw();
            src = filtered_[i % 2].tex[0];
        }

        // 4) 빛 번짐: 줄이면서 흐리고, 키우면서 더하기
        for (int i = 0; i < BLOOM_LEVELS; i++) {
            begin(bloom_, &blur_[i], blur_[i].w, blur_[i].h);
            bind("uColor", 0, i == 0 ? src : blur_[i - 1].tex[0]);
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

    // 5) 화면 출력
    begin(present_, nullptr, outW, outH);
    bind("uColor", 0, filtered_[0].tex[0]);
    bind("uBloom", 1, blur_[0].tex[0]);
    draw();
}
