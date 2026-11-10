#pragma once
#include <algorithm>
#include <cstdint>
#include <vector>

namespace mvr {

// Interactive stage tile behaviors:
//   64 (0x40) Donut Block: shakes for 30 ticks when stood upon, then falls.
//   152 (0x98) Flip Block: spins for 90 ticks when hit from below (pass-through while spinning).
//   120 (0x78) Ice Block: low-friction slippery solid surface.
//   66 (0x42) Spike Block: damages Mario on contact (unless wearing Goomba's Shoe 8004).
//   136 (0x88) Death Block: instant-death hazard tile.
//   138 (0x8A) Safe Block: solid safe block.
//   145 (0x91) Vertical Line: decorative stage guide line.
//   80 (0x50) / 81 (0x51) P Block (Active / Inactive): solid/pass-through controlled by P-Switch.
//   176 (0xB0) On/Off Switch, 178 (0xB2) On Block, 183 (0xB7) Off Block: toggled solid/dotted blocks.
//   85 (0x55) Water, 82 (0x52) Poison Water, 83 (0x53) Lava: liquid tiles.
//   2026 / 2103 Weird Mushroom: lanky high-jump power-up form (1.25x jump boost, floaty gravity).
struct DonutLiftState {
    int tx = 0, ty = 0;
    int standTicks = 0;
    float fallY = 0.0f;
    float vy = 0.0f;
    bool falling = false;

    bool tick(bool stoodOn) {
        if (falling) {
            vy = std::min(vy + 0.2f, 3.0f);
            fallY += vy;
            return true;
        }
        if (stoodOn) {
            if (++standTicks >= 30) {
                falling = true;
                vy = 0.5f;
                return true;
            }
        } else {
            standTicks = 0;
        }
        return false;
    }
};

struct FlipBlockState {
    int tx = 0, ty = 0;
    int spinTimer = 0;

    void triggerSpin() { spinTimer = 90; }
    bool isSpinning() const { return spinTimer > 0; }
    void tick() { if (spinTimer > 0) --spinTimer; }
};

struct OnOffSystem {
    bool isOn = true; // true = ON (red), false = OFF (blue)

    void toggle() { isOn = !isOn; }

    bool isTileSolid(uint16_t id) const {
        if (id == 178) return isOn;   // On Block (0xB2)
        if (id == 183) return !isOn;  // Off Block (0xB7)
        return true;
    }
};

// The Weird form itself is applied by LevelViewer::setForm -> Player::setWeird; these are the same numbers, kept here
// as the record of the item's effect. [guess] (see Player.h).
struct WeirdMarioForm {
    bool active = false;
    static constexpr float kJumpMultiplier = 1.25f;
    static constexpr float kGravityScale = 0.78f;
};

}  // namespace mvr
