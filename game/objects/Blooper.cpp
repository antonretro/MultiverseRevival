#include "game/objects/Blooper.h"
#include <algorithm>
#include <cmath>

namespace mvr {

Blooper::Blooper(float feetX, float feetY) : x_(feetX), y_(feetY) {}

void Blooper::knockAway(float fromX) {
    if (knocked_) return;
    knocked_ = true;
    vx_ = fromX < x_ ? 1.0f : -1.0f;
    vy_ = -3.0f;
}

int Blooper::frame(uint64_t tick) const {
    (void)tick;
    // vf223 @ 0x00569780: frame 59 (closed tentacles), 60 (swimming open)
    return pulsing_ ? 60 : 59;
}

void Blooper::tick(const CollisionFn& c, float stageGravity, float marioX, float marioY) {
    (void)c;
    if (gone_) return;
    if (knocked_) {
        ++knockAge_;
        vy_ = std::min(vy_ + stageGravity, 4.0f);
        x_ += vx_;
        y_ += vy_;
        if (y_ > levelBottom_ + 64) gone_ = true;
        return;
    }

    ++timer_;
    if (!pulsing_) {
        // Sinking state: vy = 0.75, vx = 0
        vy_ = 0.75f;
        vx_ = 0.0f;
        x_ += vx_;
        y_ += vy_;
        // When sinking below Mario or after 45 ticks, pulse up toward Mario
        if (y_ >= marioY + 16.0f || timer_ >= 45) {
            pulsing_ = true;
            timer_ = 0;
            vy_ = -1.5f;
            vx_ = marioX < x_ ? -1.5f : 1.5f;
        }
    } else {
        // Pulsing / propelling state: moves diagonally up for 24 ticks
        x_ += vx_;
        y_ += vy_;
        if (timer_ >= 24) {
            pulsing_ = false;
            timer_ = 0;
            vy_ = 0.75f;
            vx_ = 0.0f;
        }
    }
}

}  // namespace mvr
