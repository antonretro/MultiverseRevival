#pragma once
#include <functional>
#include "game/physics/TileCollision.h"

namespace mvr {

// 4002 Bowser's fire breath (BowserFire, BulletFactory case 0xfa2): a flame that flies sideways while it drifts to a
// chosen height.
// Original: BowserFire ctor @ 0x005b8540, state vf45 @ 0x005b89b0, size vf232 @ 0x005b8e50, frame vf223 @ 0x005b8eb0,
// aim vf52 @ 0x005b9210; spawn FUN_005693a0 @ 0x005693a0. Status: confirmed unless marked.
//   speed        vx = 2.0 toward the way Bowser faces (DAT_007899f8); vy = +-1.0 until it is at the target row, then 0  (confirmed)
//   target row   Bowser's feet y - ((rand & 3) * 16 - 12)  -> y + 12, y - 4, y - 20, y - 36                             (confirmed)
//   mouth        x +- 16, y - 16 (FUN_00567ed0)                                                                          (confirmed)
//   size         24 x 8 (24 * scale, 8 * scale)                                                                          (confirmed)
//   frames       Bullet.sprite 4 + (age % 4) / 2 (24 x 8, anchored 12, 8)                                                (confirmed)
//   hits         Mario (hurts); passes through tiles (a bullet: no wall test)                                            (inferred)
class BowserFire {
public:
    BowserFire(float x, float y, int dir, float targetY) : x_(x), y_(y), dir_(dir), targetY_(targetY) {}
    void tick();
    void pop() { alive_ = false; }
    bool alive() const { return alive_; }
    float x() const { return x_; }
    float y() const { return y_; }  // bottom of the 24 x 8 box
    int dir() const { return dir_; }
    bool dry = false;  // Dry Bowser's flame: Bullet.sprite 0x26 + (age % 4) / 2 (DryBowserFire vf 0x4fc, FUN_00451a30, 2.1 [C])
    int frame() const { return (dry ? 0x26 : 4) + ((age_ & 3) >> 1); }
    static constexpr float kSpeed = 2.0f, kHalfWidth = 12.0f, kHeight = 8.0f;

private:
    float x_, y_;
    int dir_;
    float targetY_;
    int age_ = 0;
    bool alive_ = true;
};

// 3008 Bowser: paces on his bridge, hops now and then, breathes fire and throws hammers; six fireballs bring him down.
// Original: Bowser (v5.22 class name; EnemyFactory case 0xbc0). ctor @ 0x00567360, properties vf2 @ 0x005674a0, state
// change vf45 @ 0x005676f0, size vf232 @ 0x00568010, frame vf223 @ 0x00568070, damage vf161 @ 0x00568490, state vf46
// @ 0x00568330, air vf57 @ 0x005687a0, facing vf119 @ 0x00568ca0, breath state vf113 @ 0x00568d70, walk vf52
// @ 0x00568e30, breath trigger FUN_00567a20, hammer loop FUN_00567ad0, fire FUN_005693a0, EnemyObjectBase::vf247
// (damage). Status: confirmed unless marked.
//   properties   RealType (8 = Bowser; another number dresses him as that enemy when he falls), CanFire,
//                CanThrowHammer, PowerUp, Winged                                                                         (confirmed names)
//   HP           10000 (v7.8); its hit was 0x6a4 = 1700 for everything. Demo 2.1 wins (HitRules.h bossDamage): HP 100, a
//                fireball 8 and Mario's own hits 17, so x100: a fireball takes 800, a stomp / tail / hammer 1700 (half with
//                PowerUp): thirteen fireballs; flashes 16 ticks per hit                                         (2.1 [C], scale x100)
//   box          24 x 24 (24 * scale; the sprite is 32 x 32, anchored 16, 32)                                             (confirmed)
//   facing       toward Mario: x <= Mario x faces right                                                                  (confirmed)
//   walk         +-0.4 (DAT_007c58f0). Every 4th tick of the walk (age % 4 == 0), relative to the post x
//                (here: the placed x): go right when x <= post - 64 or rand % 10 == 0, else go left when
//                x > post + 16 or rand % 10 == 0                                                                         (confirmed numbers; post = placed x inferred)
//   hop          every 10th tick of the walk (age % 10 == 0), rand % 8 == 0: vy = -2.0 (classic) / -4.0, x1.5 with
//                PowerUp                                                                                                 (confirmed)
//   gravity      classic: +0.08 per tick (DAT_007c58ec); other modes: stage gravity / 2; fall capped at 4.0               (confirmed)
//   breath       CanFire: classic 1 in 160 per tick (1 in 60 in the other modes) starts it. He stops; the flame leaves
//                at age 60 (0x3c); he walks on at age 120 (classic) / 80                                                  (confirmed)
//   hammers      CanThrowHammer, not while breathing: a hammer appears in his hand (x -+ 2, y - 36), is thrown when the
//                loop counter reaches 8; at 9 or 32 it throws again with 7 in 8 odds, up to 8 times in a row; the
//                counter resets at 256                                                                                   (confirmed)
//   fall         dead: vy -3.0, then falls (dressed as RealType's enemy upside down; Bowser: the flapping frames)         (confirmed vy)
//   stomp        no damage to him ("Pressed"); stomping hurts Mario like a Spiny                                         (confirmed no damage; Mario's side inferred)
//   frames       Enemy.sprite 0x68 + (age / 16) % 2 walking, 0x6a + ... while breathing; 0x68 + (age / 8) % 2 falling
//                                                                                                                       (confirmed)
class Bowser {
public:
    enum class State { Walk, Breath, Dying, Gone };
    using CollisionFn = std::function<TileCollision(int tx, int ty)>;

    struct Output {
        bool fire = false;    // spawn a BowserFire at fireX(), fireY() toward facing()
        bool hammer = false;  // throw a hammer from handX(), handY()
    };

    Bowser(float feetX, float feetY, bool canFire = true, bool canHammer = false, bool powerUp = false, int realType = 8,
           bool classic = true, unsigned seed = 3008);

    Output tick(const CollisionFn& c, float stageGravity, float marioX);
    // A fireball (or a star-powered touch). Returns true if it was the killing blow.
    bool hurt(int damage = kFireballDamage);
    // The bridge is cutting: stand in the air until release().
    void hold() { held_ = true; }
    void release() { held_ = false; }

    float x() const { return x_; }
    float y() const { return y_; }
    void setPosition(float x, float y) { postX_ += x - x_; x_ = x; y_ = y; }  // a crate lets it out (LevelViewer::releaseCrate)
    float halfWidth() const { return 12.0f; }
    float height() const { return 24.0f; }
    int facing() const { return facing_; }
    State state() const { return state_; }
    bool dying() const { return state_ == State::Dying; }
    bool gone() const { return state_ == State::Gone; }
    bool held() const { return held_; }
    bool breathing() const { return state_ == State::Breath; }
    int hp() const { return hp_; }
    int flash() const { return flash_; }
    // Mario with a star touched him last tick (Revival: the star bump sound plays once per touch, not every tick).
    bool starTouch = false;
    int realType() const { return realType_; }
    bool onGround() const { return onGround_; }
    bool harmful() const { return state_ != State::Dying && state_ != State::Gone; }
    float fireX() const { return x_ + (facing_ < 0 ? -16.0f : 16.0f); }
    float fireY() const { return y_ - 16.0f; }
    float handX() const { return x_ + (facing_ < 0 ? 2.0f : -2.0f); }
    float handY() const { return y_ - 36.0f; }
    bool holdingHammer() const { return holdingHammer_; }
    // Frame in Enemy.sprite for the current look.
    int frame() const;
    // Dry Bowser (3082) in Enemy.sprite: 0xe5 + (age / 16) % 2, breathing fire 0xe7 + the same (2.1 FUN_004731e0 [C]).
    int dryFrame() const { return (state_ == State::Breath ? 0xe7 : 0xe5) + ((age_ / 16) & 1); }
    void vanish() { state_ = State::Gone; }  // Dry Bowser falls apart at once (LevelViewer::burstDryBowser)
    bool flipY() const { return state_ == State::Dying && realType_ == 8; }
    int age() const { return age_; }          // ticks alive (the style's E_Bowser Idle / AimFire loop runs on it)
    int deadAge() const { return deadAge_; }  // ticks since the last hit (the E_Bowser Die / DieXxx animation plays once)
    void setLevelBottom(float y) { levelBottom_ = y; }
    // Aim row for the next flame: y + 12, y - 4, y - 20 or y - 36.
    float nextFireTarget();

    static constexpr int kHp = 10000, kFireballDamage = 800, kHitDamage = 1700, kFlash = 16;  // 2.1's 8 / 17 of 100, x100 [C]
    static constexpr float kWalkSpeed = 0.4f, kMaxFall = 4.0f, kClassicGravity = 0.08f;
    static constexpr int kPostLeft = 64, kPostRight = 16;

private:
    unsigned rand();
    void moveX(const CollisionFn& c);
    void moveY(const CollisionFn& c);

    float x_, y_, postX_, vx_ = 0, vy_ = 0, levelBottom_ = 4096;
    bool classic_, canFire_, canHammer_, powerUp_, held_ = false, onGround_ = false, goRight_ = false, holdingHammer_ = false;
    int realType_, hp_ = kHp, flash_ = 0, facing_ = -1, age_ = 0, ham_ = 0, hamCount_ = 0, deadAge_ = 0;
    State state_ = State::Walk;
    bool airborne_ = false;
    unsigned seed_;
};

}  // namespace mvr
