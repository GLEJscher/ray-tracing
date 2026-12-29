#pragma once
#include <functional>
#include <initializer_list>

#include "neon_signs.h"
#include "scene.h"

inline float dot(Vec3 a, Vec3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline Vec3 cross(Vec3 a, Vec3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
inline Vec3 unit(Vec3 v) { return v * (1 / (std::sqrt(dot(v, v)) + 1e-12f)); }
inline Vec3 tint(Vec3 a, Vec3 b) { return {a.x * b.x, a.y * b.y, a.z * b.z}; }

// 늘 같은 순서로 나오는 난수. 같은 맵은 언제나 똑같이 만들어집니다.
struct Random {
    unsigned state;
    explicit Random(int seed) : state(seed * 2654435769u + 12345u) {}
    float operator()(float lo = 0, float hi = 1) {
        state = state * 747796405u + 2891336453u;
        unsigned w = ((state >> ((state >> 28) + 4)) ^ state) * 277803737u;
        return lo + (hi - lo) * (float)(((w >> 22) ^ w) >> 8) / 16777216.0f;
    }
};

// 맵을 지을 때 쓰는 도구. 맵 파일(map_*.cpp)에서 부품을 놓고 마지막에 finish()를 부릅니다.
struct Builder {
    Scene s;
    void markSmall(size_t from);  // from번째부터 만든 면들이 작은 물체인지 살펴 표시합니다.

    // 최소/최대 모서리로 상자를 추가합니다.
    void box(Vec3 lo, Vec3 hi, int mat, Vec3 color, float rough = 0.6f, float param = 0, bool solid = true) {
        s.boxes.push_back({(lo + hi) * 0.5f, (hi - lo) * 0.5f, mat, color, rough, param, -1, solid});
    }
    // 부딪히지 않는 작은 장식
    void trim(Vec3 lo, Vec3 hi, int mat, Vec3 color, float rough = 0.6f, float param = 0) { box(lo, hi, mat, color, rough, param, false); }
    // 보이지 않지만 부딪히는 상자. 삼각형으로 만든 물체에 함께 둡니다.
    void block(Vec3 lo, Vec3 hi) { s.solids.push_back({(lo + hi) * 0.5f, (hi - lo) * 0.5f, 0, {}}); }

    // 빛나는 얇은 상자 + 같은 자리의 사각형 조명. normalAxis: 0=x, 1=y, 2=z
    void panel(Vec3 c, Vec3 half, int normalAxis, int mat, Vec3 color, Vec3 radiance, float param = 0) {
        s.boxes.push_back({c, half, mat, color, 0.5f, param, (int)s.lights.size()});
        s.lights.push_back({c, half, normalAxis, radiance});
    }
    void sign(NeonSign id, Vec3 c, float halfW, float halfH, int normalAxis, Vec3 color, float power) {
        Vec3 half = normalAxis == 0 ? Vec3{0.05f, halfH, halfW} : Vec3{halfW, halfH, 0.05f};
        panel(c, half, normalAxis, MAT_SIGN, color, color * (power * 2.2f), (float)id);
    }
    // 아크릴 간판. color는 바탕색, power는 밝기
    void boxSign(NeonSign id, Vec3 c, float halfW, float halfH, int normalAxis, Vec3 color, float power) {
        Vec3 half = normalAxis == 0 ? Vec3{0.10f, halfH, halfW} : Vec3{halfW, halfH, 0.10f};
        panel(c, half, normalAxis, MAT_BOX_SIGN, color * power, color * (power * 0.8f), (float)id);
    }
    void lantern(Vec3 c, float r, Vec3 color = {1.0f, 0.22f, 0.06f}) {
        s.spheres.push_back({c, r, MAT_LANTERN, color * 2.2f, (int)s.lights.size()});
        s.lights.push_back({c, {r, 0, 0}, 3, color * 5.0f});
        for (float k : {-1.0f, 1.0f}) trim(c + Vec3{-.4f * r, (k * .97f - .06f) * r, -.4f * r}, c + Vec3{.4f * r, (k * .97f + .06f) * r, .4f * r}, MAT_PAINT, {0.02f, 0.02f, 0.02f}, 0.3f);
    }
    // 고르게 빛나는 판
    void glow(Vec3 c, Vec3 half, int normalAxis, Vec3 color, float power) {
        panel(c, half, normalAxis, MAT_PANEL, color, color * power, power);
    }
    // 사방으로 빛나는 작은 상자. 조명은 비슷한 크기의 공으로 계산합니다.
    void glowBox(Vec3 c, Vec3 half, Vec3 color, float power) {
        s.boxes.push_back({c, half, MAT_PANEL, color, 0.5f, power, (int)s.lights.size()});
        s.lights.push_back({c, {(half.x + half.y + half.z) / 2.6f, 0, 0}, 3, color * power});
    }

    void ball(Vec3 c, float r, int mat, Vec3 color) { s.spheres.push_back({c, r, mat, color}); }
    void tube(Vec3 a, Vec3 b, float r, int mat, Vec3 color) { s.capsules.push_back({a, b, r, mat, color}); }
    void path(std::initializer_list<Vec3> pts, float r, int mat, Vec3 color) {
        const Vec3* prev = nullptr;
        for (const Vec3& p : pts) {
            if (prev) tube(*prev, p, r, mat, color);
            prev = &p;
        }
    }
    // 늘어진 전선: 짧은 캡슐 몇 개로 포물선을 흉내 냅니다.
    void wire(Vec3 a, Vec3 b, float sag, int segments = 5, float r = 0.010f) {
        Vec3 prev = a;
        for (int i = 1; i <= segments; i++) {
            float t = (float)i / segments;
            Vec3 p = a + (b - a) * t;
            p.y -= sag * 4 * t * (1 - t);
            s.capsules.push_back({prev, p, r, MAT_PAINT, {0.012f, 0.012f, 0.014f}});
            prev = p;
        }
    }

    // ---- 삼각형으로 만드는 모양 (kit.cpp) ----
    void triangle(Vec3 a, Vec3 b, Vec3 c, Vec3 na, Vec3 nb, Vec3 nc, int mat, Vec3 color, float rough, float param = 0);
    void quad(Vec3 a, Vec3 u, Vec3 v, int mat, Vec3 color, float rough = 0.6f, float param = 0);
    // 비스듬히 놓인 상자. yaw는 위에서 본 회전, pitch는 앞으로 기운 정도(라디안)
    void tilted(Vec3 c, Vec3 half, float yaw, float pitch, int mat, Vec3 color, float rough = 0.6f, bool solid = false);
    // 0~1의 두 값으로 위치를 돌려주는 함수를 격자로 잘라 매끈한 곡면을 만듭니다.
    void surface(const std::function<Vec3(float, float)>& f, int nu, int nv, int mat, Vec3 color, float rough = 0.6f, float param = 0);
    // 옆모습(반지름, 높이)을 한 바퀴 돌려 만든 그릇, 기둥, 등롱
    void lathe(Vec3 base, std::initializer_list<Vec3> profile, int sides, int mat, Vec3 color, float rough = 0.6f, bool smooth = true);
    // 울퉁불퉁한 덩어리: 바위, 쓰레기봉투
    void blob(Vec3 c, Vec3 radius, float bumps, int seed, int detail, int mat, Vec3 color, float rough = 0.7f);
    // 잎이나 꽃이 그려진 카드. picture: 0 = 벚꽃, 1 = 잎, 2 = 풀, 3 = 긴 풀
    void card(Vec3 c, Vec3 u, Vec3 v, Vec3 normal, int picture, Vec3 color);

    // 교차 검사용 나무와 칸별 조명 표를 만들고 완성된 맵을 돌려줍니다.
    Scene finish();
};

// 벽에 붙이는 부품을 놓는 틀. 벽을 마주 보고 섰을 때 x = 오른쪽, y = 위, z = 벽에서 튀어나온 거리입니다.
struct Wall {
    Builder& b;
    Vec3 o;    // 벽 위의 기준점
    int face;  // 벽이 보는 방향. 0: +x, 1: -x, 2: +z, 3: -z

    Vec3 at(Vec3 p) const;
    int axis() const { return face < 2 ? 0 : 2; }
    void box(Vec3 lo, Vec3 hi, int mat, Vec3 color, float rough = 0.6f, float param = 0, bool solid = false) const;
    void tube(Vec3 a, Vec3 c, float r, int mat, Vec3 color) const { b.tube(at(a), at(c), r, mat, color); }
    void light(Vec3 c, Vec3 half, int mat, Vec3 color, Vec3 radiance, float param = 0) const;  // 앞을 보는 빛나는 판

    void window(float x, float y, float w, float h, Vec3 light, float seed) const;
    void shop(float x, float y, float w, float h, Vec3 light, float power, float seed) const;
    void aircon(float x, float y) const;
    void shutter(float x, float w, float h, Vec3 color) const;
    void door(float x, float w, float h, Vec3 color) const;
    void downpipe(float x, float h) const;
    void meters(float x, float y, int n) const;
    void poster(float x, float y, float w, float h, float seed) const;
    void vending(float x, Vec3 color, int seed) const;
    void fireEscape(float x, float y, int floors) const;              // 비상계단. y = 첫 발판의 높이
    void pipes(float x0, float x1, float y, int n, int seed) const;   // 벽을 타고 가다 꺾여 내려오는 배관 묶음
    void tangle(float x, float y, int n, int seed) const;             // 배전함과 늘어진 전선 뭉치
};

struct Style {
    int material;
    Vec3 color;
    float lit = 0.35f;       // 불 켜진 창의 비율
    float ground = 3.3f;     // 1층 높이. 이 위부터 창을 냅니다.
    float spacing = 2.2f, width = 1.3f, height = 1.35f, storey = 2.9f;
    float aircon = 0.22f;    // 창 아래에 실외기를 다는 비율
};
// 창이 줄지어 난 벽을 만듭니다. 벽 두께만큼 안쪽에 창이 들어앉습니다. length는 x 방향 길이
constexpr float SKIN = 0.16f;
void facade(const Wall& w, float length, float height, const Style& style, int seed);
// 건물 한 채. faces: 창을 낼 방향의 비트(1: +x, 2: -x, 4: +z, 8: -z)
void building(Builder& b, Vec3 lo, Vec3 hi, const Style& style, int faces, int seed, bool solidGround = true);

// ---- 소품. p는 바닥에 닿는 점입니다. ----
void utilityPole(Builder& b, Vec3 p, float height);
void trashBags(Builder& b, Vec3 p, int n, int seed);
void crates(Builder& b, Vec3 p, int n, int seed);
void cartons(Builder& b, Vec3 p, int seed);
void stool(Builder& b, Vec3 p, Vec3 color);
void plantPot(Builder& b, Vec3 p, float size, int seed);
void streetLamp(Builder& b, Vec3 p, float height, Vec3 arm);
void bench(Builder& b, Vec3 p, bool alongZ);
void bottles(Builder& b, Vec3 p, Vec3 step, int n, int seed);
void bowl(Builder& b, Vec3 p, float r, Vec3 color);
void trafficCone(Builder& b, Vec3 p);
void pallet(Builder& b, Vec3 p);
void leaningPallet(Builder& b, Vec3 p, float yaw);
void woodCrate(Builder& b, Vec3 p, Vec3 half, float yaw);
void tarpPile(Builder& b, Vec3 p, Vec3 half, Vec3 color, int seed);      // 천으로 덮어 둔 짐 더미
void litter(Builder& b, Vec3 lo, Vec3 hi, int n, int seed);              // 바닥에 흩어진 종이와 골판지
void rubble(Builder& b, Vec3 p, int n, int seed);                        // 깨진 벽돌과 널빤지 조각
void cableBundle(Builder& b, Vec3 from, Vec3 to, float sag, int seed);   // 굵은 줄에 가는 전선이 감기고 처진 다발
void bulbString(Builder& b, Vec3 from, Vec3 to, float sag, int n);       // 전구 줄. 보이기만 하고 조명으로 계산하지 않습니다.
void waterTank(Builder& b, Vec3 p, float r, Vec3 color);
void tree(Builder& b, Vec3 p, float size, int picture, Vec3 color, int seed);
void rock(Builder& b, Vec3 p, Vec3 radius, int seed, Vec3 color = {0.30f, 0.30f, 0.29f});