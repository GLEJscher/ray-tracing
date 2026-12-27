#include "player.h"

#include <algorithm>

namespace {
constexpr float EYE_HEIGHT = 1.65f, RADIUS = 0.32f;
constexpr float WALK = 2.6f, RUN = 5.2f, MOUSE_SPEED = 0.0022f, KEY_TURN = 1.8f;

// 플레이어(원기둥)가 상자를 파고들었으면 바깥으로 밀어냅니다.
// 부딪힌 방향으로만 밀기 때문에 벽을 따라 자연스럽게 미끄러집니다.
void collide(Vec3& p, const Scene& scene) {
    for (const Box& b : scene.boxes) {
        if (b.center.y - b.half.y > EYE_HEIGHT + 0.1f || b.center.y + b.half.y < 0.15f) continue;
        float dx = p.x - b.center.x, dz = p.z - b.center.z;
        float cx = std::clamp(dx, -b.half.x, b.half.x), cz = std::clamp(dz, -b.half.z, b.half.z);
        float ox = dx - cx, oz = dz - cz, d2 = ox * ox + oz * oz;
        if (d2 >= RADIUS * RADIUS) continue;
        if (d2 > 1e-8f) {
            float d = std::sqrt(d2), push = (RADIUS - d) / d;
            p.x += ox * push;
            p.z += oz * push;
        } else {  // 중심이 상자 안에 있으면 가장 가까운 면으로
            float px = b.half.x - std::fabs(dx) + RADIUS, pz = b.half.z - std::fabs(dz) + RADIUS;
            if (px < pz) p.x += dx < 0 ? -px : px;
            else p.z += dz < 0 ? -pz : pz;
        }
    }
}
}  // namespace

void Player::reset() { *this = Player(); }

void Player::place(Vec3 pos, float yaw, float pitch) {
    pos_ = pos;
    yaw_ = yaw;
    pitch_ = pitch;
}

void Player::update(const Input& in, const Scene& scene, float dt) {
    dt = std::min(dt, 0.1f);
    yaw_ += in.mouseX * MOUSE_SPEED + (in.turnRight - in.turnLeft) * KEY_TURN * dt;
    pitch_ = std::clamp(pitch_ - in.mouseY * MOUSE_SPEED, -1.5f, 1.5f);

    float f = (float)(in.forward - in.back), s = (float)(in.right - in.left);
    float len = std::max(1.0f, std::hypot(f, s)), speed = (in.run ? RUN : WALK) / len;
    Vec3 want{(std::sin(yaw_) * f + std::cos(yaw_) * s) * speed, 0, (-std::cos(yaw_) * f + std::sin(yaw_) * s) * speed};
    vel_ = vel_ + (want - vel_) * (1 - std::exp(-12 * dt));
    // 완전히 멈춰야 화면이 선명하게 누적되므로 아주 느린 속도는 0으로 만듭니다.
    if (f == 0 && s == 0 && std::hypot(vel_.x, vel_.z) < 0.03f) vel_ = {};
    if (vel_.x == 0 && vel_.z == 0) return;

    // 벽을 뚫지 않도록 짧게 나눠서 이동합니다.
    int steps = std::max(1, (int)std::ceil(std::hypot(vel_.x, vel_.z) * dt / 0.1f));
    for (int i = 0; i < steps; i++) {
        pos_ = pos_ + vel_ * (dt / steps);
        collide(pos_, scene);
        collide(pos_, scene);
    }
}

Camera Player::camera() const {
    float cy = std::cos(yaw_), sy = std::sin(yaw_), cp = std::cos(pitch_), sp = std::sin(pitch_);
    return {pos_, {cy, 0, sy}, {-sy * sp, cp, cy * sp}, {sy * cp, sp, -cy * cp}, 0.62f};
}
