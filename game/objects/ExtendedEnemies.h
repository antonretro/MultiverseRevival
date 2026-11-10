#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace mvr {

// 3033 Boo: shy ghost that freezes when watched and stalks Mario when his back is turned.
// Original: Boo (v7.8 class name; Enemy case 3033 / 0xbd9).
// ctor @ 0x00468100, stalk @ 0x00468450.
class BooEnemy {
public:
    BooEnemy(float x, float y) : x_(x), y_(y) {}

    float x() const { return x_; }
    float y() const { return y_; }
    bool isHiding() const { return hiding_; }

    // marioFacingRight: true if Mario faces +X, false if Mario faces -X
    void tick(float marioX, float marioY, bool marioFacingRight) {
        const bool booIsRightOfMario = (x_ > marioX);
        // If Mario is facing toward Boo, Boo covers its face and stops
        hiding_ = (marioFacingRight && booIsRightOfMario) || (!marioFacingRight && !booIsRightOfMario);
        if (!hiding_) {
            const float dx = marioX - x_;
            const float dy = marioY - y_;
            const float dist = std::hypot(dx, dy);
            if (dist > 1.0f) {
                x_ += (dx / dist) * 0.65f;
                y_ += (dy / dist) * 0.65f;
            }
        }
    }

private:
    float x_ = 0;
    float y_ = 0;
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

// 3035 Monty Mole: burrows underground, shakes dirt, leaps out and chases Mario.
// Original: MontyMole (v7.8 class name; Enemy case 3035 / 0xbdb).
class MontyMole {
public:
    enum class State { Hidden, Rumbling, Leaping, Chasing };

    MontyMole(float x, float y) : x_(x), y_(y) {}

    float x() const { return x_; }
    float y() const { return y_; }
    State state() const { return state_; }
    bool activeChase() const { return state_ == State::Chasing; }

    void tick(float marioX) {
        switch (state_) {
            case State::Hidden:
                if (std::fabs(marioX - x_) < 112.0f) {
                    state_ = State::Rumbling;
                    timer_ = 30;
                }
                break;
            case State::Rumbling:
                if (--timer_ <= 0) {
                    state_ = State::Leaping;
                    vy_ = -4.0f;
                }
                break;
            case State::Leaping:
                vy_ += 0.25f;
                y_ += vy_;
                if (vy_ >= 0.0f) {
                    state_ = State::Chasing;
                }
                break;
            case State::Chasing: {
                const float dir = (marioX < x_) ? -1.0f : 1.0f;
                vx_ = std::clamp(vx_ + dir * 0.08f, -1.6f, 1.6f);
                x_ += vx_;
                break;
            }
        }
    }

private:
    float x_ = 0;
    float y_ = 0;
    float vx_ = 0;
    float vy_ = 0;
    int timer_ = 0;
    State state_ = State::Hidden;
};

// 3036 Rocky Wrench: airship mole peeking from manhole to throw wrenches.
// Original: RockyWrench (v7.8 class name; Enemy case 3036 / 0xbdc).
class RockyWrench {
public:
    RockyWrench(float x, float y) : x_(x), y_(y) {}

    float x() const { return x_; }
    float y() const { return y_; }
    bool peeking() const { return (timer_ % 120) >= 40; }

    bool tick() {
        ++timer_;
        return (timer_ % 120) == 80; // throws wrench at tick 80 of cycle
    }

private:
    float x_ = 0;
    float y_ = 0;
    int timer_ = 0;
};

// 3041 Magikoopa (Kamek): teleports and casts magic blasts that transform blocks.
// Original: Magikoopa (v7.8 class name; Enemy case 3041 / 0xbe1).
class Magikoopa {
public:
    Magikoopa(float x, float y) : x_(x), y_(y) {}

    float x() const { return x_; }
    float y() const { return y_; }
    bool visible() const { return (timer_ % 120) >= 30; }

    bool tick(float targetX) {
        ++timer_;
        if (timer_ % 120 == 30) {
            // Teleport relative to target
            x_ = targetX + ((timer_ & 1) ? 64.0f : -64.0f);
        }
        return (timer_ % 120) == 75; // fires magic spell at tick 75
    }

private:
    float x_ = 0;
    float y_ = 0;
    int timer_ = 0;
};

// 3034 Fish Bone: skeletal underwater torpedo fish that charges at Mario.
// Original: FishBone (v7.8 class name; Enemy case 3034 / 0xbda).
class FishBone {
public:
    FishBone(float x, float y) : x_(x), y_(y) {}

    float x() const { return x_; }
    float y() const { return y_; }
    bool charging() const { return charging_; }

    void tick(float marioX, float marioY) {
        if (!charging_ && std::hypot(marioX - x_, marioY - y_) < 96.0f) {
            charging_ = true;
            vx_ = (marioX < x_) ? -2.2f : 2.2f;
        }
        x_ += charging_ ? vx_ : -0.4f;
    }

private:
    float x_ = 0;
    float y_ = 0;
    float vx_ = -0.4f;
    bool charging_ = false;
};

// 3083 Rex: 2-stomp SMW dinosaur that flattens and doubles speed after the first stomp.
// Original: Rex (v7.8 class name; Enemy case 3083 / 0xc0b).
class RexEnemy {
public:
    RexEnemy(float x, float y, bool faceLeft = true)
        : x_(x), y_(y), faceLeft_(faceLeft) {}

    float x() const { return x_; }
    float y() const { return y_; }
    int hp() const { return hp_; }
    bool squashedOnce() const { return hp_ == 1; }
    bool defeated() const { return hp_ <= 0; }
    float speed() const { return hp_ == 2 ? 0.5f : 1.2f; }

    void stomp() {
        if (hp_ > 0) --hp_;
    }

    void tick() {
        if (defeated()) return;
        x_ += faceLeft_ ? -speed() : speed();
    }

private:
    float x_ = 0;
    float y_ = 0;
    int hp_ = 2;
    bool faceLeft_ = true;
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

    bool tick(float marioX) {
        if (defeated()) return false;
        const float dir = (marioX < x_) ? -1.0f : 1.0f;
        x_ += dir * 1.3f;
        return (++throwTimer_ % 90 == 0); // throws RugbyBall (3076)
    }

private:
    float x_ = 0;
    float y_ = 0;
    int hp_ = 3;
    int throwTimer_ = 0;
};

// 3075 Boulder: rolling stone sphere hazard.
// Original: Boulder (v7.8 class name; Enemy case 3075 / 0xc03).
class BoulderEnemy {
public:
    BoulderEnemy(float x, float y, float vx = -1.5f) : x_(x), y_(y), vx_(vx) {}
    float x() const { return x_; }
    float y() const { return y_; }
    void tick() { x_ += vx_; }
private:
    float x_ = 0, y_ = 0, vx_ = -1.5f;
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

private:
    float x_ = 0, y_ = 0;
    int segments_ = 4;
    uint64_t tick_ = 0;
};

// 3060 Goombrat, 3074 Goombud, 3051 Aggressive Piranha, 3084 Jumping Piranha,
// 3077 Heavy Boomerang Bro, 3078 Heavy Fire Bro, 3079 Heavy Ice Bro, 3068 Custom Enemy.
struct VariantEnemy {
    int type = 3060;
    float x = 0, y = 0;
    bool turnAtLedge = true;
    bool heavyQuake = false;

    VariantEnemy(int t, float px, float py)
        : type(t), x(px), y(py),
          turnAtLedge(t == 3060 || t == 3074),
          heavyQuake(t == 3077 || t == 3078 || t == 3079) {}
};

}  // namespace mvr
