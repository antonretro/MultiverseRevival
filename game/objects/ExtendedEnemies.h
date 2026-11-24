#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>
#include "game/objects/CustomEnemy.h"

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
//   circling     orbit 1 degree a tick (DAT_007a5cd8 = pi/180), 3 buddies at 300 ticks / 30 steps          [confirmed] vf40 @ 0x0057eea0; not built
//   touch        hurts, radius 8 px                                                                         [guess]
class BooEnemy {
public:
    static constexpr float kAccel = 0.01f, kCap = 0.75f, kFriction = 0.025f, kFloor = 0.1f;  // [confirmed] see above

    BooEnemy(float x, float y) : x_(x), y_(y) {}

    float x() const { return x_; }
    float y() const { return y_; }
    float vx() const { return vx_; }
    float vy() const { return vy_; }
    bool isHiding() const { return hiding_; }

    // Boo is invulnerable to stomps [C]: its stomp handler only plays "Pressed". Touch hurts, except while it hides [guess].
    bool checkMario(float mx, float my, float mw, float mh) const {
        return !hiding_ && ghostTouch(x_, y_, 8.0f, mx, my, mw, mh);
    }

    // marioFacingRight: true if Mario faces +X, false if Mario faces -X
    void tick(float marioX, float marioY, bool marioFacingRight) {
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
    bool hiding_ = false;
};

// 3044 Stretch: ghost attached to floor platform that slides and pops up.
// Original: Stretch (v7.8 class name; Enemy case 3044 / 0xbe4).
class StretchEnemy {
public:
    StretchEnemy(float x, float y) : x_(x), startX_(x), y_(y) {}

    float x() const { return x_; }
    float y() const { return y_; }
    bool emerged() const { return emerged_; }

    // Hurts only while popped up. Touch only, no stomp [guess]: the class has no stomp handler (base rule only) [I].
    bool checkMario(float mx, float my, float mw, float mh) const {
        return emerged_ && ghostTouch(x_, y_, 8.0f, mx, my, mw, mh);
    }

    void tick() {
        tick_++;
        x_ = startX_ + std::sin(tick_ * 0.04f) * 24.0f;
        emerged_ = (tick_ % 120) >= 40;
    }

private:
    float x_ = 0;
    float startX_ = 0;
    float y_ = 0;
    bool emerged_ = false;
    uint64_t tick_ = 0;
};

// 3085 Eerie: SMW ghost dinosaur gliding in a continuous vertical sine wave.
// Original: Eerie (v7.8 class name; Enemy case 3085 / 0xc0d).
class EerieEnemy {
public:
    EerieEnemy(float x, float y, bool faceLeft = true)
        : x_(x), baseY_(y), y_(y), vx_(faceLeft ? -1.0f : 1.0f) {}

    float x() const { return x_; }
    float y() const { return y_; }

    // Touch hurts, no stomp [guess].
    bool checkMario(float mx, float my, float mw, float mh) const {
        return ghostTouch(x_, y_, 8.0f, mx, my, mw, mh);
    }

    void tick() {
        tick_++;
        x_ += vx_;
        y_ = baseY_ + std::sin(tick_ * 0.08f) * 16.0f;
    }

private:
    float x_ = 0;
    float baseY_ = 0;
    float y_ = 0;
    float vx_ = -1.0f;
    uint64_t tick_ = 0;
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

// 3035 Monty Mole: walks along the ground and hops. Stomp squashes it, then it is gone.
// Original: MontyMole (v7.8 class name; Enemy case 3035 / 0xbdb). Lookup numbers (docs/object_index.md, B3 walkers):
//   walk speed 0.1, accel 0.02 a tick capped at 3.0, gravity 0.15 capped at 4.0, hops vy -1.0 (third hop -3.0). [C]
//   Squashed frame 128, walk frames 129 / 130 [C]. Hop timing (48 ticks), squash time (30 ticks) and the wall turn [guess].
//   Burrowing (vfunction52) is not built [unknown]: it walks from the start.
class MontyMole {
public:
    MontyMole(float x, float y) : x_(x), y_(y) {}

    float x() const { return x_; }
    float y() const { return y_; }
    bool facingRight() const { return dir_ > 0; }
    bool squashed() const { return squashTimer_ > 0; }
    bool gone() const { return gone_; }
    int frame() const { return squashed() ? 128 : 129 + static_cast<int>((tick_ / 6) & 1); }

    // solid(tx, ty): collision test. marioX: the third hop turns the mole toward Mario.
    template <typename SolidFn>
    void tick(const SolidFn& solid, float floorY, float marioX) {
        if (gone_) return;
        ++tick_;
        if (squashTimer_ > 0) {
            if (--squashTimer_ == 0) gone_ = true;
            return;
        }
        vx_ = std::clamp(vx_ + dir_ * 0.02f, -3.0f, 3.0f);
        x_ += vx_;
        // Wall turn at body height [guess].
        if (solid(static_cast<int>(std::floor((x_ + dir_ * 8.0f) / 16.0f)), static_cast<int>(std::floor((y_ - 8.0f) / 16.0f)))) {
            x_ -= vx_;
            dir_ = -dir_;
            vx_ = dir_ * 0.1f;
        }
        if (grounded_ && ++hopTimer_ >= 48) {
            hopTimer_ = 0;
            if (++hops_ >= 3) {
                hops_ = 0;
                dir_ = (marioX < x_) ? -1 : 1;
                vy_ = -3.0f;
            } else {
                vy_ = -1.0f;
            }
            grounded_ = false;
        }
        grounded_ = walkerFall(x_, y_, vy_, solid, floorY);
    }

    // Stomp squashes it. Side touch hurts. A squashed mole is no longer a threat.
    bool checkMario(float mx, float my, float mw, float mh, bool isFalling, bool& stompBounce, bool& hurtMario) {
        if (gone_ || squashed()) {
            stompBounce = hurtMario = false;
            return false;
        }
        if (!walkerTouch(x_, y_, 8.0f, 16.0f, mx, my, mw, mh, isFalling, stompBounce, hurtMario)) return false;
        if (stompBounce) squashTimer_ = 30;  // [guess]
        return true;
    }

private:
    float x_ = 0, y_ = 0;
    float vx_ = -0.1f, vy_ = 0;
    int dir_ = -1;
    int hopTimer_ = 0, hops_ = 0, squashTimer_ = 0;
    uint64_t tick_ = 0;
    bool grounded_ = false, gone_ = false;
};

// 3036 Rocky Wrench: a mole in a manhole. Hidden until tick 20 [guess], then it stays up and throws a Wrench every 200 ticks,
// 40 ticks into each cycle [C]. Wrench vx +-1.0 [C] toward Mario, vy -2.0 [C], falls with gravity [guess]. A Wrench touch hurts
// [guess]. A stomp kills the Rocky once it is up.
// Original: RockyWrench (v7.8 class name; Enemy case 3036 / 0xbdc).
class RockyWrench {
public:
    RockyWrench(float x, float y) : x_(x), y_(y) {}

    float x() const { return x_; }
    float y() const { return y_; }
    bool popped() const { return timer_ >= 20; }
    bool gone() const { return gone_; }
    const std::vector<EnemyShot>& wrenches() const { return wrenches_; }
    // 131 idle; 134 / 135 while it throws [C].
    int frame() const {
        const int phase = timer_ % 200;
        return (popped() && phase >= 40 && phase < 60) ? 134 + static_cast<int>((timer_ / 4) & 1) : 131;
    }

    // Returns true on the tick a Wrench is thrown.
    bool tick(float marioX) {
        if (gone_) return false;
        ++timer_;
        for (EnemyShot& w : wrenches_) w.tick();
        wrenches_.erase(std::remove_if(wrenches_.begin(), wrenches_.end(), [](const EnemyShot& w) { return !w.alive; }),
                        wrenches_.end());
        if (!popped() || timer_ % 200 != 40) return false;
        EnemyShot w;
        w.x = x_;
        w.y = y_ - 8.0f;
        w.vx = (marioX < x_) ? -1.0f : 1.0f;
        w.vy = -2.0f;
        w.gravity = true;
        wrenches_.push_back(w);
        return true;
    }

    // Stomp kills it once it is up. Side touch hurts [guess]. Hidden: no contact.
    bool checkMario(float mx, float my, float mw, float mh, bool isFalling, bool& stompBounce, bool& hurtMario) {
        if (gone_ || !popped()) {
            stompBounce = hurtMario = false;
            return false;
        }
        if (!walkerTouch(x_, y_, 8.0f, 16.0f, mx, my, mw, mh, isFalling, stompBounce, hurtMario)) return false;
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
    float x_ = 0, y_ = 0;
    int timer_ = 0;
    bool gone_ = false;
    std::vector<EnemyShot> wrenches_;
};

// 3041 Magikoopa: casts every 72 ticks [C]. At tick 60 of the cycle it fires a blast aimed at Mario (speed 0.75 [guess]),
// then vanishes (61-70) and relocates to Mario's side at 66 (+-64 px [guess]). Stomp kills it; side touch and blast hurt.
// Original: Magikoopa (v7.8 class name; Enemy case 3041 / 0xbe1). Frames 150 / 151 / 152 [C]: the band is approximate.
class Magikoopa {
public:
    static constexpr uint64_t kCycle = 72;
    static constexpr float kBlastSpeed = 0.75f;  // [guess]

    Magikoopa(float x, float y) : x_(x), y_(y) {}

    float x() const { return x_; }
    float y() const { return y_; }
    bool visible() const { return !vanished_; }
    bool gone() const { return gone_; }
    const std::vector<EnemyShot>& blasts() const { return blasts_; }
    int frame() const {
        const uint64_t p = tick_ % kCycle;
        return p < 24 ? 150 : p < 36 ? 151 : 152;
    }

    void tick(float marioX, float marioY) {
        for (EnemyShot& b : blasts_) b.tick();
        blasts_.erase(std::remove_if(blasts_.begin(), blasts_.end(), [](const EnemyShot& b) { return !b.alive; }), blasts_.end());
        if (gone_) return;
        ++tick_;
        const uint64_t phase = tick_ % kCycle;
        if (phase == 60) {
            const float dx = marioX - x_, dy = marioY - y_;
            const float d = std::max(1.0f, std::hypot(dx, dy));
            EnemyShot b;
            b.x = x_;
            b.y = y_ - 8.0f;
            b.vx = dx / d * kBlastSpeed;
            b.vy = dy / d * kBlastSpeed;
            blasts_.push_back(b);
        }
        vanished_ = phase >= 61 && phase < 71;
        if (phase == 66) x_ = marioX + (((tick_ / kCycle) & 1) ? 64.0f : -64.0f);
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
    float x_ = 0, y_ = 0;
    uint64_t tick_ = 0;
    bool vanished_ = false, gone_ = false;
    std::vector<EnemyShot> blasts_;
};


// 3034 Fish Bone: skeletal underwater torpedo fish that charges at Mario.
// Original: FishBone (v7.8 class name; Enemy case 3034 / 0xbda).
class FishBone {
public:
    FishBone(float x, float y) : x_(x), y_(y) {}

    float x() const { return x_; }
    float y() const { return y_; }
    bool charging() const { return charging_; }
    bool gone() const { return gone_; }

    void tick(float marioX, float marioY) {
        if (gone_) return;
        if (!charging_ && std::hypot(marioX - x_, marioY - y_) < 96.0f) {
            charging_ = true;
            vx_ = (marioX < x_) ? -2.2f : 2.2f;
        }
        x_ += charging_ ? vx_ : -0.4f;
    }

    // Stomp from above kills it [inferred]: the class stomp handler only changes state when flag +0x61 is set, otherwise it
    // falls to the base stomp, and the ctor leaves that flag at 0. Box: 16 x 16 around (x, y + 8) feet [guess].
    // Side or any other touch hurts.
    bool checkMario(float mx, float my, float mw, float mh, bool isFalling, bool& stompBounce, bool& hurtMario) {
        stompBounce = hurtMario = false;
        if (gone_) return false;
        if (!walkerTouch(x_, y_ + 8.0f, 8.0f, 16.0f, mx, my, mw, mh, isFalling, stompBounce, hurtMario)) return false;
        if (stompBounce) gone_ = true;
        return true;
    }

private:
    float x_ = 0;
    float y_ = 0;
    float vx_ = -0.4f;
    bool charging_ = false;
    bool gone_ = false;
};

// 3083 Rex (demo 2.1 only; behaviour unknown [unknown]): walks, turns at walls and ledges. The first stomp squashes it
// (IsSquished: half width 6, height 8 [guess]) and it runs faster; the second stomp defeats it. Side touch hurts [guess].
// Speeds 0.5 (walking) and 1.2 (squashed) are the earlier placeholder numbers, kept [guess].
// Original: Rex (v7.8 class name; case 3083 / 0xc0b). Demo factory 00461130; property loader FUN_004abab0 (IsSquished -> +0x150).
class RexEnemy {
public:
    RexEnemy(float x, float y, bool faceLeft = true, bool isSquished = false)
        : x_(x), y_(y), faceLeft_(faceLeft), hp_(isSquished ? 1 : 2) {}

    float x() const { return x_; }
    float y() const { return y_; }
    int hp() const { return hp_; }
    bool squashedOnce() const { return hp_ == 1; }
    bool defeated() const { return hp_ <= 0; }
    float speed() const { return hp_ == 2 ? 0.5f : 1.2f; }

    void stomp() {
        if (hp_ > 0) --hp_;
    }

    // solid(tx, ty): collision test.
    template <typename SolidFn>
    void tick(const SolidFn& solid, float floorY) {
        if (defeated()) return;
        const float dir = faceLeft_ ? -1.0f : 1.0f;
        const int frontX = static_cast<int>(std::floor((x_ + dir * 8.0f) / 16.0f));
        // Turn at a wall (body height), or at a ledge while standing (no ground in front of the feet).
        if (solid(frontX, static_cast<int>(std::floor((y_ - 8.0f) / 16.0f))) ||
            (grounded_ && !solid(frontX, static_cast<int>(std::floor((y_ + 1.0f) / 16.0f))))) {
            faceLeft_ = !faceLeft_;
        }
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
};

// 3031 Chargin' Chuck & 3076 RugbyBall: armored football linebacker taking 3 stomps.
// Original: ChargingChuck (Enemy case 3031 / 0xbd7), RugbyBall (case 3076 / 0xc04).
class ChargingChuck {
public:
    ChargingChuck(float x, float y) : x_(x), y_(y) {}

    float x() const { return x_; }
    float y() const { return y_; }
    int hp() const { return hp_; }
    bool defeated() const { return hp_ <= 0; }

    void stomp() {
        if (hp_ > 0) --hp_;
    }

    // Each stomp takes one hit (bounce + Kicked); the third kills him [I, factory field 0x57 = 3]. A side touch hurts.
    // Box 24 x 26 px [guess].
    bool checkMario(float mx, float my, float mw, float mh, bool isFalling, bool& stompBounce, bool& hurtMario) {
        stompBounce = hurtMario = false;
        if (defeated()) return false;
        if (!walkerTouch(x_, y_, 12.0f, 26.0f, mx, my, mw, mh, isFalling, stompBounce, hurtMario)) return false;
        if (stompBounce) stomp();
        return true;
    }

    // Charges toward Mario [guess speed 1.3 px a tick]. Returns true on the tick he throws a Rugby Ball (every 90 ticks [guess]).
    bool tick(float marioX) {
        if (defeated()) return false;
        const float dir = (marioX < x_) ? -1.0f : 1.0f;
        x_ += dir * 1.3f;
        return (++throwTimer_ % 90 == 0);
    }

private:
    float x_ = 0;
    float y_ = 0;
    int hp_ = 3;
    int throwTimer_ = 0;
};

// 3076 Rugby Ball: a placed ball or one Chargin' Chuck throws. It rolls on its own and hurts on any touch; never stomped [guess].
// Original: RugbyBall (Enemy case 3076 / 0xc04, size 0x15c). Its motion code is not decompiled yet, so speed and lifetime are [guess].
class RugbyBallEnemy {
public:
    static constexpr int kLifetime = 240;  // [guess] ticks before it rolls away
    RugbyBallEnemy(float x, float y, float vx = -2.0f) : x_(x), y_(y), vx_(vx) {}
    float x() const { return x_; }
    float y() const { return y_; }
    bool gone() const { return age_ >= kLifetime; }
    void tick() { x_ += vx_; ++age_; }

    bool checkMario(float mx, float my, float mw, float mh, bool isFalling, bool& stompBounce, bool& hurtMario) {
        stompBounce = hurtMario = false;
        if (gone()) return false;
        if (!walkerTouch(x_, y_, 6.0f, 8.0f, mx, my, mw, mh, isFalling, stompBounce, hurtMario)) return false;
        stompBounce = false;
        hurtMario = true;
        return true;
    }
private:
    float x_ = 0, y_ = 0, vx_ = -2.0f;
    int age_ = 0;
};

// 3075 Boulder: rolling stone sphere hazard.
// Original: Boulder (v7.8 class name; Enemy case 3075 / 0xc03, size 0x160; factory field [0x56] = 1 [I]).
// It rolls left and hurts on any touch. A stomp does nothing [guess]. Lifetime is [guess].
class BoulderEnemy {
public:
    static constexpr int kLifetime = 480;  // [guess] ticks before it rolls away
    BoulderEnemy(float x, float y, float vx = -1.5f) : x_(x), y_(y), vx_(vx) {}
    float x() const { return x_; }
    float y() const { return y_; }
    bool gone() const { return age_ >= kLifetime; }
    void tick() { x_ += vx_; ++age_; }

    bool checkMario(float mx, float my, float mw, float mh, bool isFalling, bool& stompBounce, bool& hurtMario) {
        stompBounce = hurtMario = false;
        if (gone()) return false;
        if (!walkerTouch(x_, y_, 8.0f, 16.0f, mx, my, mw, mh, isFalling, stompBounce, hurtMario)) return false;
        stompBounce = false;
        hurtMario = true;
        return true;
    }
private:
    float x_ = 0, y_ = 0, vx_ = -1.5f;
    int age_ = 0;
};

// 3080 Pokey: multi-segment desert cactus enemy.
// Original: Pokey (v7.8 class name; Enemy case 3080 / 0xc08).
class PokeyEnemy {
public:
    PokeyEnemy(float x, float y, int segments = 4)
        : x_(x), y_(y), segments_(std::clamp(segments, 1, 8)) {}

    float x() const { return x_; }
    float y() const { return y_; }
    int segments() const { return segments_; }
    bool defeated() const { return segments_ <= 0; }

    void hitSegment() { if (segments_ > 0) --segments_; }
    void tick() { x_ += std::sin(++tick_ * 0.05f) * 0.3f; }

    // The column is 16 px a segment, its feet at (x, y). A side touch hurts. A falling stomp on the top segment bounces Mario
    // and removes that segment [guess]; the last one gone ends Pokey.
    bool checkMario(float mx, float my, float mw, float mh, bool isFalling, bool& stompBounce, bool& hurtMario) {
        stompBounce = hurtMario = false;
        if (defeated()) return false;
        if (!walkerTouch(x_, y_, 8.0f, segments_ * 16.0f, mx, my, mw, mh, isFalling, stompBounce, hurtMario)) return false;
        if (stompBounce) hitSegment();
        else hurtMario = true;
        return true;
    }

private:
    float x_ = 0, y_ = 0;
    int segments_ = 4;
    uint64_t tick_ = 0;
};

// 3060 Goombrat, 3074 Goombud, 3051 Aggressive Piranha, 3084 Jumping Piranha,
// 3068 Custom Enemy (walker; the template keys are read by CustomEnemy.h). (The Heavy Bros 3077-3079 are HeavyBrothers.h.)
// Goombrat and Goombud walk like the Goomba: they turn at walls and ledges [guess], a stomp kills them (bounce + Kicked) and a
// side touch hurts. Speed 0.5 is the Goomba walk speed [C, Enemy.cpp kWalkSpeed]; the rest is [guess].
// E1 pass (Haiku), demo 2.1 only: Goombrat ctor in the enemy factory case 0xbf4 (FUN_00461130) at 0x00462c2f, vftable
// 0x00bb7208 [confirmed]. Ghidra names are vtable slot + 1, so the walk/turn body is vfunction47 = slot 46 = FUN_00564cb0
// [confirmed]: while grounded and the virtual call at vtable offset 0x4b0 (arg 1) returns >= 2.0 (DAT_00c326e0, [confirmed])
// it turns and sets state 0x4a. The probe's meaning and the walk speed (set in the state 0x4a code, not read) are [guess].
// Custom Enemy walks at its own speed, turns at walls only [guess], and is stomped only when its stompable flag is set.
// Aggressive Piranha (3051) uses the Piranha Plant rhythm: 180-tick cycle, out for 91 ticks [C, Enemy.cpp]. Unlike the Piranha
// Plant it does not hold back when Mario stands near the pipe [guess]. Jumping Piranha (3084) waits in the pipe, then leaps
// with gravity [guess]. Both piranhas are never stomped, and any touch while they are out (rise > 4) hurts [I].
struct VariantEnemy {
    static constexpr float kWalkSpeed = 0.5f;     // [guess] Goombrat / Goombud
    static constexpr float kTurnProbe = 2.0f;     // [confirmed] DAT_00c326e0, the Goombrat turn threshold in FUN_00564cb0 (demo)
    static constexpr float kPipeHeight = 24.0f;   // [I] 16 x 24 piranha frames
    static constexpr float kRiseSpeed = 0.5f;     // [guess] Aggressive Piranha rise / sink per tick
    static constexpr int kPiranhaCycle = 180;     // [C] Enemy.cpp kPiranhaCycle
    static constexpr int kPiranhaTurn = 91;       // [C] Enemy.cpp kPiranhaTurn
    static constexpr int kLeapWait = 120;         // [guess] ticks in the pipe before a leap
    static constexpr float kLeapSpeed = 2.7f;     // [guess] up speed; peak ~24 px, the pipe height
    static constexpr float kLeapGravity = 0.15f;  // [guess] same gravity as the walkers [C, walkerFall]

    int type = 3060;
    float x = 0, y = 0;  // walkers: feet; piranhas: the pipe mouth
    bool turnAtLedge = true;

    VariantEnemy(int t, float px, float py)
        : type(t), x(px), y(py), turnAtLedge(t == 3060 || t == 3074) {}

    bool walks() const { return type == 3060 || type == 3074 || type == 3068; }
    // Custom Enemy (3068): its resolved template data (picture, box, speed, stompable). Default for the other types.
    void setCustom(const CustomEnemySpec& spec) { custom_ = spec; }
    const CustomEnemySpec& custom() const { return custom_; }
    float walkSpeed() const { return type == 3068 ? custom_.walkSpeed : kWalkSpeed; }
    float halfWidth() const { return type == 3068 ? custom_.halfWidth : 8.0f; }
    float boxHeight() const { return type == 3068 ? custom_.height : 16.0f; }
    bool isPiranha() const { return type == 3051 || type == 3084; }
    bool gone() const { return gone_; }
    float rise() const { return rise_; }
    // Where the sprite is drawn: a piranha is drawn rise_ above its pipe mouth.
    float drawY() const { return isPiranha() ? y - rise_ : y; }

    // solid(tx, ty): collision test. floorY: the lowest the walkers may fall.
    template <typename SolidFn>
    void tick(const SolidFn& solid, float floorY) {
        if (gone_) return;
        if (walks()) {
            const float dir = faceLeft_ ? -1.0f : 1.0f;
            const int frontX = static_cast<int>(std::floor((x + dir * 8.0f) / 16.0f));
            if (solid(frontX, static_cast<int>(std::floor((y - 8.0f) / 16.0f))) ||
                (turnAtLedge && grounded_ && !solid(frontX, static_cast<int>(std::floor((y + 1.0f) / 16.0f))))) {
                faceLeft_ = !faceLeft_;
            }
            x += (faceLeft_ ? -1.0f : 1.0f) * walkSpeed();
            grounded_ = walkerFall(x, y, vy_, solid, floorY);
        } else if (type == 3051) {
            const int t = cycle_;  // read then advance, as Enemy.cpp does
            cycle_ = (cycle_ + 1) % kPiranhaCycle;
            rise_ = t < kPiranhaTurn ? std::min(rise_ + kRiseSpeed, kPipeHeight) : std::max(rise_ - kRiseSpeed, 0.0f);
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
        if (gone_) return false;
        if (walks()) {
            if (!walkerTouch(x, y, halfWidth(), boxHeight(), mx, my, mw, mh, isFalling, stompBounce, hurtMario)) return false;
            if (stompBounce && type == 3068 && !custom_.stompable) {  // no stomp: the touch hurts instead [guess]
                stompBounce = false;
                hurtMario = true;
            }
            if (stompBounce) gone_ = true;
            return true;
        }
        if (isPiranha()) {
            if (rise_ <= 4.0f) return false;  // hidden in the pipe [guess]
            if (!walkerTouch(x, y, 8.0f, rise_, mx, my, mw, mh, isFalling, stompBounce, hurtMario)) return false;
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
    float rise_ = 0;        // piranhas: how far out of the pipe
    int cycle_ = 0;         // Aggressive Piranha tick within its cycle
    bool leaping_ = false;  // Jumping Piranha
    int leapWait_ = 0;
    float upSpeed_ = 0;
    CustomEnemySpec custom_;
};

}  // namespace mvr
