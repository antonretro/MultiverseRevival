#include "game/objects/CheepCheep.h"
#include <algorithm>
#include <cmath>

namespace mvr {

static constexpr int T = 16;

CheepCheep::CheepCheep(float feetX, float feetY, int type)
    : x_(feetX), y_(feetY), type_(type) {
    if (flyingType()) {
        swimming_ = false;
        vx_ = swimSpeed_ = 0;
        return;
    }
    vx_ = type == 3012 ? -0.5f : -0.35f;
    swimSpeed_ = std::fabs(vx_);
}

void CheepCheep::launch(float cameraCentre, unsigned offsetRoll, unsigned speedRoll) {
    if (!waitingToLeap()) return;
    // Demo 2.1 FUN_00474e00 and FUN_00474d70: offset first, then face inward.
    x_ += static_cast<int>(offsetRoll % 160) - 80;
    dir_ = x_ >= cameraCentre ? -1 : 1;
    vx_ = static_cast<float>(dir_) * (speedRoll % 20) / 10.0f;
    vy_ = -4.2f;
    launched_ = true;
}

void CheepCheep::knockAway(float fromX) {
    if (knocked_) return;
    knocked_ = true;
    vx_ = fromX < x_ ? 1.0f : -1.0f;
    vy_ = -3.0f;
}

int CheepCheep::frame(uint64_t tick) const {
    const int base = type_ == 3012 || type_ == 3014 ? 63 : 61;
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

    if (flyingType()) {
        if (!launched_) return;
        // FUN_00474ea0: ballistic flight. Only retire on descent below the view.
        vy_ = std::min(vy_ + 0.125f * stageGravity, 4.0f);
        x_ += vx_;
        y_ += vy_;
        if (vy_ > 0 && y_ > levelBottom_ + height()) gone_ = true;
        return;
    }
    const float midY = y_ - height() / 2.0f;
    // The front can span two tile rows. Use half-open bounds so a floor touching
    // the bottom of the fish does not act as a wall (GH-30).
    auto wallAhead = [&](float dx) {
        const int col = dx < 0 ? static_cast<int>(std::floor((x_ + dx - halfWidth()) / T))
                               : static_cast<int>(std::ceil((x_ + dx + halfWidth()) / T)) - 1;
        const int top = static_cast<int>(std::floor((y_ - height()) / T));
        const int bottom = static_cast<int>(std::ceil(y_ / T)) - 1;
        return c(col, top) == TileCollision::Solid || (bottom != top && c(col, bottom) == TileCollision::Solid);
    };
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
        TileCollision k = c(col, row);
        // On crossing the top of a ledge, either foot can land before the
        // centre does. Preserve the centre sample for sloped surfaces.
        if (y_ <= row * T && k != TileCollision::Solid && k != TileCollision::SemiSolid) {
            const int left = static_cast<int>(std::floor((x_ - halfWidth()) / T));
            const int right = static_cast<int>(std::ceil((x_ + halfWidth()) / T)) - 1;
            if (left != right) {
                const auto edge = c(col == left ? right : left, row);
                if (edge == TileCollision::Solid || edge == TileCollision::SemiSolid) k = edge;
            }
        }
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
            if (wallAhead(vx_))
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

    // CanSwimSafely [C]: a wall, or a step that would take its front out of the water, turns it round.
    const auto blocked = [&](float dx) {
        return wallAhead(dx) || (water && !water(x_ + dx + std::copysign(halfWidth(), dx), midY));
    };
    if (blocked(vx_)) {
        // Stay still in a one-tile pocket. Retry both exits as the level changes.
        if (!blocked(-vx_)) vx_ = -vx_;
    } else {
        x_ += vx_;
    }
    dir_ = vx_ < 0 ? -1 : 1;
}

}  // namespace mvr
