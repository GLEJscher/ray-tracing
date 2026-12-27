#pragma once
#include "neon_signs.h"
#include "scene.h"

// 맵을 지을 때 쓰는 도구. 맵 파일(map_*.cpp)에서 부품을 놓고 마지막에 finish()를 부릅니다.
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

    void ball(Vec3 c, float r, int mat, Vec3 color) { s.spheres.push_back({c, r, mat, color}); }
    void tube(Vec3 a, Vec3 b, float r, int mat, Vec3 color) { s.capsules.push_back({a, b, r, mat, color}); }

    // 고르게 빛나는 판
    void glow(Vec3 c, Vec3 half, int normalAxis, Vec3 color, float power) {
        panel(c, half, normalAxis, MAT_PANEL, color, color * power, power);
    }
    // 사방으로 빛나는 작은 상자. 조명은 비슷한 크기의 공으로 계산합니다.
    void glowBox(Vec3 c, Vec3 half, Vec3 color, float power) {
        s.boxes.push_back({c, half, MAT_PANEL, color, 0.5f, power, (int)s.lights.size()});
        s.lights.push_back({c, {(half.x + half.y + half.z) / 2.6f, 0, 0}, 3, color * power});
    }

    // 교차 검사용 묶음과 칸별 조명 표를 만들고 완성된 맵을 돌려줍니다.
    Scene finish();
};
