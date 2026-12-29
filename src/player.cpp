#include "player.h"

#include <algorithm>

namespace {
constexpr float STAND = 1.65f, CROUCH = 0.95f, FLY = 0.3f;   // 발에서 눈까지
constexpr float ABOVE_EYE = 0.12f, RADIUS = 0.32f, STEP = 0.36f;  // STEP: 걸어서 오를 수 있는 턱
constexpr float WALK_SPEED = 3.0f, RUN_SPEED = 6.8f, CROUCH_SPEED = 1.5f, FLY_SPEED = 6.0f, FLY_FAST = 14.0f;
constexpr float MOUSE_SPEED = 0.0016f, KEY_TURN = 1.8f, GRAVITY = 14.0f;

// 원(플레이어)과 상자의 수평 거리의 제곱
float gap2(const Vec3& p, const Box& b) {
    float dx = std::max(std::fabs(p.x - b.center.x) - b.half.x, 0.0f);
    float dz = std::max(std::fabs(p.z - b.center.z) - b.half.z, 0.0f);
    return dx * dx + dz * dz;
}
float top(const Box& b) { return b.center.y + b.half.y; }
float bottom(const Box& b) { return b.center.y - b.half.y; }

// (x, z)에 있는 반지름 r의 둥근 기둥 밖으로 밀어냅니다.
void pushOut(Vec3& p, float x, float z, float r) {
    float dx = p.x - x, dz = p.z - z, d = std::hypot(dx, dz);
    if (d >= r + RADIUS || d < 1e-4f) return;
    p.x = x + dx / d * (r + RADIUS);
    p.z = z + dz / d * (r + RADIUS);
}

// 몸(p.y부터 height까지의 원기둥)이 물체를 파고들었으면 옆으로 밀어냅니다.
// 부딪힌 방향으로만 밀기 때문에 벽을 따라 자연스럽게 미끄러집니다. step보다 낮은 턱은 무시합니다.
void collide(Vec3& p, float height, float step, const Scene& scene) {
    float head = p.y + height;
    for (const Box& b : scene.solids) {
        if (bottom(b) >= head || top(b) <= p.y + step) continue;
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
    for (const Sphere& s : scene.spheres) {  // 거울 공과 유리 공. 나뭇잎이나 등불은 통과합니다.
        if (s.material != MAT_MIRROR && s.material != MAT_GLASS) continue;
        float dy = s.center.y - std::clamp(s.center.y, p.y, head), r2 = s.radius * s.radius - dy * dy;
        if (r2 > 0) pushOut(p, s.center.x, s.center.z, std::sqrt(r2));
    }
    for (const Capsule& c : scene.capsules) {  // 기둥, 배관, 나무줄기. 전선처럼 가로로 놓인 것은 통과합니다.
        float dy = c.b.y - c.a.y;
        if (std::fabs(dy) < 0.4f || std::max(c.a.y, c.b.y) < p.y + step || std::min(c.a.y, c.b.y) > head) continue;
        float t = std::clamp((p.y + height * 0.5f - c.a.y) / dy, 0.0f, 1.0f);
        pushOut(p, c.a.x + (c.b.x - c.a.x) * t, c.a.z + (c.b.z - c.a.z) * t, c.radius);
    }
}

// 몸의 중심이 물체 속에 있는지
bool buried(const Vec3& p, float height, float step, const Scene& scene) {
    for (const Box& b : scene.solids)
        if (bottom(b) < p.y + height && top(b) > p.y + step && gap2(p, b) == 0) return true;
    return false;
}

void keepInside(Vec3& p, const Scene& scene) {
    p.x = std::clamp(p.x, scene.env.lo.x, scene.env.hi.x);
    p.z = std::clamp(p.z, scene.env.lo.z, scene.env.hi.z);
}

// 옆으로 움직이고 부딪힌 만큼 밀려납니다. 몸보다 좁은 틈에서 양쪽에 밀려
// 물체 속으로 들어가거나 멀리 튕겨 나갈 때는 움직이지 않습니다.
void slide(Vec3& p, float dx, float dz, float height, float step, const Scene& scene) {
    const Vec3 from = p;
    p.x += dx;
    p.z += dz;
    for (int k = 0; k < 2; k++) collide(p, height, step, scene);
    keepInside(p, scene);
    if ((std::hypot(p.x - from.x, p.z - from.z) > 0.5f || buried(p, height, step, scene)) && !buried(from, height, step, scene)) p = from;
}

// 발밑에서 디딜 수 있는 가장 높은 면
float support(const Vec3& p, float step, const Scene& scene) {
    float y = 0;
    for (const Box& b : scene.solids)
        if (top(b) <= p.y + step && top(b) > y && gap2(p, b) < RADIUS * RADIUS * 0.5f) y = top(b);
    return y;
}

// 그 높이로 서 있을 자리가 있는지
bool fits(const Vec3& p, float height, const Scene& scene) {
    for (const Box& b : scene.solids)
        if (top(b) > p.y + STEP && bottom(b) < p.y + height && gap2(p, b) < RADIUS * RADIUS * 0.9f) return false;
    return true;
}
}  // namespace

void Player::reset(const Scene& scene) {
    *this = Player();
    pos_ = scene.env.spawn;
    yaw_ = scene.env.spawnYaw;
    camY_ = pos_.y + eye_;
}

void Player::place(Vec3 eye, float yaw, float pitch) {
    pos_ = {eye.x, eye.y - eye_, eye.z};
    camY_ = eye.y;
    yaw_ = yaw;
    pitch_ = pitch;
}

void Player::toggleFly(const Scene& scene) {
    if (!flying_) {
        flying_ = true;
        crouched_ = false;
        eye_ = FLY;
        pos_.y = camY_ - FLY;
        vel_.y = 2.5f;  // 살짝 떠올라 바뀐 것을 알 수 있게
        return;
    }
    // 눈높이는 그대로 두고 발만 내립니다. 바로 아래에 지붕이나 바닥이 있으면 그 위에 서고, 아니면 떨어집니다.
    // 열차 밑이나 천장 등 위처럼 앉을 틈도 없는 곳에서는 벽에 끼지 않도록 계속 날게 둡니다.
    const float hang = camY_ - STAND;
    for (float y : {std::max(support(pos_, 0.01f, scene), hang), hang}) {
        const Vec3 feet{pos_.x, y, pos_.z};
        if (!fits(feet, CROUCH + ABOVE_EYE, scene) || support(feet, STEP, scene) > y + 0.01f) continue;
        flying_ = false;
        pos_ = feet;
        eye_ = fits(feet, STAND + ABOVE_EYE, scene) ? STAND : CROUCH;
        vel_.y = 0;
        return;
    }
}

void Player::update(const Input& in, const Scene& scene, float dt) {
    dt = std::min(dt, 0.1f);
    yaw_ += in.mouseX * MOUSE_SPEED + (in.turnRight - in.turnLeft) * KEY_TURN * dt;
    pitch_ = std::clamp(pitch_ - in.mouseY * MOUSE_SPEED, -1.5f, 1.5f);
    // 누르는 순간에만 바뀝니다. 날면서 C를 누른 채 내려앉아도 앉지 않습니다.
    if (in.down && !downHeld_ && !flying_) crouched_ = !crouched_;
    downHeld_ = in.down;
    if (flying_) fly(in, scene, dt);
    else walk(in, scene, dt);
}

void Player::walk(const Input& in, const Scene& scene, float dt) {
    if (crouched_) eye_ = CROUCH;
    else if (eye_ < STAND && fits(pos_, STAND + ABOVE_EYE, scene)) eye_ = STAND;  // 머리 위가 막혀 있으면 계속 앉아 있습니다.

    float f = (float)(in.forward - in.back), s = (float)(in.right - in.left);
    float speed = eye_ < STAND ? CROUCH_SPEED : (in.run ? RUN_SPEED : WALK_SPEED);
    speed /= std::max(1.0f, std::hypot(f, s));
    float blend = 1 - std::exp(-16 * dt);
    vel_.x += ((std::sin(yaw_) * f + std::cos(yaw_) * s) * speed - vel_.x) * blend;
    vel_.z += ((-std::cos(yaw_) * f + std::sin(yaw_) * s) * speed - vel_.z) * blend;
    // 완전히 멈춰야 화면이 선명하게 누적되므로 아주 느린 속도는 0으로 만듭니다.
    if (f == 0 && s == 0 && std::hypot(vel_.x, vel_.z) < 0.03f) vel_.x = vel_.z = 0;

    // 벽을 뚫지 않도록 짧게 나눠서 이동합니다.
    int steps = std::max(1, (int)std::ceil(std::hypot(vel_.x, vel_.z) * dt / 0.1f));
    for (int i = 0; i < steps && (vel_.x != 0 || vel_.z != 0); i++) {
        const Vec3 from = pos_;
        const float height = eye_ + ABOVE_EYE;
        slide(pos_, vel_.x * dt / steps, vel_.z * dt / steps, height, STEP, scene);
        float ground = support(pos_, STEP, scene);
        // 턱을 오르면 머리가 천장에 박히는 곳으로는 올라서지 않습니다.
        if (ground > pos_.y && buried({pos_.x, ground, pos_.z}, height, STEP, scene) && !buried(from, height, STEP, scene)) {
            pos_ = from;
            continue;
        }
        // 계단은 오르내릴 때 바닥에 붙어 다니고, 그보다 높은 곳에서는 떨어집니다.
        if (ground > pos_.y || (vel_.y == 0 && pos_.y - ground <= STEP)) pos_.y = ground;
    }
    float ground = support(pos_, STEP, scene);
    if (pos_.y > ground) {
        vel_.y -= GRAVITY * dt;
        pos_.y += vel_.y * dt;
    }
    if (pos_.y <= ground) {
        pos_.y = ground;
        vel_.y = 0;
    }
    float target = pos_.y + eye_;
    camY_ += (target - camY_) * (1 - std::exp(-14 * dt));
    if (std::fabs(target - camY_) < 0.002f) camY_ = target;
}

void Player::fly(const Input& in, const Scene& scene, float dt) {
    // 보는 방향으로 날아갑니다.
    float f = (float)(in.forward - in.back), s = (float)(in.right - in.left), u = (float)(in.up - in.down);
    float cp = std::cos(pitch_);
    Vec3 want{std::sin(yaw_) * cp * f + std::cos(yaw_) * s, std::sin(pitch_) * f + u,
              -std::cos(yaw_) * cp * f + std::sin(yaw_) * s};
    float len = std::sqrt(want.x * want.x + want.y * want.y + want.z * want.z);
    want = want * ((in.run ? FLY_FAST : FLY_SPEED) / std::max(1.0f, len));
    vel_ = vel_ + (want - vel_) * (1 - std::exp(-7 * dt));
    float speed = std::sqrt(vel_.x * vel_.x + vel_.y * vel_.y + vel_.z * vel_.z);
    if (len == 0 && speed < 0.05f) {
        vel_ = {};
        return;
    }
    const float height = FLY + ABOVE_EYE;
    int steps = std::max(1, (int)std::ceil(speed * dt / 0.1f));
    for (int i = 0; i < steps; i++) {
        slide(pos_, vel_.x * dt / steps, vel_.z * dt / steps, height, 0, scene);
        float dy = vel_.y * dt / steps;
        pos_.y = std::clamp(pos_.y + dy, 0.0f, scene.env.hi.y);
        for (const Box& b : scene.solids) {  // 천장과 지붕
            if (bottom(b) >= pos_.y + height || top(b) <= pos_.y || gap2(pos_, b) >= RADIUS * RADIUS * 0.98f) continue;
            // 방금 살짝 파고든 면으로만 되돌립니다. 벽 옆면에 스친 것이라면 꼭대기로 튀어 오르지 않게 둡니다.
            float up = top(b) - pos_.y, down = pos_.y + height - bottom(b);
            if (std::min(up, down) > 0.25f) continue;
            pos_.y = up < down || bottom(b) < height ? top(b) : bottom(b) - height;
            vel_.y = 0;
        }
    }
    camY_ = pos_.y + eye_;
}

Camera Player::camera() const {
    float cy = std::cos(yaw_), sy = std::sin(yaw_), cp = std::cos(pitch_), sp = std::sin(pitch_);
    return {{pos_.x, camY_, pos_.z}, {cy, 0, sy}, {-sy * sp, cp, cy * sp}, {sy * cp, sp, -cy * cp}, 0.62f};
}
