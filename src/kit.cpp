#include <algorithm>

#include "scene_builder.h"

// 여러 맵이 함께 쓰는 부품: 곡면, 창문, 자판기, 전봇대, 나무 등
namespace {
const Vec3 STEEL{0.50f, 0.51f, 0.53f}, DARK{0.03f, 0.03f, 0.034f};
const Vec3 UP{0, 1, 0};
constexpr float TAU = 6.2831853f;

float wobble(Vec3 p, int seed) {  // 부드럽게 변하는 -1~1의 값
    float k = seed * 1.37f;
    return (std::sin(p.x * 2.1f + k + 1.3f * std::sin(p.y * 1.7f + k)) + std::sin(p.y * 2.7f + k * 2 + 1.1f * std::sin(p.z * 2.3f)) +
            std::sin(p.z * 2.4f + k * 3 + 1.2f * std::sin(p.x * 1.9f + k))) / 3;
}
}  // namespace

void Builder::triangle(Vec3 a, Vec3 b, Vec3 c, Vec3 na, Vec3 nb, Vec3 nc, int mat, Vec3 color, float rough, float param) {
    Vec3 n = cross(b - a, c - a);
    if (dot(n, n) < 1e-14f) return;  // 넓이가 없는 삼각형
    s.faces.push_back({a, b - a, c - a, na, nb, nc, mat, color, rough, param, false});
}
void Builder::quad(Vec3 a, Vec3 u, Vec3 v, int mat, Vec3 color, float rough, float param) {
    Vec3 n = unit(cross(u, v));
    s.faces.push_back({a, u, v, n, n, n, mat, color, rough, param, true});
}
void Builder::card(Vec3 c, Vec3 u, Vec3 v, Vec3 normal, int picture, Vec3 color) {
    s.faces.push_back({c - u - v, u * 2, v * 2, normal, normal, normal, MAT_FOLIAGE, color, 0.8f, (float)picture, true});
}
void Builder::tilted(Vec3 c, Vec3 h, float yaw, float pitch, int mat, Vec3 color, float rough, bool solid) {
    float cy = std::cos(yaw), sy = std::sin(yaw), cp = std::cos(pitch), sp = std::sin(pitch);
    Vec3 x = Vec3{cy, 0, sy} * h.x, y = Vec3{-sy * sp, cp, cy * sp} * h.y, z = Vec3{-sy * cp, -sp, cy * cp} * h.z;
    const Vec3 a[3] = {x, y, z};
    for (int i = 0; i < 3; i++)
        for (float k : {-1.0f, 1.0f}) {
            Vec3 u = a[(i + 1) % 3], v = a[(i + 2) % 3];
            quad(c + a[i] * k - u - v, u * 2, v * 2, mat, color, rough);
        }
    markSmall(s.faces.size() - 6);
    if (solid) {
        Vec3 r{std::fabs(x.x) + std::fabs(z.x), h.y, std::fabs(x.z) + std::fabs(z.z)};
        block(c - r * 0.85f, c + r * 0.85f);
    }
}
void Builder::markSmall(size_t from) {
    Vec3 lo{1e9f, 1e9f, 1e9f}, hi{-1e9f, -1e9f, -1e9f};
    for (size_t i = from; i < s.faces.size(); i++) {
        const Face& f = s.faces[i];
        for (Vec3 p : {f.a, f.a + f.u, f.a + f.v}) {
            lo = {std::min(lo.x, p.x), std::min(lo.y, p.y), std::min(lo.z, p.z)};
            hi = {std::max(hi.x, p.x), std::max(hi.y, p.y), std::max(hi.z, p.z)};
        }
    }
    Vec3 d = hi - lo;
    const bool small = d.x * d.y + d.y * d.z + d.z * d.x < 0.55f;
    for (size_t i = from; i < s.faces.size(); i++) s.faces[i].small = small;
}
void Builder::surface(const std::function<Vec3(float, float)>& f, int nu, int nv, int mat, Vec3 color, float rough, float param) {
    const int w = nu + 1;
    const size_t from = s.faces.size();
    std::vector<Vec3> p(w * (nv + 1)), n(p.size());
    const float e = 1e-3f;
    for (int j = 0; j <= nv; j++)
        for (int i = 0; i <= nu; i++) {
            float u = (float)i / nu, v = (float)j / nv;
            p[j * w + i] = f(u, v);
            Vec3 du = f(std::min(u + e, 1.0f), v) - f(std::max(u - e, 0.0f), v), dv = f(u, std::min(v + e, 1.0f)) - f(u, std::max(v - e, 0.0f));
            n[j * w + i] = unit(cross(du, dv));
        }
    // 한 점으로 모이는 끝(공의 극)에서는 이웃의 법선을 빌립니다.
    for (int j = 0; j <= nv; j++)
        for (int i = 0; i <= nu; i++)
            if (dot(n[j * w + i], n[j * w + i]) < 0.5f) {
                Vec3 sum{};
                int k = j == 0 ? 1 : nv - 1;
                for (int q = 0; q < nu; q++) sum = sum + n[k * w + q];
                n[j * w + i] = unit(sum);
            }
    for (int j = 0; j < nv; j++)
        for (int i = 0; i < nu; i++) {
            int a = j * w + i, b = a + 1, c = a + w, d = c + 1;
            triangle(p[a], p[b], p[d], n[a], n[b], n[d], mat, color, rough, param);
            triangle(p[a], p[d], p[c], n[a], n[d], n[c], mat, color, rough, param);
        }
    markSmall(from);
}
void Builder::lathe(Vec3 base, std::initializer_list<Vec3> profile, int sides, int mat, Vec3 color, float rough, bool smooth) {
    std::vector<Vec3> q(profile);
    const size_t from = s.faces.size();
    for (size_t k = 1; k < q.size(); k++) {
        Vec3 a = q[k - 1], b = q[k];
        Vec3 slope = unit({b.y - a.y, a.x - b.x, 0});  // 옆모습에 수직인 방향
        for (int i = 0; i < sides; i++) {
            float t0 = TAU * i / sides, t1 = TAU * (i + 1) / sides, tm = (t0 + t1) / 2;
            auto dir = [](float t) { return Vec3{std::cos(t), 0, std::sin(t)}; };
            auto nor = [&](float t) { return unit(dir(smooth ? t : tm) * slope.x + UP * slope.y); };
            Vec3 p00 = base + dir(t0) * a.x + UP * a.y, p10 = base + dir(t1) * a.x + UP * a.y;
            Vec3 p01 = base + dir(t0) * b.x + UP * b.y, p11 = base + dir(t1) * b.x + UP * b.y;
            triangle(p00, p01, p11, nor(t0), nor(t0), nor(t1), mat, color, rough);
            triangle(p00, p11, p10, nor(t0), nor(t1), nor(t1), mat, color, rough);
        }
    }
    markSmall(from);
}
void Builder::blob(Vec3 c, Vec3 radius, float bumps, int seed, int detail, int mat, Vec3 color, float rough) {
    surface([&](float u, float v) {
        float a = TAU * u, b = 3.1415927f * v;
        Vec3 d{std::cos(a) * std::sin(b), -std::cos(b), std::sin(a) * std::sin(b)};
        float r = 1 + bumps * (wobble(d * 1.3f, seed) + 0.5f * wobble(d * 3.1f, seed + 5) + 0.25f * wobble(d * 7.0f, seed + 9));
        return c + tint(d, radius) * r;
    }, detail * 2, detail, mat, color, rough);
}

Vec3 Wall::at(Vec3 p) const {
    switch (face) {
        case 0: return o + Vec3{p.z, p.y, -p.x};
        case 1: return o + Vec3{-p.z, p.y, p.x};
        case 2: return o + Vec3{p.x, p.y, p.z};
        default: return o + Vec3{-p.x, p.y, -p.z};
    }
}
void Wall::box(Vec3 lo, Vec3 hi, int mat, Vec3 color, float rough, float param, bool solid) const {
    Vec3 a = at(lo), c = at(hi);
    b.box({std::min(a.x, c.x), a.y, std::min(a.z, c.z)}, {std::max(a.x, c.x), c.y, std::max(a.z, c.z)}, mat, color, rough, param, solid);
}
void Wall::light(Vec3 c, Vec3 h, int mat, Vec3 color, Vec3 radiance, float param) const {
    b.panel(at(c), face < 2 ? Vec3{h.z, h.y, h.x} : h, axis(), mat, color, radiance, param);
}

void Wall::window(float x, float y, float w, float h, Vec3 light, float seed) const {
    box({x - w / 2, y, .015f}, {x + w / 2, y + h, .035f}, MAT_PANE, light, 0.5f, seed);
    box({x - w / 2 - .06f, y - .07f, 0}, {x + w / 2 + .06f, y, SKIN + .06f}, MAT_CONCRETE, {0.34f, 0.33f, 0.32f});  // 창턱
}
void Wall::shop(float x, float y, float w, float h, Vec3 light, float power, float seed) const {
    this->light({x, y + h / 2, .03f}, {w / 2, h / 2, .03f}, MAT_SHOP, light * power, light * (power * 0.42f), seed);
    const Vec3 frame{0.06f, 0.06f, 0.065f};
    for (float k : {-1.0f, 1.0f}) box({x + k * (w / 2 + .03f) - .04f, y - .05f, 0}, {x + k * (w / 2 + .03f) + .04f, y + h + .06f, .10f}, MAT_METAL, frame, 0.5f);
    box({x - w / 2, y + h, 0}, {x + w / 2, y + h + .07f, .10f}, MAT_METAL, frame, 0.5f);
    box({x - w / 2, y - .06f, 0}, {x + w / 2, y, .12f}, MAT_METAL, frame, 0.5f);
}
void Wall::aircon(float x, float y) const {
    box({x - .43f, y, .08f}, {x + .43f, y + .58f, .40f}, MAT_AIRCON, {0.55f, 0.54f, 0.50f}, 0.6f, 0, true);
    for (float k : {-.3f, .3f}) {
        tube({x + k, y - .02f, 0}, {x + k, y - .02f, .42f}, .014f, MAT_METAL, STEEL * .6f);
        tube({x + k, y - .32f, 0}, {x + k, y - .02f, .38f}, .010f, MAT_METAL, STEEL * .6f);
    }
    const Vec3 hose{0.50f, 0.48f, 0.43f};
    b.path({at({x + .43f, y + .2f, .22f}), at({x + .56f, y + .16f, .14f}), at({x + .58f, y + .45f, .05f}), at({x + .55f, y + .95f, .03f}), at({x + .5f, y + 1.0f, -.05f})}, .022f, MAT_FABRIC, hose);
}
void Wall::shutter(float x, float w, float h, Vec3 color) const {
    box({x - w / 2, 0, 0}, {x + w / 2, h, .03f}, MAT_SHUTTER, color, 0.5f);
    for (float k : {-1.0f, 1.0f}) box({x + k * w / 2 - .035f, 0, 0}, {x + k * w / 2 + .035f, h, .08f}, MAT_METAL, STEEL * .6f, 0.5f);
    box({x - w / 2 - .05f, h, 0}, {x + w / 2 + .05f, h + .28f, .26f}, MAT_PAINT, color * .8f, 0.5f);
    box({x - w / 2, 0, .0f}, {x + w / 2, .09f, .05f}, MAT_METAL, STEEL * .5f, 0.5f);
    box({x - .12f, .32f, .03f}, {x + .12f, .36f, .06f}, MAT_METAL, STEEL, 0.4f);
}
void Wall::door(float x, float w, float h, Vec3 color) const {
    const Vec3 frame = color * .5f + Vec3{.02f, .02f, .02f};
    for (float k : {-1.0f, 1.0f}) box({x + k * (w / 2 + .03f) - .04f, 0, 0}, {x + k * (w / 2 + .03f) + .04f, h + .06f, .09f}, MAT_PAINT, frame, 0.5f);
    box({x - w / 2, h, 0}, {x + w / 2, h + .07f, .09f}, MAT_PAINT, frame, 0.5f);
    box({x - w / 2, .02f, 0}, {x + w / 2, h, .04f}, MAT_PAINT, color, 0.45f);
    for (float y : {.18f, 1.12f}) box({x - w * .34f, y, .035f}, {x + w * .34f, y + .72f, .052f}, MAT_PAINT, color * 1.15f, 0.45f);
    box({x + w * .36f, .98f, .04f}, {x + w * .43f, 1.12f, .055f}, MAT_METAL, STEEL, 0.3f);
    tube({x + w * .395f, 1.05f, .09f}, {x + w * .25f, 1.05f, .09f}, .011f, MAT_METAL, STEEL);
    box({x - w / 2 - .1f, 0, 0}, {x + w / 2 + .1f, .10f, .34f}, MAT_CONCRETE, {0.32f, 0.31f, 0.30f}, 0.6f, 0, true);
}
void Wall::downpipe(float x, float h) const {
    const Vec3 c{0.30f, 0.29f, 0.27f};
    b.path({at({x, h, .10f}), at({x, .35f, .10f}), at({x, .12f, .22f})}, .052f, MAT_PAINT, c);
    for (float y = 1.1f; y < h; y += 2.3f) box({x - .085f, y, 0}, {x + .085f, y + .045f, .165f}, MAT_METAL, STEEL * .7f, 0.5f);
}
void Wall::meters(float x, float y, int n) const {
    for (int i = 0; i < n; i++) {
        float cx = x + i * .34f;
        box({cx - .14f, y, 0}, {cx + .14f, y + .38f, .13f}, MAT_PAINT, {0.38f, 0.38f, 0.36f}, 0.5f);
        box({cx - .09f, y + .17f, .12f}, {cx + .09f, y + .33f, .138f}, MAT_PANE, {0, 0, 0}, 0.3f, 3);
        tube({cx, y, .06f}, {cx, y - .9f, .03f}, .014f, MAT_PAINT, DARK);
    }
    tube({x - .2f, y + .5f, .04f}, {x + n * .34f, y + .5f, .04f}, .02f, MAT_PAINT, {0.2f, 0.2f, 0.2f});
}
void Wall::poster(float x, float y, float w, float h, float seed) const { box({x - w / 2, y, 0}, {x + w / 2, y + h, .006f}, MAT_POSTER, {0.75f, 0.73f, 0.68f}, 0.5f, seed); }

// 자판기: 안쪽에 진짜 캔이 줄지어 있어 걸어가면서 보면 깊이가 느껴집니다.
void Wall::vending(float x, Vec3 color, int seed) const {
    Random r(seed);
    const float w = .50f, h = 1.86f, d = .74f, in = .52f;
    box({x - w, .08f, 0}, {x + w, h, in}, MAT_PAINT, color, 0.35f, 0, true);          // 몸통
    box({x - w, .08f, in}, {x - w + .05f, h, d}, MAT_PAINT, color, 0.35f, 0, true);    // 앞면의 테두리
    box({x + w - .05f, .08f, in}, {x + w, h, d}, MAT_PAINT, color, 0.35f, 0, true);
    box({x - w, h - .10f, in}, {x + w, h, d}, MAT_PAINT, color, 0.35f, 0, true);
    box({x - w, .08f, in}, {x + w, .74f, d}, MAT_PAINT, color, 0.35f, 0, true);
    for (float k : {-.4f, .4f}) box({x + k - .05f, 0, .1f}, {x + k + .05f, .08f, .65f}, MAT_METAL, STEEL * .5f, 0.5f);
    const Vec3 lamp{0.86f, 0.93f, 1.0f};
    light({x, 1.25f, in + .012f}, {w - .06f, .50f, .012f}, MAT_PANEL, lamp, lamp * 1.5f, 1.5f);  // 안쪽의 밝은 판
    for (int row = 0; row < 3; row++) {
        float y = .80f + row * .33f;
        box({x - w + .05f, y - .035f, in + .02f}, {x + w - .05f, y, d - .02f}, MAT_PAINT, {0.60f, 0.61f, 0.62f}, 0.4f);
        for (int i = 0; i < 9; i++) {
            float cx = x - .40f + i * .10f, tall = r() > .5f ? .13f : .19f, t = std::floor(r() * 6) / 6 + row * .4f;
            Vec3 c{.42f + .36f * std::cos(TAU * t), .38f + .34f * std::cos(TAU * (t + .33f)), .38f + .36f * std::cos(TAU * (t + .67f))};
            tube({cx, y + .034f, in + .13f}, {cx, y + tall, in + .13f}, .032f, MAT_PAINT, c);
            if (tall > .15f) tube({cx, y + tall, in + .13f}, {cx, y + tall + .045f, in + .13f}, .014f, MAT_PAINT, {0.8f, 0.8f, 0.8f});
        }
        light({x, y - .018f, d + .001f}, {w - .10f, .010f, .004f}, MAT_PANEL, {0.35f, 0.75f, 1.0f}, Vec3{0.35f, 0.75f, 1.0f} * .5f, 1.6f);
    }
    box({x - .30f, .22f, d}, {x + .30f, .42f, d + .015f}, MAT_PAINT, DARK, 0.3f);       // 꺼내는 곳
    box({x - .27f, .24f, d + .014f}, {x + .27f, .40f, d + .02f}, MAT_PANE, {0, 0, 0}, 0.3f, 3);
    box({x + .20f, .50f, d}, {x + .42f, .70f, d + .02f}, MAT_METAL, STEEL * .8f, 0.4f);  // 동전 넣는 곳
    box({x + .24f, .60f, d + .018f}, {x + .33f, .66f, d + .024f}, MAT_PAINT, {0.02f, 0.10f, 0.03f}, 0.2f);
    poster(x - .12f, .48f, .5f, .22f, (float)(seed * 7 % 23));
}

void facade(const Wall& w, float length, float height, const Style& st, int seed) {
    Random r(seed);
    const int n = std::max(1, (int)((length - .5f) / st.spacing)), floors = std::max(0, (int)((height - st.ground - .5f) / st.storey));
    const float gap = length / n;
    float y0 = 0;
    for (int f = 0; f < floors; f++) {
        float y = st.ground + f * st.storey + .85f;
        w.box({-length / 2, y0, 0}, {length / 2, y, SKIN}, st.material, st.color, 0.6f, 0, true);
        for (int i = 0; i <= n; i++) {  // 창 사이의 벽
            float a = i == 0 ? -length / 2 : -length / 2 + (i - .5f) * gap + st.width / 2, c = i == n ? length / 2 : -length / 2 + (i + .5f) * gap - st.width / 2;
            w.box({a, y, 0}, {c, y + st.height, SKIN}, st.material, st.color, 0.6f, 0, true);
        }
        for (int i = 0; i < n; i++) {
            float x = -length / 2 + (i + .5f) * gap, warm = r();
            Vec3 light{};
            if (r() < st.lit) light = (warm > .25f ? Vec3{1.0f, 0.70f, 0.40f} : warm > .06f ? Vec3{0.80f, 0.92f, 1.0f} : Vec3{0.9f, 0.35f, 0.65f}) * r(.45f, .95f);
            w.window(x, y, st.width, st.height, light, std::floor(r(0, 900)));
            if (r() < st.aircon && gap > 2) w.aircon(x + st.width * .1f, y - .82f);
            else if (r() < .20f) {  // 창 앞의 난간
                for (float dy : {.08f, .45f}) w.tube({x - st.width / 2, y + dy, SKIN + .10f}, {x + st.width / 2, y + dy, SKIN + .10f}, .012f, MAT_METAL, STEEL * .5f);
                for (int k = 0; k <= 6; k++) w.tube({x + st.width * (k / 6.0f - .5f), y + .02f, SKIN + .10f}, {x + st.width * (k / 6.0f - .5f), y + .45f, SKIN + .10f}, .008f, MAT_METAL, STEEL * .5f);
            }
        }
        y0 = y + st.height;
    }
    w.box({-length / 2, y0, 0}, {length / 2, height, SKIN}, st.material, st.color, 0.6f, 0, true);
    w.box({-length / 2, height - .22f, 0}, {length / 2, height - .06f, SKIN + .09f}, MAT_CONCRETE, {0.30f, 0.29f, 0.28f});  // 처마 돌림띠
    if (floors) w.box({-length / 2, st.ground + .2f, 0}, {length / 2, st.ground + .32f, SKIN + .05f}, MAT_CONCRETE, {0.30f, 0.29f, 0.28f});
}

void building(Builder& b, Vec3 lo, Vec3 hi, const Style& st, int faces, int seed, bool solidGround) {
    Vec3 a = lo, c = hi;
    if (faces & 1) c.x -= SKIN;
    if (faces & 2) a.x += SKIN;
    if (faces & 4) c.z -= SKIN;
    if (faces & 8) a.z += SKIN;
    if (solidGround) b.box(a, c, st.material, st.color);
    float cx = (a.x + c.x) / 2, cz = (a.z + c.z) / 2, h = hi.y - lo.y;
    if (faces & 1) facade({b, {c.x, lo.y, cz}, 0}, c.z - a.z, h, st, seed);
    if (faces & 2) facade({b, {a.x, lo.y, cz}, 1}, c.z - a.z, h, st, seed + 1);
    if (faces & 4) facade({b, {cx, lo.y, c.z}, 2}, c.x - a.x, h, st, seed + 2);
    if (faces & 8) facade({b, {cx, lo.y, a.z}, 3}, c.x - a.x, h, st, seed + 3);
    // 옥상: 초록 방수칠, 난간벽, 물탱크와 실외기
    const Vec3 green{0.10f, 0.22f, 0.15f};
    b.trim({lo.x + .1f, hi.y, lo.z + .1f}, {hi.x - .1f, hi.y + .02f, hi.z - .1f}, MAT_CONCRETE, green);
    for (float x : {lo.x, hi.x - .18f}) b.box({x, hi.y, lo.z}, {x + .18f, hi.y + .55f, hi.z}, MAT_CONCRETE, {0.32f, 0.31f, 0.30f});
    for (float z : {lo.z, hi.z - .18f}) b.box({lo.x + .18f, hi.y, z}, {hi.x - .18f, hi.y + .55f, z + .18f}, MAT_CONCRETE, {0.32f, 0.31f, 0.30f});
    Random r(seed + 77);
    if (hi.x - lo.x > 3.5f && hi.z - lo.z > 4) {
        waterTank(b, {r(lo.x + 1.4f, hi.x - 1.4f), hi.y, r(lo.z + 1.5f, cz)}, .8f, r() > .5f ? Vec3{0.05f, 0.16f, 0.36f} : Vec3{0.52f, 0.40f, 0.08f});
        Wall roof{b, {cx, hi.y, hi.z - 1.2f}, 2};
        for (int i = 0; i < 2; i++) roof.aircon((i - .5f) * 1.2f, .35f);
    }
}

void utilityPole(Builder& b, Vec3 p, float h) {
    const Vec3 grey{0.36f, 0.35f, 0.33f};
    b.tube(p, p + UP * h, .13f, MAT_CONCRETE, grey);
    for (int i = 0; i < 7; i++) b.trim(p + Vec3{-.135f, .25f + i * .2f, -.135f}, p + Vec3{.135f, .35f + i * .2f, .135f}, MAT_PAINT, i % 2 ? DARK : Vec3{0.55f, 0.38f, 0.03f}, 0.6f);
    for (float y : {h - .4f, h - 1.3f}) {
        b.trim(p + Vec3{-.95f, y, -.05f}, p + Vec3{.95f, y + .09f, .05f}, MAT_METAL, STEEL * .6f, 0.6f);
        for (float x : {-.85f, -.4f, .4f, .85f}) b.lathe(p + Vec3{x, y + .09f, 0}, {{.02f, 0}, {.05f, .03f}, {.03f, .06f}, {.055f, .09f}, {.02f, .13f}, {0, .14f}}, 8, MAT_PAINT, {0.45f, 0.42f, 0.38f}, 0.2f);
    }
    for (float x : {-.42f, .42f}) {  // 변압기
        b.lathe(p + Vec3{x, h - 2.7f, .12f}, {{0, 0}, {.21f, 0}, {.23f, .05f}, {.23f, .72f}, {.19f, .80f}, {0, .82f}}, 14, MAT_PAINT, {0.34f, 0.35f, 0.34f}, 0.6f);
        b.tube(p + Vec3{x, h - 1.9f, .12f}, p + Vec3{x, h - 1.25f, 0}, .012f, MAT_PAINT, DARK);
    }
    for (float y : {2.6f, 3.4f}) b.trim(p + Vec3{-.17f, y, .10f}, p + Vec3{.17f, y + .5f, .30f}, MAT_PAINT, {0.32f, 0.33f, 0.33f}, 0.5f);
    for (int i = 0; i < 3; i++) b.tube(p + Vec3{.10f + .03f * i, .1f, .12f}, p + Vec3{.10f + .03f * i, h - 2.8f, .12f}, .014f, MAT_PAINT, DARK);
}
void trashBags(Builder& b, Vec3 p, int n, int seed) {
    Random r(seed);
    for (int i = 0; i < n; i++) {
        float s = r(.24f, .34f), a = i * 2.4f + seed, d = i ? .32f * std::sqrt((float)i) : 0;
        Vec3 c = p + Vec3{std::cos(a) * d, s * .78f, std::sin(a) * d};
        Vec3 color = r() > .45f ? Vec3{0.018f, 0.018f, 0.02f} : Vec3{0.50f, 0.51f, 0.48f};
        b.blob(c, {s, s * .85f, s}, .16f, seed + i * 3, 9, MAT_FABRIC, color, 0.35f);
        b.lathe(c + UP * (s * .74f), {{.07f, 0}, {.025f, .05f}, {.06f, .14f}, {.02f, .13f}}, 7, MAT_FABRIC, color, 0.35f);
        b.block(c - Vec3{s, s, s} * .6f, c + Vec3{s, s, s} * .6f);
    }
}
void crates(Builder& b, Vec3 p, int n, int seed) {  // 술집 뒤에 쌓인 플라스틱 상자
    Random r(seed);
    const Vec3 colors[] = {{0.45f, 0.04f, 0.03f}, {0.04f, 0.20f, 0.10f}, {0.50f, 0.28f, 0.02f}, {0.03f, 0.10f, 0.32f}};
    for (int i = 0; i < n; i++) {
        Vec3 c = colors[(i + seed) % 4], o = p + Vec3{r(-.03f, .03f), i * .30f, r(-.03f, .03f)};
        const float w = .23f, d = .17f;
        b.box(o + Vec3{-w, 0, -d}, o + Vec3{w, .05f, d}, MAT_PAINT, c, 0.45f);
        for (float y : {.09f, .16f, .23f}) {
            for (float k : {-1.0f, 1.0f}) {
                b.trim(o + Vec3{-w, y, k * d - .012f}, o + Vec3{w, y + .045f, k * d + .012f}, MAT_PAINT, c, 0.45f);
                b.trim(o + Vec3{k * w - .012f, y, -d}, o + Vec3{k * w + .012f, y + .045f, d}, MAT_PAINT, c, 0.45f);
            }
        }
        for (float x : {-w, w}) for (float z : {-d, d}) b.trim(o + Vec3{x - .02f, 0, z - .02f}, o + Vec3{x + .02f, .285f, z + .02f}, MAT_PAINT, c, 0.45f);
        b.block(o + Vec3{-w, 0, -d}, o + Vec3{w, .29f, d});
        if (i == n - 1) for (int k = 0; k < 6; k++) bottles(b, o + Vec3{-.15f + .15f * (k % 3), .05f, k < 3 ? -.07f : .07f}, {}, 1, seed + k);
    }
}
void cartons(Builder& b, Vec3 p, int seed) {
    Random r(seed);
    const Vec3 c{0.36f, 0.24f, 0.13f};
    float y = 0;
    for (int i = 0; i < 3; i++) {
        Vec3 h{r(.20f, .30f), r(.12f, .19f), r(.16f, .24f)};
        float yaw = r(-.35f, .35f);
        Vec3 o = p + Vec3{r(-.05f, .05f), y + h.y, r(-.05f, .05f)};
        b.tilted(o, h, yaw, 0, MAT_FABRIC, c * r(.8f, 1.15f), 0.9f, true);
        b.tilted(o, {h.x + .001f, h.y + .001f, .025f}, yaw, 0, MAT_PAINT, {0.42f, 0.33f, 0.20f}, 0.25f);  // 테이프
        y += h.y * 2;
        if (i == 1) y = 0, p = p + Vec3{r(.4f, .55f), 0, r(-.15f, .15f)};
    }
}
void stool(Builder& b, Vec3 p, Vec3 c) {  // 둥근 플라스틱 의자
    b.lathe(p, {{.165f, 0}, {.16f, .02f}, {.135f, .38f}, {.15f, .40f}, {.155f, .43f}, {.14f, .45f}, {.05f, .445f}, {0, .445f}}, 14, MAT_PAINT, c, 0.4f);
    b.block(p + Vec3{-.13f, 0, -.13f}, p + Vec3{.13f, .45f, .13f});
}
void plantPot(Builder& b, Vec3 p, float s, int seed) {
    Random r(seed);
    b.lathe(p, {{.13f * s, 0}, {.19f * s, .30f * s}, {.21f * s, .31f * s}, {.21f * s, .35f * s}, {.17f * s, .35f * s}, {.16f * s, .30f * s}, {0, .30f * s}}, 12, MAT_PLASTER, r() > .5f ? Vec3{0.38f, 0.16f, 0.09f} : Vec3{0.30f, 0.30f, 0.30f}, 0.7f);
    b.block(p + Vec3{-.16f, 0, -.16f} * s, p + Vec3{.16f, .35f, .16f} * s);
    for (int i = 0; i < 9; i++) {
        float a = TAU * i / 9 + r(0, .5f), k = r(.20f, .34f) * s;
        Vec3 out{std::cos(a), 0, std::sin(a)}, c = p + UP * ((.35f + r(.18f, .50f)) * s) + out * (.12f * s);
        Vec3 u = unit(cross(out, UP) + UP * r(-.4f, .4f)) * k, v = unit(UP + out * r(.1f, .8f)) * k;
        b.card(c, u, v, unit(out + UP * .7f), 1, {0.55f, 0.75f, 0.45f});
    }
}
void streetLamp(Builder& b, Vec3 p, float h, Vec3 arm) {
    const Vec3 c{0.10f, 0.11f, 0.11f};
    b.lathe(p, {{.17f, 0}, {.17f, .08f}, {.11f, .14f}, {.10f, .55f}, {.07f, .62f}}, 14, MAT_METAL, c, 0.5f);
    b.tube(p + UP * .5f, p + UP * h, .055f, MAT_METAL, c);
    b.path({p + UP * h, p + UP * (h + .22f) + arm * .35f, p + UP * (h + .25f) + arm}, .035f, MAT_METAL, c);
    Vec3 e = p + UP * (h + .20f) + arm;
    b.lathe(e, {{0, .10f}, {.10f, .08f}, {.20f, .0f}, {.21f, -.03f}, {.19f, -.03f}}, 14, MAT_METAL, c, 0.5f);
    b.s.boxes.push_back({e + UP * -.025f, {.13f, .012f, .13f}, MAT_PANEL, {1.0f, 0.66f, 0.34f}, 0.5f, 26, (int)b.s.lights.size()});
    b.s.lights.push_back({e + UP * -.025f, {.13f, .012f, .13f}, 1, Vec3{1.0f, 0.66f, 0.34f} * 26.0f});
}
void bench(Builder& b, Vec3 p, bool z) {
    auto at = [&](float along, float y, float across) { return p + (z ? Vec3{across, y, along} : Vec3{along, y, across}); };
    const Vec3 wood{0.30f, 0.17f, 0.08f};
    for (int i = 0; i < 4; i++) b.box(at(-.85f, .42f, -.22f + i * .115f), at(.85f, .46f, -.13f + i * .115f), MAT_WOOD, wood, 0.6f);
    for (int i = 0; i < 2; i++) b.box(at(-.85f, .58f + i * .15f, .245f), at(.85f, .69f + i * .15f, .28f), MAT_WOOD, wood, 0.6f);
    for (float a : {-.68f, .68f}) {
        b.path({at(a, .02f, -.20f), at(a, .40f, -.18f), at(a, .40f, .20f), at(a, .85f, .30f)}, .022f, MAT_METAL, {0.08f, 0.08f, 0.085f});
        b.path({at(a, .02f, .24f), at(a, .40f, .18f)}, .022f, MAT_METAL, {0.08f, 0.08f, 0.085f});
        b.path({at(a, .40f, -.20f), at(a, .64f, -.20f), at(a, .66f, .24f)}, .016f, MAT_METAL, {0.08f, 0.08f, 0.085f});
    }
}
void bottles(Builder& b, Vec3 p, Vec3 step, int n, int seed) {
    Random r(seed);
    const Vec3 glass[] = {{0.03f, 0.22f, 0.08f}, {0.14f, 0.05f, 0.015f}, {0.05f, 0.24f, 0.10f}, {0.35f, 0.38f, 0.36f}};
    for (int i = 0; i < n; i++) {
        Vec3 o = p + step * (float)i, c = glass[(int)r(0, 3.99f)];
        b.tube(o + UP * .033f, o + UP * .145f, .032f, MAT_PAINT, c);
        b.tube(o + UP * .15f, o + UP * .225f, .013f, MAT_PAINT, c);
        b.trim(o + Vec3{-.0235f, .07f, -.0235f}, o + Vec3{.0235f, .125f, .0235f}, MAT_PAINT, {0.62f, 0.60f, 0.54f}, 0.6f);
    }
}
void bowl(Builder& b, Vec3 p, float r, Vec3 c) {
    b.lathe(p, {{r * .5f, 0}, {r * .5f, r * .12f}, {r * .85f, r * .35f}, {r, r * .72f}, {r * .95f, r * .72f}, {r * .8f, r * .5f}, {0, r * .5f}}, 14, MAT_PAINT, c, 0.2f);
}
void trafficCone(Builder& b, Vec3 p) {
    const Vec3 c{0.75f, 0.13f, 0.02f};
    b.trim(p + Vec3{-.19f, 0, -.19f}, p + Vec3{.19f, .035f, .19f}, MAT_PAINT, c * .6f, 0.7f);
    b.lathe(p, {{.14f, .03f}, {.095f, .28f}}, 14, MAT_PAINT, c, 0.5f);
    b.lathe(p, {{.095f, .28f}, {.068f, .43f}}, 14, MAT_PAINT, {0.8f, 0.8f, 0.8f}, 0.3f);
    b.lathe(p, {{.068f, .43f}, {.028f, .66f}, {0, .67f}}, 14, MAT_PAINT, c, 0.5f);
    b.block(p + Vec3{-.12f, 0, -.12f}, p + Vec3{.12f, .6f, .12f});
}
void waterTank(Builder& b, Vec3 p, float r, Vec3 c) {
    for (float x : {-.6f, .6f}) for (float z : {-.6f, .6f}) b.tube(p + Vec3{x * r, 0, z * r}, p + Vec3{x * r, .7f, z * r}, .04f, MAT_METAL, STEEL * .5f);
    b.lathe(p + UP * .7f, {{0, 0}, {r, 0}, {r * 1.03f, .4f * r}, {r, .45f * r}, {r * 1.03f, .5f * r}, {r * 1.0f, 1.2f * r}, {r * .8f, 1.5f * r}, {r * .3f, 1.65f * r}, {r * .28f, 1.75f * r}, {0, 1.76f * r}}, 20, MAT_PAINT, c, 0.5f);
    b.block(p - Vec3{r, 0, r}, p + Vec3{r, .7f + 1.7f * r, r});
}

namespace {
struct TreeMaker {
    Builder& b;
    Random r;
    int picture;
    Vec3 color, bark, crown;
    float size;

    void leaves(Vec3 c, int n) {
        for (int i = 0; i < n; i++) {
            Vec3 o = c + Vec3{r(-1, 1), r(-.7f, .7f), r(-1, 1)} * (.30f * size);
            Vec3 out = o - crown, a = unit({r(-1, 1), r(-1, 1), r(-1, 1)}), u = unit(cross(a, Vec3{.3f, 1, .2f})), v = cross(a, u);
            float half = r(.29f, .43f) * size, depth = std::sqrt(dot(out, out)) / (2.1f * size);
            float shade = std::clamp(.35f + .65f * depth + .25f * out.y / size, .30f, 1.1f) * r(.85f, 1.1f);  // 안쪽은 그늘집니다.
            b.card(o, u * half, v * half, unit(unit(out) + UP * .45f + a * .35f), picture, color * shade);
        }
    }
    void grow(Vec3 p, Vec3 dir, float len, float rad, int level) {
        const int parts = level == 0 ? 4 : 3;
        for (int i = 0; i < parts; i++) {  // 조금씩 휘면서 가늘어집니다.
            Vec3 bend{r(-1, 1), r(-.5f, .7f), r(-1, 1)};
            dir = unit(dir + bend * (level == 0 ? .14f : .30f));
            Vec3 q = p + dir * (len / parts);
            float t = rad * (1 - .35f * (i + 1) / parts);
            b.tube(p, q, t, MAT_BARK, bark);
            p = q;
            if (level >= 2 || (level == 1 && i == parts - 1)) leaves(p, 2 + (level >= 3 && i % 2));
        }
        if (level >= 3) return;
        int n = level == 0 ? 5 : 3;
        float spin = r(0, TAU);
        for (int i = 0; i < n; i++) {
            float a = spin + TAU * i / n + r(-.4f, .4f), open = level == 0 ? r(.7f, 1.15f) : r(.5f, 1.0f);
            Vec3 side = unit(cross(dir, std::fabs(dir.y) > .9f ? Vec3{1, 0, 0} : UP)), other = cross(dir, side);
            Vec3 d = unit(dir * std::cos(open) + (side * std::cos(a) + other * std::sin(a)) * std::sin(open) + UP * .12f);
            grow(p, d, len * r(.62f, .80f), rad * .58f, level + 1);
        }
    }
};
}  // namespace

void tree(Builder& b, Vec3 p, float size, int picture, Vec3 color, int seed) {
    TreeMaker t{b, Random(seed), picture, color, picture ? Vec3{0.16f, 0.12f, 0.09f} : Vec3{0.13f, 0.095f, 0.085f}, p + UP * (2.9f * size), size};
    t.grow(p - UP * .1f, unit({t.r(-.12f, .12f), 1, t.r(-.12f, .12f)}), 1.75f * size, .17f * size, 0);
    for (int i = 0; i < 5; i++) {  // 땅 위로 드러난 뿌리
        float a = TAU * i / 5 + seed;
        Vec3 d{std::cos(a), 0, std::sin(a)};
        b.tube(p + UP * (.20f * size), p + d * (.42f * size) - UP * .05f, .065f * size, MAT_BARK, t.bark);
    }
}
void rock(Builder& b, Vec3 p, Vec3 radius, int seed, Vec3 color) {
    b.blob(p + UP * (radius.y * .35f), radius, .26f, seed, std::max(radius.x, radius.z) > .35f ? 11 : 6, MAT_ROCK, color, 0.9f);
    if (radius.y > .18f) b.block(p - Vec3{radius.x, 0, radius.z} * .72f, p + Vec3{radius.x * .72f, radius.y * 1.18f, radius.z * .72f});
}

// ---- 뒷골목의 살림살이 ----
void Wall::fireEscape(float x, float y, int floors) const {
    const Vec3 iron{0.10f, 0.09f, 0.085f};
    const float w = 1.45f, d = .92f, step = 2.9f;
    for (int f = 0; f < floors; f++) {
        float y0 = y + f * step;
        box({x - w, y0 - .05f, 0}, {x + w, y0, d}, MAT_GRATE, iron * 2.2f, 0.6f, 0, true);
        box({x - w, y0 - .13f, d - .04f}, {x + w, y0 + .01f, d}, MAT_PAINT, iron, 0.6f);
        for (float k : {-w + .1f, w - .1f}) tube({x + k, y0 - .75f, 0}, {x + k, y0 - .08f, d - .05f}, .022f, MAT_METAL, iron);
        for (float h : {.5f, 1.0f}) {  // 난간
            tube({x - w, y0 + h, d - .02f}, {x + w, y0 + h, d - .02f}, .019f, MAT_METAL, iron);
            for (float k : {-w, w}) tube({x + k, y0 + h, 0}, {x + k, y0 + h, d - .02f}, .019f, MAT_METAL, iron);
        }
        for (int i = 0; i <= 10; i++) tube({x - w + 2 * w * i / 10, y0, d - .02f}, {x - w + 2 * w * i / 10, y0 + 1.0f, d - .02f}, i % 5 ? .009f : .019f, MAT_METAL, iron);
        if (f + 1 == floors) break;
        float k = f % 2 ? -1.0f : 1.0f;  // 다음 층으로 오르는 계단. 층마다 방향이 바뀝니다.
        for (float z : {d * .48f, d * .92f}) {
            tube({x - k * w * .85f, y0, z}, {x + k * w * .55f, y0 + step, z}, .026f, MAT_METAL, iron);
            tube({x - k * w * .85f, y0 + .85f, z}, {x + k * w * .55f, y0 + step + .85f, z}, .015f, MAT_METAL, iron);
        }
        for (int i = 1; i < 12; i++) {
            float t = i / 12.0f, cx = x + k * w * (-.85f + 1.4f * t);
            box({cx - .11f, y0 + step * t - .015f, d * .48f}, {cx + .11f, y0 + step * t + .015f, d * .92f}, MAT_PAINT, iron * 1.5f, 0.6f);
        }
    }
    for (float z : {d * .35f, d * .75f}) tube({x + w * .75f, y - 1.5f, z}, {x + w * .75f, y, z}, .018f, MAT_METAL, iron);  // 접이식 사다리
    for (int i = 0; i < 5; i++) tube({x + w * .75f, y - 1.45f + i * .3f, d * .35f}, {x + w * .75f, y - 1.45f + i * .3f, d * .75f}, .012f, MAT_METAL, iron);
}
void Wall::pipes(float x0, float x1, float y, int n, int seed) const {
    Random r(seed);
    for (int i = 0; i < n; i++) {
        float rad = r(.022f, .055f), z = rad + .03f, h = y + i * .15f, down = x1 - i * .17f;
        Vec3 c = r() > .5f ? Vec3{0.24f, 0.20f, 0.17f} : r() > .5f ? Vec3{0.12f, 0.19f, 0.17f} : Vec3{0.30f, 0.28f, 0.25f};
        b.path({at({x0, h, z}), at({down - .08f, h, z}), at({down, h - .08f, z}), at({down, r(.05f, .9f), z})}, rad, MAT_PAINT, c);
        for (float t = .15f; t < 1; t += .35f) {  // 이음매
            Vec3 p{x0 + (down - x0) * t, h, z};
            tube(p - Vec3{.03f, 0, 0}, p + Vec3{.03f, 0, 0}, rad * 1.35f, MAT_PAINT, c * .8f);
        }
        if (r() > .4f) {  // 밸브
            b.lathe(at({down, 1.15f, z + rad}), {{0, -.01f}, {.055f, -.01f}, {.065f, 0}, {.055f, .01f}, {0, .01f}}, 10, MAT_PAINT, {0.42f, 0.05f, 0.03f}, 0.5f);
        }
    }
}
void Wall::tangle(float x, float y, int n, int seed) const {
    Random r(seed);
    box({x - .19f, y, 0}, {x + .19f, y + .52f, .20f}, MAT_PAINT, {0.30f, 0.30f, 0.27f}, 0.6f);
    for (int i = 0; i < n; i++) {
        float side = i % 2 ? 1.0f : -1.0f;
        b.wire(at({x + r(-.15f, .15f), y + r(0, .5f), .17f}), at({x + side * r(.5f, 2.2f), y + r(-.1f, .9f), .05f}), r(.18f, .75f), 7, r(.006f, .015f));
    }
    for (int i = 0; i < 2; i++) {  // 둥글게 감아 걸어 둔 여분의 전선
        Vec3 c{x + r(-.7f, .7f), y - r(.05f, .3f), .10f + .05f * i}, prev{};
        for (int k = 0; k <= 12; k++) {
            Vec3 p = c + Vec3{std::sin(TAU * k / 12) * .17f, std::cos(TAU * k / 12) * .24f, .02f * std::sin(k * 2.0f)};
            if (k) tube(prev, p, .013f, MAT_PAINT, DARK);
            prev = p;
        }
    }
}
void pallet(Builder& b, Vec3 p) {
    const Vec3 wood{0.24f, 0.16f, 0.10f};
    for (float z : {-.45f, 0.0f, .45f}) b.trim(p + Vec3{-.55f, 0, z - .045f}, p + Vec3{.55f, .10f, z + .045f}, MAT_WOOD, wood * .8f, 0.9f);
    for (int i = 0; i < 6; i++) b.trim(p + Vec3{-.55f + i * .19f, .10f, -.5f}, p + Vec3{-.41f + i * .19f, .125f, .5f}, MAT_WOOD, wood * (.8f + .08f * (i * 5 % 4)), 0.9f);
    b.block(p + Vec3{-.55f, 0, -.5f}, p + Vec3{.55f, .125f, .5f});
}
void leaningPallet(Builder& b, Vec3 p, float yaw) {
    const float tilt = -.24f;
    const Vec3 up{-std::sin(yaw) * std::sin(tilt), std::cos(tilt), std::cos(yaw) * std::sin(tilt)}, wood{0.25f, 0.16f, 0.10f};
    const Vec3 across{std::cos(yaw), 0, std::sin(yaw)};
    for (int i = 0; i < 6; i++) b.tilted(p + up * (.08f + i * .19f), {.5f, .06f, .011f}, yaw, tilt, MAT_WOOD, wood * (.75f + .1f * (i * 3 % 4)), 0.9f);
    for (float k : {-.42f, 0.0f, .42f}) b.tilted(p + up * .55f + across * k + cross(up, across) * .05f, {.04f, .55f, .04f}, yaw, tilt, MAT_WOOD, wood * .7f, 0.9f);
}
void woodCrate(Builder& b, Vec3 p, Vec3 h, float yaw) {
    const Vec3 wood{0.23f, 0.15f, 0.09f}, c = p + UP * h.y;
    b.tilted(c, h, yaw, 0, MAT_WOOD, wood, 0.9f, true);
    for (float k : {-1.0f, 1.0f}) {  // 덧댄 테두리
        b.tilted(c + UP * (k * (h.y - .035f)), {h.x + .014f, .035f, h.z + .014f}, yaw, 0, MAT_WOOD, wood * 1.35f, 0.9f);
        b.tilted(c + Vec3{std::cos(yaw), 0, std::sin(yaw)} * (k * (h.x - .035f)), {.035f, h.y - .07f, h.z + .012f}, yaw, 0, MAT_WOOD, wood * 1.2f, 0.9f);
    }
}
void tarpPile(Builder& b, Vec3 p, Vec3 h, Vec3 color, int seed) {
    auto soft = [](float x, float a, float c) { x = std::clamp((x - a) / (c - a), 0.0f, 1.0f); return x * x * (3 - 2 * x); };
    b.surface([&](float u, float v) {
        float x = u * 2 - 1, z = 1 - v * 2, edge = std::max(std::fabs(x), std::fabs(z));
        float under = .72f + .28f * soft(x + .35f * z, -.45f, .15f) - .24f * soft(z, -.05f, .5f);          // 밑에 놓인 상자들의 높낮이
        float drop = 1 - soft(edge, .52f, 1.0f), hang = 1 - drop;
        float fold = std::sin((x * 5 - z * 6) * 2.6f + seed + 2 * wobble({x * 2, 1, z * 2}, seed)) * .06f * (hang + .2f) + .02f * wobble({x * 4, z * 4, 1}, seed);
        return p + Vec3{x * h.x * (1 + fold), h.y * under * drop + .015f + .03f * (1 + wobble({x * 3, 0, z * 3}, seed)) * hang + .6f * fold * drop, z * h.z * (1 + fold)};
    }, 26, 26, MAT_FABRIC, color, 1.0f);
    b.block(p - Vec3{h.x, 0, h.z} * .72f, p + Vec3{h.x * .72f, h.y * .85f, h.z * .72f});
}
void litter(Builder& b, Vec3 lo, Vec3 hi, int n, int seed) {
    Random r(seed);
    for (int i = 0; i < n; i++) {
        bool board = r() > .72f;  // 골판지 또는 종이
        // 길 가장자리에 더 많이 쌓입니다.
        float t = r(), side = r() > .5f ? 1.0f : 0.0f, x = lo.x + (hi.x - lo.x) * std::fabs(side - .42f * t * t * 1.2f);
        float a = r(0, TAU), w = board ? r(.14f, .30f) : r(.05f, .12f), l = w * r(.65f, 1.5f), y = .012f + .0015f * i / n + (board ? .006f : 0);
        Vec3 u{std::cos(a) * w * 2, r(0, .03f), std::sin(a) * w * 2}, v{std::sin(a) * l * 2, r(0, .03f), -std::cos(a) * l * 2};
        Vec3 c = board ? Vec3{0.30f, 0.20f, 0.11f} * r(.6f, 1.1f) : Vec3{0.52f, 0.47f, 0.38f} * r(.5f, 1.0f);
        const size_t from = b.s.faces.size();
        b.quad(Vec3{x, lo.y + y, r(lo.z, hi.z)} - u * .5f - v * .5f, u, v, !board && r() > .6f ? MAT_POSTER : MAT_FABRIC, c, 0.9f, std::floor(r(0, 60)));
        b.markSmall(from);
    }
}
void rubble(Builder& b, Vec3 p, int n, int seed) {
    Random r(seed);
    for (int i = 0; i < n; i++) {
        float d = .42f * std::sqrt(r()), a = r(0, TAU);
        Vec3 h = r() > .3f ? Vec3{r(.04f, .11f), r(.025f, .035f), r(.035f, .055f)} : Vec3{r(.15f, .32f), .012f, r(.03f, .05f)};
        b.tilted(p + Vec3{std::cos(a) * d, h.y + r(0, .10f) * (1 - d * 2), std::sin(a) * d}, h, r(0, TAU), r(-.35f, .35f), h.y > .02f ? MAT_CONCRETE : MAT_WOOD,
                 h.y > .02f ? Vec3{0.40f, 0.20f, 0.13f} * r(.6f, 1.1f) : Vec3{0.24f, 0.16f, 0.10f}, 0.9f);
    }
}
void cableBundle(Builder& b, Vec3 from, Vec3 to, float sag, int seed) {
    Random r(seed);
    b.wire(from, to, sag, 10, .030f);
    for (int i = 0; i < 5; i++) {
        Vec3 o{r(-.05f, .05f), r(-.06f, .05f), r(-.05f, .05f)};
        b.wire(from + o, to - o, sag * r(.95f, 1.25f), 10, r(.009f, .017f));
    }
    for (int i = 0; i < 6; i++) {  // 군데군데 고리처럼 처진 가닥
        float t0 = r(.05f, .75f), t1 = t0 + r(.08f, .20f);
        auto on = [&](float t) { Vec3 q = from + (to - from) * t; q.y -= sag * 4 * t * (1 - t); return q; };
        b.wire(on(t0), on(t1), r(.18f, .5f), 7, r(.008f, .014f));
    }
}
void bulbString(Builder& b, Vec3 from, Vec3 to, float sag, int n) {
    b.wire(from, to, sag, n > 8 ? 9 : 6, .009f);
    for (int i = 1; i < n; i++) {
        float t = (float)i / n;
        Vec3 q = from + (to - from) * t;
        q.y -= sag * 4 * t * (1 - t);
        b.tube(q, q - UP * .06f, .018f, MAT_PAINT, DARK);
        b.ball(q - UP * .115f, .048f, MAT_LAMP, {0.62f, 0.36f, 0.14f});
    }
}
