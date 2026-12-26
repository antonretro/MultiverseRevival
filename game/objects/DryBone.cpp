#include "game/objects/DryBone.h"
#include <algorithm>
#include <cmath>

namespace mvr {

static constexpr int T = 16;
static constexpr float kWalkSpeed = 0.5f;  // confirmed (RedTurtle)
static constexpr float kMaxFall = 4.0f;    // confirmed (ApplyGravity(1.0, 4.0))

DryBone::DryBone(float feetX, float feetY) : x_(feetX), y_(feetY) {}

bool DryBone::stomp() {
    if (state_ != State::Walk) return false;
    state_ = State::Pile;
    timer_ = 0;
    vx_ = 0;
    return true;
}

void DryBone::knockAway(float fromX) {
    if (state_ == State::KnockedAway || state_ == State::Gone) return;
    state_ = State::KnockedAway;
    scatter_ = true;
    vy_ = -3.0f;
    vx_ = (x_ >= fromX) ? 1.0f : -1.0f;
}

int DryBone::frame(uint64_t tick) const {
    switch (state_) {
        case State::Pile: return timer_ < kCollapseTicks ? 55 + timer_ / 3 : 58;
        case State::Rebuild: return 57 - std::min(2, timer_ / 2);
        default: return 53 + static_cast<int>((tick >> 3) & 1);
    }
}

void DryBone::tick(const CollisionFn& c, float stageGravity) {
    if (state_ == State::Gone) return;
    ++timer_;
    if (state_ == State::KnockedAway) {
        vy_ = std::min(vy_ + stageGravity, kMaxFall);
        x_ += vx_;
        y_ += vy_;
        if (y_ > levelBottom_ + 64) state_ = State::Gone;
        return;
    }
    if (state_ == State::Pile && timer_ > kPileTicks) { state_ = State::Rebuild; timer_ = 0; }
    else if (state_ == State::Rebuild && timer_ >= kRebuildTicks) {
        state_ = State::Walk;
        timer_ = 0;
        vx_ = facingRight_ ? kWalkSpeed : -kWalkSpeed;
    }
    if (state_ == State::Walk) {
        // Red Koopa rule: turn at ledges.
        if (onGround_ && !groundAhead(c)) vx_ = -vx_;
        facingRight_ = vx_ > 0;
    }
    vy_ = std::min(vy_ + stageGravity, kMaxFall);
    if (state_ == State::Walk) moveX(c);
    moveY(c);
    if (y_ > levelBottom_ + 64) state_ = State::Gone;
}

bool DryBone::groundAhead(const CollisionFn& c) const {
    const float aheadX = x_ + (vx_ > 0 ? halfWidth() + 1 : -halfWidth() - 1);
    return c(static_cast<int>(std::floor(aheadX / T)), static_cast<int>(std::floor((y_ + 1) / T))) != TileCollision::None;
}

void DryBone::moveX(const CollisionFn& c) {
    x_ += vx_;
    const float edge = vx_ > 0 ? x_ + halfWidth() - 0.01f : x_ - halfWidth();
    const int tx = static_cast<int>(std::floor(edge / T));
    for (int ty = static_cast<int>(std::floor((y_ - height()) / T)); ty <= static_cast<int>(std::floor((y_ - 0.01f) / T)); ++ty)
        if (vx_ != 0 && c(tx, ty) == TileCollision::Solid) {
            x_ = vx_ > 0 ? tx * T - halfWidth() : (tx + 1) * T + halfWidth();
            vx_ = -vx_;
            break;
        }
}

void DryBone::moveY(const CollisionFn& c) {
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

}  // namespace mvr
