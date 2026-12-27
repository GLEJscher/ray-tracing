#pragma once
#include <cmath>

#include "renderer.h"

// 화질 단계와, 느린 컴퓨터에서 자동으로 단계를 낮추는 기능
struct Quality {
    static constexpr int LEVELS = 4;
    int level = 1;            // 0 = 가장 빠름, 3 = 가장 선명함
    bool automatic = true;    // 직접 고르면 꺼집니다.

    float scale() const {
        const float s[LEVELS] = {0.4f, 0.5f, 0.62f, 0.75f};
        return s[level] * fit_;
    }
    int bounces() const {
        const int b[LEVELS] = {2, 3, 4, 4};
        return b[level];
    }
    // 그래픽카드가 한 장에 쓴 시간을 보고 추적 해상도를 조금씩 맞춥니다. budget = 모니터가 한 장에 주는 시간(ms)
    void fit(float gpuMs, float budget, bool resting, float dt) {
        wait_ -= dt;
        if (resting || gpuMs <= 0) return;
        smooth_ += (gpuMs - smooth_) * 0.15f;
        if (wait_ > 0) return;
        float next = fit_;
        if (smooth_ > budget * 1.15f) next *= std::sqrt(budget * 0.85f / smooth_);  // 많이 모자라면 한 번에 맞춥니다.
        else if (smooth_ > budget * 0.90f) next -= 0.04f;
        else if (smooth_ < budget * 0.73f) next += 0.04f;
        next = next < 0.6f ? 0.6f : next > 1 ? 1 : next;
        if (next == fit_) return;
        fit_ = next;
        wait_ = 0.3f;  // 바뀐 결과가 측정에 나타날 때까지 기다립니다.
    }
    float fitted() const { return fit_; }
    void choose(int l) {
        fit_ = 1;
        wait_ = 0.4f;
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
    float time_ = 0, fit_ = 1, smooth_ = 0, wait_ = 1;
    int frames_ = 0;
    bool warm_ = false;
};
