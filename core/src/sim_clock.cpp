#include "realrts/sim_clock.hpp"

#include <algorithm>
#include <cmath>

namespace rts {

int SimClock::consumeFrame(double realDelta)
{
    if (state_.paused || realDelta <= 0.0) {
        return 0;
    }
    state_.accumulator += realDelta * state_.speed;
    int ticks = static_cast<int>(std::floor(state_.accumulator / config_.realSecondsPerTick));
    if (ticks > config_.maxTicksPerFrame) {
        // 상한을 넘는 밀린 시간은 버린다 (나선형 지연 방지)
        ticks = config_.maxTicksPerFrame;
        state_.accumulator = 0.0;
        return ticks;
    }
    state_.accumulator -= ticks * config_.realSecondsPerTick;
    return ticks;
}

double SimClock::alpha() const
{
    return std::clamp(state_.accumulator / config_.realSecondsPerTick, 0.0, 1.0);
}

}  // namespace rts
