#pragma once
#include <functional>
#include "game/physics/TileCollision.h"

namespace mvr {

// Fire Mario's fireball.
// Original (v5.22): FireBall ctor @ 0x005b7480 sets vx = 4, vy = 4 (thrown diagonally down);
// FireBall::vfunction45 @ 0x005b75b0 sets vy = -4 when it bounces (confirmed).
// Inferred: gravity (2x stage gravity), max fall 4, explodes on walls, lives until off-screen.
class Fireball {
public:
    using CollisionFn = std::function<TileCollision(int tx, int ty)>;
    Fireball(float x, float y, int dir) : x_(x), y_(y), vx_(4.0f * dir), vy_(4.0f) {}

    void tick(const CollisionFn& c, float stageGravity);
    void pop() { alive_ = false; }

    bool alive() const { return alive_; }
    float x() const { return x_; }
    float y() const { return y_; }  // centre
    float vx() const { return vx_; }
    int frame(uint64_t tick) const { return static_cast<int>(tick / 3) % 4; }  // Bullet.sprite 0–3 (placed by eye)

private:
    float x_, y_, vx_, vy_;
    bool alive_ = true;
};

}  // namespace mvr
