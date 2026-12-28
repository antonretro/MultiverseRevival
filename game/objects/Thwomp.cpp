#include "game/objects/Thwomp.h"
#include <algorithm>
#include <cmath>

namespace mvr {

static constexpr int T = 16;

Thwomp::Thwomp(float feetX, float feetY, int direction, bool big)
    : x_(feetX), y_(feetY), homeX_(feetX), homeY_(feetY), dir_(std::clamp(direction, 0, 3)), big_(big) {}

void Thwomp::box(float& l, float& t, float& r, float& b) const {
    l = x_ - halfWidth();
    r = x_ + halfWidth();
    t = y_ - height();
    b = y_;
}

int Thwomp::frame() const {
    const bool sideways = dir_ == 1 || dir_ == 3;
    if (angry()) return sideways ? 178 : 94;
    if (nearMario_) return sideways ? 177 : 93;
    return sideways ? 177 : 92;
}

// Is the box at (nx, ny) overlapping a solid tile? Only the leading side matters, the box moves along one axis.
bool Thwomp::blocked(const CollisionFn& c, float nx, float ny) const {
    const float l = nx - halfWidth(), r = nx + halfWidth() - 0.01f, t = ny - height(), b = ny - 0.01f;
    if (dir_ == 0 || dir_ == 2) {
        const int ty = static_cast<int>(std::floor((dir_ == 0 ? b : t) / T));
        for (int tx = static_cast<int>(std::floor(l / T)); tx <= static_cast<int>(std::floor(r / T)); ++tx)
            if (c(tx, ty) == TileCollision::Solid) return true;
    } else {
        const int tx = static_cast<int>(std::floor((dir_ == 3 ? r : l) / T));
        for (int ty = static_cast<int>(std::floor(t / T)); ty <= static_cast<int>(std::floor(b / T)); ++ty)
            if (c(tx, ty) == TileCollision::Solid) return true;
    }
    return false;
}

void Thwomp::tick(const CollisionFn& c, float stageGravity, float ml, float mt, float mr, float mb, const HitFn& hit) {
    ++timer_;
    float l, t, r, b;
    box(l, t, r, b);
    // Mario in front (beyond the Thwomp's centre along the slam direction) and how far he is across the slam axis.
    const float midX = x_, midY = y_ - height() / 2, marioMidX = (ml + mr) / 2, marioMidY = (mt + mb) / 2;
    bool front;
    float gap;
    switch (dir_) {
        case 0: front = marioMidY > midY; gap = std::max({0.0f, ml - r, l - mr}); break;
        case 2: front = marioMidY < midY; gap = std::max({0.0f, ml - r, l - mr}); break;
        case 1: front = marioMidX < midX; gap = std::max({0.0f, mt - b, t - mb}); break;
        default: front = marioMidX > midX; gap = std::max({0.0f, mt - b, t - mb}); break;
    }
    nearMario_ = front && gap < kNearGap;

    switch (state_) {
        case State::Idle:
            if (timer_ > kWarnTicks && front && gap < kTriggerGap) { state_ = State::Warn; timer_ = 0; }
            break;
        case State::Warn:
            if (timer_ >= kWarnTicks) { state_ = State::Slam; timer_ = 0; speed_ = 0; }
            break;
        case State::Slam: {
            speed_ = std::min(speed_ + stageGravity, kMaxFall);
            // Move in whole-pixel steps so it stops flush with the tile it hits.
            float left = speed_;
            while (left > 0) {
                const float step = std::min(left, 1.0f);
                const float nx = x_ + dx() * step, ny = y_ + dy() * step;
                if (blocked(c, nx, ny)) {
                    // Every solid tile of the leading edge is hit once; it stops unless all of them gave way.
                    bool stop = !hit;
                    if (hit) {
                        const float bl = nx - halfWidth(), br = nx + halfWidth() - 0.01f, bt = ny - height(), bb = ny - 0.01f;
                        const auto cell = [](float v) { return static_cast<int>(std::floor(v / T)); };
                        const bool along = dir_ == 0 || dir_ == 2;
                        const int fixed = cell(dir_ == 0 ? bb : dir_ == 2 ? bt : dir_ == 3 ? br : bl);
                        for (int k = cell(along ? bl : bt); k <= cell(along ? br : bb); ++k) {
                            const int tx = along ? k : fixed, ty = along ? fixed : k;
                            if (c(tx, ty) == TileCollision::Solid && hit(tx, ty) == Hit::Stop) stop = true;
                        }
                    }
                    if (!stop) { speed_ = 0; break; }
                    // Snap flush to the tile it hit.
                    if (dir_ == 0) y_ = std::floor((ny - 0.01f) / T) * T;
                    else if (dir_ == 2) y_ = (std::floor((ny - height()) / T) + 1) * T + height();
                    else if (dir_ == 1) x_ = (std::floor((nx - halfWidth()) / T) + 1) * T + halfWidth();
                    else x_ = std::floor((nx + halfWidth() - 0.01f) / T) * T - halfWidth();
                    state_ = State::Landed;
                    timer_ = 0;
                    break;
                }
                x_ = nx;
                y_ = ny;
                left -= step;
            }
            // Safety net: never leave the level area (ours).
            if (std::fabs(x_ - homeX_) > 4096 || std::fabs(y_ - homeY_) > 4096) { state_ = State::Return; timer_ = 0; }
            break;
        }
        case State::Landed:
            if (timer_ >= kLandTicks) { state_ = State::Return; timer_ = 0; }
            break;
        case State::Return: {
            x_ -= dx() * kReturnSpeed;
            y_ -= dy() * kReturnSpeed;
            const bool home = dir_ == 0 ? y_ <= homeY_ : dir_ == 2 ? y_ >= homeY_ : dir_ == 1 ? x_ >= homeX_ : x_ <= homeX_;
            if (home) { x_ = homeX_; y_ = homeY_; state_ = State::Idle; timer_ = 0; }
            break;
        }
    }
}

}  // namespace mvr
