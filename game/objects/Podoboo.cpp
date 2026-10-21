#include "game/objects/Podoboo.h"

namespace mvr {

Podoboo::Podoboo(float homeX, float homeY, bool classic, unsigned seed)
    : x_(homeX), y_(homeY), homeY_(homeY), classic_(classic), rng_(seed) {}

void Podoboo::tick(float levelHeight, uint64_t stageTick) {
    ++timer_;
    if (state_ == State::Rising) {
        if (classic_) {
            vy_ += kClassicRise;
            y_ += vy_;
            if (vy_ >= 0) { state_ = State::Falling; vy_ = 0; timer_ = 0; }
        } else {
            if (y_ < homeY_ + 40.0f) vy_ *= 0.9f;
            y_ += vy_;
            // The x0.9 decay covers ~46 px, so it reaches the placed y; the speed floor is a safety net (ours).
            if (y_ < homeY_ || vy_ > -0.05f) { if (y_ < homeY_) y_ = homeY_; state_ = State::Falling; vy_ = 0; timer_ = 0; }
        }
        return;
    }
    if (vy_ < kFallMax) vy_ += kFallStep;
    y_ += vy_;
    if (y_ > levelHeight + 16.0f) {
        vy_ = 0;
        const bool leap = classic_ ? (rng_() & 15) == 0 : stageTick % kModernPeriod == 0;
        if (leap) { state_ = State::Rising; vy_ = kLeapSpeed; timer_ = 0; }
    }
}

}  // namespace mvr
