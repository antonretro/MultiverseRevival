#pragma once
#include <algorithm>

namespace mvr {

// Cloud Flower (item 2034, power state 0x11) and the platform it makes, CraftedCloud 0x1795 = 6037.
// Demo 2.1 [C]: pick-up FUN_005e2xxx case 0x7f2 makes three little clouds (already Cloud Mario: back up to three); the air spin is
// allowed while there is one (FUN_005e7c80, without the AirSpin card); its first tick (FUN_005dc9b0) makes 0x1795 at
// x + clamp(vx, -3, 3) * 24, y + 16 (DAT_00c32b00 / c3275c / c32844 / c32834) and uses one up; the wait field 0x52 blocks the next
// spin for 0x24 ticks; the player tick (FUN_005d2330) gives one back every 0x1a4 ticks while there are fewer than three.
// CraftedCloud [C]: solid from above, 48 x 16 (v5.22 vfunction232 @005aafb0), gone at tick 0xf0 (Demo FUN_004f6000), blinking
// after 0xb4 (hidden while tick & 7 < 4), grows for 8 ticks (v5.22 @005aaf20: x 0.127), frame 0x81 of MapObject.sprite.
// Ours: only players stand on it (the original also carries other objects).
namespace cloudflower {
constexpr int kMax = 3, kRefillTicks = 0x1a4, kSpinWait = 0x24, kLife = 0xf0, kBlink = 0xb4, kFrame = 0x81;
}

struct CloudPlatform {
    float x = 0, y = 0;  // centre, bottom
    int t = 0;
    float top() const { return y - 16.0f; }
    bool done() const { return t >= cloudflower::kLife; }
    bool shown() const { return t <= cloudflower::kBlink || (t & 7) >= 4; }
    float scale() const { return t < 8 ? static_cast<float>(t) * 0.127f : 1.0f; }
    bool catches(float px, float halfW, float prevFeet, float feet) const {
        return px + halfW > x - 24.0f && px - halfW < x + 24.0f && prevFeet <= top() + 1.0f && feet >= top();
    }
};

namespace cloudflower {
inline CloudPlatform platformAt(float px, float py, float vx) {
    return {static_cast<float>(static_cast<int>(px + std::clamp(vx, -3.0f, 3.0f) * 24.0f)), static_cast<float>(static_cast<int>(py + 16.0f)), 0};
}
}  // namespace cloudflower

}  // namespace mvr
