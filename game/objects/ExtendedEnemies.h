#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace mvr {

// Ghost touch box: a square of half size `half` centred on (gx, gy) against Mario's box (feet at my). Any overlap counts
// [guess for the size]; ghosts never stomp.
inline bool ghostTouch(float gx, float gy, float half, float mx, float my, float mw, float mh) {
    return mx + mw * 0.5f > gx - half && mx - mw * 0.5f < gx + half && my > gy - half && my - mh < gy + half;
}

// 3033 Boo: shy ghost that freezes when watched and stalks Mario when his back is turned.
// Original: Boo (v7.8 class name; Enemy case 3033 / 0xbd9). 2019 class Boo (ctor @ 0x0057e0a0, vftable 0x007cbc98).
// E1 pass (Haiku): speeds from the 2019 decomp. Status per number below.
//   stomp        vf45 event 0x38: "Pressed" only, no kill, no state change: invulnerable to stomps [confirmed]
//   chase accel  0.01 px/tick per axis (DAT_0078f898) toward Mario, vfunction110 @ 0x0057ec60                 [confirmed value, role inferred]
//   chase cap    0.75 px/tick per axis (DAT_007a671c), same function                                        [confirmed value, role inferred]
//   friction     0.025 px/tick (DAT_00789dc8) toward 0 on each axis, vfunction115 @ 0x0057e720             [confirmed value, role inferred]
//   floor        a speed under 0.1 (DAT_0078f89c) snaps to 0, same function                                 [confirmed value]
//   hide         Mario faces Boo: it stops (friction) and covers its face, state 0x43                      [inferred, facing polarity inferred]
//   circling     CirclingBuddies: the Boo orbits its placed point, ring 10 buddies 30 degrees apart (the editor
//                preview loop 0..300 step 30). Radius = age^2 * 0.01 up to 40 px (80 when Winged); once at the cap the
//                angle advances 1 degree a tick (0.5 Winged). Position (cx + r(cos a - sin a), cy - 4 + r(sin a + cos a))
//                vf115 @ 0x0057e720, preview vf40 @ 0x0057eea0                                             [confirmed numbers; ring spawn and
//                                                                                                           sin/cos order inferred]
//   touch        hurts, radius 8 px                                                                         [guess]
class BooEnemy {
public:
    static constexpr float kAccel = 0.01f, kCap = 0.75f, kFriction = 0.025f, kFloor = 0.1f;  // [confirmed] see above

    BooEnemy(float x, float y) : x_(x), y_(y) {}
    // CirclingBuddies: orbit (x, y); startAngleDeg offsets this buddy in the ring.
    BooEnemy(float x, float y, bool winged, float startAngleDeg) : x_(x), y_(y), cx_(x), cy_(y), circling_(true), winged_(winged), angle_(startAngleDeg) {}
    static constexpr float kRingRadius = 40.0f;  // DAT_00793580 [confirmed], x2 when Winged
    static constexpr float kRadiusGrow = 0.01f;  // DAT_0078f898 [confirmed]
    bool isCircling() const { return circling_; }
    float orbitRadius() const { return radius_; }
    float orbitAngleDeg() const { return angle_; }

    float x() const { return x_; }
    float y() const { return y_; }
    void setPosition(float x, float y) { cx_ += x - x_; cy_ += y - y_; x_ = x; y_ = y; }  // a crate lets it out
    float vx() const { return vx_; }
    float vy() const { return vy_; }
    bool isHiding() const { return hiding_; }

    // A kicked shell kills it (2.1 canBeHit(5) FUN_00487da0, message 0x4a in FUN_00487ff0 [C]).
    bool defeated() const { return defeated_; }
    void knockOut() { defeated_ = true; }

    // Boo is invulnerable to stomps [C]: its stomp handler only plays "Pressed". Touch hurts, except while it hides [guess].
    bool checkMario(float mx, float my, float mw, float mh) const {
        return !defeated_ && !hiding_ && ghostTouch(x_, y_, 8.0f, mx, my, mw, mh);
    }

    // marioFacingRight: true if Mario faces +X, false if Mario faces -X
    void tick(float marioX, float marioY, bool marioFacingRight) {
        if (defeated_) return;
        if (circling_) {
            const float a = angle_ * 0.017453292f;
            const float cap = kRingRadius * (winged_ ? 2.0f : 1.0f);
            float r = static_cast<float>(age_) * static_cast<float>(age_) * kRadiusGrow;
            if (cap < r) { r = cap; angle_ += winged_ ? 0.5f : 1.0f; }
            ++age_;
            radius_ = r;
            x_ = cx_ + r * std::cos(a) - r * std::sin(a);
            y_ = cy_ - 4.0f + r * std::sin(a) + r * std::cos(a);
            hiding_ = false;
            return;
        }
        const bool booIsRightOfMario = (x_ > marioX);
        // If Mario is facing toward Boo, Boo covers its face and stops
        hiding_ = (marioFacingRight && booIsRightOfMario) || (!marioFacingRight && !booIsRightOfMario);
        if (hiding_) {
            vx_ = decay(vx_);
            vy_ = decay(vy_);
        } else {
            vx_ = accelerate(vx_, marioX - x_);
            vy_ = accelerate(vy_, marioY - y_);
        }
        x_ += vx_;
        y_ += vy_;
    }

private:
    // Accelerate one step toward the side of the target, clamped to the cap.
    static float accelerate(float v, float toTarget) {
        if (toTarget > 0) v = std::min(v + kAccel, kCap);
        else if (toTarget < 0) v = std::max(v - kAccel, -kCap);
        return v;
    }
    // Friction toward 0, snapping below the floor.
    static float decay(float v) {
        if (std::fabs(v) < kFloor) return 0.0f;
        return v > 0 ? v - kFriction : v + kFriction;
    }

    float x_ = 0;
    float y_ = 0;
    float vx_ = 0;
    float vy_ = 0;
    bool hiding_ = false, defeated_ = false;
    float cx_ = 0, cy_ = 0, radius_ = 0, angle_ = 0;
    int age_ = 0;
    bool circling_ = false, winged_ = false;
};

// 3085 Eerie: SMW ghost gliding left or right, straight or in a vertical wave.
// Original: Eerie (Demo 2.1 only; enemy factory FUN_00461130 case 0xc0d, property setter FUN_004ae480 / FUN_004ae560).
//   MoveType 0 Straight  fly style 1, speed 1.0 px/tick (1.5 when the Winged flag is set)                          (confirmed, Demo 2.1)
//   MoveType 1 / 2 Wave  fly style 2, speed 1.17 (0x3f95c28f; 1.755 Winged), amplitude 45 px (0x42340000), wave
//                        constant 20 (0x41a00000); type 1 starts with +45, type 2 with -45 (sign flips for Direction 1)  (confirmed numbers)
//   Direction 0 / 1      moves left (default, faces left) / right                                                  (confirmed)
//   wave shape           y = baseY + amplitude * sin(travelled px / 20): the constant 20 is read as the wavelength
//                        divisor; the base fly routine that consumes it was not found                              (inferred)
//   touch                hurts, no stomp (ctor hit-box 5 / 8 / 0x6b flags are unnamed)                              (guess)
class EerieEnemy {
public:
    static constexpr float kStraightSpeed = 1.0f, kStraightWinged = 1.5f, kWaveSpeed = 1.17f, kWaveWinged = 1.755f;
    static constexpr float kWaveAmplitude = 45.0f, kWaveDivisor = 20.0f;

    // moveType 0 Straight, 1 / 2 Wave; direction 0 left, 1 right.
    EerieEnemy(float x, float y, int moveType = 0, int direction = 0, bool winged = false)
        : x_(x), baseY_(y), y_(y), moveType_(moveType), right_(direction == 1) {
        const bool wave = moveType != 0;
        speed_ = wave ? (winged ? kWaveWinged : kWaveSpeed) : (winged ? kStraightWinged : kStraightSpeed);
        vx_ = right_ ? speed_ : -speed_;
        amp_ = wave ? ((moveType == 1) != right_ ? kWaveAmplitude : -kWaveAmplitude) : 0.0f;
    }
    int moveType() const { return moveType_; }
    bool facingRight() const { return right_; }

    float x() const { return x_; }
    float y() const { return y_; }
    void setPosition(float x, float y) { baseY_ += y - y_; x_ = x; y_ = y; }  // a crate lets it out (LevelViewer::releaseCrate)

    // Touch hurts, no stomp [guess].
    bool checkMario(float mx, float my, float mw, float mh) const {
        return ghostTouch(x_, y_, 8.0f, mx, my, mw, mh);
    }

    void tick() {
        tick_++;
        x_ += vx_;
        travelled_ += speed_;
        y_ = baseY_ + std::sin(travelled_ / kWaveDivisor) * amp_;
    }

private:
    float x_ = 0;
    float baseY_ = 0;
    float y_ = 0;
    float vx_ = -1.0f;
    uint64_t tick_ = 0;
    int moveType_ = 0;
    bool right_ = false;
    float speed_ = 1.0f, amp_ = 0.0f, travelled_ = 0.0f;
};

// Shared Mario-vs-walker test, the same rule as Wiggler and Bobomb: (ex, ey) is the feet, Mario overlaps the box. Falling with
// his feet within 6 px of the top = stomp; any other overlap = hurt.
inline bool walkerTouch(float ex, float ey, float halfW, float h, float mx, float my, float mw, float mh, bool isFalling,
                        bool& stompBounce, bool& hurtMario) {
    stompBounce = hurtMario = false;
    const float ex1 = ex - halfW, ex2 = ex + halfW, ey1 = ey - h, ey2 = ey;
    const float mx1 = mx - mw * 0.5f, mx2 = mx + mw * 0.5f, my1 = my - mh, my2 = my;
    if (!(mx2 > ex1 && mx1 < ex2 && my2 > ey1 && my1 < ey2)) return false;
    if (isFalling && my <= ey1 + 6.0f) stompBounce = true;
    else hurtMario = true;
    return true;
}

// Gravity for the walkers: 0.15 a tick capped at 4.0 (the Monty Mole numbers). Lands on the first solid tile row under the
// feet and never falls below floorY. Returns true while standing.
template <typename SolidFn>
inline bool walkerFall(float x, float& y, float& vy, const SolidFn& solid, float floorY) {
    vy = std::min(vy + 0.15f, 4.0f);
    y += vy;
    bool landed = false;
    const int row = static_cast<int>(std::floor(y / 16.0f));
    if (vy >= 0.0f && solid(static_cast<int>(std::floor(x / 16.0f)), row)) {
        y = row * 16.0f;
        vy = 0.0f;
        landed = true;
    }
    if (y >= floorY) {
        y = floorY;
        vy = 0.0f;
        landed = true;
    }
    return landed;
}

// Enemy shot (Magikoopa blast, Rocky Wrench): hurts Mario on touch and is used up. Lifetime 240 ticks [guess]. Only the Wrench
// falls (gravity above) [guess].
struct EnemyShot {
    float x = 0, y = 0, vx = 0, vy = 0;
    bool gravity = false;
    bool alive = true;
    int age = 0;

    void tick() {
        if (!alive) return;
        if (++age > 240) {
            alive = false;
            return;
        }
        if (gravity) vy = std::min(vy + 0.15f, 4.0f);
        x += vx;
        y += vy;
    }

    // Box test against Mario (feet at my). A touch uses the shot up.
    bool touches(float mx, float my, float mw, float mh) {
        if (!alive) return false;
        if (mx + mw * 0.5f > x - 6.0f && mx - mw * 0.5f < x + 6.0f && my > y - 6.0f && my - mh < y + 6.0f) {
            alive = false;
            return true;
        }
        return false;
    }
};

// 3035 Monty Mole: runs after Mario along the ground. A winged one hops (-1, -1, then a big -3 toward Mario). Stomp squashes
// it (a winged one loses its wings first), then it is gone.
// Original: MontyMole (Enemy case 3035 / 0xbdb). B6 pass against Demo 2.1 (_global.c: factory case 0xbdb, FUN_0048e2a0 vf45,
// FUN_0048e530 state enter, FUN_0048e660 walk state 4, FUN_0048e8c0 air state 7, FUN_0048ea80 frames); names from the 2019
// MontyMole.c (vfunction45/46/52/57/223). All numbers read from the Demo 2.1 exe (read_consts.py demo).
//   start state 0 -> state 4 (walk) as soon as it is active [C] (EnemyObjectBase::vfunction49). No burrow / pop-out-of-the-ground
//     state exists in this class: the old "burrow NOT built" note was a misreading of the walk acceleration [C].
//   walk (state 4) [C]: every 8 ticks of the state timer it turns toward Mario (facing left when Mario.x < its x); vx then
//     changes by 0.02 (DAT_00c32554) a tick toward the facing side until it reaches +-2.0 (DAT_00c326e0 / DAT_00c329f8).
//     Entering the walk sets vx +-0.1 when it is not already moving the facing way (FUN_0048e530 case 4).
//   Winged (2019 offset_0x61, Demo 2.1 +0x7d, the "Winged" key) [C]: the walk state goes straight to state 7. Entering state 7 is
//     the hop: vy -1.0 (twice), then vy -3.0 (DAT_00c32b00) and it turns toward Mario. Before, every mole hopped every 48 ticks
//     [guess]: that hop belongs to the winged one only.
//   air (state 7) [C]: gravity 0.15 (_DAT_00c325a8) capped at 4.0 (DAT_00c327b8), same Mario chase; landing returns to the walk.
//   wall: vx *= -1 and the facing flips (EnemyObjectBase::vfunction55, 2019 [C]; Demo 2.1 FUN_0048e660 calls the same slot).
//   ledges: a plain mole falls off with the same gravity [I] (the base move code that starts the fall is not traced).
//   stomp [C] (vf45 0x38): 100 points; winged -> wings off, vy 0, back to the walk; else "Pressed", squash state 0x3a.
//   frames [C] (FUN_0048ea80): squashed 0x80 = 128; walk 0x81 + (t % ((8 - s) * 2)) / (8 - s), s = (int)|vx| capped at 3, so it
//     paddles faster as it speeds up; any other state 129 + (t % 16) / 8.
//   layering: the class has no draw-priority override (no vfunction224 in 2019 MontyMole.c, none among the Demo 2.1 functions
//     next to it) [C], so it draws with the other enemies in front of the ground. Unlike the Rocky Wrench it never hides in it.
//   squash time 30 ticks [guess].
class MontyMole {
public:
    static constexpr float kWalkSpeed = 0.1f;          // [C] 0x3dcccccd in FUN_0048e530 case 4
    static constexpr float kAccel = 0.02f;             // [C] DAT_00c32554
    static constexpr float kMaxSpeed = 2.0f;           // [C] DAT_00c326e0 / DAT_00c329f8
    static constexpr int kTurnEvery = 8;               // [C] timer % 8 in FUN_0048e660 / FUN_0048e8c0
    static constexpr float kHopUp = -1.0f;             // [C] 0xbf800000
    static constexpr float kHopBig = -3.0f;            // [C] 0xc0400000
    static constexpr float kKickVy = -3.0f;            // [C] 2019 DAT_007917dc (Kicked)
    static constexpr float kGravity = 0.15f;           // [C] _DAT_00c325a8
    static constexpr float kFallCap = 4.0f;            // [C] DAT_00c327b8
    static constexpr int kStompPoints = 100;           // [C] 2019 vfunction248 argument

    MontyMole(float x, float y, bool winged = false) : x_(x), y_(y), winged_(winged) {}

    float x() const { return x_; }
    float y() const { return y_; }
    void setPosition(float x, float y) { x_ = x; y_ = y; }  // a crate lets it out (LevelViewer::releaseCrate)
    float vx() const { return vx_; }
    float vy() const { return vy_; }
    bool winged() const { return winged_; }
    bool airborne() const { return air_; }
    bool facingRight() const { return dir_ > 0; }
    bool squashed() const { return squashTimer_ > 0; }
    bool gone() const { return gone_; }
    // A block bump from below defeats it like a stomp does (squashed, then gone) [I].
    void bumpDefeat() { if (!gone_ && squashTimer_ <= 0) squashTimer_ = 30; }
    int frame() const {
        if (squashed()) return 128;
        const int t = static_cast<int>(stateTick_);
        if (air_) return 129 + (t % 16) / 8;
        const int s = std::min(static_cast<int>(std::fabs(vx_)), 3), half = 8 - s;
        return 129 + (t % (half * 2)) / half;
    }

    // solid(tx, ty): collision test. marioX: it runs after Mario.
    template <typename SolidFn>
    void tick(const SolidFn& solid, float floorY, float marioX) {
        if (gone_) return;
        if (squashTimer_ > 0) {
            if (--squashTimer_ == 0) gone_ = true;
            return;
        }
        if (!air_ && winged_ && grounded_) enterAir(marioX);  // a winged mole's walk is a hop at once [C]
        ++stateTick_;
        if (stateTick_ % kTurnEvery == 0) dir_ = (marioX < x_) ? -1 : 1;
        if (dir_ > 0) { if (vx_ < kMaxSpeed) vx_ += kAccel; }
        else if (vx_ > -kMaxSpeed) vx_ -= kAccel;
        x_ += vx_;
        const int side = vx_ < 0.0f ? -1 : 1;
        if (vx_ != 0.0f && solid(static_cast<int>(std::floor((x_ + side * 8.0f) / 16.0f)), static_cast<int>(std::floor((y_ - 8.0f) / 16.0f)))) {
            x_ -= vx_;  // wall: bounce back and face the other way [C]
            vx_ = -vx_;
            dir_ = -side;
        }
        grounded_ = walkerFall(x_, y_, vy_, solid, floorY);
        if (!grounded_ && !air_ && vy_ > kGravity) { air_ = true; stateTick_ = 0; }  // walked off a ledge [I]
        if (air_ && grounded_) enterWalk();
    }

    // Stomp squashes it (a winged one loses its wings instead). Side touch hurts. A squashed mole is no longer a threat.
    bool checkMario(float mx, float my, float mw, float mh, bool isFalling, bool& stompBounce, bool& hurtMario) {
        if (gone_ || squashed()) {
            stompBounce = hurtMario = false;
            return false;
        }
        if (!walkerTouch(x_, y_, 8.0f, 16.0f, mx, my, mw, mh, isFalling, stompBounce, hurtMario)) return false;
        if (stompBounce) {
            if (winged_) {  // [C] 2019 vf45: Winged off, vy 0, state 4
                winged_ = false;
                vy_ = 0.0f;
                enterWalk();
            } else {
                squashTimer_ = 30;  // [guess]
            }
        }
        return true;
    }

private:
    // State 7 enter (FUN_0048e530 case 7) [C]: hops 2 small, the third big and toward Mario.
    void enterAir(float marioX) {
        air_ = true;
        stateTick_ = 0;
        grounded_ = false;
        if (hops_ > 1) {
            vy_ = kHopBig;
            hops_ = 0;
            dir_ = (marioX <= x_) ? -1 : 1;
        } else {
            vy_ = kHopUp;
            ++hops_;
        }
    }
    // State 4 enter (FUN_0048e530 case 4) [C].
    void enterWalk() {
        air_ = false;
        stateTick_ = 0;
        if (dir_ > 0) { if (vx_ <= 0.0f) vx_ = kWalkSpeed; }
        else if (vx_ >= 0.0f) vx_ = -kWalkSpeed;
    }

    float x_ = 0, y_ = 0;
    float vx_ = -0.1f, vy_ = 0;
    int dir_ = -1;
    int hops_ = 0, squashTimer_ = 0;
    uint64_t stateTick_ = 0;
    bool winged_ = false, air_ = false, grounded_ = false, gone_ = false;
};

// 3036 Rocky Wrench: a mole in a manhole. Original: RockyWrench (v7.8 class name; Enemy case 3036 / 0xbdc, ctor 0x0057f3e0,
// vftable 0x007cc104). E2 pass (Haiku), 2019 decomp.
//   start state 9 (hidden) [confirmed]; target-Y data +0 = -1, throw timer data +4, held Wrench data +8 [confirmed].
//   throw cycle [confirmed] (vfunction119 @ 0x00580340): when the object timer % 200 == 0 and no Wrench is held, it spawns the held
//     Wrench (FUN_0057f8f0) and sets the throw timer to 60; at 20 (FUN_005807b0) the Wrench is released. So the release is
//     40 ticks into each 200-tick cycle [confirmed].
//   pop: state 0x5e vy -2.0 (DAT_00790eb4) [confirmed], target Y = Y + 16 * dir (DAT_0079027c 16) [confirmed]. The timing that ends the rise
//     is not fully recovered; the build keeps the first 20 ticks as the hidden time [guess].
//   Wrench release [confirmed]: vx +1.0 (DAT_00785d2c) facing right, -1.0 (DAT_00790eb0) facing left; vy -2.0 (DAT_00790eb4) on the
//     bounce message 0x3a [confirmed]; spawn offset x 16 * facing, y 20 * dir (DAT_0079027c, DAT_007a5cdc) [confirmed].
//   Wrench gravity and lifetime: not recovered (the flight code is in the base class) [guess]; the build uses 0.15 / cap 4.0 and
//     240 ticks [guess].
//   Wrench frames [confirmed] (Wrench::vfunction223 @ 0x005bbee0): 17 while it moves; when vx and vy are both 0 it spins 17 + ((age % 12) / 3).
//   stomp: releases the held Wrench (message 0x76) then the base stomp [confirmed]. A side touch hurts [guess].
//   frames [confirmed]: hidden 131 (vy <= 0) or 132 (falling); popped with the throw timer >= 21 is 133, else 131 (vfunction223).
//     134 / 135 (0x86 / 0x87) are the DIE frames for states 0x2e / 0x3a, not throw frames [C, 2019 vfunction223 @ 0x0057fae0].
//   B6 fix: the placed Y is the HIDDEN spot (one tile row inside the ground); it rises 10 px [C, 2019 vfunction111] and is drawn at
//     priority 14, behind the tile layer 15 [C, 2019 vfunction224]. The thrown Wrench is Enemy frame 17, not a second mole.
// A Wrench touch hurts [guess].
class RockyWrench {
public:
    static constexpr int kThrowInterval = 200;  // [confirmed] object timer % 200; here: sunk 80 + rise 20 + up 80 + sink 20 [I]
    static constexpr int kThrowRelease = 40;    // [confirmed] 60 -> 20 on the throw timer, counted from the start of the up phase
    static constexpr float kWrenchSpeedX = 1.0f;  // [confirmed] DAT_00785d2c
    static constexpr float kWrenchSpeedUp = -2.0f;  // [confirmed] DAT_00790eb4
    // The hole (2019 states 0x44 / 0x45 / 0x5e / 2; 2019 vfunction111 @ 0x00580200 / vfunction112 @ 0x00580130):
    // it rises 10 px (DAT_00793ad0 = 10.0) out of the tile row it is placed in, waits 0x4f+1 = 80 ticks per state, sinks back. [C]
    // The speed (0.5 a tick, DAT_00790eac) and the 80-tick waits are read from the same code; their exact order is [I].
    static constexpr float kRiseDistance = 10.0f;
    static constexpr float kRiseSpeed = 0.5f;
    static constexpr int kSunkTicks = 80, kFirstSunkTicks = 20, kRiseTicks = 20, kUpTicks = 80, kSinkTicks = 20;
    // Draw priority: 14 (behind the main tile layer 15) in states 2 / 0x29-0x2c / 0x44 / 0x45 / 0x5e, 17 otherwise [C]
    // (2019 vfunction224 @ 0x0057fc90). Every hole state sits in the first group, so the mole is always drawn behind the ground.
    static constexpr int kPriorityBehindTiles = 14;

    RockyWrench(float x, float y) : x_(x), y_(y) {}

    float x() const { return x_; }
    float y() const { return y_ + offset_; }       // where it is now (the placed Y is the hidden spot)
    float homeY() const { return y_; }
    bool popped() const { return offset_ <= -2.0f; }  // head out of the ground: can be touched / stomped
    bool gone() const { return gone_; }
    void bumpDefeat() { gone_ = true; }  // like its stomp [I]
    const std::vector<EnemyShot>& wrenches() const { return wrenches_; }
    // The Wrench in its hand while the throw timer is 21..60 [C] (frame 133 shows the raised arm).
    bool holdingWrench() const { return !gone_ && throwTimer_ >= 21; }
    // Frames [C] (2019 vfunction223 @ 0x0057fae0): up state with the throw timer >= 21 is 0x85 (133); everything else in the hole
    // is 0x83 (131). 134 / 135 (0x86 / 0x87) are the DIE frames, not throw frames.
    int frame() const { return (phase_ == Phase::Up && throwTimer_ >= 21) ? 133 : 131; }

    // Returns true on the tick a Wrench is thrown.
    bool tick(float marioX) {
        if (gone_) return false;
        ++timer_;
        for (EnemyShot& w : wrenches_) w.tick();
        wrenches_.erase(std::remove_if(wrenches_.begin(), wrenches_.end(), [](const EnemyShot& w) { return !w.alive; }),
                        wrenches_.end());
        ++phaseAge_;
        bool thrown = false;
        switch (phase_) {
            case Phase::Sunk:
                if (phaseAge_ >= (first_ ? kFirstSunkTicks : kSunkTicks)) enter(Phase::Rise);
                break;
            case Phase::Rise:
                offset_ = std::max(offset_ - kRiseSpeed, -kRiseDistance);
                if (phaseAge_ >= kRiseTicks) enter(Phase::Up);
                break;
            case Phase::Up:
                if (phaseAge_ == 1) throwTimer_ = 60;  // FUN_0057f8f0: the held Wrench, throw timer 60 [C]
                if (throwTimer_ > 0 && --throwTimer_ == 20) {  // released at 20 [C]
                    EnemyShot w;
                    const bool left = marioX < x_;
                    w.x = x_ + (left ? -16.0f : 16.0f);  // spawn x 16 * facing [C]
                    w.y = y() - 20.0f;                    // spawn y 20 * dir (DAT_007a5cdc), dir -1 while it is up [C, sign I]
                    w.vx = left ? -kWrenchSpeedX : kWrenchSpeedX;
                    w.vy = kWrenchSpeedUp;
                    w.gravity = true;
                    wrenches_.push_back(w);
                    thrown = true;
                }
                if (phaseAge_ >= kUpTicks && throwTimer_ == 0) enter(Phase::Sink);
                break;
            case Phase::Sink:
                offset_ = std::min(offset_ + kRiseSpeed, 0.0f);
                if (phaseAge_ >= kSinkTicks) enter(Phase::Sunk);
                break;
        }
        if (throwTimer_ > 0 && phase_ != Phase::Up) --throwTimer_;
        return thrown;
    }

    // Stomp kills it once its head is out. A side touch hurts [guess]. Sunk: no contact.
    bool checkMario(float mx, float my, float mw, float mh, bool isFalling, bool& stompBounce, bool& hurtMario) {
        if (gone_ || !popped()) {
            stompBounce = hurtMario = false;
            return false;
        }
        if (!walkerTouch(x_, y(), 8.0f, 16.0f, mx, my, mw, mh, isFalling, stompBounce, hurtMario)) return false;
        // It only shows 10 px over the ground, so a falling Mario lands (feet on the ground) before the usual 6 px stomp band:
        // a fall onto its upper half is a stomp [I].
        if (hurtMario && isFalling && my <= y() - 4.0f) { stompBounce = true; hurtMario = false; }
        if (stompBounce) gone_ = true;
        return true;
    }

    // A Wrench touching Mario hurts him and is used up.
    bool hurtsMario(float mx, float my, float mw, float mh) {
        bool hit = false;
        for (EnemyShot& w : wrenches_) hit = w.touches(mx, my, mw, mh) || hit;
        return hit;
    }

private:
    enum class Phase { Sunk, Rise, Up, Sink };
    void enter(Phase p) {
        phase_ = p;
        phaseAge_ = 0;
        first_ = false;
    }
    float x_ = 0, y_ = 0, offset_ = 0;
    int timer_ = 0, phaseAge_ = 0, throwTimer_ = 0;
    Phase phase_ = Phase::Sunk;
    bool first_ = true;
    bool gone_ = false;
    std::vector<EnemyShot> wrenches_;
};

// 3041 Magikoopa: an idle Magikoopa casts a blast aimed at Mario, then teleports. Stomp kills it; side touch and blast hurt.
// Original: MagiKoopa (v7.8 class name; Enemy case 3041 / 0xbe1, ctor 0x005857c0, vftable 0x007cd3b8). E2 pass (Haiku), 2019 decomp.
//   stomp [confirmed]: points 100 (vfunction248); kick flag 3: vy -3.0 (DAT_007917dc) "Kicked"; YoshiStomp (flag 4) kills; a plain stomp
//     "Pressed" and dies. The hit flag (0x61) resets the cast counter to 0 and returns to idle (state 2) [confirmed].
//   cast counter [confirmed] (vfunction36 decrements it; vfunction60 rolls it; vfunction119 rolls with % 100 when the object timer is
//     over 60): an idle Magikoopa with counter 0 rolls rand % 10 == 0 and sets the counter to 72 (0x48). It is NOT a fixed period:
//     the idle gap before each cast is random (mean about 10 ticks). The build's roll is a plain LCG [guess].
//   fire at counter 60 (FUN_00586900) [confirmed]: blast 0xfaa (MagicBlast; 0x20faa when flag +0x65), aimed at Mario with speed 0.75
//     (DAT_007a671c) on the normalised vector [confirmed]; bubble effect 0x13ac with velocity 2.0 (DAT_007899f8) times the blast velocity [confirmed];
//     sound "MagicBlast" [confirmed]. Aim sign and the muzzle offset: the decomp offsets by +-16 * scale and -9 * scale [I]; the build aims
//     at Mario from (x, y - 8) [guess].
//   teleport at counter 1 when not busy [confirmed]: state 0x5f, object timer 0..120: 50 teleport effect 0x13ae (FUN_005860b0); 60 relocate
//     (FUN_00586740, up to 50 random tile tries, each at least 48 px (DAT_0078f8a4) from Mario [confirmed]); 70 effect again; 120 back to
//     idle (state 2) [confirmed]. Shrinks 51..60 and grows 61..70 (vfunction225, divisor 10.0 DAT_00793ad0) [confirmed]. Busy 51..70 (FUN_00586070) [confirmed].
//     The build relocates 64 px from Mario on a random side [guess for the offset; 48 px minimum is [confirmed]].
//   frames [confirmed] (vfunction223): idle timer < 24 -> 150, < 36 -> 151; then, with the counter 1..35 -> 150 / 151 alternating every
//     8 ticks of a 16-tick cycle, 36..60 -> 151, else 152. Teleport -> 152.
class Magikoopa {
public:
    static constexpr int kCastStart = 72;        // [confirmed] counter after a roll (0x48)
    static constexpr int kFireAt = 60;           // [confirmed] counter value that fires (0x3c)
    static constexpr int kTeleportAt = 1;        // [confirmed] counter value that starts the teleport
    static constexpr int kTeleportEffect = 50;   // [confirmed] state timer 0x32
    static constexpr int kRelocateAt = 60;       // [confirmed] state timer 0x3c
    static constexpr int kTeleportEffect2 = 70;  // [confirmed] state timer 0x46
    static constexpr int kTeleportEnd = 120;     // [confirmed] state timer 0x78
    static constexpr float kBlastSpeed = 0.75f;  // [confirmed] DAT_007a671c
    static constexpr float kRelocateMin = 48.0f; // [confirmed] DAT_0078f8a4

    Magikoopa(float x, float y) : x_(x), y_(y), rng_(0x9e3779b9u ^ static_cast<uint32_t>(x * 16.0f) ^ (static_cast<uint32_t>(y * 16.0f) << 7)) {}

    float x() const { return x_; }
    float y() const { return y_; }
    void setPosition(float x, float y) { x_ = x; y_ = y; }  // a crate lets it out (LevelViewer::releaseCrate)
    bool visible() const { return !vanished_; }
    bool gone() const { return gone_; }
    void bumpDefeat() { gone_ = true; }  // like its stomp [I]
    bool teleporting() const { return teleporting_; }
    int castCounter() const { return counter_; }
    const std::vector<EnemyShot>& blasts() const { return blasts_; }
    int frame() const {
        if (teleporting_) return 152;
        if (stateTimer_ < 24) return 150;
        if (stateTimer_ < 36) return 151;
        if (counter_ <= 0) return 152;
        if (counter_ < 36) return 150 + ((stateTimer_ % 16) >= 8 ? 1 : 0);
        if (counter_ <= kFireAt) return 151;
        return 152;
    }

    // Starts a cast cycle (the result of a 1-in-10 roll) when idle. Tests use it to skip the random wait.
    void beginCast() {
        if (!teleporting_ && counter_ == 0) counter_ = kCastStart;
    }

    void tick(float marioX, float marioY) {
        for (EnemyShot& b : blasts_) b.tick();
        blasts_.erase(std::remove_if(blasts_.begin(), blasts_.end(), [](const EnemyShot& b) { return !b.alive; }), blasts_.end());
        if (gone_) return;
        ++tick_;
        ++stateTimer_;
        if (teleporting_) {
            vanished_ = stateTimer_ > kTeleportEffect && stateTimer_ <= kTeleportEffect2;
            if (stateTimer_ == kRelocateAt) relocate(marioX);
            if (stateTimer_ >= kTeleportEnd) {
                teleporting_ = false;
                vanished_ = false;
                stateTimer_ = 0;
            }
            return;
        }
        if (counter_ > 0) --counter_;
        if (counter_ == 0 && roll() % 10 == 0) counter_ = kCastStart;
        if (counter_ == kFireAt) fire(marioX, marioY);
        if (counter_ == kTeleportAt) {
            counter_ = 0;
            teleporting_ = true;
            stateTimer_ = 0;
        }
    }

    // Stomp kills it. Side touch hurts. Vanished: no contact.
    bool checkMario(float mx, float my, float mw, float mh, bool isFalling, bool& stompBounce, bool& hurtMario) {
        if (gone_ || vanished_) {
            stompBounce = hurtMario = false;
            return false;
        }
        if (!walkerTouch(x_, y_, 12.0f, 26.0f, mx, my, mw, mh, isFalling, stompBounce, hurtMario)) return false;
        if (stompBounce) gone_ = true;
        return true;
    }

    // Any blast touching Mario hurts him and is used up.
    bool hurtsMario(float mx, float my, float mw, float mh) {
        bool hit = false;
        for (EnemyShot& b : blasts_) hit = b.touches(mx, my, mw, mh) || hit;
        return hit;
    }

private:
    uint32_t roll() {
        rng_ = rng_ * 1664525u + 1013904223u;
        return rng_ >> 8;
    }

    void fire(float marioX, float marioY) {
        const float dx = marioX - x_, dy = marioY - y_;
        const float d = std::max(1.0f, std::hypot(dx, dy));
        EnemyShot b;
        b.x = x_;
        b.y = y_ - 8.0f;
        b.vx = dx / d * kBlastSpeed;
        b.vy = dy / d * kBlastSpeed;
        blasts_.push_back(b);
    }

    // [guess] offset: at least 48 px from Mario [confirmed], on a random side. The decomp's tile search is not ported.
    void relocate(float marioX) {
        x_ = marioX + ((roll() & 1) ? 64.0f : -64.0f);
    }

    float x_ = 0, y_ = 0;
    uint64_t tick_ = 0;
    uint32_t rng_ = 1;
    int counter_ = 0;
    int stateTimer_ = 0;
    bool teleporting_ = false, vanished_ = false, gone_ = false;
    std::vector<EnemyShot> blasts_;
};

// 3034 Fish Bone: a skeletal fish that charges at Mario once he is close. Original: FishBone (v7.8 class name; Enemy case 3034 /
// 0xbda, ctor 0x00587780, vftable 0x007cdcf8). E2 pass (Haiku), 2019 decomp.
//   trigger [confirmed] (vfunction63 @ 0x00587eb0): Mario within 64 px (DAT_007a7168) of the fish -> state 0x60 (charge). With the hit flag
//     (0x61) the radius is 128 (x 2.0, DAT_007899f8). The build has no hit flag, so 64 [confirmed].
//   wind-up [confirmed] (vfunction128 @ 0x00588180): state 0x60 runs 72 ticks (timer < 0x48) turning the sprite toward Mario and staying
//     still; at timer 72 it aims: the velocity is the unit vector toward Mario, with no speed factor, times 2.0 when hit [C values;
//     the sign of the Y term is toward Mario, the X term reads the other way in Ghidra [inferred]]. So it charges at 1.0 px a tick.
//   after the wind-up [confirmed]: a touch from any side ends the fish (state 0x76, effect via FUN_00588860). Mario's damage on that
//     contact is not recovered [guess]: the build hurts him on a side touch.
//   turn [confirmed] (vfunction63): every 500 ticks (timer % 500 == 499) it flips the facing bit and vx *= -1.0 (DAT_00790eb0).
//   wander speed -0.4 [guess]; the wander vertical accel (vfunction60: 0.5 DAT_00789dcc, cap 4.0 DAT_00790e90) [I] is not built.
//   stomp [confirmed] (vfunction45 0x38): with the hit flag: vx 0, vy -0.5 (DAT_00790eac), "Pressed", state 9. Without it the base
//     stomp applies; the build kills it [inferred].
//   frames [confirmed] (vfunction223): swim 124 + ((timer % 16) >= 8); charge 126 + ((timer % 8) >= 4). Ctor frame 123 (0x7b) [confirmed].
class FishBone {
public:
    static constexpr float kTriggerRadius = 64.0f;  // [confirmed] DAT_007a7168
    static constexpr int kWindupTicks = 72;         // [confirmed] state timer 0x48
    static constexpr float kChargeSpeed = 1.0f;     // [confirmed] unit vector toward Mario
    static constexpr int kTurnInterval = 500;       // [confirmed] timer % 500 == 499
    static constexpr float kWanderSpeed = -0.4f;    // [guess]

    FishBone(float x, float y) : x_(x), y_(y) {}

    float x() const { return x_; }
    float y() const { return y_; }
    void setPosition(float x, float y) { x_ = x; y_ = y; }  // a crate lets it out (LevelViewer::releaseCrate)
    bool charging() const { return charging_; }
    bool aimed() const { return charging_ && windup_ >= kWindupTicks; }
    bool gone() const { return gone_; }
    void knockOut() { gone_ = true; }  // a kicked shell (2.1 canBeHit(5) FUN_0048fff0 refuses only kind 2 [C])
    int frame() const {
        if (charging_) return 126 + ((timer_ % 8) >= 4 ? 1 : 0);
        return 124 + ((timer_ % 16) >= 8 ? 1 : 0);
    }

    void tick(float marioX, float marioY) {
        if (gone_) return;
        ++timer_;
        if (timer_ % kTurnInterval == kTurnInterval - 1) vx_ = -vx_;
        if (!charging_) {
            if (std::hypot(marioX - x_, marioY - y_) <= kTriggerRadius) {
                charging_ = true;
                windup_ = 0;
            }
            x_ += vx_;  // wander at kWanderSpeed [guess]; the 500-tick turn flips vx_
            return;
        }
        if (windup_ < kWindupTicks) {
            if (++windup_ == kWindupTicks) {
                const float dx = marioX - x_, dy = marioY - y_;
                const float d = std::max(1.0f, std::hypot(dx, dy));
                vx_ = dx / d * kChargeSpeed;
                vy_ = dy / d * kChargeSpeed;
            }
            return;
        }
        x_ += vx_;
        y_ += vy_;
    }

    // Stomp from above kills it [inferred]. Side touch hurts. After the wind-up any touch ends the charge (state 0x76) [confirmed].
    bool checkMario(float mx, float my, float mw, float mh, bool isFalling, bool& stompBounce, bool& hurtMario) {
        stompBounce = hurtMario = false;
        if (gone_) return false;
        if (!walkerTouch(x_, y_ + 8.0f, 8.0f, 16.0f, mx, my, mw, mh, isFalling, stompBounce, hurtMario)) return false;
        if (stompBounce || aimed()) gone_ = true;
        return true;
    }

private:
    float x_ = 0;
    float y_ = 0;
    float vx_ = kWanderSpeed;
    float vy_ = 0;
    int timer_ = 0;
    int windup_ = 0;
    bool charging_ = false;
    bool gone_ = false;
};

// 3044 Stretch: a ghost that lives in the floor, pops up, walks, sinks back, and turns into a Boo over a hole.
// Original: Stretch (v7.8 class name; Enemy case 3044 / 0xbe4). 2019 class Stretch (ctor 0x0058add0, vftable 0x007ce670).
// E3 pass (Haiku), 2019 decomp Stretch.c. Ghidra vfunctionN = vtable slot N-1; the timer is the object timer (0xb8).
//   period 8 ticks (Stretch_data+0 = 8 in the ctor) [C]; the phases are 4 periods = 32 ticks [C].
//   start: hidden (the ctor leaves state 0; starting hidden is [I]).
//   hidden (state 0x62): not drawn, not hittable [C gating: vfunction183 / vfunction193]. At timer 60 it moves to a random
//          floor column within +-10 tiles (DAT_007cea80 = -10.0, DAT_00793ad0 = 10.0) that has solid ground under it and air
//          above (vfunction153, 10 tries) [C]. After timer 120 (0x78) it pops up [C].
//   pop-up (state 0x44): frames 176 -> 173 over the first 32 ticks, then 173 [C]. At timer > 32 it walks (vfunction111) [C].
//   walk (state 4): vx +0.75 (DAT_007a671c) facing right, -0.75 (DAT_007c9a08) facing left [C]. Turns at a wall (solid at
//          body height) [I] and at a ledge with ground under its own column (vfunction52) [C]. At timer 241 (0xf1) it sinks [C].
//          Frame 172 [C].
//   sink (state 0x45): frames 173 -> 176 over 32 ticks, then 176 [C]. At timer > 32 it hides (vfunction112) [C].
//   ledge over a hole: no ground ahead and none under its own column: it spawns a Boo (enemy factory 0xbd9 = Boo [C]) at its
//          own x and y, copies its flag byte (+0x60 -> +0x64) [C], and dies (state 0x76) [C]. The gate vfunction167 is not
//          recovered: treated as always true [I].
//   stomp: the base enemy rule [C, EnemyObjectBase::vfunction45 0x38]: 100 points, "Pressed", vy -3.0 (DAT_007917dc),
//          state 0x3a (frame 122 [C]). Removed here at once [guess for the fall-out]. Yoshi stomp kills [C].
//   touch hurts while walking only [C gating]. Its falling fall-out and the walk-turn gate vfunction169 [unknown] are not built.
class StretchEnemy {
public:
    static constexpr int kPeriod = 8;                // [C] Stretch_data+0
    static constexpr float kWalkSpeed = 0.75f;       // [C] DAT_007a671c, facing right
    static constexpr float kWalkSpeedLeft = -0.75f;  // [C] DAT_007c9a08, facing left
    static constexpr int kRelocateTick = 60;         // [C] vfunction153, timer == 60
    static constexpr int kPopTick = 120;             // [C] timer > 0x78
    static constexpr int kWalkEnd = 241;             // [C] timer 0xf1 (vfunction52)
    static constexpr int kRise = 4 * kPeriod;        // [C] 32 ticks of pop-up / sink
    static constexpr float kStompBounce = -3.0f;     // [C] DAT_007917dc

    enum class Phase { Hidden, PopUp, Walk, Sink, Gone };

    StretchEnemy(float x, float y) : x_(x), y_(y) {}

    float x() const { return x_; }
    float y() const { return y_; }
    void setPosition(float x, float y) { x_ = x; y_ = y; }  // a crate lets it out (LevelViewer::releaseCrate)
    Phase phase() const { return phase_; }
    bool emerged() const { return phase_ == Phase::PopUp || phase_ == Phase::Walk || phase_ == Phase::Sink; }
    bool gone() const { return phase_ == Phase::Gone; }
    // Sprite frame, or -1 while hidden [C vfunction223]: 172 walk, 173..176 pop-up / sink, 122 once stomped.
    int frame() const {
        switch (phase_) {
            case Phase::PopUp: return timer_ < kRise ? 176 - (timer_ % kRise) / kPeriod : 173;
            case Phase::Sink: return timer_ < kRise ? 173 + (timer_ % kRise) / kPeriod : 176;
            case Phase::Walk: return 172;
            default: return -1;
        }
    }
    // True on the tick it turns into a Boo over a hole. The caller adds a BooEnemy at (x, y) and removes this one.
    bool spawnedBoo() const { return booSpawned_; }

    // Touch and stomp count only while it walks [C gating]. Stomp: base rule (100 points, Pressed, bounce); touch hurts.
    bool checkMario(float mx, float my, float mw, float mh, bool isFalling, bool& stompBounce, bool& hurtMario) {
        stompBounce = hurtMario = false;
        if (phase_ != Phase::Walk) return false;
        if (!walkerTouch(x_, y_, 8.0f, 16.0f, mx, my, mw, mh, isFalling, stompBounce, hurtMario)) return false;
        if (stompBounce) phase_ = Phase::Gone;  // [guess] no fall-out animation
        return true;
    }
    // Knocked away by an attack (tail, hammer, Giant Mario: LevelViewer::attackEnemies). Its picture falls as a death ghost;
    // it goes the way a stomp does, so its own list drops it and "Defeat N enemies" counts it.
    void knockOut() { phase_ = Phase::Gone; }

    // solid(tx, ty): collision test.
    template <typename SolidFn>
    void tick(const SolidFn& solid, float floorY) {
        booSpawned_ = false;
        if (phase_ == Phase::Gone) return;
        ++timer_;
        switch (phase_) {
            case Phase::Hidden:
                if (timer_ == kRelocateTick) relocate(solid);
                if (timer_ > kPopTick) enter(Phase::PopUp);
                break;
            case Phase::PopUp:
                if (timer_ > kRise) enter(Phase::Walk);
                break;
            case Phase::Sink:
                if (timer_ > kRise) enter(Phase::Hidden);
                break;
            case Phase::Walk: {
                if (timer_ >= kWalkEnd) {
                    enter(Phase::Sink);
                    break;
                }
                const int ownCol = static_cast<int>(std::floor(x_ / 16.0f));
                const int footRow = static_cast<int>(std::floor((y_ + 1.0f) / 16.0f));
                const int bodyRow = static_cast<int>(std::floor((y_ - 8.0f) / 16.0f));
                const int frontCol = static_cast<int>(std::floor((x_ + (faceLeft_ ? -8.0f : 8.0f)) / 16.0f));
                if (!solid(frontCol, footRow)) {
                    if (!solid(ownCol, footRow)) {  // over a hole: it becomes a Boo [C]
                        booSpawned_ = true;
                        phase_ = Phase::Gone;
                        return;
                    }
                    faceLeft_ = !faceLeft_;  // ledge with ground under it: turn [C]
                } else if (solid(frontCol, bodyRow)) {
                    faceLeft_ = !faceLeft_;  // wall [I]
                }
                x_ += faceLeft_ ? kWalkSpeedLeft : kWalkSpeed;
                break;
            }
            default: break;
        }
        // Gravity only while walking, so it stays on its floor [I].
        if (phase_ == Phase::Walk) grounded_ = walkerFall(x_, y_, vy_, solid, floorY);
    }

private:
    void enter(Phase p) {
        phase_ = p;
        timer_ = 0;
        if (p == Phase::Walk) vy_ = 0.0f;
    }

    // Floor column within 10 tiles of its own column, with ground under the feet and air above it [C, 10 tries].
    template <typename SolidFn>
    void relocate(const SolidFn& solid) {
        const int ownCol = static_cast<int>(std::floor(x_ / 16.0f));
        const int row = static_cast<int>(std::floor((y_ + 1.0f) / 16.0f));
        for (int i = 0; i < 10; ++i) {
            rng_ = rng_ * 1103515245u + 12345u;  // [I] LCG; the decomp uses its own RNG
            const int col = ownCol + static_cast<int>((rng_ >> 16) % 21u) - 10;
            if (!solid(col, row - 1) && solid(col, row)) {
                x_ = static_cast<float>(col * 16 + 8);
                return;
            }
        }
    }

    float x_ = 0;
    float y_ = 0;
    float vy_ = 0;
    Phase phase_ = Phase::Hidden;
    int timer_ = 0;
    bool faceLeft_ = true;  // [C] the ctor sets facing 1 (left)
    bool grounded_ = false;
    bool booSpawned_ = false;
    unsigned rng_ = 0x2545F491u;
};

// 3083 Rex (demo 2.1 only): walks and turns at walls, but NOT at ledges: unlike Goombrat its factory (case 0xc0b) never sets
// the ledge-turn byte +0x138 that the shared walk FUN_005abcc0 checks, so it walks off them [C]. The first stomp squashes it
// (IsSquished: half width 6, height 8 [guess]); the second defeats it. Side touch hurts [guess].
// Numbers [C] (B1 pass 2026-12-14): walk enter FUN_004ac0d0 sets vx 0.5 (DAT_00c325e4), 1.0 once squished (DAT_00c32638).
// Stomp state 0x48 (FUN_004ac3a0) stands still: the first time for 21 ticks (timer > 0x14), then it walks on squished;
// the second time 41 ticks (timer > 0x28), then it is removed.
// Original: Rex (v7.8 class name; case 3083 / 0xc0b). Demo factory 00461130; property loader FUN_004abab0 (IsSquished -> +0x150).
class RexEnemy {
public:
    RexEnemy(float x, float y, bool faceLeft = true, bool isSquished = false)
        : x_(x), y_(y), faceLeft_(faceLeft), hp_(isSquished ? 1 : 2) {}

    float x() const { return x_; }
    float y() const { return y_; }
    void setPosition(float x, float y) { x_ = x; y_ = y; }  // a crate lets it out (LevelViewer::releaseCrate)
    int hp() const { return hp_; }
    bool squashedOnce() const { return hp_ == 1; }
    bool defeated() const { return hp_ <= 0; }
    float speed() const { return hp_ == 2 ? 0.5f : 1.0f; }

    bool faceLeft() const { return faceLeft_; }
    // Walks into another enemy ahead: turns (Demo 2.1 Rex walk state FUN_004ac240 calls slot 0x498 -> 0x11c; Enemy.h
    // decideWalkerTurns) [C]. Its body for that rule: the box Mario touches.
    void turnFromEnemy() { faceLeft_ = !faceLeft_; }
    float vx() const { return defeated() || squashFreeze_ > 0 ? 0.0f : (faceLeft_ ? -speed() : speed()); }
    float bodyHalfWidth() const { return squashedOnce() ? 6.0f : 8.0f; }
    float bodyHeight() const { return squashedOnce() ? 8.0f : 16.0f; }
    // The squashed Rex stomped again lies flat for a moment before it goes: Demo 2.1 Rex frame function FUN_004ac4e0
    // (Rex::vftable 0xbceaec slot 319) draws "Stomped" / Enemy.sprite 237 in state 0x48 when squished [C], for 41 ticks
    // (FUN_004ac3a0: timer > 0x28) [C]. Before, it vanished on the spot.
    static constexpr int kStompedTicks = 41;
    static constexpr int kSquashFreezeTicks = 21;  // [C] first stomp: still until timer > 0x14 (FUN_004ac3a0)
    bool showingStomp() const { return stompPose_ > 0; }
    bool squashFrozen() const { return squashFreeze_ > 0; }

    void stomp() {
        if (hp_ > 0) --hp_;
        if (hp_ == 1) squashFreeze_ = kSquashFreezeTicks;
        if (hp_ == 0) { stompPose_ = kStompedTicks; squashFreeze_ = 0; }
    }
    void bumpDefeat() { hp_ = 0; }  // a bump knocks it out whole [I]

    // solid(tx, ty): collision test.
    template <typename SolidFn>
    void tick(const SolidFn& solid, float floorY) {
        if (stompPose_ > 0) --stompPose_;
        if (defeated()) return;
        if (squashFreeze_ > 0) {  // state 0x48 zeroes vx and vy and applies no gravity [C]
            --squashFreeze_;
            return;
        }
        const float dir = faceLeft_ ? -1.0f : 1.0f;
        const int frontX = static_cast<int>(std::floor((x_ + dir * 8.0f) / 16.0f));
        // Turn at a wall (body height). No ledge turn: Rex walks off ledges (see the class comment) [C].
        if (solid(frontX, static_cast<int>(std::floor((y_ - 8.0f) / 16.0f)))) faceLeft_ = !faceLeft_;
        x_ += (faceLeft_ ? -1.0f : 1.0f) * speed();
        grounded_ = walkerFall(x_, y_, vy_, solid, floorY);
    }

    // First stomp squashes it, second defeats it. Side touch hurts.
    bool checkMario(float mx, float my, float mw, float mh, bool isFalling, bool& stompBounce, bool& hurtMario) {
        if (defeated()) {
            stompBounce = hurtMario = false;
            return false;
        }
        const bool sq = squashedOnce();
        if (!walkerTouch(x_, y_, sq ? 6.0f : 8.0f, sq ? 8.0f : 16.0f, mx, my, mw, mh, isFalling, stompBounce, hurtMario)) return false;
        if (stompBounce) stomp();
        return true;
    }

private:
    float x_ = 0, y_ = 0, vy_ = 0;
    bool faceLeft_ = true;
    bool grounded_ = false;
    int hp_ = 2;
    int stompPose_ = 0;
    int squashFreeze_ = 0;  // ticks left standing still after the first stomp
};

// 3031 Chargin' Chuck & 3076 RugbyBall: armored football linebacker taking 3 stomps.
// Original: ChargingChuck (Enemy case 3031 / 0xbd7), RugbyBall (case 3076 / 0xc04).
// Demo 2.1 (E4): class CharginChuck, enemy factory FUN_00461130 case 0xbd7 (`_global.c` l.66811): size 0x168, vftable
// 00bcb774 (slot 0 = FUN_0049e940 ctor, slot 55 = FUN_0049e980 move) [C]. Factory fields: HP counter +0x4a = 75 [C],
// +0x40 = 2 [C], words 0x56..0x59 (+0x158..+0x164) = 0, 3, 2, 10 [C] = SubType, BallMaxCount, BallFrequency, BallAliveTime
// (the key order in the loader and these defaults [I]; corrected 2026-12-14: 3 is BallMaxCount, not a stomp count). A hit (event 0x48, FUN_0049ec10) takes
// 25 off the counter, or 12 when the flag at +0x7c is set [C]; 75 / 25 = 3 hits, so 3 stomps match [I]. Event 0x4b zeroes it.
// Run (FUN_0049f1c0 case 4): horizontal speed 1.75 px a tick [C, DAT_00c32674]; 2.0 when the flag at +0x7d is set [C, DAT_00c326e0].
// Jump (case 7): vy -4.0 [C, DAT_00c32b1c] (not used by the Revival). Charge check every 30 ticks (FUN_0049f800, `% 0x1e`) [C].
// Chuck parity pass (2026-12-10, Anthony: "they try to follow you, shake like crazy and glitch out"). Before, tick() re-aimed at
// Mario every tick (dir = sign(marioX - x)), with no gravity and no states, and every Chuck threw a Rugby Ball every 90 ticks:
// with Mario over him the direction flipped every tick (the shake), and he and his balls flew at the placed height through the
// ground. Now the Demo 2.1 state machine (`_global.c`; numbers read from the Demo 2.1 exe):
//   factory l.66811: state 0 -> default state 2, HP 75, facing left, SubType 0, BallMaxCount 3, BallFrequency 2 [C].
//   properties FUN_0049e7a0 l.111289: PowerUp +0x7c, Winged +0x7d, SubType +0x158, BallMaxCount, BallFrequency [C].
//   look (state 2, FUN_0049f4d0 l.111891): Mario behind (strictly, vs the facing) -> turn only when the state timer % 60 == 0;
//     Mario in front -> after 61 ticks the SubType's action: 0 charge, 1 dig rocks, 2 pass footballs, 3 jump, 5 clap; 1 / 2 / 5
//     charge once they have been hit [C]. SubTypes 4 and 6 (their own states 0x7f / 0x86) are not built: they charge [I].
//   turn (0x77, FUN_0049fa30 l.112212): vx 0 on entry (FUN_0049ec10 case 0x77); on tick 30 face Mario, then the action [C].
//   run (4, FUN_0049f1c0 l.111760 / FUN_0049f800 l.112082): vx 1.75 (2.0 Winged) set once from the facing; turns only when Mario
//     is strictly behind AND the timer % 30 == 0; a wall turns him (slot 0x11c [I: turn]); "ChargingChuckRun" every 10 ticks [C].
//   jump (7): vy -4.0, -2.0 for SubType 3 standing; faces Mario [C]. Gravity: the shared walkerFall (0.15, cap 4.0) [I].
//   hit (0x48, FUN_0049ec10 l.111458): 25 off the 75 (12 with PowerUp), none while already in 0x48; vx = vy = 0; hit count +1;
//     "ChargingChuckHit" [C]. Stun length 30 ticks [guess: the base class state is not read].
//   clap (SubType 5, 0x82-0x85, l.113386-113490): 30 ticks, then a hop vy -2.5 (0x83), or vy -6.0 (-7.0 Winged) when Mario's
//     middle is more than 16 px above his (0x84); "ChargingChuckClap" once vy passes -2.0 on the way up (0x85) [C].
//   pass (SubType 2, 0x7b / FUN_004a0020 l.112593): first football after 20 ticks, then every BallFrequency * 60, only while fewer
//     than BallMaxCount (1..10) Rugby Balls are out [C]. dig (SubType 1, FUN_0049fbe0 l.112332): a rock (Boulder 0xc03) after
//     BallFrequency * 30 ticks, then every 40, same cap [C]. SubType 0 / 3 / 5 never throw [C].
// Activation: he starts when Mario is within 320 px (about a screen) [I: the base-class activity check is not read].
class ChargingChuck {
public:
    enum class State { Idle, Look, Turn, Run, Jump, Hit, Clap, Pass, Dig };
    enum class Throw { None, Football, Rock };
    static constexpr float kChargeSpeed = 1.75f;       // [C] DAT_00c32674
    static constexpr float kWingedSpeed = 2.0f;        // [C] DAT_00c326e0
    static constexpr int kHitPoints = 75;              // [C] factory +0x128
    static constexpr int kHitDamage = 25;              // [C] FUN_0049ec10 case 0x48
    static constexpr int kHitDamagePowerUp = 12;       // [C] same, PowerUp flag +0x7c
    static constexpr int kLookWait = 61;               // [C] timer >= 0x3d
    static constexpr int kLookTurnEvery = 60;          // [C] timer % 0x3c
    static constexpr int kRunTurnEvery = 30;           // [C] timer % 0x1e
    static constexpr int kTurnTicks = 30;              // [C] FUN_0049fa30 timer == 0x1e
    static constexpr int kHitStunTicks = 30;           // [guess]
    static constexpr float kJumpVy = -4.0f;            // [C] DAT_00c32b1c
    static constexpr float kStandJumpVy = -2.0f;       // [C] DAT_00c329f8, SubType 3 at vx 0
    static constexpr int kClapWait = 30;               // [C] FUN_004a0e60 timer > 0x1e
    static constexpr float kClapHopVy = -2.5f;         // [C] 0xc0200000
    static constexpr float kClapJumpVy = -6.0f;        // [C] DAT_00c32b30
    static constexpr float kClapJumpVyWinged = -7.0f;  // [C] DAT_00c32b38
    static constexpr float kActivateRange = 320.0f;    // [I]

    ChargingChuck(float x, float y, int subType = 0, bool winged = false, bool powerUp = false, int ballMax = 3, int ballFreq = 2)
        : x_(x), y_(y), subType_(subType), winged_(winged), powerUp_(powerUp),
          ballMax_(std::clamp(ballMax, 1, 10)), ballFreq_(std::clamp(ballFreq, 1, 10)) {}

    float x() const { return x_; }
    float y() const { return y_; }
    float vx() const { return vx_; }
    float vy() const { return vy_; }
    int hp() const { return hp_; }  // the 75 counter
    int hits() const { return hits_; }
    int subType() const { return subType_; }
    bool defeated() const { return hp_ <= 0; }
    bool faceLeft() const { return faceLeft_; }
    State state() const { return state_; }
    int stateTicks() const { return timer_; }
    // One-shot sound cues for the viewer (2.1 names): read and cleared each tick.
    bool takeRunSound() { const bool b = runSE_; runSE_ = false; return b; }
    bool takeClapSound() { const bool b = clapSE_; clapSE_ = false; return b; }

    // The animation of the E_CharginChuck sheet for the state (names from the Demo 2.1 sheet) [I: the frame function is not read].
    const char* anim() const {
        switch (state_) {
            case State::Turn: return "LookoutTurn";
            case State::Run: return "LookoutRun";
            case State::Jump: return "LookoutJump";
            case State::Hit: return "Stomped";
            case State::Clap: return vy_ < 0.0f || !grounded_ ? (clapped_ ? "ClappinJumpClap" : "ClappinJump") : "ClappinIdle";
            case State::Pass: return "PassinIdle";
            case State::Dig: return "DigginIdle";
            default: return "Idle";
        }
    }

    void bumpDefeat() { hp_ = 0; }  // [I]

    // An attack (message 0x4a): his damage call FUN_004a1420 takes `damage` (hit::bossDamage: 8 fireball, 17 tail / hammer) of the
    // 75, half with PowerUp (+0x7c) [C]. True when it brought him down (2000 points there [C]). No stun: that is the stomp's.
    // [I] the 60-tick flash gates the next attack (2.1 sets it; which check reads it is not traced).
    // While the flash after the last attack lasts (60 ticks [C]) another one is ignored: canHurt() false.
    bool canHurt() const { return !defeated() && attackFlash_ == 0; }
    bool hurt(int damage) {
        if (!canHurt()) return false;
        hp_ -= powerUp_ ? damage / 2 : damage;
        attackFlash_ = 60;
        return defeated();
    }

    // A stomp: one hit (25 of 75, 12 with PowerUp) unless he is still in the hit stun [C]. Returns true when it took HP.
    bool stomp() {
        if (defeated() || state_ == State::Hit) return false;
        hp_ -= powerUp_ ? kHitDamagePowerUp : kHitDamage;
        ++hits_;
        vx_ = vy_ = 0.0f;
        enter(State::Hit);
        return true;
    }

    // Side touch hurts; a falling stomp bounces Mario and hits him. Box 24 x 26 px (Demo 2.1 frame 0 is 24 x 23..27) [I].
    bool checkMario(float mx, float my, float mw, float mh, bool isFalling, bool& stompBounce, bool& hurtMario) {
        stompBounce = hurtMario = false;
        if (defeated()) return false;
        if (!walkerTouch(x_, y_, 12.0f, 26.0f, mx, my, mw, mh, isFalling, stompBounce, hurtMario)) return false;
        if (stompBounce) stomp();
        return true;
    }

    // solid(tx, ty): collision test. marioX / marioY: Mario's feet. ballsOut: Rugby Balls (Football) or rocks (Rock) alive now.
    // Returns what he throws this tick.
    template <typename SolidFn>
    Throw tick(const SolidFn& solid, float floorY, float marioX, float marioY, int footballsOut = 0, int rocksOut = 0) {
        if (attackFlash_ > 0) --attackFlash_;
        if (defeated()) return Throw::None;
        if (state_ == State::Idle) {
            if (std::fabs(marioX - x_) > kActivateRange) return Throw::None;
            enter(State::Look);
        }
        ++timer_;
        Throw out = Throw::None;
        const bool behind = faceLeft_ ? marioX > x_ : marioX < x_;
        switch (state_) {
            case State::Look:
                if (behind) { if (timer_ % kLookTurnEvery == 0) enter(State::Turn); }
                else if (timer_ >= kLookWait) startAction(marioX, marioY);
                break;
            case State::Turn:
                if (timer_ == kTurnTicks) {
                    if (marioX < x_) faceLeft_ = true;
                    else if (marioX > x_) faceLeft_ = false;
                    startAction(marioX, marioY);
                }
                break;
            case State::Run:
                if (behind && timer_ % kRunTurnEvery == 0) { enter(State::Turn); vx_ = 0.0f; break; }
                if (timer_ % 10 == 0) runSE_ = true;
                break;
            case State::Hit:
                if (timer_ >= kHitStunTicks) enter(State::Look);
                break;
            case State::Clap:
                if (grounded_ && vy_ >= 0.0f && timer_ > kClapWait) {
                    // 0x84 when Mario's middle is more than 16 px over his (both ~16 / 26 tall) [C box compare, I heights].
                    const float big = winged_ ? kClapJumpVyWinged : kClapJumpVy;
                    vy_ = ((y_ - 13.0f) - (marioY - 8.0f) > 16.0f) ? big : kClapHopVy;
                    grounded_ = false;
                    clapped_ = false;
                    timer_ = 0;
                } else if (!grounded_ && !clapped_ && vy_ > kStandJumpVy && vy_ < 0.0f) {
                    clapped_ = true;
                    clapSE_ = true;
                }
                break;
            case State::Pass:
                if (footballsOut < ballMax_ && timer_ >= (thrown_ == 0 ? 20 : ballFreq_ * 60)) { out = Throw::Football; ++thrown_; timer_ = 0; }
                break;
            case State::Dig:
                if (rocksOut < ballMax_ && timer_ >= (thrown_ == 0 ? ballFreq_ * 30 : 40)) { out = Throw::Rock; ++thrown_; timer_ = 0; }
                break;
            default: break;
        }
        // Move: walls turn a runner (slot 0x11c) [I]; everything falls with the walkers' gravity.
        if (vx_ != 0.0f) {
            const float side = vx_ < 0.0f ? -1.0f : 1.0f;
            if (solid(static_cast<int>(std::floor((x_ + vx_ + side * 12.0f) / 16.0f)), static_cast<int>(std::floor((y_ - 8.0f) / 16.0f)))) {
                vx_ = -vx_;
                faceLeft_ = vx_ < 0.0f;
            } else {
                x_ += vx_;
            }
        }
        const bool wasAir = !grounded_;
        grounded_ = walkerFall(x_, y_, vy_, solid, floorY);
        if (state_ == State::Jump && wasAir && grounded_) { vx_ = 0.0f; enter(State::Look); }
        if (state_ == State::Clap && wasAir && grounded_) timer_ = 0;  // landed: back to 0x82, its 30 ticks again [C]
        return out;
    }

private:
    void enter(State s) { state_ = s; timer_ = 0; }
    void startAction(float marioX, float marioY) {
        const bool fresh = hits_ == 0;
        if (subType_ == 1 && fresh) { vx_ = 0.0f; enter(State::Dig); return; }
        if (subType_ == 2 && fresh) { vx_ = 0.0f; enter(State::Pass); return; }
        if (subType_ == 5 && fresh) { vx_ = 0.0f; enter(State::Clap); return; }
        if (subType_ == 3) {  // jump straight up and face Mario (state 7) [C]
            vy_ = vx_ == 0.0f ? kStandJumpVy : kJumpVy;
            grounded_ = false;
            faceLeft_ = marioX <= x_;
            enter(State::Jump);
            return;
        }
        (void)marioY;
        vx_ = (winged_ ? kWingedSpeed : kChargeSpeed) * (faceLeft_ ? -1.0f : 1.0f);
        enter(State::Run);
    }

    float x_ = 0, y_ = 0, vx_ = 0, vy_ = 0;
    int subType_ = 0;
    bool winged_ = false, powerUp_ = false;
    int ballMax_ = 3, ballFreq_ = 2;
    State state_ = State::Idle;
    int timer_ = 0;
    bool faceLeft_ = true;  // [C] factory byte +0xf0 = 1
    bool grounded_ = false;
    bool clapped_ = false;
    bool runSE_ = false, clapSE_ = false;
    int hp_ = kHitPoints;
    int attackFlash_ = 0;  // ticks left of the 60-tick flash after an attack (+0x4d = 0x3c, FUN_004a1420) [C]
    int hits_ = 0;
    int thrown_ = 0;
};

// Shared by the Rugby Ball and the Boulder: true when the feet at (x, y) are inside a solid tile or at the stage floor.
template <typename SolidFn>
inline bool ballFeetInGround(float x, float y, const SolidFn& solid, float floorY) {
    if (y >= floorY) return true;
    return solid(static_cast<int>(std::floor(x / 16.0f)), static_cast<int>(std::floor(y / 16.0f)));
}
// The tile top under feet that are inside ground (or the stage floor).
inline float ballGroundTop(float y, float floorY) { return std::min(std::floor(y / 16.0f) * 16.0f, floorY); }

// 3076 Rugby Ball: a placed ball or one Chargin' Chuck throws. It bounces along and hurts on any touch; never stomped [guess].
// Demo 2.1 RugbyBall (vtable 0xbcc414, size 0x15c; states via tools/accuracy/vstate21.py) [C]:
//   spawn  state 0 FUN_005abc90: on the ground -> roll (state 4), else it falls
//   roll   set-state FUN_004a3cc0: state 4 gives vx 0.25 by facing (+0xf0: left -0.25); the roll FUN_004a40b0 gives a ball on
//          the ground with vy 0 a hop vy = (rand % 150) / 100 - 4.0 (-4.0 .. -2.51)
//   fall   state 9 FUN_004a4150: ApplyGravity(0.5, 4.0) = stage gravity x 0.5, cap 4.0; feet in the ground -> land
//   land   FUN_004a4300: snap to the ground; vx 0 -> sits (state 2, flag +0x154 [I: taken as 0]); else state 4 (vx 0.25 by
//          facing again), half the time vx = (rand % 62) / 100 + 0.125 (sign kept), and a new hop vy as above
//   The state is committed at the end of the frame (the tick after a landing is a roll tick: no gravity) and the move
//   (pos += vel) runs after the state code, so a landing moves up the same tick. rand is a seeded LCG here [I].
//   In water the fall picks 0.35 / 0.45 / 0.5 by PhysicsMode (P6, ObjectWater.h); not wired for the ball yet.
//   Lifetime stays [guess] (Chuck passes clamp(BallAliveTime, 3, 60) to his ball [C]; its unit is not traced).
class RugbyBallEnemy {
public:
    static constexpr int kLifetime = 240;           // [guess] ticks before it rolls away
    static constexpr float kRollSpeed = 0.25f;      // [C] DAT_00c325b8 / DAT_00c329ac
    static constexpr float kGravityScale = 0.5f;    // [C] ApplyGravity(0x3f000000, ...)
    static constexpr float kMaxFall = 4.0f;         // [C] 0x40800000
    RugbyBallEnemy(float x, float y, bool faceLeft = true)
        : x_(x), y_(y), faceLeft_(faceLeft), rng_(0x2545f491u ^ static_cast<uint32_t>(x * 16.0f) ^ (static_cast<uint32_t>(y * 16.0f) << 9)) {}
    float x() const { return x_; }
    float y() const { return y_; }
    float vx() const { return vx_; }
    float vy() const { return vy_; }
    bool gone() const { return age_ >= kLifetime; }
    // Tests: the hop speed comes from this roll; a fixed seed makes the bounce repeatable.
    void seed(uint32_t s) { rng_ = s; }

    template <typename SolidFn>
    void tick(const SolidFn& solid, float stageGravity, float floorY) {
        ++age_;
        switch (st_) {
            case St::Spawn:
                if (ballFeetInGround(x_, y_ + 0.5f, solid, floorY)) { setRoll(); st_ = St::Roll; }
                else st_ = St::Fall;
                break;
            case St::Roll:
                if (!ballFeetInGround(x_, y_ + 0.5f, solid, floorY)) st_ = St::Fall;  // ground follow FUN_005636e0
                else if (vy_ == 0.0f) vy_ = hopVy();
                break;
            case St::Sit:
                if (!ballFeetInGround(x_, y_ + 0.5f, solid, floorY)) st_ = St::Fall;
                break;
            case St::Fall:
                if (vy_ >= 0.0f && ballFeetInGround(x_, y_, solid, floorY)) land(floorY);
                else vy_ = std::min(vy_ + stageGravity * kGravityScale, kMaxFall);
                break;
        }
        // A wall turns it (vfunc 0x498 -> 0x11c in the fall state) [I: the turn's exact test].
        if (vx_ != 0.0f && solid(static_cast<int>(std::floor((x_ + vx_ + (vx_ < 0 ? -6.0f : 6.0f)) / 16.0f)),
                                 static_cast<int>(std::floor((y_ - 4.0f) / 16.0f)))) {
            vx_ = -vx_;
            faceLeft_ = !faceLeft_;
        }
        x_ += vx_;
        y_ += vy_;
    }

    bool checkMario(float mx, float my, float mw, float mh, bool isFalling, bool& stompBounce, bool& hurtMario) {
        stompBounce = hurtMario = false;
        if (gone()) return false;
        if (!walkerTouch(x_, y_, 6.0f, 8.0f, mx, my, mw, mh, isFalling, stompBounce, hurtMario)) return false;
        stompBounce = false;
        hurtMario = true;
        return true;
    }
private:
    enum class St { Spawn, Roll, Sit, Fall };
    uint32_t roll() {
        rng_ = rng_ * 1664525u + 1013904223u;
        return rng_ >> 8;
    }
    float hopVy() { return static_cast<float>(roll() % 150u) / 100.0f - 4.0f; }  // [C] FUN_004a40b0 / FUN_004a4300
    void setRoll() { vx_ = faceLeft_ ? -kRollSpeed : kRollSpeed; }             // [C] set-state 4
    void land(float floorY) {
        y_ = ballGroundTop(y_, floorY);
        if (vx_ == 0.0f) { vy_ = 0.0f; st_ = St::Sit; return; }
        setRoll();
        if ((roll() & 1u) == 0) {  // [C] half the time a new speed 0.125 .. 0.735, same direction
            const float sp = static_cast<float>(roll() % 62u) / 100.0f + 0.125f;
            vx_ = vx_ < 0.0f ? -sp : sp;
        }
        vy_ = hopVy();
        st_ = St::Roll;
    }
    float x_ = 0, y_ = 0, vx_ = 0, vy_ = 0;
    bool faceLeft_ = true;  // [I] a placed ball's facing (+0xf0) is not traced; left as before
    St st_ = St::Spawn;
    uint32_t rng_ = 1;
    int age_ = 0;
};

// 3075 Boulder: rolling stone sphere hazard. Hurts on any touch; a stomp does nothing [guess]. Lifetime is [guess].
// Demo 2.1 Boulder (vtable 0xbcbdd4, Enemy case 0xc03, size 0x160) [C]:
//   factory: starts in the roll state (4) with vx 0 and flag +0x158 = 1; InitialDirection (+0x15c, default 0, FUN_004a2690):
//            0 = vx 0 (it sits until something moves it), 1 = -0.5 (left), 2 = +0.5, other = 0.5 by facing
//   roll   FUN_004a2b30: follows the ground, no gravity; ground lost -> fall (9); spin += |vx| x 10 a tick (x 0.5 when big)
//   fall   FUN_004a2c00: ApplyGravity(0.75, 5.0) = stage gravity x 0.75, cap 5.0; feet in the ground -> land
//   land   FUN_004a2e60 (read from the machine code): snap; set-state 4 (vx 0 -> 0.25 by facing, FUN_004a26f0); then
//          |vy| < 0.2 -> vy 0, else vy -> -vy: a full-speed bounce, no loss
//   A thrown rock (Diggin' Chuck) enters state 4 with vx 0, so set-state 4 gives it (thrower vx + 0.25) by facing [I: that
//   the throw passes the Chuck, standing still while he throws, as the set-state argument].
class BoulderEnemy {
public:
    static constexpr int kLifetime = 480;          // [guess] ticks before it rolls away
    static constexpr float kDirSpeed = 0.5f;       // [C] InitialDirection 1 / 2
    static constexpr float kLandSpeed = 0.25f;     // [C] set-state 4 with vx 0
    static constexpr float kGravityScale = 0.75f;  // [C] 0x3f400000
    static constexpr float kMaxFall = 5.0f;        // [C] 0x40a00000
    static constexpr float kBounceMin = 0.2f;      // [C] DAT_00c325b0
    // vx: the start speed (InitialDirection, or a thrown rock's); faceLeft: its facing (+0xf0).
    BoulderEnemy(float x, float y, float vx = 0.0f) : x_(x), y_(y), vx_(vx), faceLeft_(vx < 0.0f) {}
    // InitialDirection -> start speed (FUN_004a2690) [C]; faceLeft is the facing used by "other" values.
    static float initialSpeed(int initialDirection, bool faceLeft = false) {
        if (initialDirection == 0) return 0.0f;
        if (initialDirection == 1) return -kDirSpeed;
        if (initialDirection == 2) return kDirSpeed;
        return faceLeft ? -kDirSpeed : kDirSpeed;
    }
    float x() const { return x_; }
    float y() const { return y_; }
    float vx() const { return vx_; }
    float vy() const { return vy_; }
    float spin() const { return spin_; }
    bool faceLeft() const { return faceLeft_; }
    bool gone() const { return age_ >= kLifetime; }

    template <typename SolidFn>
    void tick(const SolidFn& solid, float stageGravity, float floorY) {
        ++age_;
        if (!air_) {
            if (!ballFeetInGround(x_, y_ + 0.5f, solid, floorY)) air_ = true;  // state 9 from the next tick
        } else if (vy_ >= 0.0f && ballFeetInGround(x_, y_, solid, floorY)) {
            land(floorY);
        } else {
            vy_ = std::min(vy_ + stageGravity * kGravityScale, kMaxFall);
        }
        if (vx_ != 0.0f && solid(static_cast<int>(std::floor((x_ + vx_ + (vx_ < 0 ? -8.0f : 8.0f)) / 16.0f)),
                                 static_cast<int>(std::floor((y_ - 8.0f) / 16.0f)))) {  // [I] wall turn
            vx_ = -vx_;
            faceLeft_ = !faceLeft_;
        }
        spin_ = std::fmod(spin_ + std::fabs(vx_) * 10.0f, 360.0f);  // [C] FUN_004a2b30: |vx| x 10 x scale (1.0)
        x_ += vx_;
        y_ += vy_;
    }

    bool checkMario(float mx, float my, float mw, float mh, bool isFalling, bool& stompBounce, bool& hurtMario) {
        stompBounce = hurtMario = false;
        if (gone()) return false;
        if (!walkerTouch(x_, y_, 8.0f, 16.0f, mx, my, mw, mh, isFalling, stompBounce, hurtMario)) return false;
        stompBounce = false;
        hurtMario = true;
        return true;
    }
private:
    void land(float floorY) {
        y_ = ballGroundTop(y_, floorY);
        air_ = false;
        if (vx_ == 0.0f) vx_ = faceLeft_ ? -kLandSpeed : kLandSpeed;  // set-state 4 (flag +0x158 is 1, so never sits)
        if (std::fabs(vy_) < kBounceMin) vy_ = 0.0f;
        else if (vy_ > 0.0f) vy_ = -vy_;
        // A bounce moves it up this tick; the next tick is a roll tick (the state is committed at the frame end) that finds
        // no ground and hands over to the fall: one tick without gravity, as in 2.1.
    }
    float x_ = 0, y_ = 0, vx_ = 0, vy_ = 0, spin_ = 0;
    bool faceLeft_ = false;
    bool air_ = false;  // the factory starts it in the roll state
    int age_ = 0;
};

// 3080 Pokey: multi-segment desert cactus enemy.
// Original: Pokey (demo 2.1 class `Pokey`, enemy factory FUN_00461130 case 0xc08, ctor FUN_004a5300, size 0x1bc) [confirmed].
// E6 (demo 2.1, [confirmed] unless marked):
//   Length (segment count) is word +0x1a4 = index 0x69. The ctor writes 5 there, and the "Length" key loader FUN_004a51e0
//   overwrites it when the level sets one. So the default is 5, not 4.
//   +0x6a (index 0x6a) = 25 is the cap: the death/rebuild routine FUN_004a7360 clamps Length to min(25, Length).
//   Segment step: the body moves up (count - 1) * 16 * [+0x3e] (DAT_00c32834 = 16.0 times the body scale word) [confirmed];
//   the on-screen column is 16 px a segment at scale 1 [I].
//   Draw loop FUN_004a61f0 draws Length segments, the top one with the "BodyBottom" / "Body" frame choice [confirmed].
//   Ctor fields +0x6b = 12.0, +0x6c = 1.5, +0x6d = 5.0, +0x6e = 5.0 [confirmed]; their meaning (sway / walk / box) is not recovered.
// Hit routing: event 0x48 with attacker type 3 or 6 runs the virtual at slot 228 (FUN_00568880, which only clears the
//   Winged flag at +0x7d) and then FUN_004a7f40, which sends event 0xf4 to the children and then the 0x4a death event [confirmed].
//   Type 4 (Yoshi) is immune. So the decomp routes a stomp and a fire hit through one kill path; which segment a stomp
//   removes (the top one, as the Revival does) is NOT recovered. Sway speed and the stomp-removes-top rule stay [guess].
class PokeyEnemy {
public:
    static constexpr int kDefaultSegments = 5;   // [confirmed] ctor FUN_004a5300 writes Length = 5 (+0x1a4)
    static constexpr int kMaxSegments = 25;      // [confirmed] cap word +0x6a = 25 (FUN_004a7360 clamp)
    static constexpr float kSegmentHeight = 16.0f;  // [confirmed] DAT_00c32834 = 16.0 segment step (times the body scale)

    PokeyEnemy(float x, float y, int segments = kDefaultSegments)
        : x_(x), y_(y), segments_(std::clamp(segments, 1, kMaxSegments)) {}

    float x() const { return x_; }
    float y() const { return y_; }
    int segments() const { return segments_; }
    bool defeated() const { return segments_ <= 0; }

    void hitSegment() { if (segments_ > 0) --segments_; }
    void bumpDefeat() { segments_ = 0; }  // [I]
    void tick() { x_ += std::sin(++tick_ * 0.05f) * 0.3f; }

    // The column is 16 px a segment, its feet at (x, y). A side touch hurts. A falling stomp on the top segment bounces Mario
    // and removes that segment [guess]; the last one gone ends Pokey.
    bool checkMario(float mx, float my, float mw, float mh, bool isFalling, bool& stompBounce, bool& hurtMario) {
        stompBounce = hurtMario = false;
        if (defeated()) return false;
        if (!walkerTouch(x_, y_, 8.0f, segments_ * kSegmentHeight, mx, my, mw, mh, isFalling, stompBounce, hurtMario)) return false;
        if (stompBounce) hitSegment();
        else hurtMario = true;
        return true;
    }

private:
    float x_ = 0, y_ = 0;
    int segments_ = kDefaultSegments;
    uint64_t tick_ = 0;
};

// 3060 Goombrat, 3074 Goombud, 3051 Aggressive Piranha, 3084 Jumping Piranha.
// (3068 Custom Enemy is no longer here: it has its own class, CustomEnemy.h. The Heavy Bros 3077-3079 are HeavyBrothers.h.)
// Goombud (3074, E3 pass): the demo ctor is the Galoomba base FUN_00491d70 (2019 Galoomba.c). Walk: state 4 sets vx 0.5
// (DAT_00789dcc) facing right, -0.5 (DAT_00790eac) facing left [C, base class]. A plain stomp (no hit flag) plays Kicked and
// knocks it away = dies [I, base stomp; the Goombud vftable overrides are not named]. Turns at ledges and side touch hurts [guess].
// Goombrat (B1 pass 2026-12-14, states resolved through the vtable with tools/accuracy/vstate21.py) [C]: the factory sets the
// ledge-turn byte +0x138 = 1, which the shared walk FUN_005abcc0 reads (FUN_005ad500: nothing ahead, ground under the feet).
// Walk = state 4 (FUN_00463de0 -> FUN_005abcc0), vx 0.5. Stomped = state 0x48 (FUN_004645d0), 41 ticks. State 0x4a is the
// knocked-away tumble (FUN_005abfc0), NOT a ledge turn; FUN_00564cb0 is the hit handler that sends it there (see kTurnProbe).
// E1 pass (Haiku), demo 2.1 only: Goombrat ctor in the enemy factory case 0xbf4 (FUN_00461130) at 0x00462c2f, vftable
// 0x00bb7208 [confirmed]. Ghidra names are vtable slot + 1, so the walk/turn body is vfunction47 = slot 46 = FUN_00564cb0
// [confirmed]: while grounded and the virtual call at vtable offset 0x4b0 (arg 1) returns >= 2.0 (DAT_00c326e0, [confirmed])
// it turns and sets state 0x4a. The probe's meaning and the walk speed (set in the state 0x4a code, not read) are [guess].
// Aggressive Piranha (3051, demo 2.1 PiranhaPlant with id 0xbeb, ctor FUN_0046a580, event/state code FUN_0046aac0):
//   [C] waits in the pipe until its timer passes 0x77 (120 ticks), then comes out only when Mario is more than 16 px away
//       (the plain Piranha Plant needs 25 px, the 0x19 branch), so it pops out closer to Mario than the plain plant does.
//   [C] rises at 1.0 px a tick (DAT_00c32638); the plain plant rises at 0.5 (DAT_00c325e4).
//   [guess] the time out before it sinks back (91 ticks, the Enemy.cpp plain-plant figure) and the sink speed (1.0).
//   [I] the distance is the horizontal gap to Mario (FUN_0046c950 / FUN_0046c800 are not read in full).
// Jumping Piranha (3084) waits in the pipe, then leaps with gravity [guess]. Both piranhas are never stomped, and any touch
// while they are out (rise > 4) hurts [I].
struct VariantEnemy {
    static constexpr float kWalkSpeed = 0.5f;     // [C] state-4 enter FUN_005aad60: vx +-0.5 (DAT_00c325e4 / DAT_00c329bc), both walkers
    // [C] DAT_00c326e0: FUN_00564cb0 is a HIT handler, not a ledge probe: a hit of strength >= 2.0 (vtable 0x4b0) knocks the
    // Goombrat away (state 0x4a = FUN_005abfc0, the tumble: ApplyGravity(0.75, 4.25), removed off screen). Kept for the test.
    static constexpr float kTurnProbe = 2.0f;
    static constexpr float kPipeHeight = 24.0f;   // [I] 16 x 24 piranha frames
    static constexpr int kPiranhaWait = 120;      // [C] Aggressive Piranha: in the pipe while its timer is 0..0x77 (demo 0046aac0)
    static constexpr float kPiranhaRange = 16.0f; // [C] Aggressive Piranha comes out when Mario is more than 16 px away (plain: 25)
    static constexpr float kPiranhaRise = 1.0f;   // [C] DAT_00c32638 rise per tick (plain piranha 0.5, DAT_00c325e4)
    static constexpr int kPiranhaOut = 120;       // [C] out phase incl. the rise: rise state hands over at timer 0x78 (FUN_0046b5f0)
    static constexpr int kLeapWait = 120;         // [guess] ticks in the pipe before a leap
    static constexpr float kLeapSpeed = 2.7f;     // [guess] up speed; peak ~24 px, the pipe height
    static constexpr float kLeapGravity = 0.15f;  // [guess] same gravity as the walkers [C, walkerFall]
    // [C] E5: demo 2.1 JumpingPiranhaPlant event handler FUN_004acd20 (Ghidra slot 61), states 0x56 / 0x57 with mode 0 set the
    // vertical speed to DAT_00c32b38 = -7.0 (int literal 0xC0E00000). Gravity and the time to the peak are not recovered, so
    // kLeapSpeed above stays [guess] until they are read.
    static constexpr float kLeapLaunchDecomp = -7.0f;

    int type = 3060;
    float x = 0, y = 0;  // walkers: feet; piranhas: the pipe mouth (the feet when fully out; drawY() is the drawn feet)
    bool turnAtLedge = true;

    VariantEnemy(int t, float px, float py)
        : type(t), x(px), y(py), turnAtLedge(t == 3060 || t == 3074) {}

    bool walks() const { return type == 3060 || type == 3074; }
    float walkSpeed() const { return kWalkSpeed; }
    // The big (2x) enemy: the "PowerUp" key, the same rule as the classic Enemy (Enemy.h setBig, bug #75): box and picture
    // twice the size about the feet. A piranha's pipe part grows with it (24 -> 48 px out of the pipe).
    bool big = false;
    float scale() const { return big ? 2.0f : 1.0f; }
    float pipeHeight() const { return kPipeHeight * scale(); }
    float halfWidth() const { return 8.0f * scale(); }
    float boxHeight() const { return 16.0f * scale(); }
    void remove() { gone_ = true; stomped_ = 0; }  // eaten (Yoshi's tongue), kicked away: a gone enemy keeps no stun
    bool isPiranha() const { return type == 3051 || type == 3084; }
    bool gone() const { return gone_; }
    bool faceLeft() const { return faceLeft_; }
    // Goombrat / Goombud walk into another enemy ahead: turn (Demo 2.1 shared walk state FUN_00465290 calls slot 0x498 ->
    // 0x11c; Enemy.h decideWalkerTurns) [C]. The piranhas are not bodies: their slot 0x454 is no (FUN_0046cde0, Muncher only).
    void turnFromEnemy() { if (walks()) faceLeft_ = !faceLeft_; }
    bool walking() const { return walks() && !gone_ && stomped_ == 0; }
    // A stomped walker stays on the spot in its stomped pose for kStompedTicks, then goes (b6-smb1fix: it used to vanish on
    // the stomp). Goombrat: Demo 2.1 frame function FUN_00465660 (Goombrat::vftable 0xbb7208 slot 319) shows "Stomped" /
    // Enemy.sprite 205 in state 0x48 [C]; how long it stays: 41 ticks, state 0x48 = FUN_004645d0 removes it once the state
    // timer passes 0x28 [C]. Goombud (Galoomba base,
    // FUN_004949d0) has no flat frame: drawn upside down, the stunned Galoomba's look [guess].
    static constexpr int kStompedTicks = 41;
    // A stomped Goombud does not die: its Galoomba base lies stunned upside down and gets up again (Enemy::kGaloombaStunTicks, played
    // side by side in Demo 2.1; 7.8 Galoomba the same), and a touch kicks it away (LevelViewerBatch3). It used to vanish after 30 ticks.
    static constexpr int kGoombudStunTicks = 320;
    bool stomped() const { return stomped_ > 0; }
    // A bump defeats a walker (Goombrat, Goombud; they die to a plain stomp). Piranhas sit in pipes: not touched [I].
    void bumpDefeat() { if (walks()) gone_ = true; }
    float rise() const { return rise_; }
    // Where the sprite's feet are drawn. A piranha's y is the pipe mouth = its feet when fully out (the placed spot, like the
    // plain Piranha's out position, Enemy.h sink_); rise_ is how much of its 24 px is out of the pipe, so the feet are
    // (24 - rise_) below the mouth: hidden in the pipe at 0, standing on the mouth at 24. (It used to be drawn rise_ ABOVE the
    // mouth: whole on the pipe while hidden, floating 24 px over it when out, and Yoshi's tongue aimed at that floating box.)
    float drawY() const { return isPiranha() ? y + pipeHeight() - rise_ : y; }
    // Put the drawn feet at feetY (a catch riding Yoshi's tongue).
    void setFeet(float feetY) { y = isPiranha() ? feetY - pipeHeight() + rise_ : feetY; }
    // The whole body, in or out of the pipe: x +-halfWidth, bodyTop()..drawY() (the box the tongue tests, like the plain plant's).
    float bodyTop() const { return drawY() - (isPiranha() ? pipeHeight() : boxHeight()); }

    // solid(tx, ty): collision test. floorY: the lowest the walkers may fall.
    // marioX: Mario's x, used by the Aggressive Piranha's range check (default: far away, so it comes out after its wait).
    template <typename SolidFn>
    void tick(const SolidFn& solid, float floorY, float marioX = 1.0e9f) {
        if (gone_) return;
        if (stomped_ > 0) {
            if (--stomped_ == 0 && type != 3074) gone_ = true;  // a Goombud gets up and walks on (Galoomba base, row 56)
            return;
        }
        if (walks()) {
            const float dir = faceLeft_ ? -1.0f : 1.0f;
            const int frontX = static_cast<int>(std::floor((x + dir * halfWidth()) / 16.0f));
            if (solid(frontX, static_cast<int>(std::floor((y - boxHeight() * 0.5f) / 16.0f))) ||
                (turnAtLedge && grounded_ && !solid(frontX, static_cast<int>(std::floor((y + 1.0f) / 16.0f))))) {
                faceLeft_ = !faceLeft_;
            }
            x += (faceLeft_ ? -1.0f : 1.0f) * walkSpeed();
            grounded_ = walkerFall(x, y, vy_, solid, floorY);
        } else if (type == 3051) {
            // Demo 2.1 [C]: rise state 0x56 (FUN_0046b5f0) moves up until the mouth and hands over to sink 0x57 when its
            // timer reaches 0x78, so the whole out phase is 120 ticks with the rise inside it. Sink 0x57 (FUN_0046b6d0) moves
            // down and may rise again once its timer is past 0x77, counted from the start of the sink (the sink is inside it).
            ++phaseTimer_;
            if (!out_) {
                rise_ = std::max(rise_ - kPiranhaRise * scale(), 0.0f);  // a 2x piranha sinks as fast as it rose
                // 0x77 < timer, and 2.1's first frame in a state has timer 1 (FUN_004805e0), so tick 120 of the phase
                if (phaseTimer_ >= kPiranhaWait && std::fabs(x - marioX) > kPiranhaRange) {
                    out_ = true;
                    phaseTimer_ = 0;
                }
            } else if (phaseTimer_ <= kPiranhaOut) {
                rise_ = std::min(rise_ + kPiranhaRise * scale(), pipeHeight());
            } else {
                out_ = false;
                phaseTimer_ = 1;  // this tick is the first of the sink phase
                rise_ = std::max(rise_ - kPiranhaRise * scale(), 0.0f);
            }
        } else if (type == 3084) {
            if (!leaping_) {
                if (++leapWait_ >= kLeapWait) {
                    leaping_ = true;
                    leapWait_ = 0;
                    upSpeed_ = kLeapSpeed;
                }
                return;
            }
            rise_ += upSpeed_;
            upSpeed_ -= kLeapGravity;
            if (rise_ <= 0.0f) {  // back in the pipe
                rise_ = 0.0f;
                upSpeed_ = 0.0f;
                leaping_ = false;
            }
        }
    }

    // Walkers: a stomp kills them, a side touch hurts. Piranhas: never stomped, any touch while out hurts. Other types: no contact.
    bool checkMario(float mx, float my, float mw, float mh, bool isFalling, bool& stompBounce, bool& hurtMario) {
        stompBounce = hurtMario = false;
        if (gone_ || stomped_ > 0) return false;
        if (walks()) {
            if (!walkerTouch(x, y, halfWidth(), boxHeight(), mx, my, mw, mh, isFalling, stompBounce, hurtMario)) return false;
            if (stompBounce) stomped_ = type == 3074 ? kGoombudStunTicks : kStompedTicks;
            return true;
        }
        if (isPiranha()) {
            if (rise_ <= 4.0f) return false;  // hidden in the pipe [guess]
            if (!walkerTouch(x, y, halfWidth(), rise_, mx, my, mw, mh, isFalling, stompBounce, hurtMario)) return false;
            stompBounce = false;
            hurtMario = true;
            return true;
        }
        return false;
    }

private:
    float vy_ = 0;
    bool faceLeft_ = true;
    bool grounded_ = false;
    bool gone_ = false;
    int stomped_ = 0;       // walkers: ticks left in the stomped pose
    float rise_ = 0;        // piranhas: how far out of the pipe
    bool out_ = false;      // Aggressive Piranha: out of the pipe (or on its way)
    int phaseTimer_ = 0;    // Aggressive Piranha: ticks in the current phase (in pipe / out)
    bool leaping_ = false;  // Jumping Piranha
    int leapWait_ = 0;
    float upSpeed_ = 0;
};

}  // namespace mvr
