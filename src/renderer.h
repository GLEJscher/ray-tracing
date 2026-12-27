#pragma once
#include <string>
#include <vector>

#include "gl.h"
#include "player.h"
#include "scene.h"

// 한 프레임의 흐름: 광선 추적 -> 누적 -> 잡음 제거 -> 빛 번짐 -> 화면 출력
class Renderer {
public:
    static constexpr int MAX_SAMPLES = 3000;  // 이만큼 쌓이면 더 계산하지 않고 쉽니다.

    // 실패하면 false를 돌려주고 error()에 이유를 남깁니다.
    bool init(const Scene& scene);
    // outW x outH 화면에, 그 크기의 scale배 해상도로 추적해서 그립니다.
    void render(const Camera& cam, int outW, int outH, float scale);
    void setBounces(int n);
    int samples() const { return samples_; }
    const std::string& error() const { return error_; }

private:
    struct Target {
        GLuint fbo = 0;
        GLuint tex[2] = {0, 0};
        int w = 0, h = 0;
    };
    static constexpr int BLOOM_LEVELS = 5;

    GLuint compile(const std::string& fragment);
    void uploadScene(const Scene& scene);
    bool makeTarget(Target& t, int w, int h, GLenum format0, GLenum format1, bool linear);
    bool resize(int w, int h);
    void begin(GLuint program, const Target* target, int w, int h);
    void bind(const char* name, int unit, GLuint tex);
    void uniform(const char* name, Vec3 v);
    void uniform(const char* name, int v);
    void uniform(const char* name, float v);
    void draw();

    GLuint trace_ = 0, accumulate_ = 0, denoise_ = 0, bloom_ = 0, present_ = 0;
    GLuint program_ = 0, vao_ = 0, sceneTex_ = 0, signTex_ = 0;
    int start_[4] = {}, count_[4] = {};
    Target raw_[2], history_[2], filtered_[2], blur_[BLOOM_LEVELS];
    Camera prev_{};
    int w_ = 0, h_ = 0, frame_ = 0, samples_ = 0, cur_ = 0, bounces_ = 5;
    bool reset_ = true, failed_ = false;
    std::string error_;
};
