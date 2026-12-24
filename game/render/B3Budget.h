#pragma once
// B3Budget.h: what the live 3D background does when the graphics card is busy (ours).
//
// Until 2026-12-23 one slow spell (over 7 ms a frame for 2 s) dropped the 3D world to the flat 2D layers for the rest of the
// level. Another program using the card was enough, so Wonder levels opened in 3D and turned half old seconds later (Anthony:
// "has the new things but also not at the same time"). Now: full -> half the picture size -> flat, and back up again when
// the card has room. No SDL or GL here, so tests/ can drive it frame by frame.
#include <algorithm>

namespace mvr {

class B3Budget {
public:
    enum Level { Full, Half, Flat };
    Level level() const { return level_; }
    double average() const { return ema_; }

    // One drawn 3D frame: its time (CPU submit + graphics card) and the budget, both in ms. True: level() changed.
    bool drawn(double ms, double budget) {
        if (budget <= 0 || level_ == Flat) return false;
        ema_ = frames_ == 0 ? ms : ema_ * 0.9 + ms * 0.1;
        const int n = std::clamp(static_cast<int>(ema_ / 16.7), 1, 8);  // a slow frame counts as the 60 fps frames it lasts
        if ((frames_ += n) < kWarmUp) return false;  // the first uploads are not representative
        slow_ = ema_ > (level_ == Full ? budget : budget * kFlatFactor) ? slow_ + n : 0;
        easy_ = level_ == Half && ema_ < budget * kEasyFactor ? easy_ + 1 : 0;
        if (slow_ >= kSlowFrames) {
            if (level_ == Half) {
                rest_ = restLength_;
                restLength_ = std::min(restLength_ * 2, kLongestRest);  // a card that is always too slow is asked less and less
            }
            go(level_ == Full ? Half : Flat);
            return true;
        }
        if (easy_ >= easyLength_) {
            easyLength_ = std::min(easyLength_ * 2, kLongestRest);  // never a steady back and forth
            go(Full);
            return true;
        }
        return false;
    }

    // One frame with the flat layers. True: time to try the 3D world again (at half size).
    bool rested() {
        if (level_ != Flat || --rest_ > 0) return false;
        go(Half);
        return true;
    }

    static constexpr int kWarmUp = 60, kSlowFrames = 120, kFirstRest = 600, kLongestRest = 7200;  // frames
    static constexpr double kFlatFactor = 2.0;   // half size is kept up to twice the budget
    static constexpr double kEasyFactor = 0.25;  // half size under this share of the budget: full size fits again (4x the pixels)

private:
    void go(Level l) { level_ = l; frames_ = slow_ = easy_ = 0; ema_ = 0; }
    Level level_ = Full;
    int frames_ = 0, slow_ = 0, easy_ = 0, rest_ = 0, restLength_ = kFirstRest, easyLength_ = 300;
    double ema_ = 0;
};

}  // namespace mvr
