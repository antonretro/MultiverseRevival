#include "game/objects/Boomerang.h"
#include <algorithm>
#include <cmath>

namespace mvr {

Boomerang::Boomerang(float x, float y, int dir, float marioVx) : x_(x), y_(y), dir_(dir < 0 ? -1 : 1) {
    const float forward = marioVx * dir_ > 0 ? std::fabs(marioVx) : 0.0f;
    vx_ = (3.0f + forward) * dir_;
    vy_ = -3.0f;
}

void Boomerang::tick() {
    if (!alive_) return;
    ++t_;
    if (t_ < 12) vy_ += 0.25f;
    if (t_ > 20 && t_ < 28) vy_ += 0.25f;
    if (t_ == 28) { vx_ = -2.9f * dir_; vy_ = 1.0f; }
    if (t_ >= 41 && t_ <= 47) vy_ -= 0.1f;
    if (t_ == 48) vy_ = 0;
    if (t_ > 28 && std::fabs(vx_) < 3.0f) vx_ = std::clamp(vx_ - 0.15f * dir_, -3.0f, 3.0f);
    x_ += vx_;
    y_ += vy_;
}

}  // namespace mvr
