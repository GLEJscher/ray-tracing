#pragma once
#include "scene.h"

struct Input {
    bool forward = false, back = false, left = false, right = false;
    bool turnLeft = false, turnRight = false, run = false;
    bool up = false, down = false;  // 날 때 오르내리기. 걸을 때 down을 누르면 앉고, 다시 누르면 일어섭니다.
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
    bool crouched_ = false, downHeld_ = false;  // downHeld_: 지난 프레임에도 누르고 있었는지
};
