#include "scene_builder.h"

// 지하철역 (실내). 가운데 승강장(윗면 1.1m), 왼쪽 선로에 문을 연 열차, 오른쪽은 빈 선로.
// z = -19쯤의 계단을 오르면 위층 대합실로 이어집니다.
namespace {

const Vec3 STEEL{0.56f, 0.58f, 0.61f}, DARK{0.03f, 0.03f, 0.034f}, COOL{0.82f, 0.93f, 1.0f}, WARM{1.0f, 0.72f, 0.42f};
const Vec3 CYAN{0.08f, 0.75f, 1.0f}, GREEN{0.12f, 1.0f, 0.42f}, PINK{1.0f, 0.10f, 0.42f}, SLAB{0.34f, 0.34f, 0.34f};
constexpr float FLOOR = 1.1f, CEILING = 5.6f, UPPER = 6.1f;

// 뒤에서 비추는 광고판. 테두리와 함께 벽에 붙입니다.
void adBoard(const Wall& w, float x, float y, float halfW, float halfH, float power, float seed) {
    const float t = .06f;
    w.box({x - halfW - t, y - halfH - t, 0}, {x + halfW + t, y + halfH + t, .07f}, MAT_METAL, STEEL * .8f, 0.5f);
    w.light({x, y, .075f}, {halfW, halfH, .012f}, MAT_AD, Vec3{1.0f, 0.97f, 0.92f} * power, Vec3{0.62f, 0.60f, 0.56f} * power, seed);
}
// 천장에 매단 형광등 기구
void tubeLight(Builder& b, Vec3 p, float half, Vec3 color, float power) {
    b.trim(p + Vec3{-.15f, .03f, -half - .08f}, p + Vec3{.15f, .10f, half + .08f}, MAT_PAINT, {0.50f, 0.50f, 0.49f}, 0.5f);
    b.glow(p, {.09f, .028f, half}, 1, color, power);
    for (float k : {-.8f, .8f}) b.tube(p + Vec3{0, .1f, k * half}, {p.x, CEILING, p.z + k * half}, .010f, MAT_METAL, STEEL * .6f);
}

// 열차 한 칸. 승강장 쪽(+x)에 문 네 개가 열려 있어 안으로 들어갈 수 있습니다.
void trainCar(Builder& b, float z0, int seed) {
    const float x0 = -8.55f, x1 = -5.3f, len = 20, z1 = z0 + len, mid = (x0 + x1) / 2;
    const Vec3 body{0.66f, 0.67f, 0.68f}, line{0.02f, 0.27f, 0.15f}, seat{0.05f, 0.14f, 0.30f}, lining{0.56f, 0.55f, 0.51f};
    // 차체 바닥과 아래쪽 장치
    b.box({x0, 0.92f, z0}, {x1, FLOOR, z1}, MAT_PAINT, {0.12f, 0.12f, 0.13f}, 0.5f);
    b.box({x0 + .05f, FLOOR, z0 + .05f}, {x1 - .05f, FLOOR + .02f, z1 - .05f}, MAT_TERRAZZO, {0.25f, 0.25f, 0.26f}, 1.1f);
    for (float z : {z0 + 3, z1 - 3}) {  // 바퀴
        b.box({x0 + .4f, .42f, z - 1.4f}, {x1 - .4f, .80f, z + 1.4f}, MAT_PAINT, {0.07f, 0.065f, 0.06f}, 0.8f);
        for (float dz : {-1.0f, 1.0f})
            for (float x : {-7.7f, -6.2f}) {
                b.tube({x - .05f, .58f, z + dz}, {x + .05f, .58f, z + dz}, .40f, MAT_METAL, STEEL * .5f);
            }
    }
    for (int i = 0; i < 4; i++) b.box({x0 + .25f, .35f + .1f * (i % 2), z0 + 5.6f + i * 2.3f}, {x1 - .25f, .92f, z0 + 7.4f + i * 2.3f}, MAT_PAINT, {0.10f, 0.10f, 0.105f}, 0.7f);
    // 둥근 지붕
    b.surface([&](float u, float v) {
        float a = 3.1415927f * u;
        return Vec3{mid + (x1 - x0) * .5f * std::copysign(std::pow(std::fabs(std::cos(a)), .55f), std::cos(a)), 3.42f + .46f * std::pow(std::max(std::sin(a), 0.0f), .8f), z0 + len * v};
    }, 16, 1, MAT_PAINT, body * .75f, 0.6f);
    b.block({x0, 3.45f, z0}, {x1, 3.86f, z1});
    b.trim({x0 + .06f, 3.42f, z0}, {x1 - .06f, 3.46f, z1}, MAT_PAINT, lining, 0.5f);
    for (float z : {z0 + 5, z1 - 5}) {
        b.box({x0 + .7f, 3.85f, z - 1.6f}, {x1 - .7f, 4.10f, z + 1.6f}, MAT_PAINT, body * .6f, 0.6f);
        for (int i = 0; i < 9; i++) b.trim({x0 + .68f, 3.92f, z - 1.4f + i * .33f}, {x1 - .68f, 4.02f, z - 1.28f + i * .33f}, MAT_PAINT, DARK, 0.6f);
    }
    for (float x : {x0, x1 - .08f}) {
        bool open = x > -7;
        const float in = open ? -1.0f : 1.0f, face = open ? x : x + .08f, out = open ? x1 : x0;  // 안쪽 방향, 안쪽 면, 바깥 면
        auto skin = [&](float y0, float a, float y1, float c, int m, Vec3 color) { b.box({x, y0, a}, {x + .08f, y1, c}, m, color, 0.75f); };
        for (int i = 0; i <= 4; i++) {
            float a = i == 0 ? z0 : z0 + i * 5 - 1.8f, c = i == 4 ? z1 : z0 + i * 5 + 1.8f;
            skin(.95f, a, 1.95f, c, MAT_METAL, body);
            skin(2.90f, a, 3.45f, c, MAT_METAL, body);
            skin(1.95f, a, 2.90f, a + .22f, MAT_METAL, body);
            skin(1.95f, c - .22f, 2.90f, c, MAT_METAL, body);
            b.trim({out - .006f, 1.62f, a}, {out + .006f, 1.80f, c}, MAT_PAINT, line, 0.4f);
            b.trim({out - .006f, 1.55f, a}, {out + .006f, 1.58f, c}, MAT_PAINT, {0.55f, 0.40f, 0.05f}, 0.4f);
            // 창틀 고무와 안쪽 마감
            for (float y : {1.93f, 2.88f}) b.trim({x - .01f, y, a + .2f}, {x + .09f, y + .04f, c - .2f}, MAT_PAINT, DARK, 0.5f);
            for (float z : {a + .20f, c - .24f}) b.trim({x - .01f, 1.95f, z}, {x + .09f, 2.9f, z + .04f}, MAT_PAINT, DARK, 0.5f);
            b.trim({std::min(face, face + in * .012f), FLOOR, a}, {std::max(face, face + in * .012f), 1.93f, c}, MAT_PAINT, lining, 0.5f);
            if (c - a < 1) continue;
            // 긴 의자: 앉는 면, 등받이, 양끝 칸막이
            float s0 = a + .28f, s1 = c - .28f;
            b.surface([&](float u, float v) {
                float t = v * 2, k = t < 1 ? t : 1, up = t < 1 ? 0 : t - 1;
                return Vec3{face + in * (.52f - .40f * k + .03f * std::sin(k * 3.1f) - .07f * up), FLOOR + .42f - .05f * std::sin(k * 1.57f) + .50f * up, s0 + (s1 - s0) * u};
            }, 1, 10, MAT_FABRIC, seat, 0.9f);
            b.block({std::min(face, face + in * .5f), FLOOR, s0}, {std::max(face, face + in * .5f), FLOOR + .42f, s1});
            b.trim({std::min(face + in * .06f, face + in * .44f), FLOOR + .06f, s0}, {std::max(face + in * .06f, face + in * .44f), FLOOR + .36f, s1}, MAT_METAL, STEEL * .7f, 0.6f);
            for (float z : {s0, s1}) {
                b.path({{face + in * .50f, FLOOR + .02f, z}, {face + in * .50f, 2.6f, z}, {face + in * .30f, 3.42f, z}}, .016f, MAT_METAL, STEEL);
                b.tube({face + in * .50f, FLOOR + .85f, z}, {face + in * .04f, FLOOR + .85f, z}, .013f, MAT_METAL, STEEL);
            }
            // 짐 선반과 손잡이
            for (int k = 0; k < 3; k++) b.tube({face + in * (.10f + .11f * k), 2.98f, s0}, {face + in * (.10f + .11f * k), 2.98f, s1}, .009f, MAT_METAL, STEEL);
            b.tube({face + in * .62f, 3.05f, s0 - .1f}, {face + in * .62f, 3.05f, s1 + .1f}, .014f, MAT_METAL, STEEL);
            for (int k = 0; k < 7; k++) {
                float z = s0 + .2f + k * (s1 - s0 - .4f) / 6;
                Vec3 top{face + in * .62f, 3.05f, z}, ring{face + in * .62f, 2.74f, z};
                b.trim(top + Vec3{-.006f, -.24f, -.014f}, top + Vec3{.006f, 0, .014f}, MAT_FABRIC, {0.40f, 0.40f, 0.38f}, 0.8f);
                Vec3 prev = ring + Vec3{0, .055f, 0};
                for (int q = 1; q <= 6; q++) {
                    float t = q * 1.0472f;
                    Vec3 p = ring + Vec3{0, .055f * std::cos(t), .055f * std::sin(t)};
                    b.tube(prev, p, .009f, MAT_PAINT, {0.62f, 0.60f, 0.55f});
                    prev = p;
                }
            }
            b.s.boxes.push_back({{face + in * .05f, 3.17f, (a + c) / 2}, {.012f, .13f, 1.2f}, MAT_AD, {0.8f, 0.78f, 0.74f}, .5f, (float)(seed * 9 + i * 2 + open), -1, false});  // 창 위의 광고
        }
        for (int i = 0; i < 4; i++) {
            float c = z0 + 2.5f + i * 5;
            skin(3.12f, c - .7f, 3.45f, c + .7f, MAT_METAL, body);
            for (float k : {-1.0f, 1.0f}) {  // 문짝. 열린 쪽은 벽 바깥으로 밀려나 있습니다.
                float m = open ? c + k * 1.05f : c + k * .35f, px = open ? out + .012f : x + .02f;
                b.box({px, FLOOR, m - .345f}, {px + .035f, 1.88f, m + .345f}, MAT_METAL, body * .95f, 0.75f, 0, !open);
                b.box({px, 2.78f, m - .345f}, {px + .035f, 3.12f, m + .345f}, MAT_METAL, body * .95f, 0.75f, 0, !open);
                b.box({px + .008f, 1.88f, m - .27f}, {px + .026f, 2.78f, m + .27f}, MAT_PANE, {0, 0, 0}, 0.3f, 3, !open);
                for (float e : {-.345f, .27f}) b.box({px, 1.88f, m + e}, {px + .035f, 2.78f, m + e + .075f}, MAT_METAL, body * .95f, 0.75f, 0, !open);
                b.tube({face + in * .08f, FLOOR + .5f, c + k * .74f}, {face + in * .08f, 3.0f, c + k * .74f}, .015f, MAT_METAL, STEEL);
            }
            b.trim({std::min(x1 - .16f, x1 + .05f), FLOOR, c - .7f}, {x1 + .05f, FLOOR + .025f, c + .7f}, MAT_PAINT, {0.55f, 0.38f, 0.03f}, 0.6f);
            // 문 위의 안내 화면
            b.s.boxes.push_back({{face + in * .03f, 3.27f, c}, {.012f, .09f, .42f}, MAT_AD, {0.9f, 0.95f, 1.0f}, .5f, (float)(2 + i), -1, false});
        }
    }
    for (int i = 1; i < 4; i++) b.tube({mid, FLOOR, z0 + i * 5}, {mid, 3.45f, z0 + i * 5}, 0.019f, MAT_METAL, STEEL);
    // 칸과 칸 사이
    for (float z : {z0, z1 - .1f}) {
        b.box({x0, .95f, z}, {-7.6f, 3.45f, z + .1f}, MAT_PAINT, lining, 0.5f);
        b.box({-6.3f, .95f, z}, {x1, 3.45f, z + .1f}, MAT_PAINT, lining, 0.5f);
        b.box({-7.6f, 3.05f, z}, {-6.3f, 3.45f, z + .1f}, MAT_PAINT, lining, 0.5f);
        for (float x : {-7.62f, -6.34f}) b.trim({x, FLOOR, z - .02f}, {x + .06f, 3.05f, z + .12f}, MAT_METAL, STEEL * .8f, 0.5f);
        b.trim({-7.45f, 3.12f, z - .015f}, {-6.45f, 3.32f, z + .115f}, MAT_PAINT, DARK, 0.4f);
    }
    for (float z : {z0 + 5, z0 + 15}) {
        b.trim({mid - .20f, 3.40f, z - 3.9f}, {mid + .20f, 3.43f, z + 3.9f}, MAT_PAINT, lining * .9f, 0.5f);
        b.glow({mid, 3.385f, z}, {0.12f, 0.02f, 3.6f}, 1, COOL, 3.6f);
    }
}

void track(Builder& b, float x) {
    for (int i = 0; i < 118; i++) {  // 침목
        float z = -47.5f + i * .81f;
        b.trim({x - 1.25f, .0f, z - .12f}, {x + 1.25f, .065f, z + .12f}, MAT_CONCRETE, {0.24f, 0.22f, 0.20f}, 0.9f);
        for (float dx : {-.86f, -.64f, .64f, .86f}) b.trim({x + dx - .05f, .06f, z - .06f}, {x + dx + .05f, .095f, z + .06f}, MAT_PAINT, {0.12f, 0.08f, 0.06f}, 0.8f);
    }
    for (float dx : {-.75f, .75f}) {  // 레일: 바닥판, 허리, 반짝이는 머리
        b.trim({x + dx - .07f, .065f, -48}, {x + dx + .07f, .08f, 48}, MAT_PAINT, {0.16f, 0.10f, 0.07f}, 0.8f);
        b.trim({x + dx - .012f, .08f, -48}, {x + dx + .012f, .17f, 48}, MAT_PAINT, {0.16f, 0.10f, 0.07f}, 0.8f);
        b.trim({x + dx - .036f, .165f, -48}, {x + dx + .036f, .205f, 48}, MAT_METAL, STEEL, 0.5f);
    }
}

void ceilingServices(Builder& b) {
    // 콘크리트 보, 환풍관, 배관, 전선 받침
    for (int i = 0; i < 13; i++) {
        float z = -45 + i * 7.0f + .5f;
        if (z > -27 && z < -19) continue;
        b.box({-10, CEILING - .34f, z - .2f}, {10, CEILING, z + .2f}, MAT_CONCRETE, SLAB * .95f, 0.9f);
    }
    for (float x : {-1.35f, 1.35f}) {  // 네모난 환풍관과 이음매
        b.box({x - .38f, 4.80f, -16.5f}, {x + .38f, 5.24f, 31.5f}, MAT_METAL, STEEL * .75f, 1.0f, 0, true);
        for (float z = -15.5f; z < 31; z += 2.4f) b.trim({x - .41f, 4.77f, z}, {x + .41f, 5.27f, z + .05f}, MAT_METAL, STEEL * .65f, 0.8f);
        for (float z = -13.0f; z < 30; z += 7.2f) b.trim({x - .22f, 4.775f, z}, {x + .22f, 4.80f, z + .44f}, MAT_GRATE, {0.4f, 0.4f, 0.4f}, 0.6f);
    }
    const Vec3 pipes[] = {{0.42f, 0.05f, 0.035f}, {0.36f, 0.36f, 0.34f}, {0.36f, 0.36f, 0.34f}, {0.10f, 0.20f, 0.28f}};
    for (float side : {-1.0f, 1.0f}) {
        for (int i = 0; i < 4; i++) {
            float x = side * (4.0f + i * .19f), y = 5.10f - (i == 0 ? .02f : 0);
            b.tube({x, y, -32}, {x, y, 32}, i ? .045f : .062f, MAT_PAINT, pipes[i]);
        }
        for (float z = -30; z < 32; z += 3.5f) {
            b.trim({side * 4.29f - .42f, 5.00f, z - .02f}, {side * 4.29f + .42f, 5.03f, z + .02f}, MAT_METAL, STEEL * .5f, 0.8f);
            for (float k : {-.40f, .40f}) b.tube({side * 4.29f + k, 5.0f, z}, {side * 4.29f + k, CEILING, z}, .008f, MAT_METAL, STEEL * .5f);
        }
        // 벽을 따라가는 굵은 전선들
        for (int i = 0; i < 5; i++) b.tube({side * 9.93f, 4.55f + i * .085f, -47.5f}, {side * 9.93f, 4.55f + i * .085f, 47.5f}, .030f, MAT_PAINT, i == 2 ? Vec3{0.32f, 0.10f, 0.03f} : DARK);
        for (float z = -46; z < 47; z += 2.6f) b.trim({side * 9.93f - .07f, 4.48f, z}, {side * 9.93f + .07f, 4.98f, z + .04f}, MAT_METAL, STEEL * .5f, 0.8f);
    }
    // 감시 카메라와 스피커
    for (float z : {-14.0f, 7.5f, 21.5f}) {
        b.tube({2.45f, 5.2f, z}, {2.45f, 4.72f, z}, .018f, MAT_PAINT, {0.5f, 0.5f, 0.5f});
        b.tilted({2.45f, 4.66f, z + .06f}, {.055f, .05f, .14f}, .3f, .3f, MAT_PAINT, {0.62f, 0.62f, 0.60f}, 0.4f);
        b.lathe({-2.45f, 4.74f, z}, {{.13f, 0}, {.12f, .05f}, {.05f, .12f}, {0, .13f}}, 16, MAT_PAINT, {0.55f, 0.55f, 0.53f}, 0.5f);
    }
}

void kiosk(Builder& b) {
    const Vec3 green{0.05f, 0.15f, 0.12f};
    const float z0 = 9.2f, z1 = 11.6f;
    b.box({-1.4f, FLOOR, z0}, {1.4f, 1.95f, z1}, MAT_PAINT, green, 0.5f);
    for (float x : {-1.4f, 1.3f}) for (float z : {z0, z1 - .1f}) b.box({x, 1.95f, z}, {x + .1f, 3.6f, z + .1f}, MAT_PAINT, green, 0.5f);
    for (float x : {-1.38f, 1.34f}) b.box({x, 1.95f, z0 + .1f}, {x + .04f, 3.6f, z1 - .1f}, MAT_PAINT, green, 0.5f);
    b.box({-1.65f, 3.6f, z0 - .35f}, {1.65f, 3.95f, z1 + .35f}, MAT_PAINT, {0.40f, 0.07f, 0.04f}, 0.5f);
    b.block({-1.4f, 1.9f, z0}, {1.4f, 3.7f, z1});
    for (float k : {-1.0f, 1.0f}) {
        Wall w{b, {0, 0, k < 0 ? z0 : z1}, k < 0 ? 3 : 2};
        w.light({0, 2.80f, -.06f}, {1.28f, .78f, .02f}, MAT_SHOP, Vec3{1.0f, 0.78f, 0.52f} * 1.0f, Vec3{1.0f, 0.70f, 0.42f} * .9f, k < 0 ? 71.0f : 74.0f);
        w.box({-1.5f, 1.95f, -.05f}, {1.5f, 2.01f, .30f}, MAT_WOOD, {0.34f, 0.20f, 0.10f}, 0.5f);
        for (int i = 0; i < 6; i++) {  // 앞에 꽂힌 잡지
            w.box({-1.25f + i * .44f, 1.35f, .02f}, {-.92f + i * .44f, 1.80f, .035f}, MAT_POSTER, {0.75f, 0.73f, 0.68f}, 0.4f, 90.0f + i * 3 + k);
        }
        for (float y : {1.33f, 1.52f}) w.tube({-1.3f, y, .06f}, {1.3f, y, .06f}, .008f, MAT_METAL, STEEL);
        bottles(b, w.at({-1.3f, 2.01f, .14f}), {.09f * (k < 0 ? -1 : 1), 0, 0}, 6, 3);
        for (int i = 0; i < 4; i++) w.box({-.2f + i * .28f, 2.01f, .06f}, {.03f + i * .28f, 2.09f + .03f * (i % 3), .24f}, MAT_POSTER, {0.8f, 0.7f, 0.6f}, 0.5f, 60.0f + i);
    }
    b.boxSign(SIGN_COFFEE, {0, 4.28f, z0 - .2f}, 0.86f, 0.32f, 2, {0.95f, 0.80f, 0.55f}, 1.3f);
}

void platformBench(Builder& b, float z) {
    for (int i = 0; i < 4; i++) {  // 낱개로 나뉜 플라스틱 의자
        float c = z - .95f + i * .63f;
        b.surface([&](float u, float v) {
            float w = (u - .5f) * 2, t = v * 2, k = t < 1 ? t : 1, up = t < 1 ? 0 : t - 1;
            return Vec3{.24f - .40f * k - .10f * up, FLOOR + .43f - .04f * std::sin(k * 1.57f) * (1 - w * w) + .40f * up, c + .27f * w * (1 - .12f * up * up)};
        }, 6, 10, MAT_PAINT, {0.10f, 0.22f, 0.30f}, 0.45f);
    }
    b.tube({.02f, FLOOR + .34f, z - 1.25f}, {.02f, FLOOR + .34f, z + 1.25f}, .03f, MAT_METAL, STEEL);
    for (float dz : {-1.0f, 1.0f}) {
        b.tube({.02f, FLOOR, z + dz}, {.02f, FLOOR + .34f, z + dz}, .028f, MAT_METAL, STEEL);
        b.trim({-.22f, FLOOR, z + dz - .04f}, {.26f, FLOOR + .025f, z + dz + .04f}, MAT_METAL, STEEL, 0.6f);
    }
    b.block({-.22f, FLOOR, z - 1.25f}, {.26f, FLOOR + .43f, z + 1.25f});
}

void trashBin(Builder& b, Vec3 p, Vec3 c) {
    b.lathe(p, {{.19f, 0}, {.20f, .03f}, {.20f, .62f}, {.22f, .64f}, {.22f, .69f}, {.14f, .72f}, {.13f, .66f}, {0, .60f}}, 20, MAT_METAL, STEEL, 0.7f);
    b.lathe(p, {{.203f, .30f}, {.203f, .48f}}, 20, MAT_PAINT, c, 0.5f);
    b.block(p + Vec3{-.17f, 0, -.17f}, p + Vec3{.17f, .7f, .17f});
}

void upstairs(Builder& b) {
    const Vec3 hall{0.42f, 0.40f, 0.36f}, wall{0.58f, 0.54f, 0.47f};
    b.box({-8, UPPER, -19.5f}, {8, UPPER + .01f, -14}, MAT_TERRAZZO, hall, 0.8f);  // 바닥은 계단 구멍을 피해 네 조각
    b.box({-8, UPPER, -44}, {8, UPPER + .01f, -26.4f}, MAT_TERRAZZO, hall, 0.8f);
    b.box({-8, UPPER, -26.4f}, {-2.05f, UPPER + .01f, -19.5f}, MAT_TERRAZZO, hall, 0.8f);
    b.box({2.05f, UPPER, -26.4f}, {8, UPPER + .01f, -19.5f}, MAT_TERRAZZO, hall, 0.8f);
    b.trim({-.15f, UPPER + .01f, -40}, {.15f, UPPER + .016f, -26.6f}, MAT_TACTILE, {0.58f, 0.40f, 0.05f}, 0.8f);
    for (float x : {-9.0f, 8.0f}) b.box({x, UPPER, -45}, {x + 1, 9.6f, -13}, MAT_TILE, wall, 0.8f);
    for (float z : {-45.0f, -14.0f}) b.box({-8, UPPER, z}, {8, 9.6f, z + 1}, MAT_TILE, wall, 0.8f);
    for (float x : {-8.0f, 7.97f}) b.trim({x, UPPER, -44}, {x + .03f, UPPER + .22f, -14}, MAT_STONE, {0.10f, 0.10f, 0.11f}, 0.5f);
    b.box({-9, 9.6f, -45}, {9, 10, -13}, MAT_CONCRETE, SLAB);
    for (int i = 0; i < 25; i++) b.trim({-8, 9.48f, -44 + i * 1.2f}, {8, 9.53f, -42.9f + i * 1.2f}, MAT_PAINT, {0.52f, 0.51f, 0.48f}, 0.7f);  // 천장 금속판
    for (float z : {-39.2f, -31.4f, -23.0f, -17.0f})
        for (float x : {-4.5f, 4.5f}) b.glow({x, 9.46f, z}, {1.6f, 0.02f, 0.12f}, 1, WARM, 8.0f);
    for (float x : {-5.2f, 5.2f}) for (float z : {-37.0f, -28.5f}) {
        b.lathe({x, UPPER, z}, {{.44f, 0}, {.44f, .25f}, {.38f, .27f}, {.38f, 3.4f}}, 24, MAT_PLASTER, wall, 0.5f);
        b.block({x - .36f, UPPER, z - .36f}, {x + .36f, 9.6f, z + .36f});
    }
    // 개찰구: 둥근 앞머리, 카드 대는 곳, 날개문
    for (int i = 0; i < 6; i++) {
        float x = -4.5f + i * 1.8f;
        b.box({x - .14f, UPPER, -34.1f}, {x + .14f, UPPER + .96f, -32.7f}, MAT_METAL, STEEL, 0.6f);
        for (float z : {-34.1f, -32.7f}) b.tube({x, UPPER + .02f, z}, {x, UPPER + .82f, z}, .14f, MAT_METAL, STEEL);
        b.box({x - .155f, UPPER + .94f, -34.2f}, {x + .155f, UPPER + 1.0f, -32.6f}, MAT_PAINT, DARK, 0.25f);
        b.glow({x, UPPER + 1.012f, -32.9f}, {0.08f, 0.010f, 0.10f}, 1, i % 2 ? GREEN : CYAN, 2.4f);
        if (i < 5) for (float k : {.15f, 1.39f}) b.trim({x + k, UPPER + .35f, -33.45f}, {x + k + .26f, UPPER + .88f, -33.43f}, MAT_PAINT, {0.45f, 0.06f, 0.05f}, 0.4f);
    }
    for (float k : {-1.0f, 1.0f}) {  // 개찰구 옆 난간
        b.box({k > 0 ? 4.7f : -8, UPPER, -33.45f}, {k > 0 ? 8 : -4.7f, UPPER + .12f, -33.35f}, MAT_STONE, {0.2f, 0.2f, 0.2f}, 0.6f);
        for (float y : {.45f, .78f, 1.08f}) b.tube({k * 4.75f, UPPER + y, -33.4f}, {k * 8, UPPER + y, -33.4f}, .022f, MAT_METAL, STEEL);
        for (int i = 0; i < 5; i++) b.tube({k * (4.75f + i * .78f), UPPER, -33.4f}, {k * (4.75f + i * .78f), UPPER + 1.08f, -33.4f}, .022f, MAT_METAL, STEEL);
        b.block({k > 0 ? 4.7f : -8, UPPER, -33.45f}, {k > 0 ? 8 : -4.7f, UPPER + 1.1f, -33.35f});
    }
    // 표 파는 기계와 노선도
    Wall left{b, {-8, UPPER, -38.5f}, 0}, right{b, {8, UPPER, -38.5f}, 1}, end{b, {0, UPPER, -44}, 2};
    for (int i = 0; i < 3; i++) {
        float x = -2.0f + i * 1.25f;
        left.box({x - .48f, 0, 0}, {x + .48f, 1.95f, .55f}, MAT_PAINT, {0.45f, 0.47f, 0.48f}, 0.5f, 0, true);
        left.box({x - .48f, 1.95f, 0}, {x + .48f, 2.2f, .60f}, MAT_PAINT, {0.03f, 0.18f, 0.30f}, 0.4f, 0, true);
        left.light({x, 1.38f, .555f}, {.30f, .22f, .010f}, MAT_AD, {0.9f, 1.0f, 1.15f}, {0.5f, 0.6f, 0.7f}, 12.0f + i * 3);
        left.box({x - .30f, .82f, .54f}, {x + .02f, .95f, .57f}, MAT_PAINT, DARK, 0.3f);
        left.box({x + .12f, .78f, .54f}, {x + .32f, 1.04f, .575f}, MAT_METAL, STEEL * .7f, 0.5f);
    }
    adBoard(right, -.5f, 1.75f, 2.3f, .85f, 1.0f, 28);
    adBoard(end, -4.2f, 1.7f, 1.8f, 1.0f, 1.1f, 20);
    adBoard(end, 4.2f, 1.7f, 1.8f, 1.0f, 1.1f, 7);
    end.box({-1.7f, 0, 0}, {1.7f, 2.55f, .04f}, MAT_SHUTTER, {0.36f, 0.36f, 0.35f}, 0.6f);
    b.boxSign(SIGN_EXIT, {0, 9.02f, -43.6f}, 0.80f, 0.34f, 2, {0.90f, 0.62f, 0.06f}, 1.6f);
    b.boxSign(SIGN_STATION, {0, 8.85f, -29.6f}, 1.35f, 0.40f, 2, {0.85f, 0.92f, 1.0f}, 0.9f);
    for (float x : {-1.0f, 1.0f}) b.tube({x, 9.2f, -29.6f}, {x, 9.6f, -29.6f}, .016f, MAT_METAL, STEEL);
    plantPot(b, {-7.5f, UPPER + .01f, -15.0f}, 2.0f, 5);
    plantPot(b, {7.5f, UPPER + .01f, -15.0f}, 2.0f, 6);
    trashBin(b, {7.6f, UPPER + .01f, -31.6f}, {0.05f, 0.22f, 0.10f});
}

}  // namespace

Scene buildStation() {
    Builder b;
    const Vec3 tile{0.56f, 0.58f, 0.55f}, column{0.20f, 0.33f, 0.35f}, yellow{0.60f, 0.42f, 0.05f};

    // --- 승강장과 선로 ---
    b.box({-4.85f, 0, -32}, {4.85f, FLOOR, 32}, MAT_TERRAZZO, {0.42f, 0.41f, 0.40f}, 0.85f);
    for (float k : {-1.0f, 1.0f}) {
        float lo = k < 0 ? -5.0f : 4.55f;
        b.box({lo, .85f, -32}, {lo + .45f, FLOOR + .004f, 32}, MAT_STONE, {0.44f, 0.43f, 0.41f}, 0.8f);  // 화강암 끝단
        b.block({k < 0 ? -5.0f : 4.8f, 0, -32}, {k < 0 ? -4.8f : 5.0f, FLOOR, 32});
        b.trim({k * 4.36f - .15f, FLOOR, -32}, {k * 4.36f + .15f, FLOOR + .007f, 32}, MAT_TACTILE, yellow, 0.8f);
        for (float z = -30; z < 32; z += 3.2f) b.box({k * 4.7f - .13f, .0f, z}, {k * 4.7f + .13f, .85f, z + .35f}, MAT_CONCRETE, SLAB * .8f, 0.9f);
    }
    track(b, -6.95f);
    track(b, 7.45f);
    for (int i = 0; i < 3; i++) b.box({5, 0, -26}, {5.9f - i * .3f, 0.28f + i * .28f, -24}, MAT_CONCRETE, SLAB);  // 선로에서 올라오는 발판
    b.path({{5.75f, .5f, -26.1f}, {5.75f, 1.2f, -26.1f}, {5.05f, 2.0f, -26.1f}, {5.05f, 1.1f, -26.1f}}, .02f, MAT_METAL, STEEL);

    // --- 벽과 천장. 천장에는 계단이 지나갈 구멍이 있습니다. ---
    for (float k : {-1.0f, 1.0f}) {
        float lo = k < 0 ? -11.0f : 10.0f, in = k * 10;
        b.box({lo, 0, -48}, {lo + 1, CEILING, 48}, MAT_TILE, tile, 0.8f);
        b.trim({in - .02f, 0, -48}, {in + .02f, .95f, 48}, MAT_CONCRETE, SLAB * .8f, 0.9f);
        b.trim({in - .035f, .95f, -48}, {in + .035f, 1.03f, 48}, MAT_STONE, {0.30f, 0.30f, 0.30f}, 0.6f);
        b.trim({in - .012f, 3.95f, -48}, {in + .012f, 4.22f, 48}, MAT_PAINT, {0.03f, 0.25f, 0.16f}, 0.4f);  // 노선 색 띠
    }
    b.box({-11, CEILING, -19.6f}, {11, UPPER, 48}, MAT_CONCRETE, SLAB);
    b.box({-11, CEILING, -48}, {11, UPPER, -26.4f}, MAT_CONCRETE, SLAB);
    b.box({-11, CEILING, -26.4f}, {-2, UPPER, -19.6f}, MAT_CONCRETE, SLAB);
    b.box({2, CEILING, -26.4f}, {11, UPPER, -19.6f}, MAT_CONCRETE, SLAB);
    for (float z : {-33.0f, 32.0f}) b.box({-5, 0, z}, {5, CEILING, z + 1}, MAT_TILE, tile, 0.8f);
    for (float z : {-49.0f, 48.0f}) b.box({-11, 0, z}, {11, CEILING, z + 1}, MAT_CONCRETE, {0.02f, 0.02f, 0.025f});
    for (float z : {-33.0f, 32.0f})
        for (float x : {-10.0f, 5.0f}) b.box({x, 4.4f, z}, {x + 5, CEILING, z + 1}, MAT_CONCRETE, SLAB * 0.6f);
    ceilingServices(b);

    // --- 기둥, 형광등, 안내판 ---
    for (int i = 0; i < 9; i++) {
        float z = -28 + i * 7.0f;
        for (float x : {-3.0f, 3.0f}) {
            b.box({x - .32f, FLOOR, z - .32f}, {x + .32f, CEILING, z + .32f}, MAT_TILE, column, 0.7f);
            b.trim({x - .34f, FLOOR, z - .34f}, {x + .34f, FLOOR + .22f, z + .34f}, MAT_STONE, {0.10f, 0.10f, 0.11f}, 0.5f);
            for (float dx : {-.33f, .30f}) for (float dz : {-.33f, .30f}) b.trim({x + dx, FLOOR + .22f, z + dz}, {x + dx + .03f, FLOOR + 1.9f, z + dz + .03f}, MAT_METAL, STEEL, 0.6f);
            Wall{b, {x, FLOOR, z + .32f}, 2}.poster(0, 1.15f, .44f, .62f, (float)(i * 5 + (x > 0)));
            b.boxSign(SIGN_STATION, {x + (x > 0 ? .36f : -.36f), 3.15f, z}, .30f, .10f, 0, {0.85f, 0.92f, 1.0f}, .5f);
        }
        if (i < 8) for (float x : {-3.0f, 3.0f}) tubeLight(b, {x, 4.72f, z + 3.5f}, 1.7f, i % 4 == 2 ? WARM : COOL, 16.0f);
    }
    for (float z : {-10.0f, 14.6f}) {
        b.boxSign(SIGN_STATION, {0, 4.18f, z}, 1.5f, 0.42f, 2, {0.80f, 0.90f, 1.0f}, 1.1f);
        for (float x : {-1.2f, 1.2f}) b.tube({x, 4.6f, z}, {x, CEILING, z}, 0.018f, MAT_METAL, STEEL);
    }
    b.boxSign(SIGN_EXIT, {0, 4.45f, -18.6f}, 0.90f, 0.36f, 2, {0.90f, 0.62f, 0.06f}, 1.8f);

    trainCar(b, -23, 1);
    trainCar(b, -2, 2);
    b.box({-7.75f, FLOOR - .1f, -3}, {-7.62f, 3.2f, -2}, MAT_FABRIC, DARK, 0.9f);  // 칸 사이 주름막
    b.box({-6.28f, FLOOR - .1f, -3}, {-6.15f, 3.2f, -2}, MAT_FABRIC, DARK, 0.9f);
    b.box({-7.75f, 3.1f, -3}, {-6.15f, 3.25f, -2}, MAT_FABRIC, DARK, 0.9f);
    b.box({-7.7f, FLOOR - .1f, -3}, {-6.2f, FLOOR, -2}, MAT_METAL, STEEL * .6f, 0.8f);

    // --- 승강장 위의 물건 ---
    for (float z : {-7.0f, 3.5f, 24.5f}) platformBench(b, z);
    kiosk(b);
    Wall back{b, {0, FLOOR, 18.1f}, 2};
    back.vending(-.56f, {0.50f, 0.035f, 0.04f}, 24);
    back.vending(.56f, {0.04f, 0.10f, 0.36f}, 29);
    for (float dx : {.0f, .45f}) trashBin(b, {1.42f + dx, FLOOR, 18.5f}, dx > 0 ? Vec3{0.05f, 0.22f, 0.10f} : Vec3{0.04f, 0.12f, 0.34f});
    trashBin(b, {-3.0f, FLOOR, -11.2f}, {0.05f, 0.22f, 0.10f});
    for (float z : {-13.4f, 21.6f}) {  // 소화전
        b.box({3.0f - .30f, FLOOR + .1f, z - .12f}, {3.0f + .30f, FLOOR + 1.25f, z + .12f}, MAT_PAINT, {0.50f, 0.04f, 0.03f}, 0.4f);
        b.trim({2.76f, FLOOR + .5f, z + .12f}, {3.24f, FLOOR + 1.1f, z + .128f}, MAT_POSTER, {0.75f, 0.73f, 0.70f}, 0.4f, 6);
        b.ball({3.0f, FLOOR + 1.32f, z}, .05f, MAT_LAMP, {0.5f, 0.02f, 0.02f});
    }
    b.box({-.35f, FLOOR, 28.4f}, {.35f, FLOOR + .55f, 29.1f}, MAT_STONE, {0.36f, 0.35f, 0.34f});
    b.ball({0, FLOOR + 1.02f, 28.75f}, 0.47f, MAT_GLASS, {0.97f, 0.99f, 1.0f});

    // --- 선로 건너편 벽의 광고판 ---
    Wall far{b, {10, 0, 0}, 1};
    for (int i = 0; i < 6; i++) adBoard(far, -21.0f + i * 8.4f, 2.55f, 1.7f, 1.05f, 1.0f, 3.0f + i * 4);
    for (float z : {-10.0f, 15.0f}) b.boxSign(SIGN_STATION, {9.88f, 4.08f, z}, 1.3f, 0.30f, 0, {0.85f, 0.92f, 1.0f}, 1.0f);

    // --- 계단 ---
    const int steps = 17;
    for (int i = 0; i < steps; i++) {
        float y = FLOOR + (UPPER - FLOOR) * (i + 1) / steps, z = -19.4f - i * 0.41f;
        b.box({-1.95f, FLOOR, z - .41f}, {1.95f, y, z}, MAT_STONE, {0.40f, 0.39f, 0.38f}, 0.8f);
        b.trim({-1.93f, y - .004f, z - .05f}, {1.93f, y + .006f, z + .006f}, MAT_METAL, STEEL * .8f, 0.8f);
        b.trim({-1.93f, y, z - .10f}, {1.93f, y + .004f, z - .06f}, MAT_PAINT, yellow, 0.8f);
    }
    for (float x : {-1.0f, 1.0f}) {
        float w = x * 1.95f;
        // 계단 옆벽: 돌 마감과 두 줄 손잡이
        b.surface([&](float u, float v) { return Vec3{w, FLOOR + (5.0f + .9f * v) * u + v * .9f * (1 - u) * 1.0f, -19.4f - 6.97f * u}; }, 1, 1, MAT_STONE, {0.30f, 0.30f, 0.29f}, 0.7f);
        b.block({w - .03f, FLOOR, -26.4f}, {w + .03f, UPPER + 1, -21.4f});
        for (float h : {.62f, .92f}) b.tube({x * 1.86f, FLOOR + h, -19.2f}, {x * 1.86f, UPPER + h, -26.3f}, 0.022f, MAT_METAL, STEEL);
        for (int i = 0; i < 6; i++) {
            float t = i / 5.0f;
            b.tube({x * 1.86f, FLOOR + 5 * t + .1f, -19.3f - 7.0f * t}, {x * 1.86f, FLOOR + 5 * t + .92f, -19.3f - 7.0f * t}, .018f, MAT_METAL, STEEL);
        }
        // 위층 난간
        b.box({x * 2.0f - .05f, UPPER, -26.4f}, {x * 2.0f + .05f, UPPER + .16f, -19.5f}, MAT_STONE, {0.2f, 0.2f, 0.2f}, 0.6f);
        b.block({x * 2.0f - .04f, UPPER, -26.4f}, {x * 2.0f + .04f, UPPER + 1.05f, -19.5f});
        b.tube({x * 2.0f, UPPER + 1.05f, -26.4f}, {x * 2.0f, UPPER + 1.05f, -19.54f}, .028f, MAT_METAL, STEEL);
        for (int i = 0; i < 29; i++) b.tube({x * 2.0f, UPPER + .1f, -26.4f + i * .245f}, {x * 2.0f, UPPER + 1.05f, -26.4f + i * .245f}, .010f, MAT_METAL, STEEL);
    }
    b.box({-2.04f, UPPER, -19.58f}, {2.04f, UPPER + .16f, -19.5f}, MAT_STONE, {0.2f, 0.2f, 0.2f}, 0.6f);
    b.block({-2.04f, UPPER, -19.58f}, {2.04f, UPPER + 1.05f, -19.5f});
    b.tube({-2.0f, UPPER + 1.05f, -19.54f}, {2.0f, UPPER + 1.05f, -19.54f}, .028f, MAT_METAL, STEEL);
    for (int i = 1; i < 16; i++) b.tube({-2 + i * .25f, UPPER + .1f, -19.54f}, {-2 + i * .25f, UPPER + 1.05f, -19.54f}, .010f, MAT_METAL, STEEL);
    upstairs(b);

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