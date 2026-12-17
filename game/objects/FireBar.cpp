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
    const float dx = 6.5f * (c - s), dy = 6.5f * (s + c);
    for (int i = 0; i < length_; ++i) {
        balls_[static_cast<size_t>(i)] = {x_ + i * dx, (y_ - 4.0f) + i * dy};
    }
}

void FireBar::tick() {
    if (speed_ == 0) return;
    angle_ += speed_;
    if (angle_ >= 360.0f) angle_ = 0;
    if (angle_ <= -360.0f) angle_ = std::fmod(angle_, 360.0f);
    place();
}

}  // namespace mvr
