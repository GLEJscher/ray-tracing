#pragma once
#include <cstdint>
#include <vector>

enum NeonSign {
    SIGN_RAMYEON,    // 라면
    SIGN_NORAEBANG,  // 노래방
    SIGN_BAR,
    SIGN_24H,
    SIGN_STARNIGHT,  // 별밤
    SIGN_BOWL,       // 라면 그릇 그림
    SIGN_OPEN,
    SIGN_ARROW,
    SIGN_POCHA,      // 포차
    SIGN_ORAKSIL,    // 오락실
    SIGN_COFFEE,     // 커피
    SIGN_STATION,    // 별밤역
    SIGN_EXIT,       // 출구
    SIGN_MOON,       // 초승달과 별 그림
    SIGN_BUNSIK,     // 분식
    SIGN_YAKGUK,     // 약국
    SIGN_COUNT
};

constexpr int SIGN_CELL = 256;      // 간판 하나의 텍스처 크기
constexpr int SIGN_COLUMNS = 4;     // 가로로 늘어놓는 개수
constexpr int SIGN_ROWS = 4;
constexpr float SIGN_MAX_DIST = 0.25f;  // 텍스처 값 1.0이 뜻하는 거리(미터)

// 네온관까지의 거리를 담은 텍스처(거리장, SDF)를 만듭니다.
// 글꼴 파일 없이 한글 자모와 알파벳을 선분으로 직접 그립니다.
std::vector<uint8_t> buildSignAtlas();
