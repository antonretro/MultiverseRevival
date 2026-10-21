#include "game/objects/IceBrothers.h"
#include <algorithm>
#include <cmath>

namespace mvr {

static constexpr int T = 16;

static bool solidAt(const IceBall::CollisionFn& c, float x, float y) {
    return c(static_cast<int>(std::floor(x / T)), static_cast<int>(std::floor(y / T))) == TileCollision::Solid;
}

void IceBall::tick(const CollisionFn& c) {
    if (!alive_) return;
    if (rising_) {
        vy_ += bounces_ >= 2 ? 0.1f : 0.2f;
        if (vy_ >= 1.0f) rising_ = false;
    } else if (vy_ < 5.0f) {
        vy_ += bounces_ == 0 ? 0.125f : 0.0625f;
    }
    x_ += vx_;
    if (solidAt(c, x_ + (vx_ > 0 ? 4.0f : -4.0f), y_ - 4)) { alive_ = false; return; }  // wall: gone
    const float prevY = y_;
    y_ += vy_;
    if (vy_ > 0) {
        const int ty = static_cast<int>(std::floor(y_ / T));
        const TileCollision k = c(static_cast<int>(std::floor(x_ / T)), ty);
        if (k == TileCollision::Solid || (k == TileCollision::SemiSolid && prevY <= ty * T + 0.01f)) {
            y_ = static_cast<float>(ty * T);
            if (++bounces_ >= 2) { alive_ = false; return; }
            vx_ *= 0.75f;
            vy_ = -4.0f;
            rising_ = true;
        }
    }
    if (y_ > 8192) alive_ = false;
}

IceBrothers::IceBrothers(float feetX, float feetY, unsigned seed) : x_(feetX), y_(feetY), homeX_(feetX), rng_(seed) {}

void IceBrothers::knockAway(float fromX) {
    if (knocked_) return;
    knocked_ = true;
    vx_ = fromX < x_ ? 1.0f : -1.0f;  // same knock-away as the walkers (Enemy.cpp, inferred)
    vy_ = -3.0f;
    throwCounter_ = 0;
}

bool IceBrothers::tick(const CollisionFn& c, float marioX, float stageGravity) {
    if (gone_) return false;
    ++timer_;
    if (knocked_) {
        vy_ = std::min(vy_ + 0.5f * stageGravity, 4.0f);
        x_ += vx_;
        y_ += vy_;
        if (y_ > levelBottom_ + 64) gone_ = true;
        return false;
    }
    facing_ = marioX < x_ ? -1 : 1;

    // Patrol around home x.
    const float range = 8.0f;
    if (x_ < homeX_ - range) vx_ = 0.5f;
    else if (x_ > homeX_ + range) vx_ = -0.5f;
    else if (timer_ % 180 == 179) {
        const int pick = static_cast<int>(rng_() % 3);
        vx_ = pick == 0 ? 0.0f : pick == 1 ? -0.5f : 0.5f;
    }
    moveX(c);
    vy_ = std::min(vy_ + 0.5f * stageGravity, 4.0f);
    moveY(c);
    if (y_ > levelBottom_ + 64) gone_ = true;

    // Throw loop.
    bool release = false;
    if (throwCounter_ == 0) {
        if (rng_() % kThrowChance == 0) throwCounter_ = 1;
    } else {
        ++throwCounter_;
        if (throwCounter_ == 16) release = true;
        if (throwCounter_ >= 48) throwCounter_ = 0;
    }
    return release;
}

void IceBrothers::moveX(const CollisionFn& c) {
    if (vx_ == 0) return;
    x_ += vx_;
    const float edge = vx_ > 0 ? x_ + halfWidth() - 0.01f : x_ - halfWidth();
    const int tx = static_cast<int>(std::floor(edge / T));
    for (int ty = static_cast<int>(std::floor((y_ - height()) / T)); ty <= static_cast<int>(std::floor((y_ - 0.01f) / T)); ++ty)
        if (c(tx, ty) == TileCollision::Solid) {
            x_ = vx_ > 0 ? tx * T - halfWidth() : (tx + 1) * T + halfWidth();
            vx_ = -vx_;
            return;
        }
}

void IceBrothers::moveY(const CollisionFn& c) {
    const float prevY = y_;
    y_ += vy_;
    onGround_ = false;
    if (vy_ < 0) return;
    const int ty = static_cast<int>(std::floor(y_ / T));
    for (int tx = static_cast<int>(std::floor((x_ - halfWidth()) / T)); tx <= static_cast<int>(std::floor((x_ + halfWidth() - 0.01f) / T)); ++tx) {
        const TileCollision k = c(tx, ty);
        if (k == TileCollision::Solid || (k == TileCollision::SemiSolid && prevY <= ty * T + 0.01f)) {
            y_ = static_cast<float>(ty * T);
            vy_ = 0;
            onGround_ = true;
            return;
        }
    }
}

int IceBrothers::frame(uint64_t tick) const {
    const int step = static_cast<int>(tick / 6) & 1;
    return (holding() ? 0xbc : 0xba) + step;
}

}  // namespace mvr
