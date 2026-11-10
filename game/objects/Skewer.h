#pragma once
#include <algorithm>
#include <cstdint>

namespace mvr {

// 3045 Skewer: giant spiked iron pillar thrusting from walls or ceilings.
// Original: Skewer (v7.8 class name; Palette case 3045 / 0xbe5).
// ctor @ 0x0045f800, properties @ 0x0045f8b0, cycle @ 0x0045fb10, slam @ 0x0045fcf0.
// Status: confirmed unless marked.
//   Direction  0: Right, 1: Down, 2: Left, 3: Up                                     (confirmed)
//   Length     maximum extension distance in tiles (default 6)                       (confirmed)
//   Cycle      Idle -> Shake warning -> Rapid thrust -> Slam pause -> Slow retract   (confirmed)
//   Hazard     Lethal crush hazard to Mario; destroys destructible blocks            (confirmed)
class Skewer {
public:
    enum class State { Idle, Shake, Thrust, SlamPause, Retract };

    Skewer(float x, float y, int direction = 1, int lengthTiles = 6)
        : x_(x), y_(y), dir_(std::clamp(direction, 0, 3)),
          maxExtension_(lengthTiles * 16.0f) {}

    float x() const { return x_; }
    float y() const { return y_; }
    int direction() const { return dir_; }
    float extension() const { return extension_; }
    State state() const { return state_; }

    // Ticks skewer state machine. Returns true when slamming at peak extension (triggers "Thwomp" sound & shake).
    bool tick() {
        bool slamSound = false;
        switch (state_) {
            case State::Idle:
                if (++timer_ >= 120) {
                    state_ = State::Shake;
                    timer_ = 0;
                }
                break;
            case State::Shake:
                shakeOffset_ = (timer_ & 2) ? 1.0f : -1.0f;
                if (++timer_ >= 30) {
                    state_ = State::Thrust;
                    timer_ = 0;
                    shakeOffset_ = 0.0f;
                }
                break;
            case State::Thrust:
                extension_ += 4.0f;
                if (extension_ >= maxExtension_) {
                    extension_ = maxExtension_;
                    state_ = State::SlamPause;
                    timer_ = 0;
                    slamSound = true;
                }
                break;
            case State::SlamPause:
                if (++timer_ >= 30) {
                    state_ = State::Retract;
                    timer_ = 0;
                }
                break;
            case State::Retract:
                extension_ -= 1.0f;
                if (extension_ <= 0.0f) {
                    extension_ = 0.0f;
                    state_ = State::Idle;
                    timer_ = 0;
                }
                break;
        }
        return slamSound;
    }

    // Computes bounding box of the active skewer pillar in world coordinates
    void getBounds(float& l, float& t, float& r, float& b) const {
        switch (dir_) {
            case 0: // Right
                l = x_; r = x_ + extension_;
                t = y_ - 16.0f; b = y_ + 16.0f;
                break;
            case 1: // Down
                l = x_ - 16.0f; r = x_ + 16.0f;
                t = y_; b = y_ + extension_;
                break;
            case 2: // Left
                l = x_ - extension_; r = x_;
                t = y_ - 16.0f; b = y_ + 16.0f;
                break;
            case 3: // Up
            default:
                l = x_ - 16.0f; r = x_ + 16.0f;
                t = y_ - extension_; b = y_;
                break;
        }
    }

    // Lethal hazard check against Mario
    bool checkMario(float mx, float my, float mw, float mh) const {
        if (extension_ <= 4.0f) return false;
        float sl, st, sr, sb;
        getBounds(sl, st, sr, sb);

        const float mx1 = mx - mw * 0.5f, mx2 = mx + mw * 0.5f;
        const float my1 = my - mh, my2 = my;
        return (mx2 > sl && mx1 < sr && my2 > st && my1 < sb);
    }

private:
    float x_ = 0;
    float y_ = 0;
    int dir_ = 1;
    float maxExtension_ = 96.0f;
    float extension_ = 0.0f;
    float shakeOffset_ = 0.0f;
    State state_ = State::Idle;
    int timer_ = 0;
};

}  // namespace mvr
