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
    MAT_TERRAZZO = 10,  // 광택 나는 바닥
    MAT_TILE = 11,      // 벽 타일
    MAT_WOOD = 12,
    MAT_STONE = 13,
    MAT_FOLIAGE = 14,   // 나뭇잎, 꽃
    MAT_GARDEN = 15,    // 정원 바닥: 풀, 돌길, 연못
    MAT_GRAVEL = 16,
    // 20 이상은 스스로 빛나는 재질
    MAT_SIGN = 20,
    MAT_SHOP = 21,
    MAT_LANTERN = 22,
    MAT_VENDING = 23,
    MAT_LAMP = 24,
    MAT_SHOJI = 25,     // 창호지 바른 문
    MAT_PANEL = 26,     // 고르게 빛나는 판. 밝기는 param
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
    int shape;          // 0/1/2: 법선이 x/y/z축인 사각형, 3: 구, 4: 달 (center = 방향, half.x = 겉보기 반지름)
    Vec3 radiance;
};
// 가까운 물체끼리 묶은 경계 상자 (교차 검사 가속용). 큰 묶음 바로 뒤에 그 안의 작은 묶음이 이어집니다.
struct Group {
    Vec3 lo, hi;
    int start, count;  // 이 종류의 물체 중 몇 번째부터 몇 개. 안쪽 묶음이 있으면 count = 0
    int kind;          // 0 = 상자, 1 = 캡슐, 2 = 구
    int skip;          // 광선이 빗나가면 건너뛸 다음 묶음 번호
};

// 하늘, 안개, 바닥처럼 맵 전체에 걸친 설정
struct Environment {
    Vec3 skyLow{0.075f, 0.032f, 0.095f}, skyHigh{0.012f, 0.014f, 0.035f};
    float haze = 0.0011f, stars = 0, exposure = 1.9f;
    int floor = MAT_ASPHALT;
    Vec3 spawn{0.3f, 0, 7.5f};  // 발 위치
    float spawnYaw = 0;
    Vec3 lo{-50, 0, -50}, hi{50, 40, 50};  // 돌아다닐 수 있는 범위
};

// 바닥을 바둑판으로 나눠 칸마다 영향이 큰 조명만 적어 둔 표. 조명이 많은 맵에서도 느려지지 않습니다.
struct LightGrid {
    static constexpr int PER_CELL = 16;
    static constexpr float CELL = 4.0f;
    float x = 0, z = 0;
    int nx = 1, nz = 1;
    std::vector<int> lights;  // 칸마다 PER_CELL개, 빈자리는 -1
};

struct Scene {
    std::vector<Box> boxes;
    std::vector<Sphere> spheres;
    std::vector<Capsule> capsules;
    std::vector<Light> lights;
    std::vector<Group> groups;
    Environment env;
    LightGrid grid;
};

// 조명의 넓이 x 밝기. 어느 조명을 자주 고를지 정할 때 씁니다.
float lightPower(const Light& l);

constexpr int MAP_COUNT = 3;
const char* mapName(int map);
Scene buildMap(int map);  // 0 = 네온 골목, 1 = 지하철역, 2 = 달빛 정원

Scene buildAlley();
Scene buildStation();
Scene buildGarden();
