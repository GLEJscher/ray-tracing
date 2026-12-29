#pragma once
#include <algorithm>
#include <cmath>
#include <vector>

// 웹에서 계산 해상도를 맞추는 기능. 그래픽카드가 쓴 시간을 잴 수 없는 브라우저가 많아,
// 화면이 갱신되는 간격만 보고 판단합니다. 여유가 얼마나 있는지는 알 수 없으므로,
// 잘 돌아가면 조금 올려 보고, 느려지면 바로 되돌린 뒤 다음 시도까지 더 오래 기다립니다.
class FrameFit {
public:
    static constexpr float LOWEST = 0.6f;

    // 그리지 않고 쉬는 프레임의 간격으로 모니터가 한 장에 주는 시간을 잽니다. 다 재면 true
    bool measure(float dt) {
        idle_.push_back(dt);
        if (idle_.size() < 24) return false;
        std::sort(idle_.begin(), idle_.end());
        // 30fps보다 느리면 잘못 잰 것으로 봅니다. 240Hz 같은 아주 빠른 모니터에서는 그 절반만 노립니다.
        budget_ = std::clamp(idle_[idle_.size() / 3], 0.001f, 1 / 30.0f);
        if (budget_ < 1 / 200.0f) budget_ *= 2;
        idle_.clear();
        return true;
    }
    // 매 프레임 부릅니다. resting = 멈춰 서서 빛을 쌓는 중이라 해상도를 건드리지 않을 때
    void update(float dt, bool resting) {
        idle_.clear();
        // 탭을 숨겼거나 맵을 여는 사이의 긴 간격은 세지 않습니다.
        if (resting || dt > 0.25f) { clear(); return; }
        if (wait_ > 0) { wait_ -= dt; return; }
        time_ += dt;
        frames_++;
        if (time_ < 0.35f || frames_ < 6) return;
        const float mean = time_ / frames_, ratio = mean / budget_;
        steady_ = ratio < 1.03f ? steady_ + time_ : 0;
        since_ += time_;
        clear();
        if (ratio > 1.04f) {
            if (since_ < 1.5f && good_ < fit_) {  // 방금 올린 것이 무리였습니다.
                pause_ = std::min(pause_ * 2, 20.0f);
                set(good_);
            } else {
                set(fit_ * std::clamp(std::sqrt(0.93f / ratio), 0.75f, 0.96f));
            }
        } else if (fit_ < 1 && steady_ >= pause_) {
            if (since_ >= 1.5f && good_ < fit_) pause_ = 1.5f;  // 지난번에 올린 것이 잘 버텼습니다.
            good_ = fit_;
            set(fit_ + 0.05f);
            since_ = 0;
        }
    }
    // 화질이나 맵이 바뀌면 처음부터 다시 맞춥니다.
    void restart() {
        fit_ = good_ = 1;
        pause_ = 1.5f;
        steady_ = since_ = 0;
        wait_ = 0.15f;
        clear();
    }
    float value() const { return fit_; }
    float budget() const { return budget_; }

private:
    void clear() { time_ = 0, frames_ = 0; }
    void set(float f) {
        fit_ = std::clamp(f, LOWEST, 1.0f);
        steady_ = 0;
        wait_ = 0.1f;  // 바뀐 크기의 화면을 새로 만드는 동안은 재지 않습니다.
    }
    std::vector<float> idle_;
    float budget_ = 1 / 60.0f, fit_ = 1, good_ = 1;  // good_: 마지막으로 올리기 전의 값
    float time_ = 0, steady_ = 0, since_ = 0, pause_ = 1.5f, wait_ = 0.15f;
    int frames_ = 0;
};
