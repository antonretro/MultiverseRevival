#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace mvr {

// Shared boss helpers.
// Mario-vs-boss box test, the Wiggler rule: (bx, by) is the feet of a box halfW wide and h tall; (mx, my) is Mario's feet,
// mw wide and mh tall. A falling Mario whose feet are within 6 px of the box top stomps it [guess: the 6 px is the Wiggler's].
inline bool bossTouch(float bx, float by, float halfW, float h, float mx, float my, float mw, float mh, bool isFalling, bool& stomp) {
    stomp = false;
    if (!(mx + mw * 0.5f > bx - halfW && mx - mw * 0.5f < bx + halfW && my > by - h && my - mh < by)) return false;
    stomp = isFalling && my <= by - h + 6.0f;
    return true;
}

// Death fall, Bowser's rule: vy starts at -3.0 (DAT_007917dc, confirmed), gravity up to a 4.0 cap, gone 64 px under the
// level bottom. Returns true once the body has left the level.
inline bool bossFall(float& y, float& vy, float stageGravity, float levelBottom) {
    vy = std::min(vy + stageGravity, 4.0f);
    y += vy;
    return y > levelBottom + 64.0f;
}

// 3032 Bowser Jr.: walks his fortress, charges in a spinning shell now and then; a stomp knocks him into the shell.
// Original: BowserJunior (2019 class; EnemyFactory case 0xbd8, ctor @ 0x0057bd50). Properties PowerUp, Winged, CanFire,
// CanThrowHammer (vf2 @ 0x0057be60). Hit / death vf161 @ 0x0057cba0: flash 16 ticks (+0x8 = 0x10); "HitBlock" while alive,
// "Kicked" and 5000 points to the attacker when he dies. Status: confirmed unless marked.
//   HP           5000 (ctor +0x0; "BowserJunior(%ls)'s HP = %d/5000")                                       (confirmed)
//   flash        16 ticks after a hit; during it a stomp bounces Mario but does not count                     (confirmed length)
//   stomp damage 2000 [guess]     fireball damage 1700 [guess, Bowser's value]
//   walk         0.75 px/tick toward Mario [guess]
//   charge       after 120 walk ticks he charges for 60 ticks at 2.5 px/tick [guess]; the 120 reload is the decomp timer
//                (0x78, or 0x50 outside classic)                                                                  (confirmed value, meaning inferred)
//   shell        a counted stomp puts him in the shell for 90 ticks [guess]
//   death        vy -3.0, then falls out of the level, flipped (Bowser's rule) [guess]; the level does not end
class BowserJr {
public:
    enum class State { Patrol, ShellSpin, Defeated };
    static constexpr int kHp = 5000, kStompDamage = 2000, kFireDamage = 1700, kFlash = 16, kCycle = 120, kChargeTicks = 60,
                         kShellTicks = 90;
    static constexpr float kHalfWidth = 12.0f, kHeight = 24.0f, kWalk = 0.75f, kCharge = 2.5f;

    BowserJr(float x, float y) : x_(x), y_(y) {}

    float x() const { return x_; }
    float y() const { return y_; }
    int hp() const { return hp_; }
    int flash() const { return flash_; }
    State state() const { return state_; }
    bool defeated() const { return state_ == State::Defeated; }
    bool gone() const { return gone_; }
    bool flipY() const { return defeated(); }

    // Mario lands on him. Returns true if the stomp counted (not during the flash). Mario bounces either way.
    bool stomp() {
        if (defeated() || flash_ > 0) return false;
        if (!hurt(kStompDamage)) {
            state_ = State::ShellSpin;
            spinTimer_ = kShellTicks;
        }
        return true;
    }

    // A fireball or other hit. Returns true if it was the killing blow.
    bool hurt(int damage = kFireDamage) {
        if (defeated() || flash_ > 0) return false;
        hp_ -= damage;
        flash_ = kFlash;
        if (hp_ > 0) return false;
        state_ = State::Defeated;
        vy_ = -3.0f;
        return true;
    }

    void tick(float marioX, float stageGravity, float levelBottom) {
        if (flash_ > 0) --flash_;
        if (defeated()) {
            gone_ = gone_ || bossFall(y_, vy_, stageGravity, levelBottom);
            return;
        }
        const float dir = (marioX < x_) ? -1.0f : 1.0f;
        if (state_ == State::ShellSpin) {
            x_ += dir * kCharge;
            if (--spinTimer_ <= 0) {
                state_ = State::Patrol;
                cycle_ = 0;
            }
            return;
        }
        x_ += dir * kWalk;
        if (++cycle_ >= kCycle) {  // charge [guess]
            state_ = State::ShellSpin;
            spinTimer_ = kChargeTicks;
            cycle_ = 0;
        }
    }

private:
    float x_ = 0;
    float y_ = 0;
    float vy_ = 0;
    int hp_ = kHp;
    int flash_ = 0;
    int spinTimer_ = 0;
    int cycle_ = 0;
    State state_ = State::Patrol;
    bool gone_ = false;
};

// 3042 Boom Boom: flailing fortress boss. Three stomps (six when Winged) finish him; between stomps he hides in a spiked
// shell, which hurts Mario on a stomp. Original: BoomBoom (2019 class; EnemyFactory case 0xbe2, ctor @ 0x00580930).
// Stomp vf45 event 0x38 @ 0x00580a70: hit counter +3, "Pressed", 100 points. Event 0x3a: counter +1 and flash 16 ("HitBlock")
// until the limit, then "Kicked" and 2000 points. The limit is 9, or 18 with the Winged flag (+0x60). Status: confirmed unless marked.
//   counter      +3 per stomp; limit 9 (18 Winged)                                                             (confirmed)
//   points       100 per stomp, 2000 for the kill                                                              (confirmed)
//   kill         the decomp kills on event 0x3a at the limit; here the stomp that reaches the limit kills        [guess]
//   shell        60 ticks hidden between stomps; comes out with a 16 tick flash                                  [guess]
//   spikes       stomping the spiked shell hurts Mario                                                           [guess]
//   winged       leaps 20 px every 90 ticks while walking                                                         [guess]
//   walk         1.4 px/tick toward Mario                                                                         [guess]
class BoomBoom {
public:
    enum class State { Charge, SpikedShell, Defeated };
    static constexpr int kStompStep = 3, kFlash = 16, kShellTicks = 60, kLeapTicks = 90;
    static constexpr float kHalfWidth = 12.0f, kHeight = 24.0f, kWalk = 1.4f, kLeapVy = -2.0f;

    BoomBoom(float x, float y, bool winged = false) : x_(x), y_(y), baseY_(y), winged_(winged) {}

    float x() const { return x_; }
    float y() const { return y_; }
    int counter() const { return counter_; }
    int limit() const { return winged_ ? 18 : 9; }
    int flash() const { return flash_; }
    bool winged() const { return winged_; }
    State state() const { return state_; }
    bool defeated() const { return state_ == State::Defeated; }
    bool spiked() const { return state_ == State::SpikedShell; }
    bool gone() const { return gone_; }
    bool flipY() const { return defeated(); }

    // Mario stomps him (not on the spiked shell, which hurts Mario instead). Returns true if the stomp counted.
    bool stomp() {
        if (state_ != State::Charge || flash_ > 0) return false;
        counter_ += kStompStep;
        flash_ = kFlash;
        if (counter_ >= limit()) {
            state_ = State::Defeated;
            vy_ = -3.0f;
            return true;
        }
        state_ = State::SpikedShell;
        shellTimer_ = kShellTicks;
        return true;
    }

    void tick(float marioX, float stageGravity, float levelBottom) {
        if (flash_ > 0) --flash_;
        if (defeated()) {
            gone_ = gone_ || bossFall(y_, vy_, stageGravity, levelBottom);
            return;
        }
        if (state_ == State::SpikedShell) {
            if (--shellTimer_ <= 0) {
                state_ = State::Charge;
                flash_ = kFlash;
            }
            return;
        }
        const float dir = (marioX < x_) ? -1.0f : 1.0f;
        x_ += dir * kWalk;
        if (winged_) {
            if (vy_ == 0 && y_ == baseY_ && ++leapTimer_ >= kLeapTicks) {
                leapTimer_ = 0;
                vy_ = kLeapVy;
            }
            if (vy_ != 0) {
                vy_ += 0.1f;
                y_ += vy_;
                if (y_ >= baseY_) {
                    y_ = baseY_;
                    vy_ = 0;
                }
            }
        }
    }

private:
    float x_ = 0;
    float y_ = 0;
    float baseY_ = 0;
    float vy_ = 0;
    int counter_ = 0;
    int flash_ = 0;
    int shellTimer_ = 0;
    int leapTimer_ = 0;
    bool winged_ = false;
    bool gone_ = false;
    State state_ = State::Charge;
};

// 3082 Dry Bowser: no own case in the 2019 enemy factory (0xc0a is absent) [C]; Revival runs him as the Bowser class (Bowser.h)
// with bones (hammers) and fire breath [guess]. A stomp counts as a Bowser hit here [guess; the decomp Bowser stomp only says
// "Pressed"]. Fireballs hurt him with Bowser's 1700. He collapses (falls flipped) at 0 HP and the fight is over.
// The Bowser class is used directly (see LevelViewerBatch3.cpp), so there is no DryBowser class.

}  // namespace mvr
