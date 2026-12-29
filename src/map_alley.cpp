#include "scene_builder.h"

// 좌표계: x = 골목의 좌우(-3 ~ 3), y = 높이, z = 골목 방향(9에서 -26까지 골목, -30에서 -62까지 광장). 단위는 미터.
namespace {

const Vec3 STEEL{0.50f, 0.51f, 0.53f}, DARK{0.035f, 0.037f, 0.045f}, WOOD{0.26f, 0.14f, 0.07f};
// 주황이 바탕이고, 초록과 파랑 간판은 점처럼 찍습니다.
const Vec3 ORANGE{1.0f, 0.30f, 0.04f}, CYAN{0.08f, 0.62f, 1.0f}, AMBER{1.0f, 0.45f, 0.08f}, GREEN{0.14f, 1.0f, 0.30f}, RED{1.0f, 0.08f, 0.04f};
const Vec3 SODIUM{1.0f, 0.47f, 0.13f};  // 나트륨 가로등
const Vec3 WARM{1.0f, 0.60f, 0.27f}, WHITE{0.95f, 0.97f, 1.0f};

// 벽에서 뻗어 나온 나트륨 가로등. 골목 전체를 주황빛으로 채우는 주광입니다. p = 등의 위치, wall = 벽의 x
void sodiumLamp(Builder& b, Vec3 p, float wall, float power) {
    const Vec3 c{0.16f, 0.15f, 0.13f};
    float k = wall > p.x ? 1.0f : -1.0f;
    b.path({{wall, p.y - .55f, p.z}, {wall - k * .25f, p.y - .10f, p.z}, {p.x + k * .25f, p.y + .10f, p.z}}, .028f, MAT_METAL, c);
    b.trim({p.x - .34f, p.y + .015f, p.z - .15f}, {p.x + .34f, p.y + .10f, p.z + .15f}, MAT_PAINT, c, 0.5f, -1);
    b.trim({p.x - .20f, p.y + .10f, p.z - .10f}, {p.x + .24f, p.y + .16f, p.z + .10f}, MAT_PAINT, c, 0.5f, -1);
    b.glow(p, {.24f, .015f, .11f}, 1, SODIUM, power);
}

// 줄무늬 천 차양. 앞자락이 물결처럼 늘어집니다.
void awning(const Wall& w, float x, float y, float width, float depth, Vec3 c) {
    const int n = std::max(4, (int)(width / .3f));
    for (int i = 0; i < n; i++) {
        float x0 = x - width / 2 + width * i / n, x1 = x0 + width / n;
        Vec3 color = i % 2 ? c : Vec3{0.55f, 0.52f, 0.46f};
        w.b.surface([&](float u, float v) {
            float sag = .05f * std::sin(v * 3.14159f), k = v < .82f ? v / .82f : 1;
            float drop = v < .82f ? 0 : (v - .82f) / .18f * (.16f + .05f * std::sin(u * 3.14159f));
            return w.at({x0 + (x1 - x0) * u, y - .45f * k - sag - drop, depth * k});
        }, 2, 7, MAT_FABRIC, color, 0.8f);
    }
    for (float k : {-1.0f, 1.0f}) w.tube({x + k * width * .48f, y - .5f, 0}, {x + k * width * .48f, y - .47f, depth}, .014f, MAT_METAL, STEEL * .6f);
    w.tube({x - width / 2, y - .47f, depth}, {x + width / 2, y - .47f, depth}, .014f, MAT_METAL, STEEL * .6f);
}

// 포장마차: 둥근 천막 아래 따뜻한 불빛, 조리대와 의자. 앞은 +x 쪽입니다.
void foodStall(Builder& b, float x, float z, Vec3 cloth, int seed) {
    auto roof = [&](float u, float v) {
        float a = (u - .5f) * 2, w = (v - .5f) * 2;
        return Vec3{x + .1f + 1.5f * a, 2.72f - .42f * a * a - .06f * std::cos(w * 9.42f) - .02f * std::sin(a * 20), z + 1.72f * w};
    };
    b.surface(roof, 12, 12, MAT_FABRIC, cloth, 0.7f);
    b.surface([&](float u, float v) {  // 앞자락
        return Vec3{x + 1.60f + .03f * std::sin(u * 40), 2.30f - v * (.28f + .05f * std::sin(u * 31)), z + 1.72f * (u * 2 - 1)};
    }, 24, 2, MAT_FABRIC, cloth, 0.7f);
    b.surface([&](float u, float v) {  // 뒤를 막은 천
        return Vec3{x - 1.38f + .035f * std::sin(u * 26) * v, 2.30f * (1 - v), z + 1.68f * (u * 2 - 1)};
    }, 24, 4, MAT_FABRIC, cloth * .8f, 0.8f);
    b.block({x - 1.42f, 0, z - 1.7f}, {x - 1.34f, 2.3f, z + 1.7f});
    for (float dx : {-1.36f, 1.56f})
        for (float dz : {-1.66f, 1.66f}) b.tube({x + dx, 0, z + dz}, {x + dx, 2.32f, z + dz}, .022f, MAT_METAL, STEEL);
    // 조리대
    b.box({x - .15f, .1f, z - 1.35f}, {x + .55f, .82f, z + 1.35f}, MAT_METAL, STEEL * .9f, 0.5f);
    b.box({x - .25f, .82f, z - 1.45f}, {x + .85f, .87f, z + 1.45f}, MAT_WOOD, WOOD * 1.4f, 0.5f);
    b.box({x - .10f, .87f, z - 1.2f}, {x + .30f, 1.02f, z - .2f}, MAT_METAL, STEEL, 0.4f);  // 어묵 통과 냄비
    b.trim({x - .06f, 1.0f, z - 1.16f}, {x + .26f, 1.025f, z - .24f}, MAT_PAINT, {0.20f, 0.09f, 0.025f}, 0.08f);
    b.lathe({x + .1f, .87f, z + .2f}, {{.17f, 0}, {.18f, .16f}, {.19f, .17f}, {.17f, .17f}, {.16f, .12f}, {0, .12f}}, 18, MAT_METAL, STEEL, 0.35f);
    for (int i = 0; i < 4; i++) bowl(b, {x + .62f, .87f, z - 1.15f + i * .72f}, .085f, i % 2 ? Vec3{0.60f, 0.60f, 0.56f} : Vec3{0.05f, 0.16f, 0.08f});
    bottles(b, {x + .72f, .87f, z - .8f}, {0, 0, .74f}, 3, seed);
    bottles(b, {x + .12f, .87f, z + .55f}, {0, 0, .085f}, 8, seed + 4);
    for (float dz : {-1.0f, -.33f, .33f, 1.0f}) stool(b, {x + 1.18f, 0, z + dz}, seed % 2 ? Vec3{0.04f, 0.16f, 0.42f} : Vec3{0.50f, 0.05f, 0.03f});
    for (float dz : {-.95f, 0.0f, .95f}) {  // 전구
        b.wire({x + .35f, 2.62f, z + dz}, {x + .35f, 2.24f, z + dz}, 0, 1, .006f);
        b.lathe({x + .35f, 2.14f, z + dz}, {{.14f, 0}, {.03f, .09f}, {.02f, .12f}}, 12, MAT_PAINT, {0.05f, 0.14f, 0.10f}, 0.4f);
    }
    b.s.lights.push_back({{x + .35f, 2.12f, z}, {.10f, .01f, 1.05f}, 1, WARM * 6.5f});
    for (float dz : {-.95f, 0.0f, .95f}) b.s.boxes.push_back({{x + .35f, 2.12f, z + dz}, {.07f, .02f, .07f}, MAT_PANEL, WARM, .5f, 15, (int)b.s.lights.size() - 1, false});
    b.box({x - 1.2f, 0, z + .6f}, {x - .7f, .75f, z + 1.3f}, MAT_PAINT, {0.45f, 0.46f, 0.47f}, 0.5f);  // 아이스박스
}

// 라면집: 벽을 뚫고 만든 진짜 방. 들어가 볼 수 있습니다. 건물의 1층 벽도 여기서 만듭니다.
void ramenShop(Builder& b, const Style& st) {
    const float x0 = -9, x1 = -3.3f, back = -6.6f, z0 = -4.7f, z1 = -.7f, top = 2.75f;
    b.box({x0, 0, -7}, {x1 - SKIN, 3.3f, z0}, st.material, st.color);
    b.box({x0, 0, z1}, {x1 - SKIN, 3.3f, 1.5f}, st.material, st.color);
    b.box({x0, 0, z0}, {back, 3.3f, z1}, st.material, st.color);
    b.box({back, top, z0}, {x1, 3.3f, z1}, st.material, st.color);
    b.box({x1 - SKIN, 0, -7}, {x1, 3.3f, z0}, MAT_TILE, {0.30f, 0.12f, 0.08f}, 0.8f);
    b.box({x1 - SKIN, 0, z1}, {x1, 3.3f, 1.5f}, st.material, st.color);
    // 바닥, 벽널, 천장
    b.box({back, 0, z0}, {x1, .06f, z1}, MAT_TERRAZZO, {0.30f, 0.27f, 0.23f}, 1.3f);
    b.trim({back, .06f, z0}, {back + .03f, 1.2f, z1}, MAT_WOOD, WOOD * 1.3f, 0.7f);
    for (float z : {z0, z1 - .03f}) b.trim({back, .06f, z}, {x1, 1.2f, z + .03f}, MAT_WOOD, WOOD * 1.3f, 0.7f);
    for (float z : {z0, z1 - .02f}) b.trim({back, 1.2f, z}, {x1, top, z + .02f}, MAT_PLASTER, {0.50f, 0.42f, 0.30f}, 0.8f);
    b.trim({back, 1.2f, z0}, {back + .02f, top, z1}, MAT_PLASTER, {0.50f, 0.42f, 0.30f}, 0.8f);
    b.trim({back, top - .03f, z0}, {x1, top, z1}, MAT_WOOD, WOOD, 0.7f);
    // 안쪽 조리대와 앞쪽 바 자리
    b.box({back, .06f, z0 + .1f}, {back + .6f, .92f, z1 - .1f}, MAT_METAL, STEEL, 0.45f);
    b.box({-5.05f, .06f, z0}, {-4.75f, 1.0f, z1 - .9f}, MAT_WOOD, WOOD * 1.2f, 0.6f);
    b.box({-5.15f, 1.0f, z0}, {-4.45f, 1.05f, z1 - .85f}, MAT_WOOD, WOOD * 2.0f, 0.45f);
    for (int i = 0; i < 4; i++) {
        float z = -4.3f + i * .72f;
        stool(b, {-4.05f, .06f, z}, {0.45f, 0.05f, 0.03f});
        bowl(b, {-4.62f, 1.05f, z}, .10f, i % 2 ? Vec3{0.50f, 0.06f, 0.04f} : Vec3{0.62f, 0.60f, 0.54f});
        bottles(b, {-4.95f, 1.05f, z + .3f}, {}, 1, i);
    }
    for (int i = 0; i < 3; i++) {  // 김이 오르는 큰 냄비
        b.lathe({back + .3f, .92f, -4.2f + i * .75f}, {{.24f, 0}, {.25f, .30f}, {.265f, .31f}, {.24f, .31f}, {.23f, .25f}, {0, .25f}}, 18, MAT_METAL, STEEL, 0.35f);
    }
    for (float y : {1.55f, 1.95f}) {
        b.trim({back + .03f, y, z0 + .15f}, {back + .28f, y + .03f, z1 - .15f}, MAT_WOOD, WOOD * 1.5f, 0.6f);
        for (int i = 0; i < 9; i++) {
            float z = -4.35f + i * .40f;
            if ((i * 7 + (int)(y * 10)) % 3) bottles(b, {back + .16f, y + .03f, z}, {0, 0, .08f}, 3, i);
            else for (int k = 0; k < 3; k++) bowl(b, {back + .16f, y + .03f + k * .035f, z + .05f}, .08f, {0.60f, 0.58f, 0.52f});
        }
    }
    Wall side{b, {-5.0f, 0, z0 + .02f}, 2};
    for (int i = 0; i < 4; i++) side.poster(-1.1f + i * .32f, 1.45f, .24f, .75f, 11.0f + i * 3);  // 차림표
    side.poster(1.0f, 1.35f, .6f, .85f, 40);
    for (int i = 0; i < 3; i++) {  // 매달린 등
        Vec3 c{-4.75f, 2.12f, -4.15f + i * 1.05f};
        b.wire({c.x, top, c.z}, {c.x, c.y + .14f, c.z}, 0, 1, .006f);
        b.lathe(c, {{.17f, 0}, {.12f, .10f}, {.03f, .14f}}, 16, MAT_PAINT, {0.03f, 0.03f, 0.03f}, 0.4f);
        b.s.boxes.push_back({c, {.09f, .015f, .09f}, MAT_PANEL, WARM, .5f, 16, i == 1 ? (int)b.s.lights.size() : (int)b.s.lights.size() - (i == 2), false});
        if (i == 1) b.s.lights.push_back({c, {.10f, .015f, 1.1f}, 1, WARM * 7.0f});
    }
    b.s.boxes[b.s.boxes.size() - 3].light = (int)b.s.lights.size() - 1;
    b.glow({back + .75f, top - .05f, -2.7f}, {.05f, .015f, 1.4f}, 1, {1.0f, 0.86f, 0.66f}, 6.0f);
    // 입구: 나무 틀과 천
    for (float z : {z0 + .05f, z1 - .05f}) b.box({x1 - .10f, 0, z - .05f}, {x1 + .04f, top, z + .05f}, MAT_WOOD, WOOD, 0.7f);
    b.box({x1 - .10f, top - .12f, z0}, {x1 + .04f, top, z1}, MAT_WOOD, WOOD, 0.7f, 0, false);
    b.box({x1 - .06f, 0, z0 + .1f}, {x1, .75f, -2.2f}, MAT_WOOD, WOOD * 1.2f, 0.7f);
    for (int i = 0; i < 5; i++) {
        float z = z0 + .15f + i * .74f;
        b.surface([&](float u, float v) { return Vec3{x1 + .05f + .025f * std::sin(u * 9 + i * 2) * v, top - .14f - v * .52f, z + .70f * u}; }, 6, 3, MAT_FABRIC, {0.06f, 0.07f, 0.16f}, 0.9f);
    }
}

void alleyWalls(Builder& b) {
    auto busy = [](Style s) { s.aircon = .42f; return s; };  // 실외기가 많이 달린 벽
    Style brick{MAT_BRICK, {0.42f, 0.19f, 0.13f}, .30f}, grey{MAT_CONCRETE, {0.36f, 0.35f, 0.34f}, .40f}, cream = busy({MAT_PLASTER, {0.50f, 0.45f, 0.36f}, .35f});
    Style dirty = busy({MAT_TILE, {0.38f, 0.34f, 0.28f}, .30f}), blue{MAT_PLASTER, {0.28f, 0.34f, 0.36f}, .45f};
    building(b, {-9, 0, 1.5f}, {-3.0f, 9.2f, 10}, brick, 1, 11);
    ramenShop(b, grey);
    building(b, {-9, 3.3f, -7}, {-3.3f, 13.0f, 1.5f}, [&] { Style s = grey; s.ground = .1f; s.aircon = 0; return s; }(), 1 | 4 | 8, 21);
    building(b, {-9, 0, -16}, {-2.9f, 9.2f, -7}, dirty, 1 | 4 | 8, 31);
    building(b, {-9, 0, -27}, {-3.2f, 15.4f, -16}, cream, 1 | 4, 41);
    building(b, {3.1f, 0, 3}, {9, 12.4f, 10}, blue, 2 | 8, 51);
    building(b, {2.9f, 0, -5}, {9, 6.9f, 3}, grey, 2, 61);
    building(b, {3.2f, 0, -14}, {9, 12.6f, -5}, brick, 2 | 4 | 8, 71);
    building(b, {3.0f, 0, -27}, {9, 9.6f, -14}, cream, 2, 81);
    // 별밤 건물. 가운데 통로를 지나면 광장이 나옵니다.
    Style star{MAT_BRICK, {0.36f, 0.22f, 0.17f}, .40f, 3.3f};
    b.box({-9, 0, -30 + SKIN}, {-1.7f, 3.3f, -26 - SKIN}, MAT_BRICK, star.color);
    b.box({1.7f, 0, -30 + SKIN}, {9, 3.3f, -26 - SKIN}, MAT_BRICK, star.color);
    for (float z : {-30.0f, -26 - SKIN})
        for (float k : {-1.0f, 1.0f}) b.box({k > 0 ? 1.7f : -9, 0, z}, {k > 0 ? 9 : -1.7f, 3.3f, z + SKIN}, MAT_BRICK, star.color);
    b.box({-1.7f, 3.1f, -30}, {1.7f, 3.3f, -26}, MAT_CONCRETE, {0.34f, 0.33f, 0.32f});
    star.ground = .6f;
    building(b, {-9, 3.3f, -30}, {9, 18.4f, -26}, star, 4 | 8, 91);
    building(b, {-9, 0, 10}, {9, 10, 13}, dirty, 8, 99);  // 시작 지점 뒤쪽

    // --- 왼쪽 벽의 1층 ---
    Wall l1{b, {-3.0f, 0, 5.7f}, 0}, l3{b, {-2.9f, 0, -11.5f}, 0}, l4{b, {-3.2f, 0, -21.5f}, 0}, l2{b, {-3.3f, 0, -5.8f}, 0};
    l1.shutter(-1.6f, 2.6f, 2.5f, {0.34f, 0.36f, 0.38f});
    l1.door(1.55f, .95f, 2.1f, {0.10f, 0.20f, 0.17f});
    l1.poster(2.55f, 1.25f, .5f, .7f, 3);
    l1.poster(3.05f, 1.1f, .42f, .6f, 8);
    l1.meters(2.6f, 2.15f, 3);
    l1.downpipe(3.9f, 9);
    l2.door(.2f, .9f, 2.05f, {0.16f, 0.09f, 0.05f});
    l2.meters(-.95f, 1.6f, 1);
    l3.door(-1.9f, 1.0f, 2.15f, {0.05f, 0.15f, 0.14f});
    l3.shop(.35f, .85f, 1.9f, 1.35f, {1.0f, 0.55f, 0.25f}, .9f, 5);
    awning(l3, .35f, 2.95f, 2.4f, .95f, {0.10f, 0.22f, 0.13f});
    l3.downpipe(4.3f, 9);
    l3.poster(2.6f, 1.15f, .55f, .78f, 14);
    l3.poster(3.2f, 1.2f, .5f, .7f, 21);
    l4.shutter(-3.2f, 2.8f, 2.55f, {0.20f, 0.26f, 0.30f});
    l4.door(-.4f, .95f, 2.1f, {0.30f, 0.28f, 0.25f});
    l4.shop(2.6f, .7f, 2.4f, 1.6f, {0.80f, 0.92f, 1.0f}, .75f, 9);
    l4.meters(.75f, 1.5f, 2);
    l4.downpipe(-5.2f, 15);
    // --- 오른쪽 벽의 1층 ---
    Wall r1{b, {3.1f, 0, 6.5f}, 1}, r2{b, {2.9f, 0, -1}, 1}, r3{b, {3.2f, 0, -9.5f}, 1}, r4{b, {3.0f, 0, -20.5f}, 1};
    r1.door(-.9f, 1.0f, 2.15f, {0.32f, 0.08f, 0.05f});
    r1.shop(1.35f, .9f, 1.7f, 1.3f, {1.0f, 0.75f, 0.45f}, .55f, 12);
    r1.poster(-2.2f, 1.2f, .55f, .78f, 17);
    r1.downpipe(-3.2f, 12);
    r2.vending(-1.75f, {0.50f, 0.035f, 0.035f}, 4);
    r2.vending(-.70f, {0.62f, 0.63f, 0.64f}, 9);
    r2.shutter(2.3f, 2.6f, 2.45f, {0.42f, 0.40f, 0.34f});
    r2.downpipe(-3.7f, 6.7f);
    r2.meters(.35f, 1.7f, 2);
    r3.shop(.1f, .75f, 2.8f, 1.65f, {0.75f, 0.90f, 1.0f}, 1.05f, 2);
    r3.door(2.6f, .95f, 2.1f, {0.22f, 0.23f, 0.24f});
    awning(r3, .1f, 3.05f, 3.2f, 1.0f, {0.05f, 0.10f, 0.26f});
    r3.poster(-2.3f, 1.2f, .55f, .8f, 30);
    r4.shutter(3.6f, 3.0f, 2.6f, {0.30f, 0.31f, 0.33f});
    r4.shop(-.2f, .8f, 2.2f, 1.45f, {1.0f, 0.70f, 0.38f}, .7f, 21);
    r4.door(-2.5f, .95f, 2.1f, {0.08f, 0.12f, 0.20f});
    r4.downpipe(5.6f, 9.4f);
    r4.poster(1.6f, 1.2f, .5f, .7f, 33);
    for (const Wall* w : {&l1, &l3, &r3, &r4}) {  // 벽을 타고 가는 전선 묶음
        for (int i = 0; i < 4; i++) w->tube({-3.2f, 3.02f + i * .035f, .05f}, {3.4f, 3.0f + i * .045f, .05f}, .012f, MAT_PAINT, DARK);
    }
}

void alleyProps(Builder& b) {
    // --- 간판. 네온과 아크릴 간판을 섞었습니다. (벽에서 튀어나온 간판은 법선이 z축) ---
    b.sign(SIGN_RAMYEON, {-2.60f, 4.6f, -.35f}, 0.48f, 1.0f, 2, ORANGE, 2.3f);
    b.sign(SIGN_NORAEBANG, {2.42f, 5.0f, -5.6f}, 0.48f, 1.45f, 2, GREEN, 1.7f);
    b.sign(SIGN_BAR, {-2.18f, 3.75f, -9.2f}, 0.62f, 0.36f, 2, AMBER, 3.0f);
    b.boxSign(SIGN_24H, {2.45f, 3.9f, -14.6f}, 0.60f, 0.36f, 2, {0.10f, 0.55f, 0.28f}, 1.5f);
    b.sign(SIGN_STARNIGHT, {0.0f, 4.75f, -25.86f}, 1.9f, 1.0f, 2, {0.10f, 0.42f, 1.0f}, 2.4f);
    b.sign(SIGN_BOWL, {-3.22f, 3.75f, -3.2f}, 0.75f, 0.62f, 0, RED, 2.0f);
    b.sign(SIGN_OPEN, {-2.92f, 2.45f, 4.15f}, 0.62f, 0.26f, 0, CYAN, 1.6f);
    b.boxSign(SIGN_COFFEE, {2.92f, 3.45f, 7.6f}, 1.2f, 0.42f, 0, {0.95f, 0.80f, 0.55f}, 0.9f);
    b.boxSign(SIGN_POCHA, {-2.98f, 3.5f, -24.0f}, 1.3f, 0.45f, 0, {0.95f, 0.95f, 1.0f}, 0.8f);
    for (Vec3 p : {Vec3{-3.3f, 5.1f, -.35f}, Vec3{-3.3f, 4.1f, -.35f}, Vec3{2.4f, 6.2f, -5.6f}, Vec3{2.4f, 3.9f, -5.6f}, Vec3{-2.9f, 3.9f, -9.2f}, Vec3{2.4f, 4.05f, -14.6f}})
        b.trim(p, p + Vec3{.75f, .045f, .045f}, MAT_METAL, STEEL * .5f, 0.6f);
    for (int i = 0; i < 4; i++) b.lantern({-3.0f, 2.42f, -1.15f - i * 1.05f}, 0.16f);
    b.wire({-3.0f, 2.66f, -.8f}, {-3.0f, 2.66f, -4.6f}, .02f, 4, .008f);

    // --- 가로등 ---
    sodiumLamp(b, {1.95f, 5.3f, 4.6f}, 3.1f, 120);
    sodiumLamp(b, {-2.0f, 5.5f, -6.4f}, -3.0f, 130);
    sodiumLamp(b, {2.0f, 5.6f, -12.0f}, 3.2f, 130);
    sodiumLamp(b, {-2.0f, 5.4f, -19.2f}, -3.2f, 140);
    sodiumLamp(b, {1.9f, 6.2f, -24.0f}, 3.0f, 170);

    // --- 벽등 ---
    for (Vec3 p : {Vec3{2.72f, 3.05f, 5.0f}, Vec3{-2.82f, 3.0f, -18.3f}, Vec3{-2.62f, 3.4f, 7.9f}}) {
        float wall = p.x > 0 ? .4f : -.4f;
        b.lathe(p, {{.19f, 0}, {.17f, .07f}, {.05f, .13f}, {.03f, .17f}, {0, .17f}}, 16, MAT_PAINT, {0.06f, 0.10f, 0.09f}, 0.5f);
        b.path({p + Vec3{0, .15f, 0}, p + Vec3{0, .30f, 0}, p + Vec3{wall * .6f, .34f, 0}, p + Vec3{wall, .10f, 0}}, .014f, MAT_METAL, STEEL * .5f);
        b.glow(p + Vec3{0, .01f, 0}, {.10f, .015f, .10f}, 1, {1.0f, 0.66f, 0.34f}, 26.0f);
    }
    b.glow({0, 3.05f, -28}, {.07f, .03f, 1.2f}, 1, {0.75f, 0.90f, 1.0f}, 5.5f);  // 통로 안의 형광등
    b.trim({-.12f, 3.07f, -29.3f}, {.12f, 3.1f, -26.7f}, MAT_PAINT, {0.4f, 0.4f, 0.4f});

    // --- 전봇대와 얽힌 전선 ---
    utilityPole(b, {2.45f, 0, 1.9f}, 8.6f);
    utilityPole(b, {-2.45f, 0, -14.6f}, 8.6f);
    Random r(5);
    for (int i = 0; i < 9; i++) {
        float dx = r(-.9f, .9f), dy = r(-1.4f, .1f);
        b.wire({2.45f + dx, 8.2f + dy, 1.9f}, {-2.45f + dx, 8.2f + dy + r(-.1f, .1f), -14.6f}, r(.35f, .9f), 8, r(.007f, .017f));
        b.wire({-2.45f + dx, 8.2f + dy, -14.6f}, {r(-1.5f, 1.5f), r(8.0f, 9.5f), -25.9f}, r(.2f, .6f), 5, r(.007f, .015f));
        b.wire({2.45f + dx, 8.2f + dy, 1.9f}, {r(-1.0f, 2.0f), r(7.5f, 9), 9.8f}, r(.2f, .6f), 5, r(.007f, .015f));
    }
    const float drops[][5] = {{2.45f, 1.9f, -3.0f, 5.2f, 4.6f}, {2.45f, 1.9f, 2.95f, 5.0f, -2.5f}, {2.45f, 1.9f, -3.2f, 6.2f, -3.4f}, {-2.45f, -14.6f, 3.1f, 5.6f, -11.0f},
                              {-2.45f, -14.6f, -3.1f, 5.4f, -19.5f}, {-2.45f, -14.6f, 3.0f, 6.4f, -18.5f}, {-2.45f, -14.6f, -2.9f, 6.0f, -8.6f}};
    for (const float* d : drops)
        for (int k = 0; k < 3; k++) b.wire({d[0], 6.4f + .15f * k, d[1]}, {d[2], d[3] + .05f * k, d[4] + .1f * k}, .25f + .08f * k, 5, .009f);
    b.lathe({2.62f, 5.75f, 2.05f}, {{.0f, -.09f}, {.09f, -.05f}, {.10f, .05f}, {0, .09f}}, 10, MAT_PAINT, DARK, 0.4f);

    // --- 바닥의 소품 ---
    b.box({1.75f, .12f, -7.5f}, {2.95f, 1.12f, -5.7f}, MAT_PAINT, {0.05f, 0.17f, 0.11f}, 0.5f, -1);  // 쓰레기 수거함
    b.tilted({2.33f, 1.18f, -6.6f}, {.64f, .03f, .94f}, 0, 0, MAT_PAINT, {0.025f, 0.05f, 0.04f}, 0.4f);
    for (float z : {-7.3f, -5.9f}) for (float x : {1.95f, 2.8f}) b.ball({x, .07f, z}, .07f, MAT_PAINT, DARK);
    for (float y : {.45f, .8f}) b.trim({1.72f, y, -7.5f}, {1.76f, y + .05f, -5.7f}, MAT_PAINT, {0.05f, 0.17f, 0.11f}, 0.5f);
    trashBags(b, {2.45f, 0, -8.15f}, 5, 3);
    trashBags(b, {-2.75f, 0, -17.2f}, 4, 8);
    trashBags(b, {2.55f, 0, 3.6f}, 3, 6);
    crates(b, {-2.62f, 0, 2.35f}, 4, 0);
    crates(b, {-2.60f, 0, 1.85f}, 2, 1);
    crates(b, {2.72f, 0, -12.7f}, 3, 2);
    crates(b, {-2.6f, 0, -6.55f}, 3, 3);
    cartons(b, {-2.55f, 0, 6.6f}, 2);
    cartons(b, {2.5f, 0, -16.2f}, 5);
    cartons(b, {-2.75f, 0, -24.6f}, 7);
    trafficCone(b, {1.9f, 0, 3.3f});
    trafficCone(b, {-1.55f, 0, -25.1f});
    plantPot(b, {-2.72f, 0, 3.35f}, 1.0f, 1);
    plantPot(b, {2.78f, 0, 7.0f}, 1.2f, 2);
    plantPot(b, {2.78f, 0, 6.3f}, .9f, 3);
    plantPot(b, {-2.68f, 0, -12.9f}, 1.1f, 4);
    plantPot(b, {2.75f, 0, -19.0f}, 1.1f, 5);
    plantPot(b, {2.72f, 0, -19.7f}, .8f, 6);
    for (float x : {-2.62f, 2.42f}) b.trim({x, 0, -26}, {x + .22f, .012f, 10}, MAT_GRATE, {0.30f, 0.30f, 0.31f}, 0.6f);  // 배수로
    for (Vec3 p : {Vec3{.4f, 0, 2.6f}, Vec3{-.7f, 0, -11.5f}, Vec3{.9f, 0, -20.8f}}) {  // 맨홀
        b.lathe(p, {{.36f, 0}, {.36f, .012f}, {.31f, .016f}, {.30f, .008f}, {.22f, .008f}, {.21f, .016f}, {.12f, .016f}, {.11f, .008f}, {0, .008f}}, 26, MAT_METAL, {0.20f, 0.19f, 0.18f}, 0.8f);
    }
    for (int i = 0; i < 9; i++) b.trim({-1.7f + .377f * i, 2.42f, -26.06f}, {-1.34f + .377f * i, 3.1f, -26.0f}, MAT_SHUTTER, {0.34f, 0.35f, 0.37f}, 0.5f);  // 반쯤 올린 셔터

    // --- 비상계단, 배관, 전선 뭉치 ---
    Wall l1{b, {-3.0f, 0, 5.7f}, 0}, l2{b, {-3.3f, 0, -5.8f}, 0}, l3{b, {-2.9f, 0, -11.5f}, 0}, l4{b, {-3.2f, 0, -21.5f}, 0};
    Wall r1{b, {3.1f, 0, 6.5f}, 1}, r2{b, {2.9f, 0, -1}, 1}, r3{b, {3.2f, 0, -9.5f}, 1}, r4{b, {3.0f, 0, -20.5f}, 1};
    l1.fireEscape(2.1f, 3.75f, 2);
    r3.fireEscape(1.3f, 3.85f, 3);
    l4.fireEscape(1.0f, 4.0f, 3);
    r1.pipes(-3.2f, -2.55f, 3.3f, 2, 3);
    r2.pipes(-3.4f, 3.5f, 3.0f, 3, 5);
    l3.pipes(-3.8f, 3.9f, 3.45f, 3, 7);
    r4.pipes(-5.8f, 1.25f, 3.1f, 3, 9);
    l4.pipes(-4.9f, -1.35f, 2.95f, 3, 11);
    l1.tangle(3.3f, 2.75f, 9, 1);
    r2.tangle(.1f, 3.75f, 10, 2);
    l3.tangle(1.9f, 4.1f, 9, 3);
    r3.tangle(-3.4f, 3.2f, 9, 4);
    r4.tangle(-.9f, 3.7f, 8, 5);
    l4.tangle(-3.6f, 3.6f, 8, 6);
    cableBundle(b, {-2.9f, 4.7f, 4.4f}, {2.45f, 5.7f, 1.95f}, .35f, 1);
    cableBundle(b, {2.45f, 5.9f, 1.85f}, {-3.2f, 5.6f, -6.2f}, .55f, 2);
    cableBundle(b, {-2.45f, 6.3f, -14.6f}, {3.1f, 5.2f, -8.4f}, .5f, 3);
    cableBundle(b, {-2.45f, 6.0f, -14.7f}, {3.0f, 5.4f, -21.0f}, .5f, 4);
    bulbString(b, {-3.3f, 4.35f, -1.6f}, {2.9f, 4.5f, -2.2f}, .35f, 9);
    bulbString(b, {-2.9f, 4.75f, -13.2f}, {3.2f, 4.6f, -13.6f}, .40f, 9);
    bulbString(b, {-3.2f, 4.3f, -20.4f}, {3.0f, 4.4f, -20.9f}, .35f, 9);

    // --- 뒷문마다 쌓인 짐과 쓰레기 ---
    pallet(b, {-2.35f, 0, .55f});
    woodCrate(b, {-2.58f, .125f, .55f}, {.24f, .19f, .28f}, .08f);
    woodCrate(b, {-2.08f, .125f, .60f}, {.21f, .16f, .25f}, -.12f);
    woodCrate(b, {-2.38f, .505f, .55f}, {.22f, .15f, .22f}, .25f);
    tarpPile(b, {2.42f, 0, 4.55f}, {.78f, 1.10f, .72f}, {0.25f, 0.21f, 0.16f}, 2);
    tarpPile(b, {-2.35f, 0, -19.6f}, {.75f, .95f, .85f}, {0.16f, 0.19f, 0.15f}, 5);
    leaningPallet(b, {2.55f, 0, -3.6f}, 1.45f);
    leaningPallet(b, {-2.45f, 0, -13.7f}, -1.60f);
    leaningPallet(b, {2.62f, 0, -17.6f}, 1.60f);
    woodCrate(b, {2.42f, 0, -11.6f}, {.30f, .22f, .24f}, .2f);
    woodCrate(b, {2.50f, .44f, -11.6f}, {.22f, .16f, .20f}, -.25f);
    woodCrate(b, {-2.50f, 0, -25.3f}, {.32f, .26f, .28f}, .3f);
    cartons(b, {2.35f, 0, 2.75f}, 11);
    cartons(b, {-2.55f, 0, -9.0f}, 13);
    cartons(b, {2.35f, 0, -23.2f}, 15);
    trashBags(b, {-2.45f, 0, -10.2f}, 4, 21);
    trashBags(b, {2.45f, 0, -13.7f}, 4, 23);
    rubble(b, {2.25f, 0, 1.15f}, 13, 1);
    rubble(b, {-2.35f, 0, -15.5f}, 13, 2);
    rubble(b, {2.2f, 0, -4.6f}, 11, 3);
    rubble(b, {-2.3f, 0, -23.4f}, 12, 4);
    litter(b, {-2.6f, 0, -25.5f}, {2.5f, 0, 8.5f}, 95, 7);

    // --- 아크릴 간판: 주황 바탕에 초록과 파랑을 하나씩 ---
    b.boxSign(SIGN_BUNSIK, {2.50f, 4.15f, 2.75f}, 0.41f, 0.85f, 2, {1.0f, 0.20f, 0.012f}, 1.25f);
    b.boxSign(SIGN_YAKGUK, {-2.40f, 5.6f, -11.4f}, 0.43f, 0.90f, 2, {0.03f, 0.26f, 0.80f}, 1.5f);
    b.boxSign(SIGN_COFFEE, {2.45f, 5.7f, -16.6f}, 0.52f, 0.30f, 2, {0.08f, 0.62f, 0.10f}, 1.5f);

    // --- 거울 공과 유리 공 (받침대 위 조형물) ---
    b.box({-1.65f, 0, -15.9f}, {-0.95f, 0.45f, -15.2f}, MAT_CONCRETE, {0.36f, 0.35f, 0.34f});
    b.ball({-1.3f, 0.97f, -15.55f}, 0.52f, MAT_MIRROR, {0.95f, 0.95f, 0.97f});
    b.box({1.45f, 0, 0.15f}, {2.05f, 0.6f, 0.75f}, MAT_CONCRETE, {0.36f, 0.35f, 0.34f});
    b.ball({1.75f, 1.0f, .45f}, 0.40f, MAT_GLASS, {0.97f, 0.99f, 1.0f});
}

void buildPlaza(Builder& b) {
    // --- 광장을 둘러싼 건물 ---
    Style brick{MAT_BRICK, {0.40f, 0.20f, 0.15f}, .32f}, grey{MAT_CONCRETE, {0.38f, 0.37f, 0.36f}, .40f}, cream{MAT_PLASTER, {0.48f, 0.42f, 0.33f}, .42f};
    Style tall{MAT_TILE, {0.36f, 0.34f, 0.32f}, .45f, 3.8f, 2.4f, 1.5f, 1.5f, 3.0f};
    building(b, {-19, 0, -30}, {-9, 14, -27}, brick, 8, 111);
    building(b, {9, 0, -30}, {19, 12, -27}, brick, 8, 113);
    building(b, {-19, 0, -48}, {-11, 12.9f, -30}, cream, 1 | 8, 115);
    building(b, {-19, 0, -62}, {-10.6f, 9.8f, -48}, brick, 1 | 4, 117);
    building(b, {11, 0, -45}, {19, 10, -30}, grey, 2 | 8, 119);
    building(b, {10.7f, 0, -62}, {19, 15.4f, -45}, cream, 2 | 4, 121);
    building(b, {-19, 0, -68}, {19, 19.5f, -62}, tall, 4, 123);

    // --- 가운데 거울 조형물 ---
    for (int i = 0; i < 3; i++) {
        float w = 2.5f - i * .45f;
        b.box({-w, i * .15f, -46 - w}, {w, .15f + i * .15f, -46 + w}, MAT_STONE, {0.38f, 0.37f, 0.36f}, 0.55f);
    }
    b.ball({0, 2.05f, -46}, 1.6f, MAT_MIRROR, {0.95f, 0.95f, 0.97f});
    for (float x : {-2.02f, 2.02f}) b.glow({x, 0.31f, -46}, {0.03f, 0.012f, 1.9f}, 1, x < 0 ? ORANGE : CYAN, 8.0f);
    // 광장 바닥의 보도블록 띠와 경계석
    for (float x : {-10.2f, 7.4f}) b.box({x, 0, -61.8f}, {x + 2.8f, .07f, -30.2f}, MAT_PAVER, {0.40f, 0.36f, 0.33f}, 0.8f);
    for (float x : {-7.4f, 7.25f}) b.box({x, 0, -61.8f}, {x + .15f, .10f, -30.2f}, MAT_STONE, {0.44f, 0.43f, 0.42f}, 0.8f);

    // --- 왼쪽: 포장마차 세 채와 찻집 ---
    const Vec3 orange{0.62f, 0.17f, 0.03f}, blue{0.05f, 0.17f, 0.34f};
    for (int i = 0; i < 3; i++) foodStall(b, -7.6f, -35.5f - i * 5.0f, i == 1 ? blue : orange, i);
    Wall l1{b, {-11, 0, -39}, 0}, l2{b, {-10.6f, 0, -55}, 0};
    b.sign(SIGN_POCHA, {-10.92f, 4.0f, -40.7f}, 1.3f, 0.75f, 0, AMBER, 2.4f);
    l1.shutter(-6.5f, 2.8f, 2.6f, {0.32f, 0.33f, 0.34f});
    l1.shop(-2.8f, .7f, 3.0f, 1.7f, {1.0f, 0.70f, 0.40f}, .7f, 31);
    l1.door(0, 1.0f, 2.15f, {0.10f, 0.16f, 0.22f});
    l1.shop(3.2f, .7f, 3.0f, 1.7f, {0.85f, 0.94f, 1.0f}, .6f, 33);
    l1.shutter(7.0f, 2.8f, 2.6f, {0.26f, 0.32f, 0.30f});
    l1.downpipe(-4.8f, 12.6f);
    l1.meters(1.0f, 1.6f, 3);
    b.boxSign(SIGN_COFFEE, {-10.48f, 3.35f, -54.5f}, 1.2f, 0.45f, 0, {0.10f, 0.30f, 0.18f}, 1.6f);
    l2.shop(-.5f, .55f, 4.6f, 2.0f, {1.0f, 0.72f, 0.42f}, 1.15f, 41);
    l2.door(3.0f, 1.0f, 2.2f, {0.14f, 0.09f, 0.05f});
    awning(l2, -.5f, 3.15f, 5.2f, 1.3f, {0.05f, 0.20f, 0.12f});
    for (float z : {-53.2f, -55.8f}) {  // 야외 탁자
        b.lathe({-8.5f, .07f, z}, {{.22f, 0}, {.05f, .04f}, {.03f, .62f}, {.05f, .66f}, {.40f, .67f}, {.41f, .69f}, {.40f, .71f}, {0, .71f}}, 20, MAT_WOOD, WOOD * 1.4f, 0.5f);
        b.block({-8.8f, 0, z - .3f}, {-8.2f, .78f, z + .3f});
        bowl(b, {-8.45f, .78f, z - .1f}, .05f, {0.62f, 0.60f, 0.56f});
        for (float k : {-1.0f, 1.0f}) stool(b, {-8.5f, .07f, z + k * .72f}, WOOD);
        plantPot(b, {-10.1f, .07f, z + 1.5f}, 1.5f, (int)-z);
    }

    // --- 오른쪽: 오락실과 자판기 ---
    Wall r1{b, {11, 0, -37.5f}, 1}, r2{b, {10.7f, 0, -53.5f}, 1};
    b.sign(SIGN_ORAKSIL, {10.92f, 4.5f, -37.5f}, 2.0f, 0.80f, 0, ORANGE, 2.4f);
    r1.shop(0, .45f, 5.4f, 2.1f, {0.62f, 0.62f, 1.0f}, 1.1f, 51);
    r1.door(-4.2f, 1.0f, 2.2f, {0.18f, 0.05f, 0.09f});
    r1.shutter(5.4f, 2.8f, 2.6f, {0.32f, 0.32f, 0.35f});
    const Vec3 screens[] = {CYAN, AMBER, GREEN};
    for (int i = 0; i < 3; i++) {  // 오락기: 비스듬한 조작판과 화면
        float x = -1.9f + i * 1.9f;
        Vec3 c = i == 1 ? Vec3{0.32f, 0.03f, 0.10f} : Vec3{0.04f, 0.05f, 0.22f};
        r1.box({x - .36f, .07f, .75f}, {x + .36f, .85f, 1.40f}, MAT_PAINT, c, 0.4f, 0, true);
        r1.box({x - .36f, .85f, .75f}, {x + .36f, 1.85f, 1.05f}, MAT_PAINT, c, 0.4f, 0, true);
        for (float k : {-.36f, .33f}) r1.box({x + k, .85f, 1.05f}, {x + k + .03f, 1.85f, 1.32f}, MAT_PAINT, c, 0.4f);
        r1.box({x - .36f, 1.62f, 1.05f}, {x + .36f, 1.85f, 1.32f}, MAT_PAINT, c, 0.4f);
        r1.light({x, 1.25f, 1.07f}, {.30f, .25f, .012f}, MAT_AD, (screens[i] * .5f + Vec3{.5f, .5f, .5f}) * 2.4f, (screens[i] * .5f + Vec3{.3f, .3f, .3f}) * 1.1f, 61.0f + i * 3);
        r1.light({x, 1.74f, 1.33f}, {.32f, .08f, .008f}, MAT_AD, screens[i] * 2.5f, screens[i] * 1.2f, 70.0f + i);
        r1.tube({x - .15f, .85f, 1.25f}, {x - .15f, .95f, 1.26f}, .010f, MAT_METAL, STEEL);
        b.ball(r1.at({x - .15f, .97f, 1.26f}), .025f, MAT_PAINT, {0.6f, 0.03f, 0.03f});
        for (int k = 0; k < 4; k++) b.ball(r1.at({x + .02f + .07f * k, .853f, 1.24f}), .018f, MAT_PAINT, k % 2 ? Vec3{0.6f, 0.5f, 0.05f} : Vec3{0.05f, 0.4f, 0.5f});
        stool(b, r1.at({x, .07f, 1.85f}), DARK);
    }
    r2.vending(-4.0f, {0.50f, 0.04f, 0.04f}, 14);
    r2.vending(-2.95f, {0.04f, 0.12f, 0.38f}, 19);
    r2.shop(.9f, .7f, 3.4f, 1.7f, {1.0f, 0.78f, 0.50f}, .6f, 57);
    r2.shutter(5.6f, 3.0f, 2.6f, {0.36f, 0.30f, 0.26f});
    r2.downpipe(3.4f, 15);

    // --- 끝 벽: 편의점, 커다란 달 간판 ---
    Wall end{b, {0, 0, -62}, 2};
    b.sign(SIGN_MOON, {0, 9.0f, -61.90f}, 2.6f, 2.6f, 2, {1.0f, 0.62f, 0.20f}, 1.1f);
    end.shop(-4.6f, .25f, 5.6f, 2.3f, {0.88f, 0.96f, 1.0f}, 1.35f, 63);
    end.box({-7.6f, 2.62f, 0}, {-1.6f, 3.45f, .22f}, MAT_PAINT, {0.05f, 0.30f, 0.17f}, 0.4f);
    b.boxSign(SIGN_24H, {-4.6f, 3.04f, -61.72f}, 0.9f, 0.38f, 2, {0.06f, 0.42f, 0.22f}, 1.9f);
    end.shutter(3.6f, 3.4f, 2.7f, {0.36f, 0.37f, 0.39f});
    end.door(6.6f, 1.0f, 2.2f, {0.26f, 0.09f, 0.06f});
    for (int i = 0; i < 4; i++) end.poster(.2f + (i % 2) * .62f, 1.05f + (i / 2) * .85f, .56f, .78f, 80.0f + i);

    // --- 화분에 심은 나무, 벤치, 가로등, 머리 위의 전구 줄 ---
    int seed = 40;
    for (float x : {-4.6f, 4.6f})
        for (float z : {-38.5f, -53.5f}) {
            for (float k : {-.62f, .54f}) {
                b.box({x + k, 0, z - .62f}, {x + k + .08f, 0.5f, z + .62f}, MAT_CONCRETE, {0.36f, 0.35f, 0.34f}, 0.7f);
                b.box({x - .54f, 0, z + k}, {x + .54f, 0.5f, z + k + .08f}, MAT_CONCRETE, {0.36f, 0.35f, 0.34f}, 0.7f);
            }
            b.box({x - .54f, 0, z - .54f}, {x + .54f, 0.42f, z + .54f}, MAT_GRAVEL, {0.18f, 0.13f, 0.09f}, 0.9f);
            tree(b, {x, .42f, z}, 0.92f, 1, {0.75f, 0.95f, 0.60f}, seed++);
        }
    for (float x : {-3.9f, 3.9f}) for (float z : {-44.6f, -47.4f}) bench(b, {x, 0, z}, true);
    streetLamp(b, {-6.9f, 0, -50.6f}, 4.6f, {.7f, 0, 0});
    streetLamp(b, {6.7f, 0, -42.5f}, 4.6f, {-.7f, 0, 0});
    for (float z : {-36.0f, -42.0f, -50.0f, -56.0f}) {
        b.wire({-11, 6.2f, z}, {11, 6.4f, z - 1.5f}, 1.2f, 10);
        for (int i = 1; i < 14; i++) {  // 작은 전구는 보이기만 하고 조명으로 계산하지 않습니다.
            float t = i / 14.0f;
            Vec3 p{-11 + 22 * t, 6.2f + .2f * t - 1.2f * 4 * t * (1 - t), z - 1.5f * t};
            b.tube(p, p - Vec3{0, .05f, 0}, .017f, MAT_PAINT, DARK);
            b.ball(p - Vec3{0, .10f, 0}, 0.042f, MAT_LAMP, {0.42f, 0.24f, 0.10f});
        }
    }
    trashBags(b, {9.6f, .07f, -46.0f}, 4, 12);
    crates(b, {-9.6f, .07f, -48.8f}, 4, 1);
    cartons(b, {8.8f, .07f, -60.6f}, 9);
    trafficCone(b, {2.2f, 0, -31.6f});
}

// 날아올랐을 때 보이는 바깥 도시
void buildSkyline(Builder& b) {
    const float city[][5] = {{-26, 22, 8, 12, 24}, {-24, 4, 6, 9, 16}, {-25, -16, 7, 9, 30}, {-29, -40, 6, 11, 22}, {-28, -66, 7, 10, 34},
                             {26, 20, 8, 11, 18}, {24, 0, 6, 8, 27}, {25, -20, 7, 9, 15}, {29, -42, 6, 10, 31}, {28, -68, 7, 11, 20},
                             {-10, 27, 7, 6, 21}, {9, 28, 8, 7, 29}, {-9, -82, 9, 7, 26}, {11, -84, 8, 8, 36}};
    int i = 0;
    for (const float* c : city) {
        Vec3 color = i % 3 == 0 ? Vec3{0.34f, 0.31f, 0.28f} : i % 3 == 1 ? Vec3{0.26f, 0.28f, 0.31f} : Vec3{0.30f, 0.24f, 0.21f};
        b.box({c[0] - c[2], 0, c[1] - c[3]}, {c[0] + c[2], c[4], c[1] + c[3]}, MAT_WINDOWS, color);
        b.box({c[0] - c[2] * .4f, c[4], c[1] - c[3] * .3f}, {c[0] + c[2] * .2f, c[4] + 2.6f, c[1] + c[3] * .2f}, MAT_CONCRETE, color);
        waterTank(b, {c[0] + c[2] * .55f, c[4], c[1] + c[3] * .4f}, 1.1f, {0.05f, 0.16f, 0.34f});
        if (i % 3 == 0) b.ball({c[0], c[4] + 5.6f, c[1]}, .16f, MAT_LAMP, {1.0f, 0.03f, 0.02f});
        if (i % 3 == 0) b.tube({c[0], c[4], c[1]}, {c[0], c[4] + 5.5f, c[1]}, .05f, MAT_METAL, STEEL);
        i++;
    }
}

}  // namespace

Scene buildAlley() {
    Builder b;
    alleyWalls(b);
    alleyProps(b);
    buildPlaza(b);
    buildSkyline(b);
    Environment& e = b.s.env;
    e.skyLow = {0.105f, 0.042f, 0.018f};
    e.skyHigh = {0.026f, 0.013f, 0.011f};
    e.wet = 1;
    e.haze = 0.00012f;
    e.fog = 0.027f;
    e.ambient = {0.060f, 0.028f, 0.012f};
    e.photos = true;
    e.age = 1;
    e.ao = 0.75f;
    e.grade = 0.8f;
    e.fogStart = 5;
    e.fogColor = {0.075f, 0.030f, 0.010f};
    e.exposure = 2.0f;
    e.lo = {-34, 0, -88};
    e.hi = {34, 42, 32};
    return b.finish();
}