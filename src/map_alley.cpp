#include "scene_builder.h"

// 좌표계: x = 골목의 좌우(-3 ~ 3), y = 높이, z = 골목 방향(9에서 -26까지 골목, -30에서 -62까지 광장). 단위는 미터.
namespace {

const Vec3 STEEL{0.55f, 0.57f, 0.60f}, DARK{0.035f, 0.037f, 0.045f};

// 포장마차: 주황 천막 아래 따뜻한 불빛, 조리대와 의자
void foodStall(Builder& b, float x, float z, Vec3 cloth) {
    b.box({x - 1.3f, 2.35f, z - 1.6f}, {x + 1.5f, 2.45f, z + 1.6f}, MAT_PAINT, cloth, 0.5f);
    b.box({x + 1.46f, 2.05f, z - 1.6f}, {x + 1.5f, 2.35f, z + 1.6f}, MAT_PAINT, cloth, 0.5f);
    b.box({x - 1.3f, 0, z - 1.6f}, {x - 1.26f, 2.35f, z + 1.6f}, MAT_PAINT, cloth * 0.6f, 0.6f);
    for (float dz : {-1.55f, 1.55f}) b.tube({x + 1.4f, 0, z + dz}, {x + 1.4f, 2.4f, z + dz}, 0.03f, MAT_METAL, STEEL);
    b.box({x - 0.1f, 0, z - 1.3f}, {x + 0.6f, 0.95f, z + 1.3f}, MAT_WOOD, {0.30f, 0.17f, 0.08f}, 0.4f);
    b.box({x - 0.2f, 0.95f, z - 1.4f}, {x + 0.75f, 1.0f, z + 1.4f}, MAT_METAL, STEEL, 0.25f);
    for (float dz : {-0.9f, 0.0f, 0.9f}) b.box({x + 1.0f, 0, z + dz - .16f}, {x + 1.32f, 0.45f, z + dz + .16f}, MAT_PAINT, {0.10f, 0.20f, 0.45f}, 0.3f);
    b.glow({x + 0.2f, 2.3f, z}, {0.10f, 0.03f, 1.2f}, 1, {1.0f, 0.62f, 0.28f}, 7.0f);
}

void buildPlaza(Builder& b) {
    const Vec3 pink{1.0f, 0.10f, 0.42f}, cyan{0.08f, 0.75f, 1.0f}, amber{1.0f, 0.45f, 0.08f}, green{0.12f, 1.0f, 0.42f};
    b.glow({0, 3.05f, -28}, {0.10f, 0.03f, 1.2f}, 1, {0.65f, 0.85f, 1.0f}, 5.0f);  // 통로 안의 형광등

    // --- 광장을 둘러싼 건물 ---
    b.box({-19, 0, -30}, {-9, 14, -27}, MAT_BRICK, {0.22f, 0.12f, 0.10f});
    b.box({9, 0, -30}, {19, 12, -27}, MAT_BRICK, {0.22f, 0.12f, 0.10f});
    b.box({-19, 0, -48}, {-11, 13, -30}, MAT_WINDOWS, {0.15f, 0.15f, 0.19f});
    b.box({-19, 0, -62}, {-10.6f, 9, -48}, MAT_BRICK, {0.28f, 0.12f, 0.09f});
    b.box({11, 0, -45}, {19, 10, -30}, MAT_CONCRETE, {0.22f, 0.22f, 0.25f});
    b.box({10.7f, 0, -62}, {19, 15, -45}, MAT_WINDOWS, {0.16f, 0.14f, 0.18f});
    b.box({-19, 0, -68}, {19, 20, -62}, MAT_WINDOWS, {0.12f, 0.13f, 0.18f});

    // --- 가운데 거울 조형물 ---
    b.box({-2.4f, 0, -48.4f}, {2.4f, 0.3f, -43.6f}, MAT_STONE, {0.30f, 0.30f, 0.33f}, 0.4f);
    b.box({-1.5f, 0.3f, -47.5f}, {1.5f, 0.6f, -44.5f}, MAT_STONE, {0.34f, 0.34f, 0.37f}, 0.4f);
    b.ball({0, 2.2f, -46}, 1.6f, MAT_MIRROR, {0.95f, 0.95f, 0.97f});
    for (float x : {-1.9f, 1.9f}) b.glow({x, 0.32f, -46}, {0.05f, 0.02f, 1.9f}, 1, x < 0 ? pink : cyan, 7.0f);

    // --- 왼쪽: 포장마차 세 채 ---
    for (int i = 0; i < 3; i++) foodStall(b, -8.6f, -35.5f - i * 5.2f, i == 1 ? Vec3{0.05f, 0.22f, 0.42f} : Vec3{0.70f, 0.20f, 0.03f});
    b.sign(SIGN_POCHA, {-10.94f, 4.2f, -40.7f}, 1.3f, 0.75f, 0, amber, 3.0f);
    b.sign(SIGN_COFFEE, {-10.54f, 4.0f, -54.5f}, 1.2f, 0.70f, 0, green, 2.4f);
    b.panel({-10.57f, 1.5f, -54.5f}, {0.04f, 1.0f, 2.4f}, 0, MAT_SHOP, {1.0f, 0.66f, 0.34f}, Vec3{1.0f, 0.58f, 0.26f} * 1.4f);
    b.box({-10.6f, 2.7f, -57.2f}, {-9.4f, 2.78f, -51.8f}, MAT_PAINT, {0.04f, 0.16f, 0.10f}, 0.4f);
    for (float z : {-53.2f, -55.8f}) {
        b.box({-8.9f, 0.70f, z - .4f}, {-8.1f, 0.75f, z + .4f}, MAT_WOOD, {0.32f, 0.19f, 0.10f}, 0.35f);
        b.tube({-8.5f, 0, z}, {-8.5f, 0.7f, z}, 0.04f, MAT_METAL, STEEL);
        b.box({-8.7f, 0, z + .7f}, {-8.3f, 0.45f, z + 1.1f}, MAT_WOOD, {0.32f, 0.19f, 0.10f}, 0.4f);
    }

    // --- 오른쪽: 오락실과 자판기 ---
    b.sign(SIGN_ORAKSIL, {10.94f, 4.6f, -37.5f}, 2.0f, 0.80f, 0, pink, 3.0f);
    b.panel({10.97f, 1.5f, -37.5f}, {0.04f, 1.1f, 3.0f}, 0, MAT_SHOP, {0.55f, 0.55f, 1.0f}, Vec3{0.42f, 0.42f, 1.0f} * 1.3f, 1);
    const Vec3 screens[] = {cyan, amber, green};
    for (int i = 0; i < 3; i++) {
        float z = -35.6f - i * 1.9f;
        b.box({9.6f, 0, z - .4f}, {10.4f, 1.9f, z + .4f}, MAT_PAINT, i == 1 ? Vec3{0.35f, 0.03f, 0.12f} : Vec3{0.05f, 0.05f, 0.22f}, 0.25f);
        b.box({9.2f, 0, z - .4f}, {9.6f, 0.95f, z + .4f}, MAT_PAINT, DARK, 0.3f);
        b.glow({9.58f, 1.4f, z}, {0.02f, 0.25f, 0.32f}, 0, screens[i] * 0.6f + Vec3{0.3f, 0.3f, 0.3f}, 2.2f);
    }
    for (int i = 0; i < 2; i++) {
        float z = -49.5f - i * 1.15f;
        b.box({9.95f, 0, z - .5f}, {10.7f, 1.95f, z + .5f}, MAT_PAINT, i ? Vec3{0.04f, 0.12f, 0.45f} : Vec3{0.55f, 0.04f, 0.05f}, 0.25f);
        b.panel({9.93f, 1.12f, z}, {0.02f, 0.72f, 0.42f}, 0, MAT_VENDING, {0.8f, 0.92f, 1.0f}, Vec3{0.65f, 0.8f, 1.0f} * 1.2f, (float)i);
    }

    // --- 끝 벽의 커다란 달 간판과 옆문 ---
    b.sign(SIGN_MOON, {0, 8.0f, -61.93f}, 2.6f, 2.6f, 2, {1.0f, 0.62f, 0.20f}, 1.4f);
    b.sign(SIGN_24H, {-5.5f, 3.4f, -61.93f}, 0.9f, 0.54f, 2, cyan, 2.4f);
    b.panel({-5.5f, 1.4f, -61.97f}, {1.6f, 1.0f, 0.04f}, 2, MAT_SHOP, {0.75f, 0.90f, 1.0f}, Vec3{0.6f, 0.8f, 1.0f} * 1.3f, 1);
    b.box({4.4f, 0, -62.1f}, {7.0f, 2.8f, -61.9f}, MAT_SHUTTER, {0.40f, 0.41f, 0.45f}, 0.35f);

    // --- 화분에 심은 나무, 벤치, 머리 위의 전구 줄 ---
    for (float x : {-4.6f, 4.6f})
        for (float z : {-38.5f, -53.5f}) {
            b.box({x - .6f, 0, z - .6f}, {x + .6f, 0.5f, z + .6f}, MAT_STONE, {0.28f, 0.28f, 0.30f}, 0.5f);
            b.tube({x, 0.4f, z}, {x + .1f, 2.3f, z}, 0.08f, MAT_WOOD, {0.14f, 0.09f, 0.06f});
            b.ball({x, 2.9f, z}, 0.85f, MAT_FOLIAGE, {0.14f, 0.34f, 0.11f});
            b.ball({x + .5f, 2.5f, z + .3f}, 0.6f, MAT_FOLIAGE, {0.17f, 0.38f, 0.12f});
        }
    for (float x : {-3.6f, 3.6f}) b.box({x - .25f, 0.38f, -47.2f}, {x + .25f, 0.45f, -44.8f}, MAT_WOOD, {0.30f, 0.18f, 0.09f}, 0.4f);
    for (float x : {-3.6f, 3.6f})
        for (float z : {-47.0f, -45.1f}) b.box({x - .2f, 0, z}, {x + .2f, 0.38f, z + .1f}, MAT_METAL, STEEL, 0.4f);
    for (float z : {-36.0f, -42.0f, -50.0f, -56.0f}) {
        b.wire({-11, 6.2f, z}, {11, 6.4f, z - 1.5f}, 1.2f, 8);
        for (int i = 1; i < 12; i++) {  // 작은 전구는 보이기만 하고 조명으로 계산하지 않습니다.
            float t = i / 12.0f;
            b.ball({-11 + 22 * t, 6.2f + .2f * t - 1.2f * 4 * t * (1 - t) - .07f, z - 1.5f * t}, 0.05f, MAT_LAMP, {0.30f, 0.17f, 0.07f});
        }
    }
}

// 날아올랐을 때 보이는 바깥 도시
void buildSkyline(Builder& b) {
    const float city[][5] = {{-26, 22, 8, 12, 24}, {-24, 4, 6, 9, 16}, {-25, -16, 7, 9, 30}, {-29, -40, 6, 11, 22}, {-28, -66, 7, 10, 34},
                             {26, 20, 8, 11, 18}, {24, 0, 6, 8, 27}, {25, -20, 7, 9, 15}, {29, -42, 6, 10, 31}, {28, -68, 7, 11, 20},
                             {-10, 26, 7, 6, 21}, {9, 27, 8, 7, 29}, {-9, -82, 9, 7, 26}, {11, -84, 8, 8, 36}};
    int i = 0;
    for (const float* c : city) {
        float shade = 0.11f + 0.02f * (i++ % 4);
        b.box({c[0] - c[2], 0, c[1] - c[3]}, {c[0] + c[2], c[4], c[1] + c[3]}, MAT_WINDOWS, {shade, shade, shade + 0.04f});
    }
}

}  // namespace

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
    // 별밤 건물. 가운데 통로를 지나면 광장이 나옵니다.
    b.box({-9, 0, -30}, {-1.7f, 18, -26}, MAT_WINDOWS, {0.13f, 0.13f, 0.18f});
    b.box({1.7f, 0, -30}, {9, 18, -26}, MAT_WINDOWS, {0.13f, 0.13f, 0.18f});
    b.box({-1.7f, 3.1f, -30}, {1.7f, 18, -26}, MAT_WINDOWS, {0.13f, 0.13f, 0.18f});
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
    b.box({-1.7f, 2.45f, -26.1f}, {1.7f, 3.1f, -25.9f}, MAT_SHUTTER, {0.40f, 0.41f, 0.45f}, 0.35f);  // 반쯤 올린 셔터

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

    buildPlaza(b);
    buildSkyline(b);
    b.s.env.lo = {-34, 0, -88};
    b.s.env.hi = {34, 42, 32};
    return b.finish();
}
