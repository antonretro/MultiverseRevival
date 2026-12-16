#pragma once
#include <cstdint>
#include <functional>
#include <random>
#include "game/physics/TileCollision.h"

namespace mvr {

// 3029 Boomerang Bro: patrols, hops and throws boomerangs at Mario.
// Original: BoomerangBrothers (v5.22 class name; EnemyFactory case 0xbd5).
// ctor @ 0x0057ad90, state change vf45 @ 0x0057ae70, throw check vf261 @ 0x0057b1b0,
// projectile pos vf264 @ 0x0057b1f0, frame vf223 @ 0x0057b2f0.
// Status: confirmed unless marked.
//   patrol: home x +- 8 at +-0.5 (confirmed)
//   facing: toward Mario (confirmed)
//   throw check: rand() % 120 == 0 (vfunction261, confirmed)
//   throw loop: counter 1..15 held, released at 16, idle at 48 (confirmed)
//   hand: (x -/+ 8, y - 16) (confirmed)
//   frames: Enemy.sprite 108, 109 empty-handed, 110 holding boomerang (confirmed)
//   projectile: Boomerang (bullet 4009 / 0xfa9)
class BoomerangBrothers {
public:
    using CollisionFn = std::function<TileCollision(int tx, int ty)>;
    BoomerangBrothers(float feetX, float feetY, unsigned seed = 3029);

    bool tick(const CollisionFn& c, float stageGravity, float marioX);
    void knockAway(float fromX);

    float x() const { return x_; }
    float y() const { return y_; }
    void setPosition(float x, float y) { homeX_ += x - x_; x_ = x; y_ = y; }  // a crate lets it out (LevelViewer::releaseCrate)
    float halfWidth() const { return 7.0f; }
    float height() const { return 24.0f; }
    int facing() const { return facing_; }
    bool holding() const { return throwCounter_ >= 1 && throwCounter_ < 16; }
    int throwCounter() const { return throwCounter_; }
    float handX() const { return x_ + (facing_ < 0 ? -8.0f : 8.0f); }
    float handY() const { return y_ - 16.0f; }
    bool knockedAway() const { return knocked_; }
    int knockAge() const { return knockAge_; }  // ticks since it was knocked away: the HD "Die" animation's timer (GH-15)
    bool gone() const { return gone_; }
    bool onGround() const { return onGround_; }
    void setLevelBottom(float y) { levelBottom_ = y; }
    int frame(uint64_t tick) const;

    static constexpr int kThrowChance = 120, kJumpTimer = 96;
    static constexpr float kHopSpeed = -4.5f, kDropSpeed = -2.0f, kPatrol = 8.0f;

private:
    void moveX(const CollisionFn& c);
    void moveY(const CollisionFn& c);
    void chooseHop(const CollisionFn& c);

    float x_, y_, homeX_, vx_ = 0, vy_ = 0, dropFromY_ = 0;
    int facing_ = -1, timer_ = 0, throwCounter_ = 0;
    bool onGround_ = false, knocked_ = false, gone_ = false, dropping_ = false;
    int knockAge_ = 0;
    float levelBottom_ = 4096;
    std::minstd_rand rng_;
};

}  // namespace mvr
