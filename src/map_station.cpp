#include "scene_builder.h"

// 지하철역 (실내). 가운데 승강장(윗면 1.1m), 왼쪽 선로에 문을 연 열차, 오른쪽은 빈 선로.
// z = -19쯤의 계단을 오르면 위층 대합실로 이어집니다.
namespace {

const Vec3 STEEL{0.56f, 0.58f, 0.61f}, WHITE{0.62f, 0.64f, 0.63f}, COOL{0.82f, 0.93f, 1.0f}, WARM{1.0f, 0.72f, 0.42f};
constexpr float FLOOR = 1.1f, CEILING = 5.6f, UPPER = 6.1f;

// 열차 한 칸. 승강장 쪽(+x)에 문 네 개가 열려 있어 안으로 들어갈 수 있습니다.
void trainCar(Builder& b, float z0) {
    const float x0 = -8.55f, x1 = -5.3f, len = 20, z1 = z0 + len;
    const Vec3 body{0.60f, 0.62f, 0.64f}, line{0.02f, 0.30f, 0.16f}, seat{0.05f, 0.16f, 0.38f};
    b.box({x0, 0.45f, z0}, {x1, FLOOR, z1}, MAT_PAINT, {0.10f, 0.10f, 0.12f}, 0.4f);
    b.box({x0 + .05f, FLOOR, z0 + .05f}, {x1 - .05f, FLOOR + .02f, z1 - .05f}, MAT_TERRAZZO, {0.22f, 0.23f, 0.25f}, 0.25f);
    b.box({x0, 3.45f, z0}, {x1, 3.65f, z1}, MAT_PAINT, body, 0.35f);
    b.box({x0 + .4f, 3.65f, z0 + .5f}, {x1 - .4f, 3.85f, z1 - .5f}, MAT_PAINT, body * 0.6f, 0.5f);
    for (float x : {x0, x1 - .08f}) {
        bool open = x > -7;
        for (int i = 0; i <= 4; i++) {  // 문과 문 사이의 벽. 창에는 유리를 끼우지 않았습니다.
            float a = i == 0 ? z0 : z0 + i * 5 - 1.8f, c = i == 4 ? z1 : z0 + i * 5 + 1.8f;
            b.box({x, FLOOR, a}, {x + .08f, 1.95f, c}, MAT_PAINT, body, 0.3f);
            b.box({x - .01f, 1.70f, a}, {x + .09f, 1.86f, c}, MAT_PAINT, line, 0.3f);
            b.box({x, 2.95f, a}, {x + .08f, 3.45f, c}, MAT_PAINT, body, 0.3f);
            b.box({x, 1.95f, a}, {x + .08f, 2.95f, a + .15f}, MAT_PAINT, body, 0.3f);
            b.box({x, 1.95f, c - .15f}, {x + .08f, 2.95f, c}, MAT_PAINT, body, 0.3f);
            float in = open ? x - .5f : x + .08f;
            if (c - a > 1) b.box({in, FLOOR, a + .3f}, {in + .5f, 1.55f, c - .3f}, MAT_PAINT, seat, 0.6f);
        }
        for (int i = 0; i < 4; i++) {
            float c = z0 + 2.5f + i * 5;
            b.box({x, 3.15f, c - .7f}, {x + .08f, 3.45f, c + .7f}, MAT_PAINT, body, 0.3f);
            if (!open) b.box({x, FLOOR, c - .7f}, {x + .08f, 3.15f, c + .7f}, MAT_METAL, STEEL, 0.25f);
        }
    }
    for (int i = 1; i < 4; i++) b.tube({-6.9f, FLOOR, z0 + i * 5}, {-6.9f, 3.45f, z0 + i * 5}, 0.025f, MAT_METAL, STEEL);
    for (float z : {z0, z1 - .1f}) {
        b.box({x0, FLOOR, z}, {-7.6f, 3.45f, z + .1f}, MAT_PAINT, body, 0.35f);
        b.box({-6.3f, FLOOR, z}, {x1, 3.45f, z + .1f}, MAT_PAINT, body, 0.35f);
        b.box({-7.6f, 3.05f, z}, {-6.3f, 3.45f, z + .1f}, MAT_PAINT, body, 0.35f);
    }
    for (float z : {z0 + 5, z0 + 15}) b.glow({-6.92f, 3.42f, z}, {0.12f, 0.03f, 3.6f}, 1, COOL, 3.6f);
}

void bench(Builder& b, float x, float z) {
    b.box({x - .25f, FLOOR + .40f, z - 1.1f}, {x + .25f, FLOOR + .47f, z + 1.1f}, MAT_WOOD, {0.36f, 0.21f, 0.10f}, 0.35f);
    for (float dz : {-.85f, .75f}) b.box({x - .2f, FLOOR, z + dz}, {x + .2f, FLOOR + .40f, z + dz + .1f}, MAT_METAL, STEEL, 0.35f);
}

}  // namespace

Scene buildStation() {
    Builder b;
    const Vec3 cyan{0.08f, 0.75f, 1.0f}, amber{1.0f, 0.45f, 0.08f}, green{0.12f, 1.0f, 0.42f}, pink{1.0f, 0.10f, 0.42f};
    const Vec3 tile{0.50f, 0.56f, 0.55f}, slab{0.30f, 0.31f, 0.33f};

    // --- 승강장과 선로 ---
    b.box({-5, 0, -32}, {5, FLOOR, 32}, MAT_TERRAZZO, {0.34f, 0.34f, 0.35f}, 0.14f);
    for (float x : {-4.45f, 4.05f}) b.box({x, FLOOR, -32}, {x + .4f, FLOOR + .015f, 32}, MAT_PAINT, {0.62f, 0.42f, 0.03f}, 0.5f);
    for (float x : {-7.7f, -6.2f, 6.7f, 8.2f}) b.box({x - .04f, 0, -48}, {x + .04f, 0.16f, 48}, MAT_METAL, STEEL, 0.2f);
    for (int i = 0; i < 3; i++)  // 선로에서 승강장으로 올라오는 발판
        b.box({5, 0, -26}, {5.9f - i * .3f, 0.28f + i * .28f, -24}, MAT_CONCRETE, slab);

    // --- 벽과 천장. 천장에는 계단이 지나갈 구멍이 있습니다. ---
    b.box({-11, 0, -48}, {-10, CEILING, 48}, MAT_TILE, tile, 0.18f);
    b.box({10, 0, -48}, {11, CEILING, 48}, MAT_TILE, tile, 0.18f);
    b.box({-11, CEILING, -19.6f}, {11, UPPER, 48}, MAT_CONCRETE, slab);
    b.box({-11, CEILING, -48}, {11, UPPER, -26.4f}, MAT_CONCRETE, slab);
    b.box({-11, CEILING, -26.4f}, {-2, UPPER, -19.6f}, MAT_CONCRETE, slab);
    b.box({2, CEILING, -26.4f}, {11, UPPER, -19.6f}, MAT_CONCRETE, slab);
    for (float z : {-33.0f, 32.0f}) b.box({-5, 0, z}, {5, CEILING, z + 1}, MAT_TILE, tile, 0.18f);
    for (float z : {-49.0f, 48.0f}) b.box({-11, 0, z}, {11, CEILING, z + 1}, MAT_CONCRETE, {0.02f, 0.02f, 0.025f});
    for (float z : {-33.0f, 32.0f})  // 터널 입구
        for (float x : {-10.0f, 5.0f}) b.box({x, 4.4f, z}, {x + 5, CEILING, z + 1}, MAT_CONCRETE, slab * 0.6f);

    // --- 기둥, 형광등, 안내판 ---
    for (int i = 0; i < 9; i++) {
        float z = -28 + i * 7.0f;
        for (float x : {-3.0f, 3.0f}) b.box({x - .32f, FLOOR, z - .32f}, {x + .32f, CEILING, z + .32f}, MAT_TILE, {0.16f, 0.34f, 0.38f}, 0.15f);
        if (i < 8) for (float x : {-3.0f, 3.0f}) b.glow({x, 5.45f, z + 3.5f}, {0.09f, 0.03f, 1.9f}, 1, i % 4 == 2 ? WARM : COOL, 12.0f);
    }
    for (float z : {-10.0f, 14.0f}) {
        b.sign(SIGN_STATION, {0, 4.25f, z}, 1.5f, 0.50f, 2, cyan, 1.7f);
        for (float x : {-1.2f, 1.2f}) b.tube({x, 4.7f, z}, {x, CEILING, z}, 0.02f, MAT_METAL, STEEL);
    }
    b.sign(SIGN_EXIT, {0, 4.45f, -18.6f}, 0.90f, 0.42f, 2, amber, 2.6f);

    trainCar(b, -23);
    trainCar(b, -2);

    // --- 승강장 위의 물건 ---
    for (float z : {-7.0f, 3.5f, 24.5f}) bench(b, 0, z);
    b.box({-1.4f, FLOOR, 9.2f}, {1.4f, 3.7f, 11.6f}, MAT_PAINT, {0.05f, 0.14f, 0.13f}, 0.3f);  // 매점
    b.box({-1.7f, 3.7f, 8.8f}, {1.7f, 3.8f, 12.0f}, MAT_PAINT, {0.50f, 0.08f, 0.05f}, 0.4f);
    b.panel({0, 2.5f, 9.17f}, {1.2f, 0.85f, 0.03f}, 2, MAT_SHOP, {1.0f, 0.66f, 0.34f}, Vec3{1.0f, 0.58f, 0.26f} * 1.4f);
    b.panel({0, 2.5f, 11.63f}, {1.2f, 0.85f, 0.03f}, 2, MAT_SHOP, {1.0f, 0.66f, 0.34f}, Vec3{1.0f, 0.58f, 0.26f} * 1.4f, 1);
    b.sign(SIGN_COFFEE, {0, 4.35f, 8.75f}, 0.86f, 0.50f, 2, pink, 2.2f);
    for (int i = 0; i < 2; i++) {
        float x = -0.55f + i * 1.1f;
        b.box({x - .5f, FLOOR, 18.1f}, {x + .5f, FLOOR + 1.95f, 18.85f}, MAT_PAINT, i ? Vec3{0.04f, 0.12f, 0.45f} : Vec3{0.55f, 0.04f, 0.05f}, 0.25f);
        b.panel({x, FLOOR + 1.12f, 18.87f}, {0.42f, 0.72f, 0.02f}, 2, MAT_VENDING, {0.8f, 0.92f, 1.0f}, Vec3{0.65f, 0.8f, 1.0f} * 1.2f, (float)i);
    }
    b.box({-.35f, FLOOR, 28.4f}, {.35f, FLOOR + .55f, 29.1f}, MAT_STONE, {0.3f, 0.3f, 0.32f});
    b.ball({0, FLOOR + 1.02f, 28.75f}, 0.47f, MAT_GLASS, {0.97f, 0.99f, 1.0f});

    // --- 오른쪽 벽의 광고판 ---
    const Vec3 ads[] = {{1.0f, 0.35f, 0.45f}, {0.35f, 0.65f, 1.0f}, {1.0f, 0.75f, 0.30f}, {0.40f, 1.0f, 0.60f}};
    for (int i = 0; i < 4; i++) {
        float z = -19.0f + i * 13;
        b.box({9.93f, 1.35f, z - 1.75f}, {10, 3.65f, z + 1.75f}, MAT_METAL, STEEL, 0.3f);
        b.glow({9.92f, 2.5f, z}, {0.02f, 1.0f, 1.6f}, 0, ads[i], 0.9f);
        b.box({9.88f, 1.75f, z - .9f}, {9.90f, 2.1f, z + .9f}, MAT_PAINT, {0.02f, 0.02f, 0.03f}, 0.5f);
    }
    b.sign(SIGN_STATION, {9.94f, 4.3f, 0.5f}, 1.5f, 0.50f, 0, green, 1.7f);

    // --- 계단과 위층 대합실 ---
    const int steps = 17;
    for (int i = 0; i < steps; i++) {
        float y = FLOOR + (UPPER - FLOOR) * (i + 1) / steps, z = -19.4f - i * 0.41f;
        b.box({-1.95f, FLOOR, z - .41f}, {1.95f, y, z}, MAT_STONE, {0.34f, 0.34f, 0.36f}, 0.4f);
        b.box({-1.95f, y - .05f, z - .02f}, {1.95f, y + .004f, z + .012f}, MAT_PAINT, {0.42f, 0.30f, 0.05f}, 0.4f);  // 계단 끝 표시
    }
    for (float x : {-2.0f, 2.0f}) {
        b.tube({x * .93f, 2.0f, -19.3f}, {x * .93f, 7.05f, -26.4f}, 0.03f, MAT_METAL, STEEL);
        b.box({x - .04f, UPPER, -26.4f}, {x + .04f, UPPER + 1, -19.5f}, MAT_METAL, STEEL, 0.3f);
    }
    b.box({-2.04f, UPPER, -19.58f}, {2.04f, UPPER + 1, -19.5f}, MAT_METAL, STEEL, 0.3f);
    // 대합실 바닥은 계단 구멍을 피해 네 조각으로 깝니다.
    const Vec3 hall{0.36f, 0.34f, 0.31f};
    b.box({-8, UPPER, -19.5f}, {8, UPPER + .01f, -14}, MAT_TERRAZZO, hall, 0.14f);
    b.box({-8, UPPER, -44}, {8, UPPER + .01f, -26.4f}, MAT_TERRAZZO, hall, 0.14f);
    b.box({-8, UPPER, -26.4f}, {-2.05f, UPPER + .01f, -19.5f}, MAT_TERRAZZO, hall, 0.14f);
    b.box({2.05f, UPPER, -26.4f}, {8, UPPER + .01f, -19.5f}, MAT_TERRAZZO, hall, 0.14f);
    for (float x : {-9.0f, 8.0f}) b.box({x, UPPER, -45}, {x + 1, 9.6f, -13}, MAT_TILE, {0.55f, 0.50f, 0.42f}, 0.18f);
    for (float z : {-45.0f, -14.0f}) b.box({-8, UPPER, z}, {8, 9.6f, z + 1}, MAT_TILE, {0.55f, 0.50f, 0.42f}, 0.18f);
    b.box({-9, 9.6f, -45}, {9, 10, -13}, MAT_CONCRETE, slab);
    for (float z : {-39.0f, -31.0f, -23.0f, -17.0f})
        for (float x : {-4.5f, 4.5f}) b.glow({x, 9.5f, z}, {1.6f, 0.03f, 0.10f}, 1, WARM, 9.0f);
    for (int i = 0; i < 6; i++) {  // 개찰구
        float x = -4.5f + i * 1.8f;
        b.box({x - .15f, UPPER, -34.2f}, {x + .15f, UPPER + 1.0f, -32.6f}, MAT_METAL, STEEL, 0.25f);
        b.glow({x, UPPER + 1.015f, -32.9f}, {0.08f, 0.012f, 0.12f}, 1, i % 2 ? green : cyan, 3.0f);
    }
    b.panel({0, 7.6f, -43.95f}, {3.4f, 1.3f, 0.04f}, 2, MAT_SHOJI, {0.55f, 0.70f, 1.0f}, Vec3{0.55f, 0.70f, 1.0f} * 1.4f);
    b.sign(SIGN_EXIT, {0, 9.1f, -41.5f}, 0.90f, 0.42f, 2, amber, 2.6f);

    Environment& e = b.s.env;
    e.floor = MAT_GRAVEL;
    e.haze = 0.00022f;
    e.exposure = 1.75f;
    e.spawn = {1.4f, FLOOR, 21.5f};
    e.spawnYaw = -0.12f;
    e.lo = {-9.6f, 0, -47};
    e.hi = {9.6f, 9.6f, 47};
    return b.finish();
}
