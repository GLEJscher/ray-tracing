#pragma once
#include "scene.h"

struct Input {
    bool forward = false, back = false, left = false, right = false;
    bool turnLeft = false, turnRight = false, run = false;
    bool up = false, down = false;  // 날 때 오르내리기
    float mouseX = 0, mouseY = 0;   // 이번 프레임의 마우스 이동량(픽셀)
};

struct Camera {
    Vec3 pos, right, up, forward;
    float tanHalfFov;
};

class Player {
public:
    // 그 맵의 시작 위치로
    void reset(const Scene& scene);
    // 눈의 위치를 직접 정합니다. (스크린샷용)
    void place(Vec3 eye, float yaw, float pitch);
    void update(const Input& in, const Scene& scene, float dt);
    void toggleFly(const Scene& scene);
    // 앉기와 일어서기. 짧게 눌러도 놓치지 않게 키를 누른 순간 부릅니다. 나는 중에는 무시합니다.
    void toggleCrouch() { crouched_ = !crouched_ && !flying_; }
    bool flying() const { return flying_; }
    Camera camera() const;

private:
    void walk(const Input& in, const Scene& scene, float dt);
    void fly(const Input& in, const Scene& scene, float dt);

    Vec3 pos_;             // y는 발 높이
    Vec3 vel_;
    float eye_ = 1.65f;    // 발에서 눈까지의 높이. 앉으면 낮아집니다.
    float camY_ = 1.65f;   // 실제 카메라 높이. 계단이나 앉기에서 부드럽게 따라갑니다.
    float yaw_ = 0, pitch_ = 0;
    bool flying_ = false;
    bool crouched_ = false;
};
