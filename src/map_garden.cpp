#include <algorithm>
#include <utility>
#include <vector>

#include "scene_builder.h"

// 달빛 정원 (실외). 돌길을 따라 도리이와 다리를 지나 3층 탑에 이릅니다.
// 풀밭과 연못의 모양은 shaders/materials.glsl의 pond()에 있습니다. 연못은 중심 (2, -12), 반지름 (10, 6.5).
namespace {

const Vec3 RED{0.44f, 0.055f, 0.03f}, BLACK{0.035f, 0.035f, 0.04f}, WOOD{0.24f, 0.14f, 0.08f}, TILE{0.12f, 0.135f, 0.15f};
const Vec3 STONE{0.34f, 0.34f, 0.33f}, FLAME{1.0f, 0.40f, 0.10f};
const Vec3 UP{0, 1, 0};

// x 방향으로 놓인 들보. 양 끝이 위로 휘어 올라갑니다.
void curvedBeam(Builder& b, Vec3 c, float half, float h, float d, float lift, float flare, int mat, Vec3 color) {
    auto at = [&](float u, float y, float z) {
        float t = u * 2 - 1, up = lift * t * t * std::fabs(t);
        return c + Vec3{t * (half + flare * y), up + y * h, z * d};
    };
    for (float k : {-1.0f, 1.0f}) {
        b.surface([&](float u, float v) { return at(u, v, k); }, 14, 1, mat, color, 0.45f);
        b.surface([&](float u, float v) { return at(u, k * .5f + .5f, v * 2 - 1); }, 14, 1, mat, color, 0.45f);
        b.surface([&](float u, float v) { return at(k * .5f + .5f, u, v * 2 - 1); }, 1, 1, mat, color, 0.45f);
    }
}

void torii(Builder& b, float z) {
    for (float k : {-1.0f, 1.0f}) {
        b.tube({k * 1.72f, 0, z}, {k * 1.60f, 3.5f, z}, 0.15f, MAT_PAINT, RED);
        b.lathe({k * 1.72f, 0, z}, {{.30f, 0}, {.30f, .10f}, {.25f, .14f}, {.24f, .30f}, {.20f, .34f}, {.15f, .34f}}, 18, MAT_STONE, STONE * .8f, 0.9f);
        b.lathe({k * 1.70f, .34f, z}, {{.157f, 0}, {.155f, .40f}}, 18, MAT_PAINT, BLACK, 0.5f);
        b.trim({k * 1.66f - .17f, 2.62f, z - .07f}, {k * 1.66f + .17f, 2.76f, z + .07f}, MAT_PAINT, RED * .8f, 0.5f);  // 쐐기
        b.tilted({k * 2.05f, 2.99f, z}, {.10f, .025f, .11f}, 0, 0, MAT_PAINT, BLACK, 0.5f);
    }
    b.box({-2.1f, 2.76f, z - .08f}, {2.1f, 2.97f, z + .08f}, MAT_PAINT, RED, 0.5f);
    b.box({-.17f, 2.95f, z - .06f}, {.17f, 3.47f, z + .06f}, MAT_PAINT, RED * .9f, 0.5f);
    b.trim({-.13f, 2.98f, z + .06f}, {.13f, 3.42f, z + .075f}, MAT_WOOD, BLACK, 0.5f);
    curvedBeam(b, {0, 3.44f, z}, 2.30f, .19f, .14f, .16f, .10f, MAT_PAINT, RED);
    curvedBeam(b, {0, 3.63f, z}, 2.45f, .15f, .21f, .20f, .12f, MAT_PAINT, BLACK);
}

// 참배길에 줄지어 선 굵은 도리이
void pathTorii(Builder& b, float z, int seed) {
    Random r(seed);
    const float lean = r(-.02f, .02f), h = r(2.86f, 3.0f);
    const Vec3 red = RED * r(.80f, 1.15f);
    for (float k : {-1.0f, 1.0f}) {
        b.tube({k * 1.62f, 0, z}, {k * 1.57f + lean, h, z}, .165f, MAT_PAINT, red);
        b.lathe({k * 1.62f, 0, z}, {{.23f, 0}, {.23f, .05f}, {.176f, .06f}, {.174f, .46f}, {.16f, .47f}}, 16, MAT_PAINT, BLACK, 0.6f);
    }
    b.trim({-1.86f + lean, h - .52f, z - .055f}, {1.86f + lean, h - .34f, z + .055f}, MAT_PAINT, red, 0.6f);
    b.trim({-2.02f + lean, h - .02f, z - .11f}, {2.02f + lean, h + .15f, z + .11f}, MAT_PAINT, red, 0.6f);
    b.trim({-2.12f + lean, h + .15f, z - .15f}, {2.12f + lean, h + .23f, z + .15f}, MAT_PAINT, BLACK, 0.6f);
}
// 도리이 사이에 매단 등. 쇠틀과 종이
void hangingLantern(Builder& b, Vec3 c, float power) {
    b.glowBox(c, {.10f, .13f, .10f}, FLAME, power);
    for (float x : {-.112f, .112f}) for (float z : {-.112f, .112f}) b.trim(c + Vec3{x - .010f, -.15f, z - .010f}, c + Vec3{x + .010f, .15f, z + .010f}, MAT_PAINT, BLACK);
    b.lathe(c + Vec3{0, .14f, 0}, {{.24f, 0}, {.20f, .035f}, {.09f, .10f}, {.03f, .16f}, {0, .17f}}, 6, MAT_PAINT, BLACK, 0.5f, false);
    b.trim(c + Vec3{-.125f, -.17f, -.125f}, c + Vec3{.125f, -.145f, .125f}, MAT_PAINT, BLACK);
    b.tube(c + Vec3{0, .30f, 0}, {c.x, 2.62f, c.z}, .006f, MAT_PAINT, BLACK);
}
// 붉은 나무 등: 네모 기둥 위의 작은 집
void redLantern(Builder& b, float x, float z) {
    const Vec3 p{x, 0, z}, red = RED * 1.1f;
    b.box(p + Vec3{-.16f, 0, -.16f}, p + Vec3{.16f, .14f, .16f}, MAT_STONE, STONE * .8f, 0.95f);
    b.box(p + Vec3{-.055f, .14f, -.055f}, p + Vec3{.055f, 1.22f, .055f}, MAT_PAINT, red, 0.6f);
    b.trim(p + Vec3{-.17f, 1.22f, -.17f}, p + Vec3{.17f, 1.27f, .17f}, MAT_PAINT, red, 0.6f);
    b.glowBox(p + UP * 1.45f, {.115f, .17f, .115f}, {1.0f, 0.42f, 0.12f}, 15.0f);
    for (float dx : {-.135f, .135f}) for (float dz : {-.135f, .135f}) b.trim(p + Vec3{dx - .018f, 1.27f, dz - .018f}, p + Vec3{dx + .018f, 1.64f, dz + .018f}, MAT_PAINT, red, 0.6f);
    for (float y : {1.45f}) for (float k : {-.125f, .125f}) {
        b.trim(p + Vec3{-.13f, y - .008f, k - .008f}, p + Vec3{.13f, y + .008f, k + .008f}, MAT_PAINT, red, 0.6f);
        b.trim(p + Vec3{k - .008f, y - .008f, -.13f}, p + Vec3{k + .008f, y + .008f, .13f}, MAT_PAINT, red, 0.6f);
    }
    for (float k : {-1.0f, 1.0f}) b.tilted(p + Vec3{0, 1.72f, k * .115f}, {.25f, .014f, .15f}, 0, k * .50f, MAT_PAINT, BLACK, 0.6f);
    b.block(p + Vec3{-.16f, 0, -.16f}, p + Vec3{.16f, 1.8f, .16f});
}
// 첫 도리이에 두른 금줄과 흰 종이
void sacredRope(Builder& b, float z) {
    auto at = [&](float t) { return Vec3{t * 1.55f, 2.46f - .22f * (1 - t * t), z + .16f}; };
    for (int i = 0; i < 12; i++) {
        const float t0 = i / 6.0f - 1, t1 = (i + 1) / 6.0f - 1, m = (t0 + t1) / 2;
        b.tube(at(t0), at(t1), .045f + .045f * (1 - m * m), MAT_FABRIC, {0.40f, 0.31f, 0.17f});
    }
    for (float t : {-.62f, -.21f, .21f, .62f}) {
        Vec3 p = at(t) + Vec3{-.05f, -.08f, .03f};
        for (int i = 0; i < 4; i++) b.quad(p + Vec3{(i % 2) * .055f, -.12f * (i + 1), .012f * i}, {.10f, 0, 0}, {0, .125f, 0}, MAT_FABRIC, {0.72f, 0.71f, 0.67f}, 0.9f);
    }
}
// 곧게 뻗은 삼나무. 아래쪽은 줄기만 있고 가지는 높은 곳에 층층이 처져 있습니다.
void cedar(Builder& b, float x, float z, float h, int seed) {
    Random r(seed);
    const Vec3 bark{0.15f, 0.095f, 0.065f}, tip{x + r(-.35f, .35f), h, z + r(-.35f, .35f)};
    const float rad = h * .031f;
    const bool near = std::fabs(x) < 6;   // 길에서 먼 나무는 안개에 묻히므로 단순하게 만듭니다.
    auto trunk = [&](float t) { return Vec3{x + (tip.x - x) * t, h * t, z + (tip.z - z) * t}; };
    b.surface([&](float u, float v) {  // 밑동이 퍼지고 세로로 골이 진 줄기
        const float a = 6.2831853f * u, t = v * v * .97f, flare = .75f * std::exp(-h * t * 2.6f);
        const float w = rad * (1.02f - t + flare * (.75f + .45f * std::sin(a * 5 + seed)) + .05f * std::sin(a * 9 + seed * 2.0f) * (1 - t));
        return trunk(t) + Vec3{std::cos(a) * w, -.02f, std::sin(a) * w};
    }, near ? 16 : 10, near ? 7 : 5, MAT_BARK, bark, 0.95f);
    for (int i = 0; i < 5; i++) {
        const float a = 1.2566f * i + seed;
        b.tube({x, rad * 1.8f, z}, {x + std::cos(a) * rad * 2.1f, -.04f, z + std::sin(a) * rad * 2.1f}, rad * .42f, MAT_BARK, bark);
    }
    const int tiers = near ? 11 : 8;
    for (int k = 0; k < tiers; k++) {
        const float t = (k + .3f) / tiers, y = h * (.34f + .66f * t), reach = h * .20f * std::pow(1 - t, .8f) + .30f, spin = r(0, 6.28f);
        const int n = near ? (t < .4f ? 7 : t < .75f ? 5 : 4) : (t < .5f ? 5 : 4);
        for (int i = 0; i < n; i++) {  // 처진 가지. 풀 그림의 가는 잎을 바늘잎으로 씁니다.
            const float a = spin + 6.2831853f * i / n + r(-.3f, .3f), len = reach * r(.8f, 1.1f);
            const Vec3 out{std::cos(a), -r(.30f, .60f), std::sin(a)}, side{-std::sin(a), r(-.35f, .35f), std::cos(a)};
            b.card(trunk(y / h) + out * (len * .52f), side * (len * (near ? .64f : .80f)), out * (len * .55f), unit(UP + out * .6f), 2, Vec3{0.24f, 0.31f, 0.20f} * (r(.65f, 1.0f) * (.6f + .4f * t)));
        }
    }
}

// 참배길 입구를 지키는 돌사자. side는 바라보는 쪽(길 쪽으로 고개를 돌립니다)
void guardian(Builder& b, float x, float z, float side, int seed) {
    const Vec3 c = STONE * .85f;
    b.box({x - .46f, 0, z - .62f}, {x + .46f, .16f, z + .62f}, MAT_STONE, c * .9f, 0.95f);
    b.box({x - .36f, .16f, z - .52f}, {x + .36f, .82f, z + .52f}, MAT_STONE, c, 0.95f);
    b.box({x - .43f, .82f, z - .59f}, {x + .43f, .94f, z + .59f}, MAT_STONE, c, 0.95f);
    auto at = [&](float px, float py, float pz) { return Vec3{x + px, .94f + py, z + pz}; };
    auto part = [&](Vec3 p, Vec3 r, float bumps, int detail) { b.blob(p, r, bumps, seed++, detail, MAT_ROCK, c, 0.95f); };
    part(at(0, .24f, -.20f), {.21f, .25f, .27f}, .05f, 10);   // 엉덩이
    part(at(0, .42f, .06f), {.19f, .30f, .20f}, .05f, 10);    // 가슴
    const Vec3 head = at(side * .05f, .80f, .16f);
    part(head, {.18f, .17f, .18f}, .05f, 11);
    part(head + Vec3{side * .05f, -.045f, .16f}, {.115f, .085f, .10f}, .04f, 9);   // 주둥이
    part(head + Vec3{side * .06f, .005f, .25f}, {.045f, .03f, .025f}, 0, 6);       // 코
    for (float k : {-1.0f, 1.0f}) {
        part(head + Vec3{side * .04f + k * .085f, .065f, .135f}, {.045f, .03f, .04f}, 0, 6);   // 눈두덩
        part(head + Vec3{k * .15f, .11f, -.01f}, {.04f, .07f, .05f}, .05f, 6);                  // 귀
        b.tube(at(k * .115f, .42f, .20f), at(k * .12f, .06f, .29f), .062f, MAT_ROCK, c);
        part(at(k * .12f, .045f, .34f), {.075f, .05f, .10f}, .04f, 7);
        part(at(k * .19f, .13f, -.10f), {.09f, .15f, .19f}, .05f, 8);
        part(at(k * .20f, .045f, .08f), {.065f, .05f, .10f}, .04f, 7);
    }
    for (int i = 0; i < 16; i++) {  // 소용돌이치는 갈기
        const float a = i * 2.4f, y = 1 - (i + .5f) / 16 * 1.5f, w = std::sqrt(std::max(0.0f, 1 - y * y));
        const Vec3 d{std::cos(a) * w, y, -std::fabs(std::sin(a) * w)};
        part(head + Vec3{d.x * .17f, d.y * .17f - .03f, d.z * .16f - .03f}, {.062f, .062f, .062f}, .08f, 6);
    }
    for (int i = 0; i < 5; i++) part(at((i % 2 ? .05f : -.05f), .30f + i * .10f, -.45f + .015f * i), {.09f - i * .008f, .10f, .075f}, .10f, 7);   // 꼬리
    b.block({x - .46f, 0, z - .62f}, {x + .46f, 1.95f, z + .62f});
}

// 육각 석등. 받침, 기둥, 불집, 지붕을 돌려 깎은 모양으로 만듭니다.
void stoneLantern(Builder& b, float x, float z, float s = 1) {
    const Vec3 p{x, 0, z};
    auto part = [&](std::initializer_list<Vec3> profile, int sides) {
        std::vector<Vec3> q(profile);
        for (size_t i = 1; i < q.size(); i++) b.lathe(p, {q[i - 1] * s, q[i] * s}, sides, MAT_STONE, STONE, 0.95f, sides > 8);
    };
    part({{.36f, 0}, {.36f, .10f}, {.27f, .15f}, {.26f, .22f}, {.15f, .27f}}, 6);
    part({{.105f, .25f}, {.095f, .55f}, {.125f, .59f}, {.125f, .64f}, {.095f, .68f}, {.10f, .98f}}, 14);
    part({{.12f, .96f}, {.27f, 1.06f}, {.28f, 1.13f}, {.24f, 1.15f}, {.0f, 1.15f}}, 6);
    b.glowBox(p + UP * (1.30f * s), Vec3{.095f, .115f, .095f} * s, FLAME, 17.0f / s);
    for (int i = 0; i < 6; i++) {
        float a = i * 1.0472f;
        b.tube(p + Vec3{std::cos(a) * .185f, 1.14f, std::sin(a) * .185f} * s, p + Vec3{std::cos(a) * .185f, 1.47f, std::sin(a) * .185f} * s, .030f * s, MAT_STONE, STONE);
    }
    part({{0, 1.45f}, {.24f, 1.45f}, {.42f, 1.50f}, {.43f, 1.55f}, {.30f, 1.62f}, {.16f, 1.74f}, {.08f, 1.80f}}, 6);
    part({{.06f, 1.78f}, {.10f, 1.84f}, {.085f, 1.90f}, {.03f, 1.96f}, {0, 2.0f}}, 12);
    b.block(p + Vec3{-.24f, 0, -.24f} * s, p + Vec3{.24f, 1.8f, .24f} * s);
}

// 가장자리가 불규칙한 디딤돌
void slab(Builder& b, float x, float z, float rx, float rz, int seed) {
    Random r(seed);
    const int n = 8;
    Vec3 rim[n], low[n], c{x, r(.032f, .055f), z};
    for (int i = 0; i < n; i++) {
        float a = 6.2831853f * (i + r(-.22f, .22f)) / n, k = r(.84f, 1.06f), sq = 1 / std::max(std::fabs(std::cos(a)), std::fabs(std::sin(a)));
        k *= .80f + .20f * sq;
        rim[i] = {x + std::cos(a) * rx * k, c.y - r(0, .008f), z + std::sin(a) * rz * k};
        low[i] = {x + (rim[i].x - x) * 1.05f, -.01f, z + (rim[i].z - z) * 1.05f};
    }
    Vec3 color = STONE * r(.75f, 1.15f);
    for (int i = 0; i < n; i++) {
        int j = (i + 1) % n;
        Vec3 out = unit({(rim[i].x + rim[j].x) / 2 - x, 0, (rim[i].z + rim[j].z) / 2 - z}), ni = unit(UP * 1.5f + unit(rim[i] - c) * .6f), nj = unit(UP * 1.5f + unit(rim[j] - c) * .6f);
        b.triangle(c, rim[i], rim[j], UP, ni, nj, MAT_STONE, color, 0.95f);
        b.triangle(rim[i], low[i], low[j], ni, out, out, MAT_STONE, color * .8f, 0.95f);
        b.triangle(rim[i], low[j], rim[j], ni, out, nj, MAT_STONE, color * .8f, 0.95f);
    }
}

void grass(Builder& b, float x, float z, float size, int picture, Random& r) {
    Vec3 color = Vec3{0.40f, 0.47f, 0.24f} * r(.55f, 1.1f);
    float a = r(0, 3.14f);
    for (int k = 0; k < 2; k++, a += 1.4f) {
        Vec3 u{std::cos(a), 0, std::sin(a)}, lean{r(-.2f, .2f), 1, r(-.2f, .2f)};
        b.card({x, size * .92f, z}, u * (size * 1.1f), lean * size, unit(UP + u * r(-.3f, .3f)), picture, color);
    }
}

// 연못까지의 거리 비율. 1이면 물가
float shore(float x, float z) { return std::hypot((x - 2) / 10, (z + 12) / 6.5f); }

// 기와지붕 한 층. 가운데가 우묵하고 네 귀퉁이가 들려 있습니다.
void tiledRoof(Builder& b, Vec3 c, float eave, float inner, float rise) {
    auto lift = [&](float s, float t) { return .42f * std::pow(std::fabs(s), 3.5f) * (1 - t) * (1 - t); };
    auto top = [&](float s, float t) { return rise * (.55f * t + .45f * t * t) + lift(s, t); };
    for (int side = 0; side < 4; side++) {
        auto turn = [&](float x, float y, float z) {
            return side == 0 ? c + Vec3{x, y, z} : side == 1 ? c + Vec3{z, y, -x} : side == 2 ? c + Vec3{-x, y, -z} : c + Vec3{-z, y, x};
        };
        b.surface([&](float u, float t) { float s = u * 2 - 1, w = eave + (inner - eave) * t; return turn(s * w, top(s, t), w); }, 16, 7, MAT_ROOF, TILE, 0.7f);
        b.surface([&](float u, float t) { float s = u * 2 - 1, w = eave - .03f + (inner - eave) * t; return turn(s * w, lift(s, t) - .10f + .10f * t, w); }, 16, 2, MAT_WOOD, WOOD * .7f, 0.8f);
        b.surface([&](float u, float v) { float s = u * 2 - 1; return turn(s * eave, lift(s, 0) - .10f + .115f * v, eave - .03f * (1 - v)); }, 16, 1, MAT_PAINT, RED * .8f, 0.6f);
        for (int i = 0; i <= 18; i++) {  // 서까래
            float s = (i / 18.0f * 2 - 1) * .97f;
            float in = std::max(inner, std::fabs(s) * eave - .15f);
            float t = (eave - in) / (eave - inner);
            b.tube(turn(s * eave, lift(s, 0) - .14f, eave - .08f), turn(s * eave, lift(s, t) - .13f + .1f * t, in), .036f, MAT_PAINT, RED * .7f);
        }
        for (int i = 0; i < 6; i++) {  // 귀마루
            float t0 = i / 6.0f, t1 = (i + 1) / 6.0f, w0 = eave + (inner - eave) * t0, w1 = eave + (inner - eave) * t1;
            b.tube(turn(w0, top(1, t0) + .05f, w0), turn(w1, top(1, t1) + .05f, w1), .085f, MAT_ROOF, TILE);
        }
        b.lathe(turn(eave * .97f, lift(1, 0) - .42f, eave * .97f), {{.075f, 0}, {.06f, .05f}, {.045f, .14f}, {.01f, .18f}, {.006f, .28f}}, 10, MAT_METAL, {0.42f, 0.34f, 0.18f}, 0.7f);  // 풍경
    }
}

void pagoda(Builder& b, float z) {
    // 돌 기단: 판돌을 두르고 앞에 계단
    b.box({-5, 0, z - 5}, {5, 0.30f, z + 5}, MAT_STONE, STONE * .85f, 0.95f);
    b.box({-4.4f, 0.30f, z - 4.4f}, {4.4f, 0.60f, z + 4.4f}, MAT_STONE, STONE, 0.95f);
    for (int i = 0; i < 9; i++) for (float k : {-1.0f, 1.0f}) b.trim({-4.42f + i * .98f, .30f, z + k * 4.41f - .012f}, {-4.40f + i * .98f, .60f, z + k * 4.41f + .012f}, MAT_PAINT, BLACK, 0.9f);
    b.box({-1.4f, 0, z + 5}, {1.4f, .15f, z + 5.35f}, MAT_STONE, STONE, 0.95f);
    float y = 0.6f, half = 3.0f;
    for (int floor = 0; floor < 3; floor++) {
        const float h = floor ? 2.0f : 2.8f, wide = half * .70f, cy = y + h * .47f, tall = h * .34f;
        b.box({-half + .12f, y, z - half + .12f}, {half - .12f, y + h, z + half - .12f}, MAT_CONCRETE, {0.62f, 0.56f, 0.45f}, 0.9f);
        b.block({-half, y, z - half}, {half, y + h, z + half});
        for (int face = 0; face < 4; face++) {
            Wall w{b, face == 0 ? Vec3{half - .12f, y, z} : face == 1 ? Vec3{-half + .12f, y, z} : face == 2 ? Vec3{0, y, z + half - .12f} : Vec3{0, y, z - half + .12f}, face};
            for (float k : {-1.0f, -.36f, .36f, 1.0f}) {
                float x = k * (half - .12f);
                w.tube({x, 0, 0}, {x, h, 0}, .13f, MAT_PAINT, RED);
                w.box({x - .22f, h - .30f, -.1f}, {x + .22f, h - .20f, .24f}, MAT_PAINT, RED * .8f, 0.6f);  // 공포
                w.box({x - .34f, h - .18f, -.1f}, {x + .34f, h - .08f, .40f}, MAT_PAINT, RED * .8f, 0.6f);
            }
            for (float yy : {.06f, .18f * h, .80f * h}) w.box({-half + .1f, yy, -.02f}, {half - .1f, yy + .14f, .09f}, MAT_PAINT, RED * .9f, 0.6f);
            Vec3 paper{0.62f, 0.34f, 0.14f};
            if (floor < 2 || face > 1) w.light({0, cy - y, .025f}, {wide, tall, .025f}, MAT_SHOJI, paper, Vec3{1.0f, 0.55f, 0.22f} * (floor ? .45f : .65f));
            for (float k : {-1.0f, 1.0f}) w.box({k * wide - .05f, cy - y - tall - .05f, 0}, {k * wide + .05f, cy - y + tall + .05f, .08f}, MAT_WOOD, WOOD, 0.7f);
            if (floor) {  // 둘러 난 마루와 난간
                float r = half + .55f;
                w.box({-r, -.02f, 0}, {r, .06f, .67f}, MAT_WOOD, WOOD, 0.7f);
                for (float yy : {.28f, .58f}) w.tube({-r - .1f, yy, .60f}, {r + .1f, yy, .60f}, .030f, MAT_PAINT, RED);
                for (int i = 0; i <= 8; i++) w.tube({r * (i / 4.0f - 1), .05f, .60f}, {r * (i / 4.0f - 1), .62f, .60f}, .028f, MAT_PAINT, RED);
            }
        }
        for (float s : {-1.0f, 1.0f}) for (float t : {-1.0f, 1.0f}) {  // 처마를 받치는 바깥 기둥
            if (floor) continue;
            b.tube({s * (half + .85f), y, z + t * (half + .85f)}, {s * (half + .85f), y + h, z + t * (half + .85f)}, 0.13f, MAT_PAINT, RED);
            b.lathe({s * (half + .85f), y, z + t * (half + .85f)}, {{.24f, 0}, {.22f, .08f}, {.14f, .12f}}, 16, MAT_STONE, STONE, 0.9f);
        }
        y += h;
        const float inner = floor == 2 ? .12f : half - .55f, rise = floor == 2 ? 1.75f : .95f;
        tiledRoof(b, {0, y + .05f, z}, half + 1.65f, inner, rise);
        b.block({-half - 1.2f, y + .1f, z - half - 1.2f}, {half + 1.2f, y + .4f, z + half + 1.2f});
        b.block({-half * .8f, y + .4f, z - half * .8f}, {half * .8f, y + .75f, z + half * .8f});
        y += floor == 2 ? rise : .80f;
        half -= 0.65f;
    }
    // 꼭대기의 청동 장식
    const Vec3 bronze{0.50f, 0.38f, 0.18f};
    b.box({-.28f, y - .1f, z - .28f}, {.28f, y + .15f, z + .28f}, MAT_METAL, bronze, 0.7f);
    b.tube({0, y, z}, {0, y + 3.0f, z}, 0.035f, MAT_METAL, bronze);
    for (int i = 0; i < 7; i++) b.lathe({0, y + .45f + i * .27f, z}, {{.03f, .02f}, {.24f - i * .02f, 0}, {.26f - i * .02f, .03f}, {.24f - i * .02f, .06f}, {.03f, .05f}}, 18, MAT_METAL, bronze, 0.6f);
    b.lathe({0, y + 2.5f, z}, {{.02f, 0}, {.10f, .08f}, {.12f, .18f}, {.06f, .32f}, {0, .50f}}, 14, MAT_METAL, bronze, 0.5f);
}

void bridge(Builder& b) {
    auto arch = [](float t) { return 1.25f * (1 - t * t) + 0.12f; };
    auto along = [](float t) { return -12 + t * 7.2f; };
    for (int i = 0; i < 21; i++) {  // 발이 닿는 면
        float t = (i + .5f) / 21 * 2 - 1;
        b.block({-1.2f, arch(t) - .28f, along(t) - .345f}, {1.2f, arch(t), along(t) + .345f});
    }
    const int planks = 58;
    Random r(3);
    for (int i = 0; i < planks; i++) {
        float t = (i + .5f) / planks * 2 - 1, slope = std::atan2(-2.5f * t, 7.2f);
        b.tilted({r(-.015f, .015f), arch(t) - .035f, along(t)}, {1.24f, .035f, .117f / std::cos(slope)}, 0, -slope, MAT_WOOD, WOOD * r(1.1f, 1.7f), 0.8f);
    }
    for (float x : {-1.05f, 1.05f}) {
        for (float k : {-.07f, .07f})
            b.surface([&](float u, float v) { float t = u * 2 - 1; return Vec3{x + k, arch(t) - .07f - v * .30f, along(t)}; }, 22, 1, MAT_PAINT, RED * .8f, 0.6f);
        b.surface([&](float u, float v) { float t = u * 2 - 1; return Vec3{x - .07f + .14f * v, arch(t) - .37f, along(t)}; }, 22, 1, MAT_PAINT, RED * .8f, 0.6f);
        for (float t : {-.45f, .45f}) b.tube({x, 0, along(t)}, {x, arch(t) - .2f, along(t)}, .12f, MAT_WOOD, WOOD);
    }
    const int posts = 10;
    for (float x : {-1.14f, 1.14f})
        for (int i = 0; i <= posts; i++) {
            float t = (float)i / posts * 2 - 1, next = (float)(i + 1) / posts * 2 - 1, y = arch(t), z = along(t);
            bool big = i % 5 == 0;
            float w = big ? .085f : .05f, top = big ? 1.02f : .86f;
            b.box({x - w, y - .25f, z - w}, {x + w, y + top, z + w}, MAT_PAINT, RED, 0.5f);
            if (big) b.lathe({x, y + top, z}, {{.095f, 0}, {.095f, .06f}, {.05f, .08f}, {.085f, .14f}, {.08f, .21f}, {.03f, .28f}, {0, .32f}}, 14, MAT_METAL, {0.16f, 0.15f, 0.12f}, 0.6f);
            if (i == posts) break;
            for (int k = 0; k < 3; k++) {  // 휘어진 난간
                float a = t + (next - t) * k / 3, c = t + (next - t) * (k + 1) / 3;
                for (float h : {.22f, .48f, .88f}) b.tube({x, arch(a) + h, along(a)}, {x, arch(c) + h, along(c)}, h > .8f ? .055f : .035f, MAT_PAINT, RED);
            }
        }
}

// 기와를 얹은 담장. 두 점 a, c 사이를 잇습니다.
void gardenWall(Builder& b, float x0, float z0, float x1, float z1) {
    const bool alongX = x1 - x0 > z1 - z0;
    const float d = .22f;
    Vec3 lo{x0 - (alongX ? 0 : d), 0, z0 - (alongX ? d : 0)}, hi{x1 + (alongX ? 0 : d), 2.15f, z1 + (alongX ? d : 0)};
    b.box(lo, hi, MAT_CONCRETE, {0.60f, 0.56f, 0.47f}, 0.9f);
    Vec3 e = alongX ? Vec3{0, 0, .05f} : Vec3{.05f, 0, 0};
    b.box({lo.x - e.x, 0, lo.z - e.z}, {hi.x + e.x, .42f, hi.z + e.z}, MAT_STONE, STONE * .8f, 0.95f);
    b.box({lo.x - e.x, 2.0f, lo.z - e.z}, {hi.x + e.x, 2.14f, hi.z + e.z}, MAT_WOOD, WOOD, 0.8f);
    float len = alongX ? x1 - x0 : z1 - z0;
    for (float t = 0; t <= len; t += 3.4f) {
        Vec3 p = alongX ? Vec3{x0 + t, 0, z0} : Vec3{x0, 0, z0 + t}, w = alongX ? Vec3{.07f, 0, d + .03f} : Vec3{d + .03f, 0, .07f};
        b.box({p.x - w.x, .42f, p.z - w.z}, {p.x + w.x, 2.0f, p.z + w.z}, MAT_WOOD, WOOD, 0.8f);
    }
    Vec3 dir = alongX ? Vec3{len, 0, 0} : Vec3{0, 0, len}, out = alongX ? Vec3{0, 0, .58f} : Vec3{.58f, 0, 0}, ridge{x0, 2.52f, z0};
    for (float k : {-1.0f, 1.0f}) {
        b.quad(ridge, dir, out * k + Vec3{0, -.36f, 0}, MAT_ROOF, TILE, 0.7f);
        b.quad(ridge + out * k + Vec3{0, -.36f, 0}, dir, Vec3{0, -.07f, 0}, MAT_ROOF, TILE * .8f, 0.7f);
        b.quad(ridge + out * k + Vec3{0, -.43f, 0}, dir, out * (-k * .7f) + Vec3{0, .06f, 0}, MAT_WOOD, WOOD * .7f, 0.8f);
    }
    b.tube(ridge + Vec3{0, .03f, 0}, ridge + dir + Vec3{0, .03f, 0}, .09f, MAT_ROOF, TILE);
}

void hills(Builder& b) {
    auto ridge = [](float a, float k) {
        return .66f + .22f * std::sin(a * 3 + k) + .15f * std::sin(a * 7 + k * 2.3f) + .08f * std::sin(a * 17 + k * 4.1f) + .045f * std::sin(a * 41 + k) + .03f * std::sin(a * 83 + k * 3);
    };
    for (int layer = 0; layer < 2; layer++) {
        float near = layer ? 120.0f : 62.0f, deep = layer ? 60.0f : 45.0f, high = layer ? 46.0f : 20.0f, k = layer * 5.0f + 1;
        b.surface([&](float u, float v) {
            float a = u * 6.2831853f, r = near + deep * v, bumps = std::sin(a * 57 + v * 9) * std::sin(a * 31 - v * 13);
            return Vec3{std::sin(a) * r, high * ridge(a, k) * std::sin(v * 1.5708f) + bumps * high * .035f * v - .5f, -12 - std::cos(a) * r};
        }, 180, 5, MAT_HILL, layer ? Vec3{0.05f, 0.065f, 0.075f} : Vec3{0.045f, 0.065f, 0.045f}, 1.0f);
    }
}

void plants(Builder& b) {
    Random r(17);
    int seed = 200;
    // 디딤돌 길: 도리이 길과 다리 건너 탑까지
    auto path = [&](float z0, float z1) {
        for (float z = z0; z > z1; z -= .78f) {
            float shift = r(-.12f, .12f);
            slab(b, -.42f + shift, z + r(-.05f, .05f), r(.36f, .44f), r(.31f, .37f), seed++);
            slab(b, .44f + shift, z - .36f + r(-.05f, .05f), r(.36f, .44f), r(.31f, .37f), seed++);
        }
    };
    path(-1.6f, -4.4f);
    for (auto s : {std::pair<float, float>{-1.2f, 21.0f}, {-28.7f, -19.6f}}) {
        b.box({-1.22f, 0, s.first}, {1.22f, .055f, s.second}, MAT_PAVER, STONE * .95f, 0.95f);
        for (float x : {-1.32f, 1.32f}) for (float z = s.first; z < s.second - .2f; z += .92f) {  // 양옆의 경계석
            const float w = r(.085f, .115f);
            b.box({x - w, 0, z}, {x + w, r(.07f, .12f), z + r(.84f, .90f)}, MAT_STONE, STONE * r(.6f, .95f), 0.95f);
        }
    }
    for (int i = 0; i < 9; i++) slab(b, 1.6f + i * .42f, .9f + .35f * std::sin(i * .9f), .27f, .24f, seed++);  // 유리 공으로 가는 샛길
    // 길가의 풀. 길 가까이에 많이 둡니다.
    for (int i = 0; i < 650; i++) {
        float k = r(), x = (k * k * 9 + 1.5f) * (r() > .5f ? 1 : -1), z = r(-29, 20);
        if (shore(x, z) < 1.12f) continue;
        grass(b, x, z, r(.10f, .20f), 2, r);
    }
    // 물가: 돌을 두르고 사이사이에 긴 풀
    for (int i = 0; i < 64; i++) {
        float a = 6.2831853f * (i + r(-.3f, .3f)) / 64, k = r(1.02f, 1.10f), x = 2 + std::cos(a) * 10 * k, z = -12 + std::sin(a) * 6.5f * k;
        if (std::fabs(x) < 1.7f) continue;
        float s = r(.18f, .48f);
        rock(b, {x, -.03f, z}, {s, s * r(.45f, .75f), s * r(.7f, 1.0f)}, seed++, Vec3{0.30f, 0.30f, 0.29f} * r(.7f, 1.2f));
        if (r() > .35f) for (int n = 0; n < 3; n++) grass(b, x + r(-.6f, .6f), z + r(-.6f, .6f), r(.24f, .42f), 3, r);
    }
    const float rocks[][4] = {{8.9f, -4.6f, .9f, .8f}, {12.6f, -8.0f, .7f, 1.1f}, {13.2f, -14.6f, 1.0f, .8f}, {8.4f, -19.2f, .8f, .9f}, {-6.6f, -5.4f, .8f, .6f},
                              {-9.6f, -14.2f, 1.0f, .9f}, {-5.6f, -19.0f, .7f, .6f}, {-4.4f, 14.6f, .6f, .5f}, {5.2f, 11.6f, .7f, .6f}};
    for (const float* k : rocks) {
        rock(b, {k[0], -.05f, k[1]}, {k[2], k[3], k[2] * .8f}, seed++);
        for (int n = 0; n < 5; n++) { float a = n * 1.26f; grass(b, k[0] + std::cos(a) * k[2] * 1.05f, k[1] + std::sin(a) * k[2] * .9f, r(.16f, .30f), n % 2 ? 2 : 3, r); }
    }
    for (int i = 0; i < 26; i++) {  // 다듬은 떨기나무
        const float side = i % 2 ? 1.0f : -1.0f, x = side * r(3.4f, 11), z = r(-30, 19);
        if (shore(x, z) < 1.3f) continue;
        float s = r(.35f, .62f);
        for (int n = 0; n < 26; n++) {
            Vec3 d = unit({r(-1, 1), r(0, 1), r(-1, 1)}), t = unit(cross(d, Vec3{.2f, .1f, 1})), c{x, .05f, z};
            b.card(c + tint(d, {s, s * .8f, s}), unit(t + d * .4f) * (s * .42f), unit(cross(d, t) + d * .3f) * (s * .42f), unit(d + UP * .3f), 1, Vec3{0.22f, 0.32f, 0.17f} * (.35f + .65f * d.y));
        }
        b.ball({x, .05f, z}, s * .78f, MAT_HILL, {0.010f, 0.016f, 0.008f});
    }
    const float trees[][3] = {{8.6f, -1.6f, 1.25f}, {-11.6f, -7.5f, 1.3f}, {14.6f, -12.0f, 1.3f}, {-8.6f, -22.6f, 1.1f}};
    int i = 0;
    for (const float* t : trees) tree(b, {t[0], 0, t[1]}, t[2], 0, Vec3{0.78f, 0.56f, 0.62f} * (.90f + .05f * (i % 3)), 7 + i), i++;
    // 삼나무 숲: 참배길 양옆에 줄지어 서고, 바깥으로 갈수록 듬성듬성합니다.
    std::vector<Vec3> at;
    for (float z = 19.5f; z > -2; z -= 3.4f) for (float k : {-1.0f, 1.0f}) at.push_back({k * r(3.7f, 4.7f), r(9.5f, 12.5f), z + r(-.7f, .7f)});
    for (int n = 0; n < 900 && at.size() < 46; n++) {
        const Vec3 p{r(-22.3f, 22.3f), r(9, 14), r(-44.5f, 20.5f)};
        bool clear = std::fabs(p.x) > 5 && shore(p.x, p.z) > 1.35f && !(std::fabs(p.x) < 8.5f && p.z < -26) && std::hypot(p.x - 5.4f, p.z - 1.1f) > 2;
        for (const float* t : trees) clear = clear && std::hypot(p.x - t[0], p.z - t[1]) > 3.4f;
        for (const Vec3& q : at) clear = clear && std::hypot(p.x - q.x, p.z - q.z) > 3.6f;
        if (clear) at.push_back(p);
    }
    for (const Vec3& p : at) cedar(b, p.x, p.z, p.y, 60 + i++);
}

}  // namespace

Scene buildGarden() {
    Builder b;
    b.s.lights.push_back({unit({0.42f, 0.55f, -0.72f}), {0.03f, 0, 0}, 4, Vec3{0.60f, 0.76f, 1.0f} * 210.0f});  // 달

    for (float z : {14.6f, -21.5f, -24.6f}) torii(b, z);
    sacredRope(b, 14.6f);
    for (float k : {-1.0f, 1.0f}) guardian(b, k * 2.75f, 15.3f, -k, k < 0 ? 500 : 560);
    for (int i = 0; i < 13; i++) pathTorii(b, 12.4f - i * .96f, 300 + i);
    for (float z : {11.92f, 8.08f, 4.24f}) hangingLantern(b, {-.98f, 2.16f, z}, 20.0f);
    for (float x : {-2.7f, 2.7f}) {
        for (float z : {17.0f, -0.6f, -26.5f}) stoneLantern(b, x, z);
        for (float z : {-2.9f, -20.0f, -23.0f}) redLantern(b, x * .82f, z);
    }
    for (float z : {10.0f, 6.2f, 2.3f}) redLantern(b, z == 6.2f ? 2.55f : -2.55f, z);
    stoneLantern(b, 10.8f, -5.0f, 1.25f);
    bridge(b);
    plants(b);
    pagoda(b, -34);

    // 연못에 띄운 등: 나무 받침, 종이, 가는 살
    const float floats[][2] = {{4.2f, -9.2f}, {6.8f, -12.6f}, {4.6f, -15.2f}, {9.2f, -10.6f}, {-3.8f, -11.4f}, {-3.2f, -14.4f}};
    for (const float* f : floats) {
        b.trim({f[0] - .22f, 0, f[1] - .22f}, {f[0] + .22f, 0.04f, f[1] + .22f}, MAT_WOOD, WOOD, 0.8f);
        b.glowBox({f[0], 0.21f, f[1]}, {0.13f, 0.16f, 0.13f}, {1.0f, 0.44f, 0.18f}, 3.4f);
        for (float dx : {-.14f, .14f}) for (float dz : {-.14f, .14f}) b.trim({f[0] + dx - .012f, .04f, f[1] + dz - .012f}, {f[0] + dx + .012f, .39f, f[1] + dz + .012f}, MAT_WOOD, WOOD, 0.8f);
        for (float y : {.20f, .375f}) for (float k : {-.14f, .14f}) {
            b.trim({f[0] - .14f, y, f[1] + k - .008f}, {f[0] + .14f, y + .014f, f[1] + k + .008f}, MAT_WOOD, WOOD, 0.8f);
            b.trim({f[0] + k - .008f, y, f[1] - .14f}, {f[0] + k + .008f, y + .014f, f[1] + .14f}, MAT_WOOD, WOOD, 0.8f);
        }
    }
    b.box({-3.3f, .30f, 2.0f}, {-2.7f, 0.44f, 3.8f}, MAT_STONE, STONE, 0.9f);  // 돌 의자
    for (float z : {2.25f, 3.3f}) b.box({-3.2f, 0, z}, {-2.8f, .30f, z + .25f}, MAT_STONE, STONE * .8f, 0.95f);
    b.lathe({5.4f, 0, 1.1f}, {{.50f, 0}, {.46f, .10f}, {.30f, .16f}, {.27f, .40f}, {.40f, .46f}, {.40f, .53f}, {0, .53f}}, 22, MAT_STONE, STONE, 0.9f);
    b.block({5.05f, 0, .75f}, {5.75f, .53f, 1.45f});
    b.ball({5.4f, 1.0f, 1.1f}, 0.5f, MAT_GLASS, {0.97f, 0.99f, 1.0f});

    for (float x : {-24.0f, 24.0f}) gardenWall(b, x, -46, x, 22);
    for (float z : {-46.0f, 22.0f}) gardenWall(b, -24, z, 24, z);
    hills(b);

    Environment& e = b.s.env;
    e.skyLow = {0.017f, 0.025f, 0.040f};
    e.skyHigh = {0.003f, 0.005f, 0.012f};
    e.stars = 1;
    e.fog = 0.026f;
    e.fogStart = 6;
    e.fogColor = {0.016f, 0.024f, 0.031f};
    e.ambient = {0.026f, 0.031f, 0.036f};
    e.photos = true;
    e.age = 0.8f;
    e.ao = 0.7f;
    e.grade = 0.35f;
    e.exposure = 2.5f;
    e.floor = MAT_GARDEN;
    e.spawn = {0.2f, 0.055f, 19.6f};
    e.lo = {-32, 0, -54};
    e.hi = {32, 36, 30};
    return b.finish();
}