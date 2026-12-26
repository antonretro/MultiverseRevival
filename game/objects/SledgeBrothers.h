#pragma once
#include <cstdint>
#include <functional>
#include <random>
#include "game/physics/TileCollision.h"

namespace mvr {

// 3023 Sledge Bro: heavyweight hammer brother. Patrols, hops, throws hammers,
// and when landing, shakes the screen and stuns Mario if on the ground.
// Original: SledgeBrothers (v5.22 class name; EnemyFactory case 0xbcf).
// ctor @ 0x005749c0, hand vf264 @ 0x00574a60, frame vf223 @ 0x00574b60,
// land/quake vf122 @ 0x00574f90, walk vf52, jump vf112 @ 0x00575090.
// Status: confirmed unless marked.
//   patrol: home x +- 8 at +-0.5 (confirmed)
//   facing: toward Mario (confirmed)
//   hop: vy = -4.5 (DAT_007c733c) / drop vy = -2.0 (confirmed)
//   landing quake: vf122 shakes screen and stuns Mario if on ground; plays "Cannon" sound (confirmed)
//   throw: rand() % 60 == 0; throwCounter 1..15 held, released at 16, idle at 48 (confirmed)
//   hand: (x -/+ 7, y - 32) (DAT_00790e98 = 32.0) (confirmed)
//   frames: Enemy.sprite 100, 101 walk (8 ticks/frame) / 102 throwing / 103 holding hammer (confirmed)
//   size: halfWidth 14.0, height 32.0 (confirmed)
class SledgeBrothers {
public:
    using CollisionFn = std::function<TileCollision(int tx, int ty)>;

    struct Output {
        bool throwHammer = false;
        bool quake = false;
    };

    SledgeBrothers(float feetX, float feetY, unsigned seed = 3023);

    Output tick(const CollisionFn& c, float stageGravity, float marioX);
    void knockAway(float fromX);

    float x() const { return x_; }
    float y() const { return y_; }
    void setPosition(float x, float y) { homeX_ += x - x_; x_ = x; y_ = y; }  // a crate lets it out (LevelViewer::releaseCrate)
    float halfWidth() const { return 14.0f; }
    float height() const { return 32.0f; }
    int facing() const { return facing_; }
    bool holding() const { return throwCounter_ >= 1 && throwCounter_ < 16; }
    int throwCounter() const { return throwCounter_; }
    float handX() const { return x_ + (facing_ < 0 ? -7.0f : 7.0f); }
    float handY() const { return y_ - 32.0f; }
    bool knockedAway() const { return knocked_; }
    int knockAge() const { return knockAge_; }  // ticks since it was knocked away: the HD "Die" animation's timer (GH-15)
    bool gone() const { return gone_; }
    bool onGround() const { return onGround_; }
    void setLevelBottom(float y) { levelBottom_ = y; }
    int frame(uint64_t tick) const;

    static constexpr int kThrowChance = 60, kJumpTimer = 96;
    void setThrowChance(int n) { throwChance_ = n > 0 ? n : 1; }  // 1 in n a tick; the Heavy Bros 120 [C]
    static constexpr float kHopSpeed = -4.5f, kDropSpeed = -2.0f, kPatrol = 8.0f;

private:
    void moveX(const CollisionFn& c);
    void moveY(const CollisionFn& c, bool& landed);
    void chooseHop(const CollisionFn& c);

    float x_, y_, homeX_;
    float vx_ = 0.5f, vy_ = 0.0f;
    float dropFromY_ = 0.0f;
    float levelBottom_ = 4096.0f;
    int facing_ = -1;
    int timer_ = 0;
    int throwCounter_ = 0;
    int throwChance_ = kThrowChance;
    bool onGround_ = false;
    bool airborne_ = false;  // off the ground at the end of a tick: only then is touching down a landing
    bool dropping_ = false;
    bool knocked_ = false;
    int knockAge_ = 0;
    bool gone_ = false;
    std::mt19937 rng_;
};

}  // namespace mvr
