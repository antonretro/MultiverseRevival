#include "game/objects/HammerBro.h"
#include <algorithm>
#include <cmath>

namespace mvr {

static constexpr int T = 16;

void ThrownHammer::tick(float stageGravity) {
    if (!alive_) return;
    ++age_;
    vy_ = std::min(vy_ + stageGravity, 4.0f);
    x_ += vx_;
    y_ += vy_;
    if (y_ > 8192) alive_ = false;
}

HammerBro::HammerBro(float feetX, float feetY, unsigned seed) : x_(feetX), y_(feetY), homeX_(feetX), rng_(seed) {
    vx_ = (rng_() & 1) == 0 ? -0.5f : 0.5f;  // state 4: rand() & 1 == 0 -> -0.5 else 0.5 (confirmed)
}

void HammerBro::knockAway(float fromX) {
    if (knocked_) return;
    knocked_ = true;
    vx_ = fromX < x_ ? 1.0f : -1.0f;
    vy_ = -3.0f;
    throwCounter_ = 0;
}

int HammerBro::frame(uint64_t tick) const {
    return (holding() ? 98 : 96) + static_cast<int>((tick % 12) / 6);
}

// Drop through or hop (timer 96). Drop = a small hop with the floor under it ignored on the way down.
void HammerBro::chooseHop(const CollisionFn& c) {
    bool drop = false;
    if ((rng_() & 1) != 0 && y_ < 200.0f) {
        const int fx = static_cast<int>(std::floor(x_ / T)), fy = static_cast<int>(std::floor(y_ / T));
        for (int k = 2; k < 7 && !drop; ++k)
            if (c(fx, fy + k) == TileCollision::Solid) drop = true;
        // Only worth dropping when it stands on a platform it can pass (semi-solid) (inferred).
        if (drop && c(fx, fy) != TileCollision::SemiSolid) drop = false;
    }
    if (drop) { vy_ = kDropSpeed; dropping_ = true; dropFromY_ = y_; }
    else vy_ = kHopSpeed;
    onGround_ = false;
}

bool HammerBro::tick(const CollisionFn& c, float stageGravity, float marioX) {
    if (gone_) return false;
    ++timer_;
    if (knocked_) {
        ++knockAge_;
        vy_ = std::min(vy_ + stageGravity, 4.0f);  // knocked away: full gravity, like the walkers (inferred)
        x_ += vx_;
        y_ += vy_;
        if (y_ > levelBottom_ + 64) gone_ = true;
        return false;
    }
    facing_ = marioX < x_ ? -1 : 1;

    // Pace around the post.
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

void HammerBro::moveX(const CollisionFn& c) {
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

void HammerBro::moveY(const CollisionFn& c) {
    const float prevY = y_;
    y_ += vy_;
    onGround_ = false;
    if (vy_ < 0) return;
    const int ty = static_cast<int>(std::floor(y_ / T));
    for (int tx = static_cast<int>(std::floor((x_ - halfWidth()) / T)); tx <= static_cast<int>(std::floor((x_ + halfWidth() - 0.01f) / T)); ++tx) {
        const TileCollision k = c(tx, ty);
        const bool passable = dropping_ && y_ < dropFromY_ + 20.0f;  // ignore semi-solid floors just after a drop
        if (k == TileCollision::Solid || (k == TileCollision::SemiSolid && prevY <= ty * T + 0.01f && !passable)) {
            y_ = static_cast<float>(ty * T);
            vy_ = 0;
            onGround_ = true;
            return;
        }
    }
}

}  // namespace mvr
