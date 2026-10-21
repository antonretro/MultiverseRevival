#include "game/objects/RotoDisc.h"
#include <algorithm>
#include <cmath>

namespace mvr {

static constexpr float kDeg = 3.14159265358979f / 180.0f;

RotoDisc::RotoDisc(float pivotX, float pivotY, int length, float speed, float initialAngle)
    : pivotX_(pivotX), pivotY_(pivotY), length_(std::clamp(length, 0, 30)), speed_(std::clamp(speed, -30.0f, 30.0f)),
      angle_(std::clamp(initialAngle, -360.0f, 360.0f)) {
    calcPos();
}

void RotoDisc::calcPos() {
    const float r = 16.0f * length_;
    x_ = std::trunc(pivotX_ + std::cos(angle_ * kDeg) * r);
    y_ = std::trunc(pivotY_ + std::sin(angle_ * kDeg) * r);
}

void RotoDisc::tick() {
    calcPos();
    angle_ += speed_;
    if (angle_ >= 360.0f) angle_ -= 360.0f;
}

}  // namespace mvr
