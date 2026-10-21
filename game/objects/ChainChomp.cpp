#include "game/objects/ChainChomp.h"
#include <algorithm>
#include <cmath>

namespace mvr {

static constexpr int T = 16;
static constexpr float kPi = 3.14159265358979f;

ChainChomp::ChainChomp(float feetX, float feetY, bool chained, bool powerUp, unsigned seed)
    : x_(feetX), y_(feetY), stakeX_(feetX), stakeY_(feetY), chained_(chained), powerUp_(powerUp), seed_(seed) {
    updateLinks();
}

// MSVC rand(), the original's source.
unsigned ChainChomp::rand() {
    seed_ = seed_ * 214013u + 2531011u;
    return (seed_ >> 16) & 0x7fff;
}

int ChainChomp::frame() const {
    if (state_ == State::Hop) return 0x41 + ((age_ & 15) >> 3);
    return 0x42;
}

void ChainChomp::knockAway(float fromX) {
    if (state_ == State::Dying || state_ == State::Gone) return;
    state_ = State::Dying;
    vx_ = fromX < x_ ? 1.0f : -1.0f;
    vy_ = -3.0f;
}

void ChainChomp::updateLinks() {
    // Link 0 sits at the chomp, the others are pulled to stay within 12 px of their neighbour; the last is held to the
    // anchor when the chain is taut. A simple rope, placed by eye.
    const float ax = anchorX(), ay = anchorY();
    const float cx = x_, cy = y_ - 4.0f;
    for (int i = 0; i < kLinks; ++i) {
        const float f = static_cast<float>(i + 1) / static_cast<float>(kLinks + 1);
        links_[i].x = cx + (ax - cx) * f;
        links_[i].y = cy + (ay - cy) * f + (std::sin(f * kPi) * 3.0f);  // a small sag
    }
}

void ChainChomp::tick(const CollisionFn& c, float stageGravity, float marioX, float marioY) {
    if (state_ == State::Gone) return;
    if (state_ == State::Dying) {
        vy_ = std::min(vy_ + stageGravity, 4.0f);
        x_ += vx_;
        y_ += vy_;
        if (y_ > levelBottom_ + 64) state_ = State::Gone;
        return;
    }
    ++age_;

    if (!chained_) {
        // Free: a hopping walk toward the way it faces; it turns around at walls.
        facing_ = marioX < x_ ? -1 : 1;
        if (state_ == State::Hop) {
            vx_ = static_cast<float>(facing_);
            vy_ = -std::sin(2.0f * static_cast<float>(age_ % 180) * kPi / 180.0f) * 0.5f;
        }
        moveX(c);
        moveY(c);
        if (onGround_ && age_ % 180 == 0) vy_ = -2.5f;
        if (y_ > levelBottom_ + 64) state_ = State::Gone;
        return;
    }

    if (state_ == State::Hop && falling_) {  // after a lunge: down to the ground first (placed by eye)
        facing_ = marioX < x_ ? -1 : 1;
        vx_ = 0;
        vy_ = std::min(vy_ + stageGravity, 4.0f);
        moveY(c);
        if (onGround_) { falling_ = false; age_ = 0; }
    } else if (state_ == State::Hop) {
        facing_ = marioX < x_ ? -1 : 1;
        const float t = static_cast<float>(age_ % 180);
        vy_ = -std::sin(2.0f * t * kPi / 180.0f) * 0.5f;  // vf115: -sin(age * 2 deg) * 0.5
        // Back toward the stake at 0.5 when it has drifted off.
        vx_ = std::fabs(stakeX_ - x_) > 2.0f ? (x_ < stakeX_ ? 0.5f : -0.5f) : 0.0f;
        moveX(c);
        moveY(c);
        if (age_ > kHopMin && std::fabs(stakeX_ - x_) < 16.0f && onGround_) { state_ = State::Stand; age_ = 0; vx_ = vy_ = 0; }
    } else if (state_ == State::Stand) {
        vx_ = vy_ = 0;
        moveY(c);  // settle on the ground
        if (age_ == kStandTicks) {
            // Pick the target (state 2) and start the lunge (state 7).
            float tx = marioX, ty = marioY;
            if ((rand() & 1) != 0) {
                tx = marioX + static_cast<float>(rand() % 100) - static_cast<float>(rand() % 100);
                ty = marioY + static_cast<float>(rand() % 100) - static_cast<float>(rand() % 100);
            }
            if (ty >= y_) ty = y_ - (ty - y_);  // below the chomp: mirrored above it
            facing_ = tx < x_ ? -1 : 1;
            vx_ = std::clamp((tx - x_) / 10.0f, -4.0f, 4.0f);
            vy_ = std::clamp((ty - y_) / 10.0f, -4.0f, 4.0f);
            state_ = State::Lunge;
            age_ = 0;
        }
    } else if (state_ == State::Lunge) {
        const float dx = x_ - anchorX(), dy = (y_ - 4.0f) - anchorY();
        const float d = std::sqrt(dx * dx + dy * dy);
        if (d > kStopDistance) {
            vx_ = vy_ = 0;
            if (d > kBreakDistance) { chained_ = false; state_ = State::Hop; age_ = 0; }
        }
        x_ += vx_;
        y_ += vy_;
        // Keep out of walls.
        if (c(static_cast<int>(std::floor(x_ / T)), static_cast<int>(std::floor((y_ - 1) / T))) == TileCollision::Solid) {
            x_ -= vx_;
            y_ -= vy_;
            vx_ = vy_ = 0;
        }
        if (age_ >= kLungeTicks) { state_ = State::Hop; age_ = 0; vx_ = vy_ = 0; falling_ = true; }
    }
    if (y_ > levelBottom_ + 64) state_ = State::Gone;
    updateLinks();
}

void ChainChomp::moveX(const CollisionFn& c) {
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

void ChainChomp::moveY(const CollisionFn& c) {
    const float prevY = y_;
    // The sine bob is already the whole vertical motion while hopping on the ground; gravity pulls it back to the
    // floor so the bob rests on it.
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
