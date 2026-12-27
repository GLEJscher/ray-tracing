#include "scene.h"

#include <algorithm>

#include "neon_signs.h"

namespace {

float axis(const Vec3& v, int i) { return i == 0 ? v.x : i == 1 ? v.y : v.z; }
Vec3 least(Vec3 a, Vec3 b) { return {std::min(a.x, b.x), std::min(a.y, b.y), std::min(a.z, b.z)}; }
Vec3 most(Vec3 a, Vec3 b) { return {std::max(a.x, b.x), std::max(a.y, b.y), std::max(a.z, b.z)}; }

// 종류별 물체의 최소/최대 모서리
Vec3 low(const Box& b) { return b.center - b.half; }
Vec3 high(const Box& b) { return b.center + b.half; }
Vec3 low(const Capsule& c) { return least(c.a, c.b) - Vec3{c.radius, c.radius, c.radius}; }
Vec3 high(const Capsule& c) { return most(c.a, c.b) + Vec3{c.radius, c.radius, c.radius}; }
Vec3 low(const Sphere& s) { return s.center - Vec3{s.radius, s.radius, s.radius}; }
Vec3 high(const Sphere& s) { return s.center + Vec3{s.radius, s.radius, s.radius}; }

struct Builder {
    Scene s;

    // 최소/최대 모서리로 상자를 추가합니다.
    void box(Vec3 lo, Vec3 hi, int mat, Vec3 color, float rough = 0.6f) {
        s.boxes.push_back({(lo + hi) * 0.5f, (hi - lo) * 0.5f, mat, color, rough, 0});
    }

    // 빛나는 얇은 상자 + 같은 자리의 사각형 조명. normalAxis: 0=x, 1=y, 2=z
    void panel(Vec3 c, Vec3 half, int normalAxis, int mat, Vec3 color, Vec3 radiance, float param = 0) {
        s.boxes.push_back({c, half, mat, color, 0.5f, param, (int)s.lights.size()});
        s.lights.push_back({c, half, normalAxis, radiance});
    }

    void sign(NeonSign id, Vec3 c, float halfW, float halfH, int normalAxis, Vec3 color, float power) {
        Vec3 half = normalAxis == 0 ? Vec3{0.05f, halfH, halfW} : Vec3{halfW, halfH, 0.05f};
        panel(c, half, normalAxis, MAT_SIGN, color, color * (power * 2.2f), (float)id);
    }

    void lantern(Vec3 c, float r) {
        Vec3 color{1.0f, 0.22f, 0.06f};
        s.spheres.push_back({c, r, MAT_LANTERN, color, (int)s.lights.size()});
        s.lights.push_back({c, {r, 0, 0}, 3, color * 5.0f});
    }

    // 늘어진 전선: 짧은 캡슐 몇 개로 포물선을 흉내 냅니다.
    void wire(Vec3 a, Vec3 b, float sag, int segments = 4) {
        Vec3 prev = a;
        for (int i = 1; i <= segments; i++) {
            float t = (float)i / segments;
            Vec3 p = a + (b - a) * t;
            p.y -= sag * 4 * t * (1 - t);
            s.capsules.push_back({prev, p, 0.012f, MAT_PAINT, {0.01f, 0.01f, 0.012f}});
            prev = p;
        }
    }

    // 물체들을 공간적으로 반씩 나눠 가며 큰 묶음 안에 작은 묶음을 만듭니다.
    // 물체가 늘어도 광선 하나가 검사할 양은 조금만 늘어납니다.
    template <class T>
    void split(std::vector<T>& v, int begin, int end, int kind) {
        if (begin >= end) return;
        Vec3 lo = low(v[begin]), hi = high(v[begin]);
        for (int i = begin + 1; i < end; i++) {
            lo = least(lo, low(v[i]));
            hi = most(hi, high(v[i]));
        }
        int self = (int)s.groups.size();
        bool leaf = end - begin <= 3;
        s.groups.push_back({lo, hi, begin, leaf ? end - begin : 0, kind, 0});
        if (!leaf) {
            Vec3 d = hi - lo;
            int ax = d.x > d.y && d.x > d.z ? 0 : (d.y > d.z ? 1 : 2);
            int mid = (begin + end) / 2;
            std::nth_element(v.begin() + begin, v.begin() + mid, v.begin() + end, [ax](const T& p, const T& q) {
                return axis(low(p) + high(p), ax) < axis(low(q) + high(q), ax);
            });
            split(v, begin, mid, kind);
            split(v, mid, end, kind);
        }
        s.groups[self].skip = (int)s.groups.size();
    }

    void buildGroups() {
        // 건물처럼 큰 상자는 묶음을 비대하게 만들므로 따로 모읍니다. 먼저 검사하면 뒤쪽을 많이 건너뜁니다.
        auto mid = std::partition(s.boxes.begin(), s.boxes.end(), [](const Box& b) {
            return std::max({b.half.x, b.half.y, b.half.z}) > 2.4f;
        });
        int big = (int)(mid - s.boxes.begin());
        split(s.boxes, 0, big, 0);
        split(s.boxes, big, (int)s.boxes.size(), 0);
        split(s.spheres, 0, (int)s.spheres.size(), 2);
        split(s.capsules, 0, (int)s.capsules.size(), 1);
    }
};

}  // namespace

// 좌표계: x = 골목의 좌우(-3 ~ 3), y = 높이, z = 골목 방향(9에서 -26으로 걸어 들어감). 단위는 미터.
Scene buildAlley() {
    Builder b;
    const Vec3 pink{1.0f, 0.10f, 0.42f}, cyan{0.08f, 0.75f, 1.0f}, violet{0.50f, 0.16f, 1.0f};
    const Vec3 amber{1.0f, 0.45f, 0.08f}, green{0.12f, 1.0f, 0.42f}, red{1.0f, 0.08f, 0.06f};
    const Vec3 dark{0.035f, 0.037f, 0.045f}, steel{0.55f, 0.57f, 0.60f};

    // --- 건물 ---
    b.box({-9, 0, 1.5f}, {-3.0f, 9, 10}, MAT_BRICK, {0.30f, 0.12f, 0.08f});
    b.box({-9, 0, -7}, {-3.3f, 14, 1.5f}, MAT_WINDOWS, {0.16f, 0.17f, 0.20f});
    b.box({-9, 0, -16}, {-2.9f, 8, -7}, MAT_BRICK, {0.20f, 0.13f, 0.11f});
    b.box({-9, 0, -27}, {-3.2f, 16, -16}, MAT_WINDOWS, {0.13f, 0.13f, 0.17f});
    b.box({3.1f, 0, 3}, {9, 12, 10}, MAT_WINDOWS, {0.17f, 0.15f, 0.16f});
    b.box({2.9f, 0, -5}, {9, 7.5f, 3}, MAT_CONCRETE, {0.24f, 0.24f, 0.25f});
    b.box({3.2f, 0, -14}, {9, 13, -5}, MAT_BRICK, {0.26f, 0.11f, 0.09f});
    b.box({3.0f, 0, -27}, {9, 10, -14}, MAT_CONCRETE, {0.20f, 0.20f, 0.23f});
    b.box({-9, 0, -30}, {9, 18, -26}, MAT_WINDOWS, {0.13f, 0.13f, 0.18f});  // 막다른 끝
    b.box({-9, 0, 10}, {9, 10, 12}, MAT_BRICK, {0.18f, 0.12f, 0.11f});      // 시작 지점 뒤쪽

    // --- 간판 (벽에서 튀어나온 간판은 법선이 z축) ---
    b.sign(SIGN_RAMYEON, {-2.35f, 3.9f, -1.0f}, 0.48f, 1.0f, 2, pink, 2.6f);
    b.sign(SIGN_NORAEBANG, {2.42f, 4.5f, -5.6f}, 0.48f, 1.45f, 2, cyan, 2.1f);
    b.sign(SIGN_BAR, {-2.25f, 4.1f, -10.5f}, 0.62f, 0.36f, 2, amber, 3.4f);
    b.sign(SIGN_24H, {2.35f, 3.7f, -14.6f}, 0.60f, 0.36f, 2, green, 2.6f);
    b.sign(SIGN_STARNIGHT, {0.0f, 5.0f, -25.93f}, 1.9f, 1.0f, 2, violet, 3.4f);
    b.sign(SIGN_BOWL, {2.84f, 3.2f, 0.6f}, 0.75f, 0.62f, 0, red, 2.6f);
    b.sign(SIGN_OPEN, {-2.94f, 2.35f, 4.2f}, 0.62f, 0.26f, 0, cyan, 2.8f);
    b.sign(SIGN_ARROW, {-2.84f, 2.7f, -13.6f}, 0.75f, 0.30f, 0, pink, 2.8f);
    for (float z : {-1.0f}) b.box({-3.3f, 4.6f, z - .03f}, {-2.8f, 4.66f, z + .03f}, MAT_METAL, steel, 0.3f);
    b.box({2.88f, 5.5f, -5.63f}, {3.2f, 5.56f, -5.57f}, MAT_METAL, steel, 0.3f);
    b.box({-2.9f, 4.2f, -10.53f}, {-2.85f, 4.26f, -10.47f}, MAT_METAL, steel, 0.3f);

    // --- 라면집: 따뜻한 쇼윈도, 차양, 홍등 ---
    b.panel({-3.27f, 1.45f, -2.6f}, {0.04f, 0.95f, 1.6f}, 0, MAT_SHOP, {1.0f, 0.62f, 0.28f},
            Vec3{1.0f, 0.55f, 0.22f} * 1.5f);
    b.box({-3.3f, 2.62f, -4.5f}, {-2.3f, 2.70f, -0.4f}, MAT_PAINT, {0.45f, 0.05f, 0.05f}, 0.4f);
    b.box({-3.3f, 0, -4.35f}, {-3.0f, 0.48f, -0.85f}, MAT_PAINT, {0.16f, 0.08f, 0.04f}, 0.35f);
    for (int i = 0; i < 3; i++) b.lantern({-2.45f, 2.36f, -1.2f - i * 1.35f}, 0.17f);
    b.box({-2.75f, 0, -3.0f}, {-2.35f, 0.5f, -2.6f}, MAT_PAINT, {0.5f, 0.06f, 0.05f}, 0.3f);
    b.box({-2.75f, 0, -2.1f}, {-2.35f, 0.5f, -1.7f}, MAT_PAINT, {0.5f, 0.06f, 0.05f}, 0.3f);

    // --- 자판기 두 대 ---
    b.box({2.15f, 0, -3.4f}, {2.9f, 1.95f, -2.4f}, MAT_PAINT, {0.55f, 0.04f, 0.05f}, 0.25f);
    b.panel({2.13f, 1.12f, -2.9f}, {0.02f, 0.72f, 0.42f}, 0, MAT_VENDING, {0.9f, 0.95f, 1.0f},
            Vec3{0.75f, 0.85f, 1.0f} * 1.3f);
    b.box({2.15f, 0, -2.3f}, {2.9f, 1.95f, -1.3f}, MAT_PAINT, {0.04f, 0.12f, 0.45f}, 0.25f);
    b.panel({2.13f, 1.12f, -1.8f}, {0.02f, 0.72f, 0.42f}, 0, MAT_VENDING, {0.75f, 0.9f, 1.0f},
            Vec3{0.6f, 0.8f, 1.0f} * 1.1f, 1);

    // --- 술집 문과 쇼윈도, 안쪽 가게 ---
    b.box({-2.95f, 0, -9.9f}, {-2.84f, 2.2f, -8.9f}, MAT_PAINT, {0.05f, 0.14f, 0.13f}, 0.3f);
    b.panel({3.17f, 1.5f, -9.4f}, {0.04f, 0.85f, 1.3f}, 0, MAT_SHOP, {0.45f, 0.75f, 1.0f},
            Vec3{0.30f, 0.60f, 1.0f} * 1.3f, 1);
    b.box({2.55f, 2.5f, -11.0f}, {3.2f, 2.58f, -7.8f}, MAT_PAINT, {0.05f, 0.08f, 0.22f}, 0.4f);

    // --- 벽등 ---
    b.panel({2.7f, 3.05f, 5.6f}, {0.22f, 0.03f, 0.10f}, 1, MAT_LAMP, {1.0f, 0.70f, 0.38f},
            Vec3{1.0f, 0.62f, 0.30f} * 11.0f);
    b.box({2.42f, 3.09f, 5.44f}, {3.1f, 3.14f, 5.76f}, MAT_METAL, {0.3f, 0.3f, 0.32f}, 0.4f);
    b.panel({-2.8f, 3.05f, -19.5f}, {0.22f, 0.03f, 0.10f}, 1, MAT_LAMP, {1.0f, 0.70f, 0.38f},
            Vec3{1.0f, 0.62f, 0.30f} * 10.0f);
    b.box({-3.2f, 3.09f, -19.66f}, {-2.5f, 3.14f, -19.34f}, MAT_METAL, {0.3f, 0.3f, 0.32f}, 0.4f);

    // --- 실외기와 발코니 ---
    const Vec3 acs[] = {{-2.95f, 4.6f, -5.2f}, {-2.6f, 4.9f, -8.4f}, {2.85f, 5.2f, 4.4f},
                        {2.6f, 4.7f, -0.8f},   {2.9f, 3.9f, -11.8f}, {-2.85f, 5.6f, -18.0f}};
    for (Vec3 p : acs) {
        b.box(p - Vec3{0.3f, 0.32f, 0.45f}, p + Vec3{0.3f, 0.32f, 0.45f}, MAT_AIRCON, {0.42f, 0.43f, 0.42f}, 0.5f);
    }
    for (float y : {5.8f, 8.8f}) {
        b.box({-3.3f, y, -5.8f}, {-2.3f, y + 0.08f, -2.6f}, MAT_METAL, {0.25f, 0.25f, 0.27f}, 0.45f);
        b.box({-2.34f, y + 0.95f, -5.8f}, {-2.3f, y + 1.0f, -2.6f}, MAT_METAL, {0.25f, 0.25f, 0.27f}, 0.45f);
        b.box({-2.34f, y + 0.5f, -5.8f}, {-2.3f, y + 0.54f, -2.6f}, MAT_METAL, {0.25f, 0.25f, 0.27f}, 0.45f);
    }

    // --- 바닥의 소품 ---
    b.box({1.75f, 0, -7.4f}, {3.0f, 1.15f, -5.5f}, MAT_PAINT, {0.04f, 0.17f, 0.12f}, 0.35f);  // 쓰레기 수거함
    b.box({1.70f, 1.15f, -7.45f}, {3.05f, 1.22f, -5.45f}, MAT_PAINT, dark, 0.3f);
    b.box({-2.9f, 0, 2.2f}, {-2.2f, 0.55f, 2.9f}, MAT_PAINT, {0.30f, 0.19f, 0.09f}, 0.7f);  // 나무 상자
    b.box({-2.85f, 0.55f, 2.3f}, {-2.3f, 1.0f, 2.85f}, MAT_PAINT, {0.34f, 0.21f, 0.10f}, 0.7f);
    b.box({-2.85f, 0, 3.0f}, {-2.3f, 0.45f, 3.5f}, MAT_PAINT, {0.06f, 0.18f, 0.38f}, 0.4f);
    b.box({2.3f, 0, -12.9f}, {3.0f, 0.6f, -12.2f}, MAT_PAINT, {0.30f, 0.19f, 0.09f}, 0.7f);
    b.box({-1.1f, 0, -26.1f}, {1.1f, 2.6f, -25.9f}, MAT_SHUTTER, {0.40f, 0.41f, 0.45f}, 0.35f);  // 셔터

    // --- 거울 공과 유리 공 (받침대 위 조형물) ---
    b.box({-1.65f, 0, -15.3f}, {-0.95f, 0.45f, -14.6f}, MAT_CONCRETE, {0.3f, 0.3f, 0.32f});
    b.s.spheres.push_back({{-1.3f, 0.97f, -14.95f}, 0.52f, MAT_MIRROR, {0.95f, 0.95f, 0.97f}});
    b.box({1.65f, 0, 0.75f}, {2.25f, 0.6f, 1.35f}, MAT_CONCRETE, {0.3f, 0.3f, 0.32f});
    b.s.spheres.push_back({{1.95f, 1.0f, 1.05f}, 0.40f, MAT_GLASS, {0.97f, 0.99f, 1.0f}});

    // --- 배관과 전선 ---
    const Vec3 pipe{0.30f, 0.31f, 0.33f};
    b.s.capsules.push_back({{-2.92f, 0, 0.9f}, {-2.92f, 9, 0.9f}, 0.055f, MAT_METAL, pipe});
    b.s.capsules.push_back({{2.95f, 0, -5.12f}, {2.95f, 9, -5.12f}, 0.06f, MAT_METAL, pipe});
    b.s.capsules.push_back({{-2.95f, 0, -16.2f}, {-2.95f, 9, -16.2f}, 0.06f, MAT_METAL, pipe});
    b.wire({-3.0f, 6.6f, 3.0f}, {2.9f, 7.0f, 1.0f}, 0.6f);
    b.wire({-3.2f, 6.2f, -6.0f}, {3.1f, 6.7f, -7.5f}, 0.7f);
    b.wire({-2.9f, 6.9f, -11.0f}, {3.1f, 6.0f, -12.5f}, 0.5f);

    b.buildGroups();
    return b.s;
}
