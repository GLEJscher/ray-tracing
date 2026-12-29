#include "photos.h"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <iterator>

#include "scene.h"

#define STB_IMAGE_IMPLEMENTATION
#define STB_IMAGE_STATIC
#define STBI_ONLY_JPEG
#define STBI_NO_STDIO
#if defined(__GNUC__)
#pragma GCC diagnostic ignored "-Wunused-function"
#endif
#include "stb_image.h"

const Photo& photoInfo(int id) {
    static const Photo table[PHOTO_COUNT] = {
        {"brick", MAT_BRICK, 1.15f, 2.0f, 0.3f, false, false},
        {"asphalt", MAT_ASPHALT, 3.0f, 2.3f, 0.3f, true, false},
        {"concrete", MAT_CONCRETE, 3.0f, 1.6f, 0.6f, true, false},
        {"plaster", MAT_PLASTER, 2.6f, 1.5f, 0.6f, true, false},
        {"rust", -1, 1.0f, 1.0f, 0.0f, false, false},
        {"shutter", MAT_SHUTTER, 2.0f, 1.5f, 0.7f, false, false},
        {"wood", MAT_WOOD, 1.8f, 1.9f, 0.6f, false, true},
    };
    return table[id];
}

int photoFor(int material) {
    if (material == MAT_WINDOWS) material = MAT_CONCRETE;
    for (int i = 0; i < PHOTO_COUNT; i++)
        if (photoInfo(i).material == material) return i;
    return -1;
}

bool loadPhoto(const std::string& dir, int id, int size, std::vector<uint8_t>& a, std::vector<uint8_t>& b) {
    static const char* const parts[4] = {"_color.jpg", "_normal.jpg", "_rough.jpg", "_shade.jpg"};
    const Photo& info = photoInfo(id);
    std::vector<uint8_t> px[4];
    for (int k = 0; k < 4; k++) {
        std::ifstream in(dir + info.name + parts[k], std::ios::binary);
        std::vector<char> file((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        int w = 0, h = 0, n = 0;
        uint8_t* d = file.empty() ? nullptr : stbi_load_from_memory((const uint8_t*)file.data(), (int)file.size(), &w, &h, &n, 3);
        const bool ok = d && w == size && h == size;
        if (ok) px[k].assign(d, d + (size_t)size * size * 3);
        stbi_image_free(d);
        if (!ok) return false;
    }
    // 셰이더는 색을 제곱해서 쓰므로 제곱근을 저장합니다.
    uint8_t tone[256];
    for (int i = 0; i < 256; i++) tone[i] = (uint8_t)std::lround(255 * std::min(std::sqrt(std::pow(i / 255.0f, 2.2f) * info.gain), 1.0f));
    a.resize((size_t)size * size * 4);
    b.resize(a.size());
    for (int y = 0; y < size; y++)
        for (int x = 0; x < size; x++) {
            // 사진은 위에서부터, 텍스처는 아래에서부터 담깁니다.
            const int sx = info.turn ? y : x, sy = size - 1 - (info.turn ? x : y);
            const size_t from = ((size_t)sy * size + sx) * 3, to = ((size_t)y * size + x) * 4;
            for (int c = 0; c < 3; c++) a[to + c] = tone[px[0][from + c]];
            a[to + 3] = (uint8_t)std::lround(255 * info.tint);
            b[to] = px[1][from + (info.turn ? 1 : 0)];
            b[to + 1] = px[1][from + (info.turn ? 0 : 1)];
            b[to + 2] = px[2][from] / 2;
            b[to + 3] = (uint8_t)std::lround(std::sqrt(px[3][from] / 255.0f) * 255);
        }
    return true;
}
