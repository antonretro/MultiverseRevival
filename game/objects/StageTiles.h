#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <functional>
#include <vector>

namespace mvr {

// Interactive stage tile behaviors (B15, B16; rules and evidence in docs/object_index.md "B15 B16 block tiles"):
//   64 (0x40) Donut Block: falls after Mario stands on it for kStandTicks, then is removed.
//   152 (0x98) Flip Block: bounces and spins for 240 ticks when hit from below (passable while spinning).
//   120 (0x78) Ice Block: low-friction slippery solid surface.
//   66 (0x42) Spike Block: damages Mario on contact (unless wearing Goomba's Shoe 8004).
//   136 (0x88) Death Block: instant-death hazard tile.
//   138 (0x8A) Safe Block: solid safe block.
//   145 (0x91) Vertical Line: decorative stage guide line.
//   80 (0x50) / 81 (0x51) P Block (Active / Inactive): solid/pass-through controlled by P-Switch.
//   176 (0xB0) On/Off Switch, 178 (0xB2) On Block, 183 (0xB7) Off Block: toggled solid/dotted blocks.
//   85 (0x55) Water, 82 (0x52) Poison Water, 83 (0x53) Lava: liquid tiles.
//   2026 / 2103 Weird Mushroom: lanky high-jump power-up form (1.25x jump boost, floaty gravity).
// Donut Block (tile 64; object 0x178f = 6031 in the 2019 event factory [C]). Original: DonutBlock (ctor 005a4e30 [C]).
// The decomp sets the fall timer to 16 ticks (offset_0x10 = 16.0 [C]) and removes the tile when it runs out
// (vfunction104 -> FUN_0049c100(x, y, 0x40) and an event 0x76 [C]). No respawn code found [C]. The stand time before
// the fall (30 ticks) is [guess].
struct DonutLiftState {
    static constexpr int kStandTicks = 30;  // [guess]
    static constexpr int kFallTicks = 16;   // [C]

    int tx = 0, ty = 0;
    int standTicks = 0;
    int fallTicks = 0;
    bool falling = false;

    // Returns true on the tick the fall is over (remove the entry; the tile was already made passable).
    bool tick(bool stoodOn) {
        if (falling) return ++fallTicks >= kFallTicks;
        if (stoodOn) {
            if (++standTicks >= kStandTicks) falling = true;
        } else {
            standTicks = 0;
        }
        return false;
    }
    // How far the falling donut has dropped, in pixels (a [guess] parabola ending two tiles down).
    float fallOffset() const { return falling ? static_cast<float>(fallTicks * fallTicks) * 0.125f : 0.0f; }
};

// Flip Block (tile 152; object 0x179a = 6042 [C]). Original: FlipBlock (ctor 005ac8f0, vfunction49 [C]). A head hit
// bounces the block (16 offsets, table below [C]) and then it spins through frames 152..155 (vfunction223 [C]) until
// the counter passes 0xf0 = 240 [C]. It returns to tile 152 only when nothing is inside it (FUN_004322c0 check [C]).
// Mario can pass through while it spins: the tile is passable meanwhile [guess].
struct FlipBlockState {
    static constexpr int kSpinTicks = 240;  // [C] 0xf0
    static constexpr int kBounceTicks = 16;  // [C]

    int tx = 0, ty = 0;
    int counter = 0;

    // Y offset while bouncing (decomp table auStack_78[16 - counter], [C]); 0 after the bounce.
    static int bounceOffset(int c) {
        static constexpr int kTable[17] = {0, 0, 0, 1, -1, -3, -4, -5, -6, -7, -7, -7, -6, -6, -5, -3, -1};
        return c >= 0 && c < kBounceTicks ? kTable[kBounceTicks - c] : 0;
    }
    // Tile sheet frame drawn for the counter: 152 + (counter mod 32) / 8 [C, vfunction223].
    static int frameFor(int c) { return 152 + (c % 32) / 8; }

    // Returns true on the tick the block should go back to tile 152 (spin over and nothing inside).
    bool tick(bool occupied) {
        ++counter;
        return counter > kSpinTicks && !occupied;
    }
};

// Spike (66) and Death Block (136) contact: true when the player's box, widened by 1 px, touches a tile with `id`.
// The feet tile counts (standing on it touches it). tileAt(tx, ty) gives the tile id; left/right/top/bottom are pixels.
inline bool boxTouchesTile(const std::function<uint16_t(int, int)>& tileAt, float left, float right, float top,
                           float bottom, uint16_t id, int tileSize) {
    const int tx0 = static_cast<int>(std::floor((left - 1.0f) / tileSize));
    const int tx1 = static_cast<int>(std::floor((right + 1.0f) / tileSize));
    const int ty0 = static_cast<int>(std::floor(top / tileSize));
    const int ty1 = static_cast<int>(std::floor((bottom + 1.0f) / tileSize));
    for (int ty = ty0; ty <= ty1; ++ty)
        for (int tx = tx0; tx <= tx1; ++tx)
            if (tileAt(tx, ty) == id) return true;
    return false;
}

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
