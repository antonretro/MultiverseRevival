#include "game/objects/CheepCheep.h"
#include <algorithm>
#include <cmath>

namespace mvr {

static constexpr int T = 16;

CheepCheep::CheepCheep(float feetX, float feetY, int type)
    : x_(feetX), y_(feetY), type_(type) {
    vx_ = type == 3012 ? -0.5f : -0.35f;
    swimSpeed_ = std::fabs(vx_);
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

void CheepCheep::tick(const CollisionFn& c, float stageGravity, const WaterFn& water) {
    if (gone_) return;
    if (knocked_) {
        ++knockAge_;
        vy_ = std::min(vy_ + stageGravity, 4.0f);
        x_ += vx_;
        y_ += vy_;
        if (y_ > levelBottom_ + 64) gone_ = true;
        return;
    }

    const float midY = y_ - height() / 2.0f;
    const bool wet = !water || water(x_, midY);
    if (!wet) {
        // State 9 [C]: it falls (0.5 x stage gravity, cap 4.0) and keeps its sideways speed until it lands; on the ground it
        // lies still [I].
        if (swimming_) { swimming_ = false; vy_ = 0.0f; }
        if (vx_ != 0.0f) dir_ = vx_ < 0 ? -1 : 1;
        vy_ = std::min(vy_ + kFallAccel * stageGravity, kFallCap);
        const float ny = y_ + vy_;
        const int row = static_cast<int>(std::floor(ny / T));
        const int col = static_cast<int>(std::floor(x_ / T));
        const TileCollision k = c(col, row);
        const float slopeY = isSlope(k) ? slopeSurfaceY(k, col, row, x_) : 0.0f;
        if (vy_ >= 0.0f && isSlope(k) && ny >= slopeY) {  // lands on a slope's surface (review), not the solid row below
            y_ = slopeY;
            vy_ = 0.0f;
            vx_ = 0.0f;
        } else if (vy_ >= 0.0f && (k == TileCollision::Solid || (k == TileCollision::SemiSolid && y_ <= row * T + 0.01f))) {
            y_ = static_cast<float>(row * T);
            vy_ = 0.0f;
            vx_ = 0.0f;
        } else {
            y_ = ny;
        }
        if (vx_ != 0.0f) {
            const int side = vx_ > 0 ? 1 : -1;
            if (c(static_cast<int>(std::floor((x_ + vx_ + side * halfWidth()) / T)), static_cast<int>(std::floor((y_ - height() / 2.0f) / T))) == TileCollision::Solid)
                vx_ = 0.0f;
            else
                x_ += vx_;
        }
        if (y_ > levelBottom_ + 64) gone_ = true;
        return;
    }
    if (!swimming_) {  // back in the water: swim again (state 0x15) [C], at its own speed the way it faces
        swimming_ = true;
        vy_ = 0.0f;
        vx_ = swimSpeed_ * static_cast<float>(dir_);
    }

    const float nx = x_ + vx_;
    const int dir = vx_ > 0 ? 1 : -1;
    const int checkX = static_cast<int>(std::floor((nx + dir * halfWidth()) / T));
    const int ty = static_cast<int>(std::floor(midY / T));
    // CanSwimSafely [C]: a wall, or a step that would take its front out of the water, turns it round.
    if (c(checkX, ty) == TileCollision::Solid || (water && !water(nx + dir * halfWidth(), midY))) {
        vx_ = -vx_;
    } else {
        x_ = nx;
    }
    dir_ = vx_ < 0 ? -1 : 1;
}

}  // namespace mvr
