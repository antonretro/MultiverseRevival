#include "game/objects/BallNChain.h"
#include <algorithm>
#include <cmath>

namespace mvr {

static constexpr float kDeg = 3.14159265358979f / 180.0f;

BallNChain::BallNChain(float pivotX, float pivotY, int length, float speed, float initialAngle, MoveMode mode)
    : pivotX_(pivotX), pivotY_(pivotY), length_(std::max(2, length)), speed_(std::clamp(speed, -30.0f, 30.0f)),
      angle_(std::clamp(initialAngle, -360.0f, 360.0f)), mode_(mode) {
    calcPoints();
}

void BallNChain::setLinkPicture(int width, int height) {
    if (width <= 0 || height <= 0) return;
    gap_ = std::max(1, (width + height) / 2);
    length_ = std::max(1, length_ * 16 / gap_);
    calcPoints();
}

float BallNChain::wrap(float a) {
    while (a >= 270.0f) a -= 360.0f;
    while (a < -90.0f) a += 360.0f;
    return a;
}

void BallNChain::calcPoints() {
    points_.resize(static_cast<size_t>(length_));
    const float c = std::cos(angle_ * kDeg), s = std::sin(angle_ * kDeg);
    const float gap = static_cast<float>(gap_);  // 16 (DAT_008ca4b8, confirmed) unless the style uses its chain picture's size
    for (int i = 0; i < length_; ++i)
        points_[static_cast<size_t>(length_ - 1 - i)] = {pivotX_ + c * gap * i, pivotY_ + s * gap * i};
}

// Pendulum swing (FUN_004945a0). 90 = straight down. Bounds Wide 0..180, Narrow 45..135 (confirmed from the
// disassembly at 0x494501..0x494533).
void BallNChain::pendulum() {
    const float A = std::fabs(speed_) * 0.05f, q = A * 0.25f;
    const float lo = mode_ == MoveMode::PendulumWide ? 0.0f : 45.0f;
    const float hi = mode_ == MoveMode::PendulumWide ? 180.0f : 135.0f;
    const float a = angle_;
    float& v = angVel_;
    if (v == 0) {
        v += (a < 90 || a >= 270) ? A : -A;
    } else if (v > 0) {
        if (a < 95) v += A;
        if (a > 95) {
            v -= A;
            if (a > hi - 10) v -= q;
            if (a > hi) v -= q;
            if (a > hi + 10) v -= q;
        }
    } else {
        if (a < 85) {
            v += A;
            if (a < lo + 10) v += q;
            if (a < lo) v += q;
            if (a < lo - 10) v += q;
        }
        if (a > 85) v -= A;
    }
    angle_ += v;
}

void BallNChain::tick() {
    calcPoints();
    angle_ = wrap(angle_);
    if (mode_ == MoveMode::Spinning) angle_ += speed_;
    else pendulum();
    angle_ = wrap(angle_);
}

void BallNChain::hitbox(float& l, float& t, float& r, float& b) const {
    const Point& p = points_.front();
    l = p.x - 16;
    r = p.x + 16;
    t = p.y - 32 + 8;
    b = p.y + 8;
}

}  // namespace mvr
