#include "game/objects/Item.h"
#include <algorithm>
#include <cmath>

namespace mvr {

static constexpr int T = 16;

Item::Item(Kind kind, int blockTx, int blockTy)
    : kind_(kind), x_(blockTx * T + T / 2.0f), y_((blockTy + 1) * T), startY_((blockTy + 1) * T) {
    if (kind_ == Kind::Coin) vy_ = -4.0f;  // coin pops up out of the block (inferred height)
}

int Item::frame(uint64_t tick) const {
    // Frames placed by eye from Item.sprite (85 frames).
    switch (kind_) {
        case Kind::Coin: { static const int spin[] = {1, 13, 14, 13}; return spin[(tick / 4) % 4]; }
        case Kind::Mushroom: return 2;
        case Kind::OneUp: return 3;
        case Kind::FireFlower: return 4 + static_cast<int>(tick / 4) % 4;
        case Kind::Star: return 8 + static_cast<int>(tick / 4) % 3;
    }
    return 2;
}

void Item::tick(const CollisionFn& c, float stageGravity) {
    if (state_ == State::Gone) return;
    ++timer_;

    if (kind_ == Kind::Coin) {  // pop up and vanish: a counted coin, not a pickup
        vy_ += stageGravity;
        y_ += vy_;
        if (vy_ > 0 && y_ >= startY_ - T) state_ = State::Gone;
        return;
    }

    if (state_ == State::Emerging) {
        y_ -= 0.5f;  // rises one tile in 32 ticks
        if (y_ <= startY_ - T) {
            y_ = startY_ - T;
            state_ = State::Active;
            vx_ = (kind_ == Kind::FireFlower) ? 0.0f : 1.0f;
            if (kind_ == Kind::Star) vy_ = -4.0f;
        }
        return;
    }

    if (kind_ == Kind::FireFlower) return;  // flowers stay put
    vy_ = std::min(vy_ + stageGravity, 4.0f);
    moveX(c);
    moveY(c);
    if (y_ > 4096) state_ = State::Gone;
}

void Item::moveX(const CollisionFn& c) {
    x_ += vx_;
    const float half = 7.0f;
    const int top = static_cast<int>(std::floor((y_ - 14) / T));
    const int bottom = static_cast<int>(std::floor((y_ - 0.01f) / T));
    const int tx = static_cast<int>(std::floor((vx_ > 0 ? x_ + half - 0.01f : x_ - half) / T));
    for (int ty = top; ty <= bottom; ++ty)
        if (c(tx, ty) == TileCollision::Solid) {
            x_ = vx_ > 0 ? tx * T - half : (tx + 1) * T + half;
            vx_ = -vx_;
            return;
        }
}

void Item::moveY(const CollisionFn& c) {
    const float prevY = y_;
    y_ += vy_;
    if (vy_ < 0) return;
    const float half = 7.0f;
    const int ty = static_cast<int>(std::floor(y_ / T));
    for (int tx = static_cast<int>(std::floor((x_ - half) / T)); tx <= static_cast<int>(std::floor((x_ + half - 0.01f) / T)); ++tx) {
        const TileCollision k = c(tx, ty);
        if (k == TileCollision::Solid || (k == TileCollision::SemiSolid && prevY <= ty * T + 0.01f)) {
            y_ = static_cast<float>(ty * T);
            vy_ = (kind_ == Kind::Star) ? -4.0f : 0.0f;  // stars keep bouncing
            return;
        }
    }
}

}  // namespace mvr
