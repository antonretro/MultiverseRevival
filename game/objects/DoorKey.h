#pragma once
#include <cmath>

namespace mvr {

// The flight of a Door Key (Item 2025, class DoorKey) to a locked Door. Evidence: Mario78 export (= v7.8-2023 exe),
// DoorKey::vf133 @005a0e70 (the flight), vf86 @005a1300 (touch burst), Door::vf38 @00446390 (unlock), Player::vf22
// @00547600 (keys belong to the player). 2019 / Demo 2.1 have no per-class export; the coordinator's address for the Demo
// twin is DoorKey::vf46 @0x00558560. [C] = read in those functions, [I] = inferred.
//
//   age 0         vy = DAT_008ca6a0 = -4.0 px/tick [C], and the key remembers whether it is left of the door     [C]
//   age 0..15     vy += DAT_008ca3dc = 0.33 per tick: a hop up and back [C; "y += vy" is [I]]
//   age 16        remembers the start point [C]
//   age 17..76    position = lerp(start, door, (age - 16) / 60.0) [C: FUN_004dd760 with duration 0x42700000 = 60.0f; the
//                 easing curve is [I] linear], plus a small sine wobble [C present, amplitude not decoded, left out]
//   age 76 (0x3c after the start) the key calls the unlock hook on the holder, enters state 0x82 (used up) and is gone [C]
// Door side (Door::vf38): state 0x5d: Locked cleared; at age 1 it also clears Locked on its pair (FUN_0052cd30 = pair
// lookup, +0xfc flag) [C]; "DoorUnlock" plays (Door::vf53 @00446290, state 0x5d) [C]; at age 0x18 = 24 it settles [C].
// Key sprite: Item.sprite frames 22..25 chosen by stage tick % 0x48: 22 below 0x30, 23 below 0x38, 24 below 0x40, else 25 [C].
class KeyFlight {
public:
    static constexpr int kHopTicks = 16;
    static constexpr int kTravelTicks = 60;
    static constexpr float kStartVy = -4.0f, kGravity = 0.33f;

    KeyFlight(float x, float y, float targetX, float targetY, int pair, int stage, int farStage = -1)
        : x_(x), y_(y), tx_(targetX), ty_(targetY), pair_(pair), stage_(stage), farStage_(farStage) {}
    int farStage() const { return farStage_; }  // the stage the paired door is in (-1: same stage)

    float x() const { return x_; }
    float y() const { return y_; }
    int pair() const { return pair_; }
    int stage() const { return stage_; }
    int age() const { return age_; }
    bool arrived() const { return age_ >= kHopTicks + kTravelTicks; }

    // One tick. Returns true on the tick the key reaches the door (call the unlock then).
    bool tick() {
        if (arrived()) return false;
        if (age_ == 0) vy_ = kStartVy;
        if (age_ < kHopTicks) {
            y_ += vy_;
            vy_ += kGravity;
        } else {
            if (age_ == kHopTicks) { sx_ = x_; sy_ = y_; }
            const float t = static_cast<float>(age_ + 1 - kHopTicks) / static_cast<float>(kTravelTicks);
            x_ = sx_ + (tx_ - sx_) * t;
            y_ = sy_ + (ty_ - sy_) * t;
        }
        ++age_;
        return arrived();
    }

    // Item.sprite frame of a key on stage tick `t` (DoorKey::vf238 @005a04b0).
    static int spriteFrame(int stageTick) {
        const int m = ((stageTick % 0x48) + 0x48) % 0x48;
        return m < 0x30 ? 22 : m < 0x38 ? 23 : m < 0x40 ? 24 : 25;
    }

private:
    float x_, y_, tx_, ty_;
    float sx_ = 0, sy_ = 0, vy_ = 0;
    int pair_, stage_, farStage_;
    int age_ = 0;
};

}  // namespace mvr
