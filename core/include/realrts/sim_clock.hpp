#pragma once

#include <cstdint>

namespace rts {

struct TickConfig {
    double realSecondsPerTick = 0.1;   // 1배속에서 틱 간격 (10 Hz)
    double gameSecondsPerTick = 60.0;  // 한 틱이 나타내는 게임 시간
    int maxTicksPerFrame = 8;          // 프레임당 처리할 틱 수 상한
};

struct ClockState {
    bool paused = false;
    double speed = 1.0;
    double accumulator = 0.0;
};

// 렌더 프레임 시간을 고정 틱 수로 변환한다. 정지 중 흐른 시간은 누적하지 않는다.
class SimClock {
public:
    explicit SimClock(TickConfig config = {}) : config_(config) {}

    int consumeFrame(double realDelta);
    double alpha() const;  // 직전 틱과 현재 틱 사이의 보간 계수

    void setPaused(bool paused) { state_.paused = paused; }
    void setSpeed(double speed) { state_.speed = speed > 0.0 ? speed : 1.0; }
    bool paused() const { return state_.paused; }

    ClockState& state() { return state_; }
    const ClockState& state() const { return state_; }
    const TickConfig& config() const { return config_; }

private:
    TickConfig config_;
    ClockState state_;
};

}  // namespace rts
