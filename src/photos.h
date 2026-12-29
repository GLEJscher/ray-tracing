#pragma once
#include <cstdint>
#include <string>
#include <vector>

// 실물을 촬영해 만든 질감 (Poly Haven, CC0). 배열 텍스처에서 수식으로 구운 질감 뒤에 이어 붙입니다.
// Environment::photos가 켜진 맵에서만 쓰고, 파일이 없으면 수식 질감을 그대로 씁니다.
enum PhotoId { PHOTO_BRICK, PHOTO_ASPHALT, PHOTO_CONCRETE, PHOTO_PLASTER, PHOTO_RUST, PHOTO_SHUTTER, PHOTO_WOOD, PHOTO_COUNT };

struct Photo {
    const char* name;   // assets/textures/<크기>/<name>_color.jpg 등
    int material;       // 이 사진을 입힐 재질. -1이면 녹처럼 덧씌우는 용도
    float meters;       // 한 장이 덮는 크기
    float gain, tint;   // 밝기 배율, 물체 색을 따라가는 정도(0~1)
    bool scatter;       // 군데군데 다른 부분을 섞어 반복되는 티를 없앱니다. 줄이 맞아야 하는 무늬에는 쓰지 않습니다.
    bool turn;          // 가로 결을 세로로 돌립니다.
};
const Photo& photoInfo(int id);
// 재질에 입힐 사진 번호. 없으면 -1
int photoFor(int material);
// 사진 한 벌을 size x size 픽셀 두 장(a: 색과 물들임, b: 법선, 거칠기, 그늘)으로 읽습니다.
bool loadPhoto(const std::string& dir, int id, int size, std::vector<uint8_t>& a, std::vector<uint8_t>& b);
