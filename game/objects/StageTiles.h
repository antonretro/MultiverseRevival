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

// On/Off switch state. Original: FUN_0049c440 (2019 decomp, _global.c l.103155) [C]: a press swaps every
// 178 <-> 179 and 182 <-> 183 tile in the grid, toggles the global flag (+0x344, starts ON) and starts a 15-tick
// timer (+0x348) during which further presses are ignored. Solidity is per tile id, so the swap changes collision
// and art by itself: 178 and 182 are solid, 179 and 183 are dotted (passable) [I].
struct OnOffSystem {
    static constexpr int kBusyTicks = 15;  // decomp timer value per press [C]; tick rate [guess]

    bool isOn = true;     // global flag, true at stage start (decomp +0x344 = 1)
    int busyTicks = 0;    // ticks left before the switch can be pressed again

    // The other form of a block: 178 (On Block solid) <-> 179, 182 (Off Block solid) <-> 183. Other ids: unchanged.
    static uint16_t partner(uint16_t id) {
        switch (id) {
            case 178: return 179;
            case 179: return 178;
            case 182: return 183;
            case 183: return 182;
            default: return id;
        }
    }

    static bool isSolidTile(uint16_t id) { return id == 178 || id == 182; }

    bool canPress() const { return busyTicks <= 0; }

    // Returns true when the flag changed (the caller then swaps the tiles with partner()).
    bool press() {
        if (!canPress()) return false;
        isOn = !isOn;
        busyTicks = kBusyTicks;
        return true;
    }

    void tick() {
        if (busyTicks > 0) --busyTicks;
    }
};

// P Block (B14). Tiles 80 (0x50, P Block) is solid and 81 (0x51, P Block inactive) is passable (TileCollision.cpp) [C].
// The P-Switch (6020) sets the stage P timer to 720 ticks (LevelViewerDoors.cpp). While it runs, every inactive 81 in the
// grid becomes a solid 80; when it runs out, those same tiles go back to 81. A solid 80 placed in the level stays solid.
// Our rule, not read from the decomp: the P timer's end (FUN_0047fd30 @ 0x0047fd30 [C]) is the only trigger found for the
// revert; the tile swap itself is not in the export [guess]. Tile index = ty * width + tx.
struct PBlockSystem {
    static constexpr uint16_t kSolid = 80, kInactive = 81;

    bool on = false;               // the P timer is running
    std::vector<size_t> turned;    // tile indices turned solid by the current press

    // Indices of the inactive tiles that become solid now (the caller sets each one to kSolid).
    std::vector<size_t> press(const std::vector<uint16_t>& tiles) {
        on = true;
        turned.clear();
        for (size_t i = 0; i < tiles.size(); ++i)
            if (tiles[i] == kInactive) turned.push_back(i);
        return turned;
    }

    // Indices to revert to kInactive (the caller checks each is still kSolid). Clears the record.
    std::vector<size_t> release() {
        on = false;
        std::vector<size_t> out;
        out.swap(turned);
        return out;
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
