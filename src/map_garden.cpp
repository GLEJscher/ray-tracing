#include "scene_builder.h"

// 달빛 정원 (실외). 돌길을 따라 도리이와 다리를 지나 3층 탑에 이릅니다.
// 풀, 돌길, 연못의 모양은 shaders/materials.glsl의 garden()에 있습니다. 연못은 중심 (2, -12), 반지름 (10, 6.5).
namespace {

const Vec3 RED{0.52f, 0.05f, 0.03f}, BLACK{0.03f, 0.03f, 0.035f}, WOOD{0.24f, 0.13f, 0.07f}, ROOF{0.05f, 0.07f, 0.09f};
const Vec3 FLAME{1.0f, 0.50f, 0.16f};

void torii(Builder& b, float z) {
    for (float x : {-1.7f, 1.7f}) {
        b.tube({x, 0, z}, {x * .94f, 3.5f, z}, 0.15f, MAT_PAINT, RED);
        b.box({x - .24f, 0, z - .24f}, {x + .24f, 0.28f, z + .24f}, MAT_STONE, {0.10f, 0.10f, 0.11f});
    }
    b.box({-1.95f, 2.75f, z - .08f}, {1.95f, 2.97f, z + .08f}, MAT_PAINT, RED, 0.4f);
    b.box({-2.35f, 3.45f, z - .15f}, {2.35f, 3.65f, z + .15f}, MAT_PAINT, RED, 0.4f);
    b.box({-2.55f, 3.65f, z - .21f}, {2.55f, 3.80f, z + .21f}, MAT_PAINT, BLACK, 0.4f);
}

void stoneLantern(Builder& b, float x, float z) {
    const Vec3 stone{0.26f, 0.27f, 0.27f};
    b.box({x - .28f, 0, z - .28f}, {x + .28f, 0.18f, z + .28f}, MAT_STONE, stone);
    b.tube({x, 0.1f, z}, {x, 0.95f, z}, 0.10f, MAT_STONE, stone);
    b.box({x - .24f, 0.95f, z - .24f}, {x + .24f, 1.05f, z + .24f}, MAT_STONE, stone);
    b.glowBox({x, 1.22f, z}, {0.15f, 0.16f, 0.15f}, FLAME, 6.0f);
    for (float dx : {-.17f, .17f})
        for (float dz : {-.17f, .17f}) b.box({x + dx - .03f, 1.05f, z + dz - .03f}, {x + dx + .03f, 1.40f, z + dz + .03f}, MAT_STONE, stone);
    b.box({x - .36f, 1.40f, z - .36f}, {x + .36f, 1.50f, z + .36f}, MAT_STONE, stone);
    b.box({x - .20f, 1.50f, z - .20f}, {x + .20f, 1.60f, z + .20f}, MAT_STONE, stone);
}

// 벚나무: 줄기에서 갈라진 가지 끝마다 꽃 뭉치
void cherry(Builder& b, float x, float z, float size, int seed) {
    const Vec3 bark{0.10f, 0.065f, 0.05f};
    Vec3 fork{x + .15f * size, 1.7f * size, z};
    b.tube({x, -0.1f, z}, fork, 0.17f * size, MAT_WOOD, bark);
    for (int i = 0; i < 6; i++) {
        float a = seed * 1.7f + i * 1.047f, reach = (i % 2 ? 1.15f : 1.75f) * size, up = (i % 2 ? 3.7f : 2.9f) * size;
        Vec3 tip{fork.x + std::cos(a) * reach, up, fork.z + std::sin(a) * reach};
        b.tube(fork, tip, 0.06f * size, MAT_WOOD, bark);
        for (int k = 0; k < 4; k++) {  // 가지 끝마다 크기가 다른 뭉치를 겹쳐 울퉁불퉁한 윤곽을 만듭니다.
            float t = a + k * 1.9f + seed, off = k ? 0.62f * size : 0, tone = 0.88f + 0.06f * ((i + k + seed) % 4);
            Vec3 c = tip + Vec3{std::cos(t) * off, (k % 2 ? 0.28f : -0.18f) * size, std::sin(t) * off};
            b.ball(c, (k ? 0.58f : 0.82f) * size, MAT_FOLIAGE, Vec3{0.88f, 0.50f, 0.60f} * tone);
        }
    }
    for (int k = 0; k < 4; k++)
        b.ball({fork.x + std::cos(k * 1.6f) * .6f * size, (3.9f + .25f * (k % 2)) * size, fork.z + std::sin(k * 1.6f) * .6f * size}, 0.85f * size, MAT_FOLIAGE, {0.90f, 0.56f, 0.65f});
}

void pagoda(Builder& b, float z) {
    b.box({-5, 0, z - 5}, {5, 0.30f, z + 5}, MAT_STONE, {0.28f, 0.28f, 0.29f});
    b.box({-4.4f, 0.30f, z - 4.4f}, {4.4f, 0.60f, z + 4.4f}, MAT_STONE, {0.30f, 0.30f, 0.31f});
    float y = 0.6f, half = 3.0f;
    for (int floor = 0; floor < 3; floor++) {
        float h = floor ? 2.0f : 2.8f;
        b.box({-half, y, z - half}, {half, y + h, z + half}, MAT_WOOD, WOOD, 0.5f);
        for (float s : {-1.0f, 1.0f}) {  // 창호지 창과 붉은 기둥
            float power = floor ? 0.9f : 1.2f, wide = half * 0.72f, cy = y + h * 0.5f, tall = h * 0.36f;
            b.panel({0, cy, z + s * (half + .02f)}, {wide, tall, 0.03f}, 2, MAT_SHOJI, {1.0f, 0.62f, 0.28f}, Vec3{1.0f, 0.60f, 0.26f} * power);
            if (floor == 0) b.panel({s * (half + .02f), cy, z}, {0.03f, tall, wide}, 0, MAT_SHOJI, {1.0f, 0.62f, 0.28f}, Vec3{1.0f, 0.60f, 0.26f} * power);
            for (float t : {-1.0f, 1.0f}) b.tube({s * (half + .5f), y, z + t * (half + .5f)}, {s * (half + .5f), y + h, z + t * (half + .5f)}, 0.12f, MAT_PAINT, RED);
        }
        y += h;
        for (int i = 0; i < 4; i++) {  // 위로 갈수록 좁아지는 지붕
            float w = half + 1.5f - i * 0.62f;
            b.box({-w, y + i * .15f, z - w}, {w, y + i * .15f + .16f, z + w}, MAT_PAINT, i ? ROOF : RED * 0.6f, 0.45f);
        }
        y += 0.61f;
        half -= 0.65f;
    }
    b.tube({0, y - .1f, z}, {0, y + 2.6f, z}, 0.07f, MAT_METAL, {0.62f, 0.45f, 0.18f});
    for (int i = 0; i < 4; i++) b.ball({0, y + .5f + i * .45f, z}, 0.20f - i * .03f, MAT_METAL, {0.62f, 0.45f, 0.18f});
}

}  // namespace

Scene buildGarden() {
    Builder b;
    Vec3 moon{0.42f, 0.55f, -0.72f};
    moon = moon * (1 / std::sqrt(moon.x * moon.x + moon.y * moon.y + moon.z * moon.z));
    b.s.lights.push_back({moon, {0.03f, 0, 0}, 4, Vec3{0.62f, 0.78f, 1.0f} * 165.0f});  // 달

    for (float z : {13.0f, 10.0f, 7.0f, 4.0f, -21.5f, -24.0f}) torii(b, z);
    for (float z : {11.5f, 5.5f, -0.5f, -20.0f, -26.5f})
        for (float x : {-2.7f, 2.7f}) stoneLantern(b, x, z);

    // --- 연못을 건너는 무지개다리 ---
    const int planks = 21;
    auto arch = [](float t) { return 1.25f * (1 - t * t) + 0.12f; };
    for (int i = 0; i < planks; i++) {
        float t = (i + .5f) / planks * 2 - 1, y = arch(t), z = -12 + t * 7.2f;
        b.box({-1.2f, y - .28f, z - .345f}, {1.2f, y, z + .345f}, MAT_WOOD, WOOD * (i % 2 ? 1.3f : 1.6f), 0.45f);
    }
    const int posts = 10;
    for (float x : {-1.14f, 1.14f})
        for (int i = 0; i <= posts; i++) {
            float t = (float)i / posts * 2 - 1, next = (float)(i + 1) / posts * 2 - 1, y = arch(t), z = -12 + t * 7.2f;
            b.box({x - .06f, y - .2f, z - .06f}, {x + .06f, y + .95f, z + .06f}, MAT_PAINT, RED, 0.35f);
            if (i == posts) break;
            for (float h : {0.45f, 0.85f}) b.tube({x, y + h, z}, {x, arch(next) + h, -12 + next * 7.2f}, 0.055f, MAT_PAINT, RED * 1.4f);
        }
    // 연못에 띄운 등
    const float floats[][2] = {{4.2f, -9.2f}, {6.8f, -12.6f}, {4.6f, -15.2f}, {9.2f, -10.6f}, {-3.8f, -11.4f}, {-3.2f, -14.4f}};
    for (const float* f : floats) {
        b.box({f[0] - .24f, 0, f[1] - .24f}, {f[0] + .24f, 0.05f, f[1] + .24f}, MAT_WOOD, WOOD);
        b.glowBox({f[0], 0.23f, f[1]}, {0.16f, 0.18f, 0.16f}, {1.0f, 0.40f, 0.20f}, 3.4f);
    }
    // 연못가의 돌. 앞쪽은 납작해서 밟고 올라설 수 있습니다.
    const float rocks[][4] = {{8.4f, -6.2f, .8f, .5f}, {10.6f, -8.0f, .6f, .9f}, {11.6f, -13.6f, .9f, .6f}, {7.6f, -18.0f, .7f, .8f},
                              {-5.6f, -7.8f, .7f, .35f}, {-8.0f, -14.2f, .9f, .7f}, {-4.6f, -17.6f, .6f, .4f}};
    for (const float* r : rocks) b.box({r[0] - r[2], 0, r[1] - r[2] * .8f}, {r[0] + r[2], r[3], r[1] + r[2] * .8f}, MAT_STONE, {0.17f, 0.18f, 0.18f}, 0.7f);

    const float trees[][3] = {{-6.0f, 9.0f, 1.15f}, {6.2f, 6.8f, 1.0f}, {-6.6f, 0.8f, 1.2f}, {8.6f, -1.8f, 1.25f}, {-11.0f, -8.0f, 1.3f},
                              {15.0f, -12.0f, 1.35f}, {-8.6f, -22.0f, 1.15f}, {9.6f, -23.0f, 1.2f}, {-15.0f, 5.0f, 1.3f}, {15.5f, 9.5f, 1.3f}};
    int seed = 0;
    for (const float* t : trees) cherry(b, t[0], t[1], t[2], seed++);

    pagoda(b, -34);
    b.box({-3.2f, 0, 2.0f}, {-2.6f, 0.42f, 3.8f}, MAT_STONE, {0.24f, 0.24f, 0.25f}, 0.5f);  // 돌 의자
    b.box({4.4f, 0, 0.6f}, {5.4f, 0.5f, 1.6f}, MAT_STONE, {0.24f, 0.24f, 0.25f}, 0.5f);
    b.ball({4.9f, 1.0f, 1.1f}, 0.5f, MAT_GLASS, {0.97f, 0.99f, 1.0f});

    // --- 담장과 먼 산 ---
    for (float x : {-24.0f, 24.0f}) {
        b.box({x - .25f, 0, -46}, {x + .25f, 2.2f, 22}, MAT_STONE, {0.34f, 0.33f, 0.31f});
        b.box({x - .5f, 2.2f, -46}, {x + .5f, 2.4f, 22}, MAT_PAINT, ROOF, 0.45f);
    }
    for (float z : {-46.0f, 22.0f}) {
        b.box({-24, 0, z - .25f}, {24, 2.2f, z + .25f}, MAT_STONE, {0.34f, 0.33f, 0.31f});
        b.box({-24.5f, 2.2f, z - .5f}, {24.5f, 2.4f, z + .5f}, MAT_PAINT, ROOF, 0.45f);
    }
    const Vec3 far{0.030f, 0.045f, 0.050f};
    b.ball({-70, -52, -130}, 82, MAT_FOLIAGE, far);
    b.ball({40, -70, -150}, 95, MAT_FOLIAGE, far);
    b.ball({130, -60, -60}, 85, MAT_FOLIAGE, far);
    b.ball({-125, -62, 10}, 86, MAT_FOLIAGE, far);
    b.ball({30, -75, 130}, 95, MAT_FOLIAGE, far);

    Environment& e = b.s.env;
    e.skyLow = {0.060f, 0.085f, 0.150f};
    e.skyHigh = {0.008f, 0.014f, 0.040f};
    e.stars = 1;
    e.haze = 0.0009f;
    e.exposure = 2.1f;
    e.floor = MAT_GARDEN;
    e.spawn = {0.2f, 0, 17.5f};
    e.lo = {-32, 0, -54};
    e.hi = {32, 36, 30};
    return b.finish();
}
