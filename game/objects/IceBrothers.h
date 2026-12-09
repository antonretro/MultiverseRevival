#pragma once
#include <cstdint>
#include <functional>
#include <random>
#include <vector>
#include "game/physics/TileCollision.h"

namespace mvr {

// 4011 IceBall: thrown by Ice Bros. Freezes Mario instead of hurting him.
// Original: IceBall (v7.8; BulletFactory case 0xfab, fall vf38 @ 0x0043be10, bounce vf53 @ 0x0043c3a0, rise
// FUN_0043c520, hit vf265 @ 0x0043cbf0, frame vf238 @ 0x0043d710).
//   spawn     vx 3.5 (toward the thrower's facing), vy 2.0                                         (confirmed)
//   falling   vy += 0.125 (0.0625 after the first bounce) while vy < 5                             (confirmed)
//   landing   1st: vx *= 0.75, vy = -4 and rise with vy += 0.2 until vy >= 1; 2nd: destroyed       (confirmed; the
//                                                                                                   vy >= 1 switch inferred)
//   walls     destroyed                                                                            (confirmed)
//   Mario     frozen (FrozenIce 6036) unless dying / starred / blinking; sound "Freeze", else
//             "IceBallBreak"; the ball is gone either way                                          (confirmed)
//   frame     Bullet.sprite 0x24 (36)                                                              (confirmed)
class IceBall {
public:
    using CollisionFn = std::function<TileCollision(int tx, int ty)>;
    IceBall(float x, float y, int dir) : x_(x), y_(y), vx_(3.5f * dir), vy_(2.0f) {}
    void tick(const CollisionFn& c);
    void pop() { alive_ = false; }
    bool alive() const { return alive_; }
    float x() const { return x_; }
    float y() const { return y_; }  // feet
    float vx() const { return vx_; }
    float vy() const { return vy_; }
    int bounces() const { return bounces_; }
    static constexpr int kFrame = 0x24;

private:
    float x_, y_, vx_, vy_;
    bool alive_ = true, rising_ = false;
    int bounces_ = 0;
};

// 3054 Ice Bro: a Hammer Bro that patrols and throws ice balls; it never jumps (unless Winged).
// Original: IceBrothers (v7.8 class name; HammerBrothers ctor + overrides vf60 @ 0x004936a0, vf284 @ 0x004937e0,
// vf238 @ 0x004939e0). Demo 2.1 builds it as "IceBro" (enemy factory case 0xbee).
//   patrol     home x ± 8 (± 16 Winged) at ± 0.5; inside, every 180 ticks rand % 3 -> stop / left / right;
//              outside, pushed back at 0.5                                                           (confirmed)
//   facing     always toward Mario                                                                  (confirmed)
//   air        gravity = 0.5 x stage gravity, max fall 4 (vfunction70(0.5, 4.0) is ApplyGravity(scale,
//              max): vy += scale * stage gravity, like Player::applyGravity and HammerBro) (confirmed args)
//   throw      idle: 1 in N per tick starts a throw; ball held for counter 1..15, released at 16,
//              back to idle at 48. N = 120 in Demo 2.1 (field +0x168; 60 for Hammer Bro)            (loop confirmed;
//                                                                                                     N = chance inferred)
//   hand       (x -/+ 2, y - 24) (DAT_008ca554 = 24)                                                 (confirmed)
//   frames     Enemy.sprite 0xba, 0xbb empty-handed / 0xbc, 0xbd holding, every 6 ticks;
//              E_IceBros "Idle" / "AimWeapon" / "Die"                                               (frames confirmed;
//                                                                                                     which pair is which inferred)
//   hits       one stomp or fireball knocks it out (no HP field)                                     (inferred)
class IceBrothers {
public:
    using CollisionFn = std::function<TileCollision(int tx, int ty)>;
    IceBrothers(float feetX, float feetY, unsigned seed = 3054);

    // Returns true on the tick it lets go of a ball (spawn one at handX/handY toward facing()).
    bool tick(const CollisionFn& c, float marioX, float stageGravity = 0.33f);
    void knockAway(float fromX);

    float x() const { return x_; }
    float y() const { return y_; }
    void setPosition(float x, float y) { homeX_ += x - x_; x_ = x; y_ = y; }  // a crate lets it out (LevelViewer::releaseCrate)
    float vx() const { return vx_; }
    float halfWidth() const { return 7.0f; }
    float height() const { return 24.0f; }
    int facing() const { return facing_; }
    bool holding() const { return throwCounter_ >= 1 && throwCounter_ < 16; }
    int throwCounter() const { return throwCounter_; }
    float handX() const { return x_ + (facing_ < 0 ? 2.0f : -2.0f); }
    float handY() const { return y_ - 24.0f; }
    bool knockedAway() const { return knocked_; }
    bool gone() const { return gone_; }
    void setLevelBottom(float y) { levelBottom_ = y; }
    int frame(uint64_t tick) const;

    static constexpr int kThrowChance = 120;

private:
    void moveX(const CollisionFn& c);
    void moveY(const CollisionFn& c);

    float x_, y_, homeX_, vx_ = 0, vy_ = 0;
    int facing_ = -1, timer_ = 0, throwCounter_ = 0;
    bool onGround_ = false, knocked_ = false, gone_ = false;
    float levelBottom_ = 4096;
    std::minstd_rand rng_;
};

}  // namespace mvr
