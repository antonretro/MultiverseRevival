#pragma once
#include <algorithm>
#include <cmath>

namespace mvr {

// 3061 Angry Sun. The original has only the name ("Angry Sun", Demo 2.1 / v7.8 editor strings; no class, no factory case in
// any export [C: absent]). Its property names and sprites come from our parity notes (docs/parity_beta5.md F42 [doc]): Enemy.sprite
// frames 196-197; CirclingCount, CirclingRadius, DelayAfterDive, DelayBeforeDive, DiveDepth, DiveDuration, DelayUntilFirstDive,
// StartFromLeft, StartMovement, CanRespawn. The behaviour is the classic SMB3 Angry Sun (coordinator decision) [I], every number ours:
//   - it appears once the camera reaches where it was placed, then stays fixed on the screen in a top corner (right, or left
//     with StartFromLeft), circling a little (CirclingRadius) and wobbling;
//   - after DelayUntilFirstDive (first time) / DelayAfterDive (then), and DelayBeforeDive of warning shake, it swoops in a U across the screen to the
//     other top corner: x straight across, y down DiveDepth and back up, over DiveDuration ticks; then it waits there;
//   - touching it hurts Mario; it cannot be stomped; a Starman or a sliding shell knocks it out (it falls off the screen);
//     fireballs do not hurt it (SMB3).
// Units of the keys: ticks and pixels [guess]. All the defaults are in AngrySunTuning so they can be tuned in one place.
struct AngrySunTuning {
    static constexpr int kFirstDelay = 120;       // ticks in the corner before the first dive (DelayUntilFirstDive)
    static constexpr int kDelayAfterDive = 90;    // ticks resting in the new corner after a dive (DelayAfterDive)
    static constexpr int kDelayBeforeDive = 60;   // then ticks of faster wobbling as a warning (DelayBeforeDive)
    static constexpr int kDiveDuration = 100;     // ticks for the whole U (DiveDuration)
    static constexpr float kDiveDepth = 130.0f;   // px below the corner height at the bottom of the U (DiveDepth)
    static constexpr float kCornerX = 40.0f;      // px from the screen side to the sun's centre in its corner
    static constexpr float kCornerY = 44.0f;      // px from the screen top to the sun's feet in its corner
    static constexpr float kCircleRadius = 4.0f;  // px, the small circle while it waits (CirclingRadius)
    static constexpr int kCirclePeriod = 64;      // ticks per circle
    static constexpr float kShakeFast = 2.0f;     // px of side shake while it warns before a dive
    static constexpr int kFrameTicks = 8;         // ticks per frame of the 196 / 197 flicker
    static constexpr int kScore = 1000;           // points when knocked out [guess]
    static constexpr float kKnockVy = -3.0f, kKnockVx = 1.0f, kFall = 0.25f;  // knocked out: up, then falls off the screen
};

class AngrySun {
public:
    enum class State { Asleep, Wait, Warn, Dive, KnockedAway, Gone };

    struct Config {
        int firstDelay = AngrySunTuning::kFirstDelay, delayAfter = AngrySunTuning::kDelayAfterDive,
            delayBefore = AngrySunTuning::kDelayBeforeDive, diveDuration = AngrySunTuning::kDiveDuration;
        float diveDepth = AngrySunTuning::kDiveDepth, circleRadius = AngrySunTuning::kCircleRadius;
        bool startLeft = false;
    };

    AngrySun(float placedX, float placedY) : AngrySun(placedX, placedY, Config{}) {}
    AngrySun(float placedX, float placedY, Config c) : placedX_(placedX), placedY_(placedY), cfg_(c), left_(c.startLeft) {
        cfg_.diveDuration = std::max(10, cfg_.diveDuration);
        timer_ = std::max(0, cfg_.firstDelay);
    }

    // One tick. cam = the view's top-left (world px), view = its size. Returns nothing; read x() / y().
    void tick(float camX, float camY, float viewW, float viewH) {
        (void)viewH;
        ++age_;
        if (state_ == State::Gone) return;
        if (state_ == State::KnockedAway) {
            vy_ += AngrySunTuning::kFall;
            x_ += vx_;
            y_ += vy_;
            if (y_ > camY + viewH + 64) state_ = State::Gone;
            return;
        }
        if (state_ == State::Asleep) {  // wakes once the view reaches where it was placed
            if (placedX_ < camX - 16 || placedX_ > camX + viewW + 16) return;
            state_ = State::Wait;
        }
        const float cornerL = camX + AngrySunTuning::kCornerX, cornerR = camX + viewW - AngrySunTuning::kCornerX;
        const float cornerY = camY + AngrySunTuning::kCornerY;
        const float from = left_ ? cornerL : cornerR, to = left_ ? cornerR : cornerL;
        switch (state_) {
            case State::Wait:
            case State::Warn: {
                const float a = static_cast<float>(age_) * 6.2831853f / AngrySunTuning::kCirclePeriod;
                x_ = from + std::cos(a) * cfg_.circleRadius;
                y_ = cornerY + std::sin(a) * cfg_.circleRadius;
                if (state_ == State::Warn) x_ += (age_ / 2 % 2 ? 1.0f : -1.0f) * AngrySunTuning::kShakeFast;
                if (--timer_ <= 0) {  // resting -> warning shake -> dive
                    if (state_ == State::Wait && cfg_.delayBefore > 0) { state_ = State::Warn; timer_ = cfg_.delayBefore; }
                    else { state_ = State::Dive; diveT_ = 0; }
                }
                break;
            }
            case State::Dive: {
                const float t = static_cast<float>(++diveT_) / static_cast<float>(cfg_.diveDuration);
                x_ = from + (to - from) * std::min(1.0f, t);
                y_ = cornerY + std::sin(std::min(1.0f, t) * 3.14159265f) * cfg_.diveDepth;  // the U: down, then back up
                if (t >= 1.0f) {
                    left_ = !left_;  // it now rests in the other corner
                    state_ = State::Wait;
                    timer_ = std::max(1, cfg_.delayAfter);
                }
                break;
            }
            default: break;
        }
    }

    void knockAway(float fromX) {
        if (state_ == State::KnockedAway || state_ == State::Gone) return;
        state_ = State::KnockedAway;
        vy_ = AngrySunTuning::kKnockVy;
        vx_ = x_ >= fromX ? AngrySunTuning::kKnockVx : -AngrySunTuning::kKnockVx;
    }

    float x() const { return x_; }  // centre
    float y() const { return y_; }  // feet
    float halfWidth() const { return 10.0f; }
    float height() const { return 22.0f; }
    State state() const { return state_; }
    float placedX() const { return placedX_; }
    float placedY() const { return placedY_; }
    bool awake() const { return state_ != State::Asleep && state_ != State::Gone; }
    bool harmful() const { return state_ == State::Wait || state_ == State::Warn || state_ == State::Dive; }
    bool knockedAway() const { return state_ == State::KnockedAway; }
    bool gone() const { return state_ == State::Gone; }
    bool restingLeft() const { return left_; }
    int frame() const { return 196 + static_cast<int>((age_ / AngrySunTuning::kFrameTicks) & 1); }

private:
    float placedX_, placedY_;
    Config cfg_;
    bool left_;
    State state_ = State::Asleep;
    int timer_ = 0, diveT_ = 0, age_ = 0;
    float x_ = 0, y_ = 0, vx_ = 0, vy_ = 0;
};

}  // namespace mvr
