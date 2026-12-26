#pragma once
#include <cstdint>
#include <functional>
#include "game/physics/TileCollision.h"

namespace mvr {

// 3025 Dry Bone: a Red Koopa made of bones. Stomped, it falls apart into a pile and rebuilds itself.
// Original: DryBone (v5.22 class name, derives RedTurtle; EnemyFactory case 0xbd1). ctor @ 0x00578380, state change
// vf45 @ 0x00578460, pile timers vf108 @ 0x00578b60, pile tick vf106 @ 0x00578be0, frame vf223 @ 0x005787f0, draw
// vf40 @ 0x00578e70. Status: confirmed unless marked.
//   walking       RedTurtle: 0.5 px per tick, starts left, turns at walls and at ledges                       (confirmed by inheritance)
//   gravity       ApplyGravity(1.0, 4.0): the stage gravity, fall capped at 4                                   (confirmed)
//   stomp         vf45 case 0x38: becomes the pile (state 0x33), speed 0, sound "BreakBlock" (the pile is
//                 not a kickable shell: vf178)                                                                (confirmed)
//   pile          245 ticks (timer > 0xf5 -> state 0x35); shakes (x - 1 while t & 7 < 4) from tick 200; the
//                 collapse plays during the first 9 ticks                                                      (confirmed)
//   rebuild       state 0x35 for 6 ticks, then it walks again                                                  (confirmed length; direction kept: inferred)
//   hit by fire / shell / star   falls apart into debris (state 0x3a, EffectDryBoneDebris), sound "Kicked"     (confirmed state; here it flies off
//                                                                                                                like the walkers: placed by eye)
//   frames        Enemy.sprite 53, 54 walking (every 8 ticks); collapse 55, 56, 57; pile 58                      (confirmed numbers)
//   Winged / FlyMode / MoveDistance (flying variant) and PowerUp are not rebuilt.
class DryBone {
public:
    enum class State { Walk, Pile, Rebuild, KnockedAway, Gone };
    using CollisionFn = std::function<TileCollision(int tx, int ty)>;

    DryBone(float feetX, float feetY);

    void tick(const CollisionFn& c, float stageGravity);
    // Mario landed on it: true when it fell apart (Mario bounces).
    bool stomp();
    void knockAway(float fromX);
    // True once after a hit that finishes it: the viewer throws its three bones (FUN_00483340 [C]); the body is not drawn any more.
    bool takeScatter() { const bool s = scatter_; scatter_ = false; return s; }
    bool facesRight() const { return facingRight_; }

    float x() const { return x_; }
    float y() const { return y_; }
    void setPosition(float x, float y) { x_ = x; y_ = y; }  // a crate lets it out (LevelViewer::releaseCrate)
    float vx() const { return vx_; }
    State state() const { return state_; }
    int timer() const { return timer_; }  // ticks in the current state
    bool harmful() const { return state_ == State::Walk; }
    void turnFromEnemy() { if (state_ == State::Walk) { vx_ = -vx_; facingRight_ = vx_ > 0; } }
    bool stompable() const { return state_ == State::Walk; }
    // Fireballs fizzle on it (row 172): Demo 2.1's "can be hit" for Dry Bones, FUN_00483850, takes kinds 1, 4-8, 10, 0xd, 0xe,
    // 0x10, 0x11 and not 2 (FireBall) [C]. Swap for hit::canBeHit(kind 2) once HitRules.h lands.
    bool fireproof() const { return true; }
    float halfWidth() const { return 7.0f; }
    float height() const { return state_ == State::Walk ? 24.0f : 8.0f; }
    void setLevelBottom(float y) { levelBottom_ = y; }
    int frame(uint64_t tick) const;
    bool flipX() const { return facingRight_ == kFramesFaceLeft; }
    bool flipY() const { return state_ == State::KnockedAway; }
    // Horizontal draw offset: the pile shakes in its last 45 ticks.
    float shake() const { return (state_ == State::Pile && timer_ > 200 && (timer_ & 7) < 4) ? -1.0f : 0.0f; }

    static constexpr int kPileTicks = 245, kShakeFrom = 200, kCollapseTicks = 9, kRebuildTicks = 6;
    // Which way the Enemy.sprite frames face (checked by eye): they are drawn mirrored when walking the other way.
    static constexpr bool kFramesFaceLeft = false;

private:
    void moveX(const CollisionFn& c);
    void moveY(const CollisionFn& c);
    bool groundAhead(const CollisionFn& c) const;

    float x_, y_, vx_ = -0.5f, vy_ = 0;
    State state_ = State::Walk;
    int timer_ = 0;
    bool scatter_ = false;
    bool onGround_ = false, facingRight_ = false;
    float levelBottom_ = 4096;
};

}  // namespace mvr
