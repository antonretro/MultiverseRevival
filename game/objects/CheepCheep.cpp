#include "game/objects/CheepCheep.h"
#include <algorithm>
#include <cmath>

namespace mvr {

static constexpr int T = 16;

CheepCheep::CheepCheep(float feetX, float feetY, int type)
    : x_(feetX), y_(feetY), type_(type) {
    vx_ = type == 3012 ? -0.5f : -0.35f;
}

void CheepCheep::knockAway(float fromX) {
    if (knocked_) return;
    knocked_ = true;
    vx_ = fromX < x_ ? 1.0f : -1.0f;
    vy_ = -3.0f;
}

int CheepCheep::frame(uint64_t tick) const {
    const int base = type_ == 3012 ? 63 : 61;
    return base + static_cast<int>((tick % 16) / 8);
}

void CheepCheep::tick(const CollisionFn& c, float stageGravity) {
    if (gone_) return;
    if (knocked_) {
        vy_ = std::min(vy_ + stageGravity, 4.0f);
        x_ += vx_;
        y_ += vy_;
        if (y_ > levelBottom_ + 64) gone_ = true;
        return;
    }

    const float nx = x_ + vx_;
    const int dir = vx_ > 0 ? 1 : -1;
    const int checkX = static_cast<int>(std::floor((nx + dir * halfWidth()) / T));
    const int ty = static_cast<int>(std::floor((y_ - height() / 2.0f) / T));
    if (c(checkX, ty) == TileCollision::Solid) {
        vx_ = -vx_;
    } else {
        x_ = nx;
    }
}

}  // namespace mvr
