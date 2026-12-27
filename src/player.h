#pragma once
#include "scene.h"

struct Input {
    bool forward = false, back = false, left = false, right = false;
    bool turnLeft = false, turnRight = false, run = false;
    float mouseX = 0, mouseY = 0;  // 이번 프레임의 마우스 이동량(픽셀)
};

struct Camera {
    Vec3 pos, right, up, forward;
    float tanHalfFov;
};

class Player {
public:
    void reset();
    void place(Vec3 pos, float yaw, float pitch);
    void update(const Input& in, const Scene& scene, float dt);
    Camera camera() const;

private:
    Vec3 pos_{0.3f, 1.65f, 7.5f};
    Vec3 vel_;
    float yaw_ = 0, pitch_ = 0;
};
