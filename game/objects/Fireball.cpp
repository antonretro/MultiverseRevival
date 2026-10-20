#include "game/objects/Fireball.h"
#include <algorithm>
#include <cmath>

namespace mvr {

static constexpr int T = 16;
static constexpr float kRadius = 4.0f;

void Fireball::tick(const CollisionFn& c, float stageGravity) {
    if (!alive_) return;
    // horizontal: hitting a wall makes it pop
    x_ += vx_;
    const int tx = static_cast<int>(std::floor((x_ + (vx_ > 0 ? kRadius : -kRadius)) / T));
    if (c(tx, static_cast<int>(std::floor(y_ / T))) == TileCollision::Solid) { alive_ = false; return; }

    // vertical: bounce off floors
    vy_ = std::min(vy_ + stageGravity * 2.0f, 4.0f);
    const float prevBottom = y_ + kRadius;
    y_ += vy_;
    if (vy_ > 0) {
        const int ty = static_cast<int>(std::floor((y_ + kRadius) / T));
        const TileCollision k = c(static_cast<int>(std::floor(x_ / T)), ty);
        if (k == TileCollision::Solid || (k == TileCollision::SemiSolid && prevBottom <= ty * T + 0.01f)) {
            y_ = ty * T - kRadius;
            vy_ = -4.0f;  // original bounce speed
        }
    } else if (c(static_cast<int>(std::floor(x_ / T)), static_cast<int>(std::floor((y_ - kRadius) / T))) == TileCollision::Solid) {
        vy_ = 0;
    }
}

}  // namespace mvr
