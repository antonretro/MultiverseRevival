#pragma once
#include <cmath>
#include <vector>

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
//
// Demo 2.1 (DoorKey vtable 0xbd7b38, found by the Mario.exe RTTI scan) has the same flight with Mario as the target, not a
// door: the last KeyCoin (FUN_005e1e20 flags it, DoorKeyCoin FUN_004be330 spawns item 0x7e9 at the coin and plays
// "DoorKeyAppear") makes a key that stands 2 ticks (state 0x29 -> 0x5d at state age 2, FUN_004bf130 [C]), then flies:
// FUN_004bf2a0 (disassembled; Ghidra dropped its body) [C]: age 0 vy -4.0, age < 16 vy += 0.33 (DAT_00c325c0), age 16 start
// point, then start + (target - start) * (age - 16) / 60.0 (DAT_00c328b8) plus a sine wobble (left out), the target read
// again every tick; at age 76 the key is applied to Mario (vf 0x36c = OnApplyItem, case 0x7e9: he holds it).
class KeyFlight {
public:
    static constexpr int kHopTicks = 16;
    static constexpr int kTravelTicks = 60;
    static constexpr int kAppearTicks = 2;  // Demo 2.1: state 0x29 lasts 2 ticks before the flight (FUN_004bf130) [C]
    static constexpr float kStartVy = -4.0f, kGravity = 0.33f;

    KeyFlight(float x, float y, float targetX, float targetY, int pair, int stage, int farStage = -1)
        : x_(x), y_(y), tx_(targetX), ty_(targetY), pair_(pair), stage_(stage), farStage_(farStage) {}
    // A Demo 2.1 key on its way to Mario (pair -1): stands kAppearTicks, then flies to wherever retarget() says he is.
    static KeyFlight toPlayer(float x, float y, float targetX, float targetY, int stage) {
        KeyFlight f(x, y, targetX, targetY, -1, stage);
        f.wait_ = kAppearTicks;
        return f;
    }
    bool toPlayer() const { return pair_ < 0; }
    void retarget(float targetX, float targetY) { tx_ = targetX; ty_ = targetY; }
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
        if (wait_ > 0) { --wait_; return false; }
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
    int wait_ = 0;  // appear ticks left before the flight (toPlayer)
};

// Held keys follow Mario (Demo 2.1 DoorKey follow tick FUN_004bf5e0 [C]): every tick the leader's whole-pixel position
// differs from the last one recorded, it is pushed onto a 12-point trail (16-byte entries at +0x138); the key stands on the
// second-oldest point, so it trails the leader and stops when he stops. Each key's leader is the key before it (the
// holder's +0x120), so N keys make one line. Resting on its point on the ground, a key hops: vy -2.0 (DAT_00c329f8), then
// the offset takes the old vy and vy += 0.3 (DAT_00c325bc) until it is back down (+0x168 / +0x16c).
// Ours keeps one trail of Mario's points; key i stands kLag * (i + 1) points back, the same spacing as the chain [I].
class KeyTrail {
public:
    static constexpr int kPoints = 12;
    static constexpr int kLag = kPoints - 2;  // the key reads entry 1 of 12 after a push: 10 points behind the newest
    static constexpr float kHopVy = -2.0f, kHopGravity = 0.3f;

    void clear() { xs_.clear(); ys_.clear(); bob_ = bobV_ = 0; moved_ = false; }
    // One tick with the leader (Mario) at (x, y). `grounded`: he stands on the ground (the hop test [I]).
    void tick(float x, float y, int keys, bool grounded) {
        const int ix = static_cast<int>(x), iy = static_cast<int>(y);
        moved_ = xs_.empty() || xs_.back() != ix || ys_.back() != iy;
        if (moved_) {
            xs_.push_back(ix);
            ys_.push_back(iy);
            const size_t cap = static_cast<size_t>(kLag * (keys > 0 ? keys : 1) + 2);
            while (xs_.size() > cap) { xs_.erase(xs_.begin()); ys_.erase(ys_.begin()); }
        }
        if (bob_ < 0.0f || bobV_ == kHopVy) {  // FUN_004bf5e0 bob step [C]
            const float v = bobV_;
            bobV_ = v + kHopGravity;
            bob_ = v + bob_;
        } else if (bobV_ > 0.0f) {
            bob_ = bobV_ = 0;
        }
        if (!moved_ && grounded && bob_ == 0.0f && bobV_ == 0.0f) bobV_ = kHopVy;
    }
    // Where key i (0 = nearest Mario) stands; false before any point is recorded.
    bool keyAt(int i, float& x, float& y) const {
        if (xs_.empty()) return false;
        const int n = static_cast<int>(xs_.size());
        int k = n - 1 - kLag * (i + 1);
        if (k < 0) k = 0;
        x = static_cast<float>(xs_[k]);
        y = static_cast<float>(ys_[k]) + bob_;
        return true;
    }
    float bob() const { return bob_; }

private:
    std::vector<int> xs_, ys_;
    float bob_ = 0, bobV_ = 0;
    bool moved_ = false;
};

}  // namespace mvr
