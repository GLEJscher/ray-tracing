#pragma once
#include <vector>
#include "vec3.h"

// 재질 번호. 셰이더(shaders/scene.glsl)의 MAT_* 상수와 값이 같아야 합니다.
// 어떤 질감을 몇 미터 간격으로 입힐지는 materials.cpp의 표에 있습니다.
enum Material {
    MAT_ASPHALT = 0, MAT_BRICK, MAT_CONCRETE, MAT_WINDOWS, MAT_PAINT, MAT_METAL, MAT_MIRROR, MAT_GLASS,
    MAT_AIRCON = 8, MAT_SHUTTER, MAT_TERRAZZO, MAT_TILE, MAT_WOOD, MAT_STONE,
    MAT_FOLIAGE = 14,   // 꽃, 잎, 풀이 그려진 카드. param = 그림 번호
    MAT_GARDEN = 15,    // 정원 바닥: 풀, 연못
    MAT_GRAVEL = 16, MAT_PLASTER,
    MAT_PANE = 18,      // 안쪽에 방이 있는 것처럼 보이는 창. param = 방 번호, 색의 세기 = 불빛
    MAT_ROOF = 19, MAT_FABRIC, MAT_BARK, MAT_ROCK, MAT_PAVER, MAT_TACTILE,
    MAT_POSTER = 25,    // 벽보와 광고. param = 그림 번호
    MAT_HILL = 26,      // 먼 산
    MAT_GRATE = 27,     // 배수로 덮개
    MAT_COUNT = 28,
    // 40 이상은 스스로 빛나는 재질
    MAT_SIGN = 40,
    MAT_SHOP = 41,      // 안쪽이 보이는 밝은 가게 창
    MAT_LANTERN = 42,
    MAT_BOX_SIGN = 43,  // 아크릴 안에 등이 든 간판
    MAT_LAMP = 44,
    MAT_SHOJI = 45,     // 창호지 바른 문
    MAT_PANEL = 46,     // 고르게 빛나는 판. 밝기는 param
    MAT_AD = 47,        // 뒤에서 비추는 광고판
};
struct MaterialInfo {
    int texture;                 // textures.h의 질감 번호
    float f0, bump, rough;       // 정면 반사율, 요철의 세기, 거칠기 배율
    bool metal;
    float grime;                 // 넓게 번지는 얼룩의 세기
};
const MaterialInfo& materialInfo(int material);

struct Box {
    Vec3 center, half;
    int material;
    Vec3 color;
    float rough = 0.6f;
    float param = 0;  // 간판이면 네온 그림 번호
    int light = -1;   // 빛나는 물체면 lights의 번호
    bool solid = true;  // 부딪히는지
};
struct Sphere {
    Vec3 center;
    float radius;
    int material;
    Vec3 color;
    int light = -1;
};
struct Capsule {  // 배관, 전선, 나뭇가지
    Vec3 a, b;
    float radius;
    int material;
    Vec3 color;
};
// 삼각형(a, a+u, a+v) 또는 그 두 배인 평행사변형. 곡면은 꼭짓점마다 법선을 다르게 줍니다.
struct Face {
    Vec3 a, u, v, na, nu, nv;
    int material;
    Vec3 color;
    float rough = 0.6f, param = 0;
    bool quad = false;
    bool small = false;  // 병이나 그릇처럼 작은 물체의 일부. 흐릿하게 번진 빛을 계산할 때는 건너뜁니다.
};
struct Light {
    Vec3 center, half;  // 구라면 half.x가 반지름
    int shape;          // 0/1/2: 법선이 x/y/z축인 사각형, 3: 구, 4: 달 (center = 방향, half.x = 겉보기 반지름)
    Vec3 radiance;
};
// 광선 탐색용 나무(BVH)의 마디. 자식 둘의 경계 상자를 함께 담습니다.
struct Node {
    Vec3 lo[2], hi[2];
    int child[2];  // 0 이상: 마디 번호, 음수: -(첫 물체 * 8 + 개수)
};
enum Shape { SHAPE_BOX, SHAPE_CAPSULE, SHAPE_SPHERE, SHAPE_TRIANGLE, SHAPE_QUAD };
struct Item {
    int shape, index;
};

// 하늘, 안개, 바닥처럼 맵 전체에 걸친 설정
struct Environment {
    Vec3 skyLow{0.075f, 0.032f, 0.095f}, skyHigh{0.012f, 0.014f, 0.035f};
    float haze = 0.0011f, stars = 0, exposure = 1.9f, wet = 0;
    float fog = 0, fogStart = 5;        // 멀수록 짙어지는 안개의 진하기(미터당)와 시작 거리. 이보다 가까운 곳은 맑습니다.
    Vec3 fogColor{};                    // 안개가 조명과 상관없이 띠는 색
    Vec3 ambient{};                     // 0이 아니면 퍼진 빛을 두 번까지만 따라가고, 나머지는 이 값으로 어림합니다.
    bool photos = false;                // 사진 질감을 쓸지
    float age = 0;                      // 녹, 때, 닳은 모서리의 세기 (0 = 깨끗함)
    float ao = 0;                       // 구석과 틈의 그늘을 진하게 하는 정도
    float grade = 0;                    // 따뜻한 색 보정의 세기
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
    std::vector<Face> faces;
    std::vector<Item> items;  // 위의 모든 물체를 나무의 잎 순서대로 늘어놓은 것
    std::vector<Node> nodes;
    int coarseRoot = 0;       // 큰 물체만 담은 가벼운 나무의 첫 마디. 한 번 퍼진 뒤의 빛을 빠르게 따라갈 때 씁니다.
    std::vector<Box> solids;  // 부딪히는 상자들. 보이지 않는 것도 있습니다.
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
