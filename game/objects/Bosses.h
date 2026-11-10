#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace mvr {

// 3032 Bowser Jr.: 3-hit fortress boss that breathes fire and charges in a spinning shell.
// Original: BowserJunior (v7.8 class name; Enemy case 3032 / 0xbd8).
// ctor @ 0x00462100, stomp @ 0x00462890, shell spin @ 0x00462c40.
class BowserJr {
public:
    enum class State { Patrol, ShellSpin, Defeated };

    BowserJr(float x, float y) : x_(x), y_(y) {}

    float x() const { return x_; }
    float y() const { return y_; }
    int hp() const { return hp_; }
    State state() const { return state_; }
    bool defeated() const { return state_ == State::Defeated; }

    bool stomp() {
        if (state_ != State::Patrol) return false;
        if (--hp_ <= 0) {
            state_ = State::Defeated;
            return true;
        }
        state_ = State::ShellSpin;
        spinTimer_ = 90;
        return true;
    }

    void tick(float marioX) {
        if (state_ == State::Defeated) return;
        const float dir = (marioX < x_) ? -1.0f : 1.0f;
        if (state_ == State::ShellSpin) {
            x_ += dir * 2.5f;
            if (--spinTimer_ <= 0) state_ = State::Patrol;
        } else {
            x_ += dir * 0.75f;
        }
    }

private:
    float x_ = 0;
    float y_ = 0;
    int hp_ = 3;
    int spinTimer_ = 0;
    State state_ = State::Patrol;
};

// 3042 Boom Boom: SMB3 fortress boss requiring 3 stomps, hiding in spiked shell between hits.
// Original: BoomBoom (v7.8 class name; Enemy case 3042 / 0xbe2).
// ctor @ 0x00464200, stomp @ 0x00464810, spiked shell @ 0x00464b20.
class BoomBoom {
public:
    enum class State { Charge, SpikedShell, Defeated };

    BoomBoom(float x, float y, bool winged = false)
        : x_(x), y_(y), winged_(winged) {}

    float x() const { return x_; }
    float y() const { return y_; }
    int hp() const { return hp_; }
    bool winged() const { return winged_; }
    State state() const { return state_; }
    bool defeated() const { return state_ == State::Defeated; }
    bool stompSafe() const { return state_ == State::Charge; }

    bool stomp() {
        if (state_ != State::Charge) return false;
        if (--hp_ <= 0) {
            state_ = State::Defeated;
            return true;
        }
        state_ = State::SpikedShell;
        shellTimer_ = 60;
        return true;
    }

    void tick(float marioX) {
        if (state_ == State::Defeated) return;
        if (state_ == State::SpikedShell) {
            if (--shellTimer_ <= 0) state_ = State::Charge;
            return;
        }
        const float dir = (marioX < x_) ? -1.0f : 1.0f;
        x_ += dir * 1.4f;
    }

private:
    float x_ = 0;
    float y_ = 0;
    int hp_ = 3;
    int shellTimer_ = 0;
    bool winged_ = false;
    State state_ = State::Charge;
};

// 3082 Dry Bowser: skeletal undead Bowser immune to fireballs, throwing bones and blue flames.
// Original: DryBowser (v7.8 class name; Enemy case 3082 / 0xc0a).
// ctor @ 0x00466100, bone throw @ 0x00466740.
class DryBowser {
public:
    DryBowser(float x, float y) : x_(x), y_(y) {}

    float x() const { return x_; }
    float y() const { return y_; }
    int hp() const { return hp_; }
    bool fireImmune() const { return true; }
    bool defeated() const { return hp_ <= 0; }

    void hitByShellOrHammer() {
        if (hp_ > 0) --hp_;
    }

    bool tick() {
        if (defeated()) return false;
        if (++attackTimer_ >= 120) {
            attackTimer_ = 0;
            return true;  // throws bone / blue fire
        }
        return false;
    }

private:
    float x_ = 0;
    float y_ = 0;
    int hp_ = 5;
    int attackTimer_ = 0;
};

}  // namespace mvr
