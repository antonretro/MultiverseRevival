#pragma once
#include <algorithm>
#include <cmath>
#include <functional>

namespace mvr {

// The motion a carriable block shares once let go: v7.8 PowBlock and PSwitch have the same in-air and landing code
// (PowBlock::vfunction101 @00459840 / vfunction131 @00459db0, PSwitch::vfunction101 @004570e0 / vfunction131 @004571b0) [C]:
//   in the air    vy += gravity * 1.0, capped at 4.0 (GameObjectBase::vfunction70(1.0, 4.0)) [C]
//   landing       y snaps to the ground; |vy| <= 1.0 (DAT_008ca428) stops it, else it bounces: vx *= 0.7 (DAT_008ca404),
//                 vy *= -0.5 (DAT_008ca658) [C, values read from v7.8-2023 Mario.exe]
// X / Y are the bottom centre (16 x 16 box). Ground = a Solid / one-way tile under the feet (`solid(tx, ty)`, the probe
// YoshiVehicle::tick uses), else the stage floor `floorY`. Walls stop vx and a ceiling stops a rise [I].
struct CarryBody {
    using SolidFn = std::function<bool(int tx, int ty)>;
    static constexpr float kHalf = 8.0f, kFallAccel = 1.0f, kFallMax = 4.0f;          // [C] / half width [I]
    static constexpr float kBounceStop = 1.0f, kBounceX = 0.7f, kBounceY = -0.5f;     // [C]

    float x = 0, y = 0, vx = 0, vy = 0;
    bool carried = false;

    bool airborne() const { return vx != 0.0f || vy != 0.0f; }
    void hold() { carried = true; vx = vy = 0.0f; }
    void release(float nvx, float nvy) { carried = false; vx = nvx; vy = nvy; }

    // One tick of motion. True on the tick it lands (y on the ground, vy still the impact speed): the caller then
    // calls bounce() or stops it (the POW's slam).
    bool move(float gravity, float floorY, const SolidFn& solid) {
        if (carried) return false;
        auto solidAt = [&](float px, float py) {
            return solid && solid(static_cast<int>(std::floor(px / 16.0f)), static_cast<int>(std::floor(py / 16.0f)));
        };
        const bool grounded = y >= floorY || (solidAt(x, y) && std::fmod(y, 16.0f) == 0.0f);
        if (grounded && vy >= 0.0f && vx == 0.0f) { vy = 0.0f; return false; }  // resting
        if (vx != 0.0f) {
            const float front = x + vx + (vx > 0 ? kHalf : -kHalf);
            if (solidAt(front, y - 8.0f)) vx = 0.0f;  // wall [I]
            else x += vx;
        }
        const float prev = y;
        vy = std::min(vy + gravity * kFallAccel, kFallMax);
        y += vy;
        if (vy < 0.0f && solidAt(x, y - 16.0f)) {  // ceiling: head just under that tile [I]
            y = std::floor((y - 16.0f) / 16.0f) * 16.0f + 32.0f;
            vy = 0.0f;
        }
        if (vy < 0.0f) return false;
        const int ty = static_cast<int>(std::floor(y / 16.0f));
        if (solidAt(x, y) && prev <= ty * 16.0f + 1.0f) { y = ty * 16.0f; return true; }
        if (y >= floorY) { y = floorY; return true; }
        return false;
    }

    // vfunction131's bounce after a landing.
    void bounce() {
        if (std::fabs(vy) <= kBounceStop) { vx = vy = 0.0f; }
        else { vx *= kBounceX; vy *= kBounceY; }
    }
};

}  // namespace mvr
