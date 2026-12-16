#include "game/objects/BoomerangBrothers.h"
#include <algorithm>
#include <cmath>

namespace mvr {

static constexpr int T = 16;

BoomerangBrothers::BoomerangBrothers(float feetX, float feetY, unsigned seed)
    : x_(feetX), y_(feetY), homeX_(feetX), rng_(seed) {
    vx_ = (rng_() & 1) == 0 ? -0.5f : 0.5f;
}

void BoomerangBrothers::knockAway(float fromX) {
    if (knocked_) return;
    knocked_ = true;
    vx_ = fromX < x_ ? 1.0f : -1.0f;
    vy_ = -3.0f;
    throwCounter_ = 0;
}

int BoomerangBrothers::frame(uint64_t tick) const {
    // vf223 @ 0x0057b2f0: frames 108, 109 walking; 110 holding/throwing
    if (holding() || throwCounter_ >= 16) return 110;
    return 108 + static_cast<int>((tick % 12) / 6);
}

void BoomerangBrothers::chooseHop(const CollisionFn& c) {
    bool drop = false;
    if ((rng_() & 1) != 0 && y_ < 200.0f) {
        const int fx = static_cast<int>(std::floor(x_ / T)), fy = static_cast<int>(std::floor(y_ / T));
        for (int k = 2; k < 7 && !drop; ++k)
            if (c(fx, fy + k) == TileCollision::Solid) drop = true;
        if (drop && c(fx, fy) != TileCollision::SemiSolid) drop = false;
    }
    if (drop) { vy_ = kDropSpeed; dropping_ = true; dropFromY_ = y_; }
    else vy_ = kHopSpeed;
    onGround_ = false;
}

bool BoomerangBrothers::tick(const CollisionFn& c, float stageGravity, float marioX) {
    if (gone_) return false;
    ++timer_;
    if (knocked_) {
        ++knockAge_;
        vy_ = std::min(vy_ + stageGravity, 4.0f);
        x_ += vx_;
        y_ += vy_;
        if (y_ > levelBottom_ + 64) gone_ = true;
        return false;
    }
    facing_ = marioX < x_ ? -1 : 1;

    // Patrol home X +- 8
    if (x_ < homeX_ - kPatrol) vx_ = 0.5f;
    else if (x_ > homeX_ + kPatrol) vx_ = -0.5f;
    moveX(c);

    if (onGround_ && timer_ >= kJumpTimer) {
        chooseHop(c);
        timer_ = 0;
    }
    vy_ = std::min(vy_ + stageGravity * 0.5f, 4.0f);
    moveY(c);
    if (onGround_) dropping_ = false;
    if (y_ > levelBottom_ + 64) gone_ = true;

    // Throw loop: 1 in 120 idle (vfunction261, confirmed)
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

void BoomerangBrothers::moveX(const CollisionFn& c) {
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

void BoomerangBrothers::moveY(const CollisionFn& c) {
    y_ += vy_;
    onGround_ = false;
    if (vy_ >= 0) {
        const int ty = static_cast<int>(std::floor(y_ / T));
        const int ltx = static_cast<int>(std::floor((x_ - halfWidth() + 1) / T));
        const int rtx = static_cast<int>(std::floor((x_ + halfWidth() - 1) / T));
        for (int tx = ltx; tx <= rtx; ++tx) {
            const TileCollision col = c(tx, ty);
            const bool semi = col == TileCollision::SemiSolid && (!dropping_ || y_ > dropFromY_ + 16);
            if (col == TileCollision::Solid || semi) {
                y_ = ty * T;
                vy_ = 0;
                onGround_ = true;
                return;
            }
        }
    } else {
        const int ty = static_cast<int>(std::floor((y_ - height()) / T));
        const int ltx = static_cast<int>(std::floor((x_ - halfWidth() + 1) / T));
        const int rtx = static_cast<int>(std::floor((x_ + halfWidth() - 1) / T));
        for (int tx = ltx; tx <= rtx; ++tx)
            if (c(tx, ty) == TileCollision::Solid) {
                y_ = (ty + 1) * T + height();
                vy_ = 0;
                return;
            }
    }
}

}  // namespace mvr
