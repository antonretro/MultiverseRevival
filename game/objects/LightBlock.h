#pragma once
#include <algorithm>
#include <cstdint>

namespace mvr {

// 6041 Light Block: portable glowing block that illuminates dark levels.
// Original: LightBlock (v7.8 class name; EventObjectFactory case 0x1799).
// ctor @ 0x006a77d0, vf43 (lighting) @ 0x006a7980, vf2 (properties) @ 0x006a7820.
// Status: confirmed unless marked.
//   Radius     circular light radius (default 96 px)                                 (confirmed)
//   Carry      Pick up and throw mechanics matching POW blocks                       (confirmed)
class LightBlock {
public:
    LightBlock(float x, float y, float radius = 96.0f)
        : x_(x), y_(y), radius_(radius) {}

    float x() const { return x_; }
    float y() const { return y_; }
    float radius() const { return radius_; }
    bool isCarried() const { return carried_; }

    void setCarried(bool c) { carried_ = c; }
    void setPosition(float x, float y) { x_ = x; y_ = y; }

    // Glow (v7.8-2023 LightBlock vf43 @ 0x00460790 / draw vf48 @ 0x004605d0, Mario78 decomp [C]; Demo 2.1 draws the same:
    // its Rolla Koopa Lane capture shows the 50 / 50 mix below). `lit` 0..100 starts at 0 and each tick moves 30 % of the way
    // (DAT_008ca3d8 = 0.3 [C]) to 100 while the block is on, to 0 while off, truncated to a whole number. LightingCycle
    // (level key, default 0 [I]) picks when it is on from the stage tick t: 0 always; 1 t % 240 < 120; 2 t % 240 >= 120;
    // 3..6 the quarter (t % 480) / 120 == cycle - 3; anything else never [C].
    // Drawn: below 100 the dark frame 0x83 and over it the lit frame 0x82 at alpha lit * 255 / 100; at 100 only 0x82 [C].
    void setCycle(int c) { cycle_ = c; }
    int lit() const { return lit_; }
    bool on(int64_t t) const {
        if (t < 0) t = 0;
        switch (cycle_) {
        case 0: return true;
        case 1: return t % 240 < 120;
        case 2: return t % 240 >= 120;
        case 3: case 4: case 5: case 6: return (t % 480) / 120 == cycle_ - 3;
        default: return false;
        }
    }
    void tickLight(int64_t t) {
        if (on(t)) {
            if (lit_ <= 99) lit_ = static_cast<int>(static_cast<float>(100 - lit_) * 0.3f + static_cast<float>(lit_));
        } else if (lit_ >= 1) {
            lit_ = static_cast<int>(static_cast<float>(lit_) - static_cast<float>(lit_) * 0.3f);
        }
    }

    void tick(float gravity, float floorY) {
        if (carried_) return;
        if (y_ < floorY) {
            vy_ += gravity;
            y_ += vy_;
            if (y_ >= floorY) {
                y_ = floorY;
                vy_ = 0.0f;
            }
        }
    }

private:
    float x_ = 0;
    float y_ = 0;
    float vy_ = 0;
    float radius_ = 96.0f;
    bool carried_ = false;
    int cycle_ = 0;
    int lit_ = 0;
};

}  // namespace mvr
