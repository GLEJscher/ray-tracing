#pragma once
#include "renderer.h"

// 화질 단계와, 느린 컴퓨터에서 자동으로 단계를 낮추는 기능
struct Quality {
    static constexpr int LEVELS = 4;
    int level = 1;            // 0 = 가장 빠름, 3 = 가장 선명함
    bool automatic = true;    // 직접 고르면 꺼집니다.

    float scale() const {
        const float s[LEVELS] = {0.33f, 0.5f, 0.75f, 1.0f};
        return s[level];
    }
    int bounces() const {
        const int b[LEVELS] = {3, 4, 5, 6};
        return b[level];
    }
    void choose(int l) {
        level = l;
        automatic = false;
    }
    // 1.5초 평균이 24fps에 못 미치면 한 단계 낮춥니다.
    void update(float dt) {
        if (!automatic || level == 0) return;
        if (dt > 1.0f) return;  // 탭을 숨겼다 돌아온 경우
        time_ += dt;
        frames_++;
        if (time_ < 1.5f) return;
        if (warm_ && frames_ / time_ < 24) level--;
        warm_ = true;  // 처음 구간은 셰이더 준비 때문에 느리므로 넘깁니다.
        time_ = 0;
        frames_ = 0;
    }

private:
    float time_ = 0;
    int frames_ = 0;
    bool warm_ = false;
};
