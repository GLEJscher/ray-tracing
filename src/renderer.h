#pragma once
#include <string>
#include <vector>

#include "gl.h"
#include "player.h"
#include "scene.h"

// 한 프레임의 흐름: 광선 추적 -> 누적 -> 잡음 제거 -> 합치기 -> 화면 해상도로 복원 -> 빛 번짐 -> 출력
class Renderer {
public:
    static constexpr int MAX_SAMPLES = 800;  // 멈춘 채 이만큼 쌓이면 더 계산하지 않고 쉽니다.

    // 실패하면 false를 돌려주고 error()에 이유를 남깁니다.
    // photoDir = 사진 질감이 든 폴더(끝에 / 포함). 없으면 수식 질감만 씁니다.
    bool init(const std::string& photoDir);
    // 맵을 그래픽카드로 올립니다. 맵을 바꿀 때마다 다시 부릅니다.
    void load(const Scene& scene);
    // outW x outH 화면에, 그 크기의 scale배 해상도로 추적해서 그립니다.
    void render(const Camera& cam, int outW, int outH, float scale);
    void setBounces(int n);
    int samples() const { return samples_; }
    int traceWidth() const { return w_; }
    int traceHeight() const { return h_; }
    float gpuMs() const { return gpuMs_; }  // 최근 한 프레임을 그리는 데 그래픽카드가 쓴 시간. 모르면 0
    const std::string& error() const { return error_; }

private:
    struct Target {
        GLuint fbo = 0;
        GLuint tex[4] = {};
        int w = 0, h = 0;
    };
    static constexpr int BLOOM_LEVELS = 6;

    GLuint compile(const std::string& fragment);
    bool makeTarget(Target& t, int w, int h, int count, bool linear);
    void bakeTextures(const std::string& photoDir);
    void loadTree(const Scene& s);
    void carryOver(Target& to, Target& from, int count);
    bool resize(int w, int h, int outW, int outH);
    void begin(GLuint program, const Target* target, int w, int h);
    void bind(const char* name, int unit, GLuint tex, GLenum kind = GL_TEXTURE_2D);
    void bindScene();
    void setCamera(const Camera& cam);
    void uniform(const char* name, Vec3 v);
    void uniform(const char* name, int v);
    void uniform(const char* name, float v);
    void draw();

    GLuint trace_ = 0, accumulate_ = 0, denoise_ = 0, composite_ = 0, resolve_ = 0, bake_ = 0, bloom_ = 0, present_ = 0;
    GLuint program_ = 0, vao_ = 0, sceneTex_ = 0, nodeTex_ = 0, signTex_ = 0, texA_ = 0, texB_ = 0;
    int row_[4] = {};   // uRow: 나무, 조명, 조명 개수, 재질 표
    Target raw_[2], light_[2], filtered_[2], merged_, resolved_[2], blur_[BLOOM_LEVELS];
    Environment env_;
    LightGrid grid_;   // 표 자체는 텍스처에 있고 여기서는 크기만 씁니다.
    int gridStart_ = 0, coarse_ = 0, fogRow_ = 0, fogCount_ = 0;
    Vec3 moon_, treeLo_, treeStep_;
    float moonSize_ = 0;
    Camera prev_{};
    float jitter_[2] = {}, prevJitter_[2] = {};
    int w_ = 0, h_ = 0, outW_ = 0, outH_ = 0, frame_ = 0, samples_ = 0, cur_ = 0, bounces_ = 5;
    GLuint query_[4] = {};
    int queryAt_ = 0;
    float gpuMs_ = 0;
    bool reset_ = true, failed_ = false, photos_ = false;
    std::string error_;
};
