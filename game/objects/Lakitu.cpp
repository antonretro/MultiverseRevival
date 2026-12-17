#include "game/objects/Lakitu.h"
#include <algorithm>
#include <cmath>

namespace mvr {

Lakitu::Lakitu(float x, float y)
    : x_(x), y_(y), targetY_(y) {}

void Lakitu::knockAway(float fromX) {
    if (knocked_) return;
    knocked_ = true;
    vx_ = fromX < x_ ? 1.0f : -1.0f;
    vy_ = -3.0f;
}

int Lakitu::frame(uint64_t tick) const {
    (void)tick;
    // vf223 @ 0x0056d2c0: 0x45 (69) normal, 0x46 (70) preparing throw
    if (throwTimer_ > 0 && throwTimer_ <= 16) return 70;
    return 69;
}

Lakitu::Output Lakitu::tick(float stageGravity, float marioX) {
    Output out;
    if (gone_) return out;
    if (knocked_) {
        ++knockAge_;
        vy_ = std::min(vy_ + stageGravity, 4.0f);
        x_ += vx_;
        y_ += vy_;
        if (y_ > levelBottom_ + 64) {
            gone_ = true;
            out.dropCloud = true;
            out.cloudX = x_;
            out.cloudY = y_;
        }
        return out;
    }

    facing_ = marioX < x_ ? -1 : 1;

    // Follow Mario's horizontal coordinate with smooth pursuit
    const float dx = marioX - x_;
    if (std::fabs(dx) > 2.0f) {
        vx_ = std::clamp(dx * 0.05f, -1.5f, 1.5f);
    } else {
        vx_ = 0.0f;
    }
    x_ += vx_;

    // Gentle hover bob
    ++timer_;
    y_ = targetY_ + std::sin(timer_ * 0.05f) * 4.0f;

    // Throw cycle (every ~180 ticks)
    ++throwTimer_;
    if (throwTimer_ == 16) {
        out.dropSpiny = true;
    } else if (throwTimer_ >= 180) {
        throwTimer_ = 0;
    }
    return out;
}

void LakituCloud::tick(bool occupied, float moveX, float moveY) {
    if (waitingForRider_ && !occupied) return;
    waitingForRider_ = false;
    occupied_ = occupied;
    if (timeLeft_ > 0) --timeLeft_;
    if (occupied) {
        x_ += moveX;
        y_ += moveY;
    }
}

int LakituCloud::frame(uint64_t tick) const {
    (void)tick;
    // Vehicle.sprite 0 is empty. Enemy.sprite 69 includes the rider.
    return 0;
}

}  // namespace mvr
