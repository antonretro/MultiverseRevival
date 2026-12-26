#include "game/objects/Lakitu.h"
#include <algorithm>
#include <cmath>

namespace mvr {

Lakitu::Lakitu(float x, float y)
    : x_(x), y_(y), targetY_(y), rng_(static_cast<uint32_t>(static_cast<int>(x) * 73856093 ^ static_cast<int>(y) * 19349663) | 1u) {}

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

Lakitu::Output Lakitu::tick(float stageGravity, float marioX, int alreadyOut) {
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

    // The throw (Lakitu.h). A fixed generator, so replays stay identical (the original uses rand()).
    const int id = throwId();
    if (id < 0) return out;
    if (throwTimer_ == 0) {
        rng_ = rng_ * 1664525u + 1013904223u;
        if ((rng_ >> 16) % kStartChance == 0) throwTimer_ = 1;
        return out;
    }
    if (++throwTimer_ == kThrowTick) {
        if (alreadyOut < (id == 2023 ? kMaxCoins : kMaxOut)) {
            out.throwId = id;
            out.throwVy = id == 3018 ? -2.0f : -3.0f;
        } else {
            throwTimer_ = 1;
        }
    } else if (throwTimer_ >= kThrowEnd) {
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
