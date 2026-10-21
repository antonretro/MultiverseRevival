#include "game/objects/FireBar.h"
#include <algorithm>
#include <cmath>

namespace mvr {

static constexpr float kDegToRad = 0.017453288659453392f;  // DAT_007a5cd8 (confirmed)

FireBar::FireBar(float x, float y, int length, float speed, float initialAngle)
    : x_(x), y_(y), speed_(speed), angle_(initialAngle), length_(std::clamp(length, 1, 100)) {
    place();
}

void FireBar::place() {
    balls_.resize(static_cast<size_t>(length_));
    const float a = angle_ * kDegToRad, c = std::cos(a), s = std::sin(a);
    for (int i = 0; i < length_; ++i) {
        const float d = 6.5f * static_cast<float>(i);
        balls_[static_cast<size_t>(i)] = {x_ + d * c - d * s, (y_ - 4.0f) + d * s + d * c};
    }
}

void FireBar::tick() {
    if (timer_ % 6 == 5) angle_ += speed_ * 6.0f;
    if (angle_ >= 360.0f) angle_ = 0;
    ++timer_;
    place();
}

}  // namespace mvr
