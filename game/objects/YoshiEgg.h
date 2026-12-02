#pragma once

namespace mvr {

// 2019 Yoshi Egg (Item, class YoshiEgg, Item factory case 0x7e3). Sits where the block released it, hops, then hatches into a
// Yoshi (Vehicle 8001 = 0x1f41).
// Original: ctor @ 0x0055cfa0, per-tick hook vfunction84 @ 0x0055d0a0, hatch vfunction50 @ 0x0055d100 (FUN_0048c4d0(x, y, 0x1f41, 0)).
// Status: timings and hop speed confirmed, hop arc and look ours. On the hatch the viewer puts a green Yoshi (YoshiVehicle) where
// the egg is (LevelViewer::updateFinal) and the egg disappears.
//   hop      at tick 30 the egg's vertical speed is set to -1.5 (DAT_007c30f0)          (confirmed)
//   hatch    at tick 42 it hatches into item 8001                                       (confirmed; meaning of "hatch" inferred)
//   arc      gravity 0.25 per tick pulls it back down to the ground                     (ours)
class YoshiEgg {
public:
    YoshiEgg(float x, float y) : x_(x), y_(y) {}

    // One tick. Returns true on the tick it hatches.
    bool tick() {
        if (hatched_) return false;
        ++t_;
        if (t_ == kHopTick) vy_ = kHopSpeed;
        if (vy_ != 0 || lift_ < 0) {
            lift_ += vy_;
            vy_ += 0.25f;
            if (lift_ >= 0) { lift_ = 0; vy_ = 0; }
        }
        if (t_ == kHatchTick) { hatched_ = true; return true; }
        return false;
    }
    bool hatched() const { return hatched_; }
    int age() const { return t_; }
    float x() const { return x_; }
    float y() const { return y_ + lift_; }

    static constexpr int kHopTick = 30, kHatchTick = 42;
    static constexpr float kHopSpeed = -1.5f;

private:
    float x_, y_;
    float lift_ = 0, vy_ = 0;
    int t_ = 0;
    bool hatched_ = false;
};

}  // namespace mvr
