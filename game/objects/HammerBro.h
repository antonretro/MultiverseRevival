#pragma once
#include <cstdint>
#include <functional>
#include <random>
#include "game/physics/TileCollision.h"

namespace mvr {

// 3015 Hammer Bro's thrown hammer (ThrowingHammer, BulletFactory case 0xfa3).
// Original: ThrowingHammer ctor @ 0x00566560, throw vf45 @ 0x00566630, frame vf223 @ 0x00566860, hit vf246 @ 0x005668f0.
//   thrown        vx = 1.5 toward the thrower's facing, vy = -3.0 (DAT_00790e8c, DAT_007917dc)             (confirmed)
//   held          sits at the Bro's hand (frame 6, no motion) from throw counter 1 to 15                     (confirmed)
//   flight        frame 6 + (t & 15) / 4 -> Bullet.sprite 6..9 (spinning)                                    (confirmed)
//   gravity       the bullet fall is not decoded: stage gravity, fall capped at 4                             (inferred)
//   tiles         passes through them (no wall test in the bullet's update)                                    (inferred)
//   hits          Mario (hurts)                                                                                (confirmed)
class ThrownHammer {
public:
    ThrownHammer(float x, float y, int dir) : x_(x), y_(y), vx_(1.5f * dir), vy_(-3.0f) {}
    void tick(float stageGravity);
    void pop() { alive_ = false; }
    bool alive() const { return alive_; }
    float x() const { return x_; }
    float y() const { return y_; }  // centre (the 8 x 16 frames are centred)
    bool bone = false;  // Dry Bowser's: a hammer in all but looks (DryBowserBone, a ThrowingHammer; Bullet.sprite 0x28, FUN_00452fe0 [C])
    int frame() const { return bone ? 0x28 : 6 + static_cast<int>((age_ & 15) >> 2); }
    static constexpr float kHalfWidth = 4.0f, kHalfHeight = 8.0f;

private:
    float x_, y_, vx_, vy_;
    int age_ = 0;
    bool alive_ = true;
};

// 3015 Hammer Bro: paces around its post, hops now and then and throws hammers at Mario.
// Original: HammerBrothers (v5.22 class name; EnemyFactory case 0xbc7). ctor @ 0x0056b3e0, state change vf45 @ 0x0056b4d0,
// throw loop vf262 @ 0x0056b890, hand vf264 @ 0x0056baa0, frame vf223 @ 0x0056bb40, walk vf52 @ 0x0056c240,
// jump vf112 @ 0x0056bea0, air vf111 @ 0x0056c010, facing vf119 @ 0x0056c1e0. Status: confirmed unless marked.
//   patrol       post x +- 8 (+- 16 when Winged); a start direction of +-0.5 at random; reverses at either end   (confirmed)
//   facing       toward Mario                                                                                  (confirmed)
//   gravity      ApplyGravity(0.5, 4.0): 0.5 x stage gravity, fall capped at 4                                 (confirmed args)
//   hop          when the walk timer reaches 96: 1 in 2 a hop (vy -4.5); otherwise it drops through the
//                platform it stands on (vy -2.0) when there is solid ground 2..6 tiles below (Classic pack:
//                the tile one row below its floor) and is not near the bottom (y >= 200 -> hop)             (confirmed numbers; the
//                                                                                                              pass-through is inferred)
//   throw        idle: rand() % 60 == 0 per tick starts a throw; hammer follows the hand for counter 1..15,
//                is released at 16, idle again at 48                                                          (confirmed)
//   hand         (x -/+ 2, y - 24): facing right -2, facing left +2                                            (confirmed)
//   frames       Enemy.sprite 96, 97 empty-handed / 98, 99 holding, every 6 ticks                              (confirmed)
//   hits         a stomp or a fireball knocks it out                                                           (inferred: vf45 case 0x38)
//   Winged variant and PowerUp drop are not rebuilt.
class HammerBro {
public:
    using CollisionFn = std::function<TileCollision(int tx, int ty)>;
    HammerBro(float feetX, float feetY, unsigned seed = 3015);

    // Returns true on the tick it lets go of a hammer (spawn a ThrownHammer at handX / handY toward facing()).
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
    float handX() const { return x_ + (facing_ < 0 ? 2.0f : -2.0f); }
    float handY() const { return y_ - 24.0f; }
    bool knockedAway() const { return knocked_; }
    int knockAge() const { return knockAge_; }  // ticks since it was knocked away: the HD "Die" animation's timer (GH-15)
    bool gone() const { return gone_; }
    bool onGround() const { return onGround_; }
    void setLevelBottom(float y) { levelBottom_ = y; }
    int frame(uint64_t tick) const;

    static constexpr int kThrowChance = 60, kJumpTimer = 96;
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
