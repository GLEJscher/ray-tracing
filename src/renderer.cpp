#include "renderer.h"
#include "photos.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

#include "neon_signs.h"
#include "textures.h"
#include "shaders.h"  // CMake가 shaders/ 폴더로 만들어 주는 파일

namespace {
#ifdef __EMSCRIPTEN__
const char* HEADER =
    "#version 300 es\nprecision highp float;\nprecision highp int;\nprecision highp sampler2D;\nprecision highp usampler2D;\nprecision mediump sampler2DArray;\n";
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

// 법선(12비트씩)과 색(제곱근으로 바꿔 8비트씩)을 실수 하나에 담습니다.
float packNormal(Vec3 n) {
    float k = 1 / (std::fabs(n.x) + std::fabs(n.y) + std::fabs(n.z) + 1e-9f), x = n.x * k, y = n.y * k;
    if (n.z < 0) {
        float ox = x;
        x = (1 - std::fabs(y)) * (x >= 0 ? 1 : -1);
        y = (1 - std::fabs(ox)) * (y >= 0 ? 1 : -1);
    }
    return (float)((int)std::lround((x + 1) * 2047.5f) + 4096 * (int)std::lround((y + 1) * 2047.5f));
}
float packColor(Vec3 c) {
    auto k = [](float v) { return (int)std::lround(std::sqrt(std::clamp(v, 0.0f, 1.0f)) * 255); };
    return (float)(k(c.x) + 256 * k(c.y) + 65536 * k(c.z));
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

// 장면을 텍스처에 담아 셰이더로 보냅니다. 한 줄은 픽셀 네 개입니다.
// 줄 순서: 물체(나무의 잎 순서), 나무의 마디, 조명, 칸별 조명 표, 재질 표
void Renderer::load(const Scene& s) {
    std::vector<float> d;
    auto put = [&](Vec3 v, float w) { d.insert(d.end(), {v.x, v.y, v.z, w}); };
    auto rows = [&] { return (int)d.size() / 16; };
    auto code = [](int material, int shape) { return (float)(material + 64 * shape); };

    std::vector<int> owner(s.lights.size(), 0);  // 조명마다 그 빛을 내는 물체의 줄 번호
    for (const Item& it : s.items) {
        int light = -1;
        if (it.shape == SHAPE_BOX) {
            const Box& b = s.boxes[it.index];
            light = b.light;
            if (light >= 0) owner[light] = rows();
            put(b.center, code(b.material, it.shape));
            put(b.half, b.param);
            put(b.color, b.rough);
            put({(float)light, 0, 0}, 0);
        } else if (it.shape == SHAPE_CAPSULE) {
            const Capsule& c = s.capsules[it.index];
            put(c.a, code(c.material, it.shape));
            put(c.b, c.radius);
            put(c.color, 0.35f);
            put({-1, 0, 0}, 0);
        } else if (it.shape == SHAPE_SPHERE) {
            const Sphere& p = s.spheres[it.index];
            light = p.light;
            if (light >= 0) owner[light] = rows();
            put(p.center, code(p.material, it.shape));
            put({p.radius, p.radius, p.radius}, 0);
            put(p.color, 0.4f);
            put({(float)light, 0, 0}, 0);
        } else {
            const Face& f = s.faces[it.index];
            put(f.a, code(f.material, it.shape));
            put(f.u, packNormal(f.na));
            put(f.v, packNormal(f.nu));
            put({packColor(f.color), f.rough, packNormal(f.nv)}, f.param);
        }
    }
    loadTree(s);
    row_[1] = rows();
    row_[2] = (int)s.lights.size();
    for (size_t i = 0; i < s.lights.size(); i++) {
        const Light& l = s.lights[i];
        put(l.center, (float)l.shape);
        put(l.half, (float)owner[i]);
        put(l.radiance, lightPower(l));
        put({}, 0);
    }
    coarse_ = s.coarseRoot;
    gridStart_ = rows();
    for (int light : s.grid.lights) d.push_back((float)light);
    row_[3] = rows();
    for (int m = 0; m < MAT_COUNT; m++) {
        const MaterialInfo& k = materialInfo(m);
        const int photo = photos_ && s.env.photos ? photoFor(m) : -1;
        if (photo >= 0) {   // 사진에는 때와 얼룩이 이미 있으니 덧칠을 줄입니다.
            put({(float)(TEX_COUNT + photo), 0.04f, 0.8f}, 1);
            put({0, k.grime * 0.6f, photoInfo(photo).meters}, photoInfo(photo).scatter ? 2.0f : 1.0f);
        } else {
            put({(float)k.texture, k.f0, k.bump}, k.rough);
            put({k.metal ? 1.0f : 0.0f, k.grime, TEX_METERS[k.texture]}, 0);
        }
        put({}, 0);
        put({}, 0);
    }
    // 안개를 밝히는 센 조명들. 모든 픽셀이 훑으므로 티가 나지 않는 약한 조명은 뺍니다.
    std::vector<int> strong(s.lights.size());
    for (size_t i = 0; i < strong.size(); i++) strong[i] = (int)i;
    std::sort(strong.begin(), strong.end(), [&](int a, int b) { return lightPower(s.lights[a]) > lightPower(s.lights[b]); });
    fogRow_ = rows();
    fogCount_ = 0;
    for (int i : strong) {
        const Light& l = s.lights[i];
        if (l.shape == 4) continue;
        if (fogCount_ == 40 || lightPower(l) < lightPower(s.lights[strong[0]]) * 0.02f) break;
        put(l.center, (float)l.shape);
        put(l.half, 0);
        put(l.radiance, lightPower(l));
        put({}, 0);
        fogCount_++;
    }
    grid_ = s.grid;
    env_ = s.env;
    moonSize_ = 0;
    for (const Light& l : s.lights)
        if (l.shape == 4) moon_ = l.center, moonSize_ = l.half.x;
    reset_ = true;

    const int height = (rows() + 255) / 256;   // 가로 한 줄에 256줄씩
    d.resize((size_t)height * 1024 * 4);
    if (sceneTex_) glDeleteTextures(1, &sceneTex_);
    glGenTextures(1, &sceneTex_);
    glBindTexture(GL_TEXTURE_2D, sceneTex_);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA32F, 1024, height, 0, GL_RGBA, GL_FLOAT, d.data());
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
}

// 나무의 마디를 픽셀 두 개로 압축해 올립니다. 경계는 맵 전체를 65535칸으로 나눈 눈금에, 늘 바깥쪽으로 맞춥니다.
// 광선 하나가 마디를 수십 개씩 읽기 때문에 크기를 줄이면 그만큼 빨라집니다.
void Renderer::loadTree(const Scene& s) {
    float lo[3] = {1e9f, 1e9f, 1e9f}, hi[3] = {-1e9f, -1e9f, -1e9f};
    for (const Node& n : s.nodes)
        for (int k = 0; k < 2; k++) {
            const float a[3] = {n.lo[k].x, n.lo[k].y, n.lo[k].z}, b[3] = {n.hi[k].x, n.hi[k].y, n.hi[k].z};
            for (int i = 0; i < 3; i++) lo[i] = std::min(lo[i], a[i]), hi[i] = std::max(hi[i], b[i]);
        }
    float step[3];
    for (int i = 0; i < 3; i++) step[i] = (hi[i] - lo[i]) / 65533.0f, lo[i] -= step[i];
    treeLo_ = {lo[0], lo[1], lo[2]};
    treeStep_ = {step[0], step[1], step[2]};

    const int height = ((int)s.nodes.size() + 511) / 512;
    std::vector<uint32_t> d((size_t)height * 4096);
    uint32_t* at = d.data();
    for (const Node& n : s.nodes)
        for (int k = 0; k < 2; k++, at += 4) {
            const float a[3] = {n.lo[k].x, n.lo[k].y, n.lo[k].z}, b[3] = {n.hi[k].x, n.hi[k].y, n.hi[k].z};
            uint32_t q[6];
            for (int i = 0; i < 3; i++) {
                q[i] = (uint32_t)std::max(0.0f, std::floor((a[i] - lo[i]) / step[i] - 0.02f));
                q[i + 3] = (uint32_t)std::min(65535.0f, std::ceil((b[i] - lo[i]) / step[i] + 0.02f));
            }
            for (int i = 0; i < 3; i++) at[i] = q[i * 2] | q[i * 2 + 1] << 16;
            at[3] = (uint32_t)n.child[k];
        }
    if (nodeTex_) glDeleteTextures(1, &nodeTex_);
    glGenTextures(1, &nodeTex_);
    glBindTexture(GL_TEXTURE_2D, nodeTex_);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA32UI, 1024, height, 0, GL_RGBA_INTEGER, GL_UNSIGNED_INT, d.data());
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
}

bool Renderer::init(const std::string& photoDir) {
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

    if (!(bake_ = compile(SHADER_bake_frag))) return false;
    bakeTextures(photoDir);
#ifndef __EMSCRIPTEN__
    glGenQueries(4, query_);
#endif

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

// 질감을 한 장씩 그려 배열 텍스처에 담고, 멀리서 볼 때 쓸 작은 그림도 만들어 둡니다.
void Renderer::bakeTextures(const std::string& photoDir) {
    std::vector<uint8_t> photo[PHOTO_COUNT][2];
    photos_ = true;
    for (int i = 0; i < PHOTO_COUNT && photos_; i++) photos_ = loadPhoto(photoDir, i, TEX_SIZE, photo[i][0], photo[i][1]);
    if (!photos_) std::fprintf(stderr, "사진 질감을 찾지 못해 수식 질감을 씁니다: %s\n", photoDir.c_str());
    const int layers = TEX_COUNT + (photos_ ? (int)PHOTO_COUNT : 0);
    GLuint* arrays[2] = {&texA_, &texB_};
    for (GLuint* t : arrays) {
        glGenTextures(1, t);
        glBindTexture(GL_TEXTURE_2D_ARRAY, *t);
        for (int i = 0; i < TEX_LEVELS; i++)
            glTexImage3D(GL_TEXTURE_2D_ARRAY, i, GL_RGBA8, TEX_SIZE >> i, TEX_SIZE >> i, layers, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
        glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
        glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_S, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_T, GL_REPEAT);
    }
    Target draft;
    makeTarget(draft, TEX_SIZE, TEX_SIZE, 2, false);
    Target layer;
    glGenFramebuffers(1, &layer.fbo);
    for (int i = 0; i < TEX_COUNT; i++) {
        for (int pass = 0; pass < 2; pass++) {
            begin(bake_, pass ? &layer : &draft, TEX_SIZE, TEX_SIZE);
            if (pass) {
                const GLenum buffers[2] = {GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT0 + 1};
                glFramebufferTextureLayer(GL_FRAMEBUFFER, buffers[0], texA_, 0, i);
                glFramebufferTextureLayer(GL_FRAMEBUFFER, buffers[1], texB_, 0, i);
                glDrawBuffers(2, buffers);
            }
            // 1단계에서만 읽지만, 그리는 중인 그림을 묶어 두지 않도록 0단계에서는 비웁니다.
            bind("uColor", 0, pass ? draft.tex[0] : 0);
            bind("uHeight", 1, pass ? draft.tex[1] : 0);
            uniform("uLayer", i);
            uniform("uPass", pass);
            uniform("uMeters", TEX_METERS[i]);
            draw();
        }
    }
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    for (int k = 0; k < 2; k++) {
        glBindTexture(GL_TEXTURE_2D_ARRAY, *arrays[k]);
        for (int i = 0; i < PHOTO_COUNT && photos_; i++)
            glTexSubImage3D(GL_TEXTURE_2D_ARRAY, 0, 0, 0, TEX_COUNT + i, TEX_SIZE, TEX_SIZE, 1, GL_RGBA, GL_UNSIGNED_BYTE, photo[i][k].data());
        glGenerateMipmap(GL_TEXTURE_2D_ARRAY);
    }
    glDeleteFramebuffers(1, &layer.fbo);
    glDeleteFramebuffers(1, &draft.fbo);
    glDeleteTextures(4, draft.tex);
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

// 추적 해상도가 바뀌어도 지금까지 모은 빛을 버리지 않도록 옛 그림을 새 크기로 옮깁니다.
void Renderer::carryOver(Target& to, Target& from, int count) {
    glBindFramebuffer(GL_READ_FRAMEBUFFER, from.fbo);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, to.fbo);
    GLenum all[4], one[4];
    for (int i = 0; i < count; i++) all[i] = GL_COLOR_ATTACHMENT0 + i;
    for (int i = 0; i < count; i++) {
        for (int k = 0; k < count; k++) one[k] = k == i ? all[k] : (GLenum)GL_NONE;
        glReadBuffer(all[i]);
        glDrawBuffers(count, one);
        glBlitFramebuffer(0, 0, from.w, from.h, 0, 0, to.w, to.h, GL_COLOR_BUFFER_BIT, GL_NEAREST);
    }
    glDrawBuffers(count, all);
    glDeleteFramebuffers(1, &from.fbo);
    glDeleteTextures(4, from.tex);
}

bool Renderer::resize(int w, int h, int outW, int outH) {
    if (outW == outW_ && outH == outH_ && w_ > 0) {   // 추적 해상도만 바뀐 경우
        w_ = w;
        h_ = h;
        bool ok = makeTarget(merged_, w, h, 1, false);
        for (int i = 0; i < 2; i++) {
            Target raw = raw_[i], light = light_[i];
            raw_[i] = light_[i] = Target{};
            ok = makeTarget(raw_[i], w, h, 4, false) && makeTarget(light_[i], w, h, 2, false) && ok;
            carryOver(raw_[i], raw, 4);
            carryOver(light_[i], light, 2);
            ok = makeTarget(filtered_[i], w, h, 2, false) && ok;
        }
        if (!ok) error_ = "화면 버퍼를 만들지 못했습니다.";
        return ok;
    }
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
void Renderer::bind(const char* name, int unit, GLuint tex, GLenum kind) {
    glActiveTexture(GL_TEXTURE0 + unit);
    glBindTexture(kind, tex);
    glUniform1i(glGetUniformLocation(program_, name), unit);
}
void Renderer::uniform(const char* name, Vec3 v) { glUniform3f(glGetUniformLocation(program_, name), v.x, v.y, v.z); }
void Renderer::uniform(const char* name, int v) { glUniform1i(glGetUniformLocation(program_, name), v); }
void Renderer::uniform(const char* name, float v) { glUniform1f(glGetUniformLocation(program_, name), v); }
void Renderer::draw() { glDrawArrays(GL_TRIANGLES, 0, 3); }

void Renderer::setBounces(int n) { bounces_ = n; }

void Renderer::bindScene() {
    bind("uScene", 0, sceneTex_);
    bind("uNodes", 9, nodeTex_);
    uniform("uTreeLo", treeLo_);
    uniform("uTreeStep", treeStep_);
    bind("uTexA", 7, texA_, GL_TEXTURE_2D_ARRAY);
    bind("uTexB", 8, texB_, GL_TEXTURE_2D_ARRAY);
    glUniform4i(glGetUniformLocation(program_, "uRow"), row_[0], row_[1], row_[2], row_[3]);
    glUniform3i(glGetUniformLocation(program_, "uGridSize"), grid_.nx, grid_.nz, gridStart_);
    glUniform2f(glGetUniformLocation(program_, "uGridOrigin"), grid_.x, grid_.z);
    uniform("uFloor", env_.floor);
    uniform("uCoarse", coarse_);
    uniform("uHaze", env_.haze);
    uniform("uFog", env_.fog);
    uniform("uFogStart", env_.fogStart);
    uniform("uFogRow", fogRow_);
    uniform("uFogCount", fogCount_);
    uniform("uAmbient", env_.ambient);
    uniform("uFogColor", env_.fogColor);
    uniform("uAge", env_.age);
    uniform("uRust", photos_ && env_.photos ? (float)(TEX_COUNT + PHOTO_RUST) : 0.0f);
    uniform("uAo", env_.ao);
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

#ifndef __EMSCRIPTEN__
    // 그래픽카드가 쓴 시간을 잽니다. 결과는 몇 프레임 뒤에 나오므로 네 개를 돌려 씁니다.
    GLuint done = 0, ns = 0, query = query_[queryAt_ % 4];
    const bool timed = samples_ < MAX_SAMPLES;
    if (timed) {
        if (queryAt_ >= 4) glGetQueryObjectuiv(query, GL_QUERY_RESULT_AVAILABLE, &done);
        if (done) {
            glGetQueryObjectuiv(query, GL_QUERY_RESULT, &ns);
            gpuMs_ = ns * 1e-6f;
        }
        queryAt_++;
        glBeginQuery(GL_TIME_ELAPSED, query);
    }
#endif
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
        uniform("uWet", env_.wet);
        uniform("uPixel", 2 * cam.tanHalfFov / outH);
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
            uniform("uFirst", (int)(i == 0));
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
    uniform("uGrade", env_.grade);
    uniform("uSharp", 0.17f + 0.04f * std::max(0.0f, 1 - samples_ / 30.0f));  // 움직일 때 조금 더 또렷하게
    draw();
#ifndef __EMSCRIPTEN__
    if (timed) glEndQuery(GL_TIME_ELAPSED);
#endif
}
