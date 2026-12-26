#include "game/objects/SledgeBrothers.h"
#include <algorithm>
#include <cmath>

namespace mvr {

static constexpr int T = 16;

SledgeBrothers::SledgeBrothers(float feetX, float feetY, unsigned seed)
    : x_(feetX), y_(feetY), homeX_(feetX), rng_(seed) {
    vx_ = (rng_() & 1) == 0 ? -0.5f : 0.5f;
}

void SledgeBrothers::knockAway(float fromX) {
    if (knocked_) return;
    knocked_ = true;
    vx_ = fromX < x_ ? 1.0f : -1.0f;
    vy_ = -3.0f;
    throwCounter_ = 0;
}

int SledgeBrothers::frame(uint64_t tick) const {
    // vf223 @ 0x00574b60: 100, 101 walking; 103 holding; 102 throwing
    if (holding()) return 103;
    if (throwCounter_ >= 16) return 102;
    return 100 + static_cast<int>((tick % 16) / 8);
}

void SledgeBrothers::chooseHop(const CollisionFn& c) {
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

SledgeBrothers::Output SledgeBrothers::tick(const CollisionFn& c, float stageGravity, float marioX) {
    Output out;
    if (gone_) return out;
    ++timer_;
    if (knocked_) {
        ++knockAge_;
        vy_ = std::min(vy_ + stageGravity, 4.0f);
        x_ += vx_;
        y_ += vy_;
        if (y_ > levelBottom_ + 64) gone_ = true;
        return out;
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

    // Gravity: ApplyGravity(0.5, 4.0)
    vy_ = std::min(vy_ + 0.5f * stageGravity, 4.0f);
    bool landed = false;
    moveY(c, landed);
    // The quake is the landing of a hop or fall. moveY lands him on every tick he stands, so he shook the screen and stunned Mario
    // the whole time (2026-12-25).
    if (landed && airborne_) out.quake = true;
    airborne_ = !onGround_;

    // Throw cycle: 1..15 hold, 16 release, 48 idle again
    if (throwCounter_ == 0) {
        if (onGround_ && (rng_() % static_cast<unsigned>(throwChance_)) == 0) throwCounter_ = 1;
    } else {
        ++throwCounter_;
        if (throwCounter_ == 16) out.throwHammer = true;
        else if (throwCounter_ >= 48) throwCounter_ = 0;
    }
    return out;
}

void SledgeBrothers::moveX(const CollisionFn& c) {
    const float nx = x_ + vx_;
    const int dir = vx_ > 0 ? 1 : -1;
    const int checkX = static_cast<int>(std::floor((nx + dir * halfWidth()) / T));
    const int topY = static_cast<int>(std::floor((y_ - height() + 1) / T));
    const int botY = static_cast<int>(std::floor((y_ - 1) / T));
    bool blocked = false;
    for (int ty = topY; ty <= botY; ++ty) {
        if (c(checkX, ty) == TileCollision::Solid) { blocked = true; break; }
    }
    if (blocked) {
        vx_ = -vx_;
    } else {
        x_ = nx;
    }
}

void SledgeBrothers::moveY(const CollisionFn& c, bool& landed) {
    landed = false;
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
                dropping_ = false;
                landed = true;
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
