#pragma once
#include <vector>
#include "vec3.h"

// 셰이더(shaders/scene.glsl)의 MAT_* 상수와 값이 같아야 합니다.
enum Material {
    MAT_ASPHALT = 0,
    MAT_BRICK = 1,
    MAT_CONCRETE = 2,
    MAT_WINDOWS = 3,
    MAT_PAINT = 4,
    MAT_METAL = 5,
    MAT_MIRROR = 6,
    MAT_GLASS = 7,
    MAT_AIRCON = 8,
    MAT_SHUTTER = 9,
    // 10 이상은 스스로 빛나는 재질
    MAT_SIGN = 10,
    MAT_SHOP = 11,
    MAT_LANTERN = 12,
    MAT_VENDING = 13,
    MAT_LAMP = 14,
};

struct Box {
    Vec3 center, half;
    int material;
    Vec3 color;
    float rough = 0.6f;
    float param = 0;  // 간판이면 네온 그림 번호
    int light = -1;   // 빛나는 물체면 lights의 번호
};
struct Sphere {
    Vec3 center;
    float radius;
    int material;
    Vec3 color;
    int light = -1;
};
struct Capsule {  // 배관, 전선
    Vec3 a, b;
    float radius;
    int material;
    Vec3 color;
};
struct Light {
    Vec3 center, half;  // 구라면 half.x가 반지름
    int shape;          // 0/1/2: 법선이 x/y/z축인 사각형, 3: 구
    Vec3 radiance;
};
// 가까운 물체끼리 묶은 경계 상자 (교차 검사 가속용). 큰 묶음 바로 뒤에 그 안의 작은 묶음이 이어집니다.
struct Group {
    Vec3 lo, hi;
    int start, count;  // 이 종류의 물체 중 몇 번째부터 몇 개. 안쪽 묶음이 있으면 count = 0
    int kind;          // 0 = 상자, 1 = 캡슐, 2 = 구
    int skip;          // 광선이 빗나가면 건너뛸 다음 묶음 번호
};

struct Scene {
    std::vector<Box> boxes;
    std::vector<Sphere> spheres;
    std::vector<Capsule> capsules;
    std::vector<Light> lights;
    std::vector<Group> groups;
};

Scene buildAlley();
