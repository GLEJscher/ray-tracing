#pragma once

// 질감 번호. 그림은 프로그램을 켤 때 shaders/bake.frag가 그래픽카드에서 그립니다.
enum Texture {
    TEX_ASPHALT, TEX_BRICK, TEX_CONCRETE, TEX_PLASTER, TEX_TILE, TEX_TERRAZZO, TEX_PAINT, TEX_STEEL, TEX_WOOD, TEX_GRANITE,
    TEX_ROCK, TEX_GRASS, TEX_GRAVEL, TEX_FABRIC, TEX_BARK,
    TEX_CARDS,  // 꽃, 잎, 풀 그림 2x2 (투명한 부분 있음)
    TEX_ROOF,
    TEX_GRIME,  // 넓은 얼룩: r = 큰 얼룩, g = 흘러내린 자국, b = 잔 얼룩, a = 웅덩이 깊이
    TEX_TACTILE, TEX_PAVER,
    TEX_COUNT
};
// 질감 한 장이 덮는 크기(미터). 이 간격으로 반복됩니다.
constexpr float TEX_METERS[TEX_COUNT] = {3, 1.92f, 3.6f, 4, 1.2f, 1.2f, 2, 1, 1.6f, 1.6f, 2.5f, 3, 1.5f, 0.8f, 1, 1, 1.2f, 16, 0.6f, 1.2f};
#ifdef __EMSCRIPTEN__
constexpr int TEX_SIZE = 512, TEX_LEVELS = 10;
#else
constexpr int TEX_SIZE = 1024, TEX_LEVELS = 11;
#endif