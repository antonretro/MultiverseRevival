#pragma once
#include <cstdint>
#include <vector>

namespace mvr {

struct Level;

// Turns the editor's logical "ground" tile (121) into the drawn ground shape (184–254), exactly like v8.3.
//
// Original (v8.3 / Demo 2.1):
//   shape selection  FUN_00596bd0 @ 0x00596bd0 — pass 1: 3x3 rule table @ 0x00c14e18 (45 rules);
//                                               pass 2: 3+5+3 rule table built on the stack (17 rules)
//   variants         FUN_00597050 @ 0x00597050 — 6 fill/edge shapes get 1 of 3 variants from a 100-entry table @ 0x00c14d50
//   tile lookup      FUN_005993d0 @ 0x005993d0 — x outside the level = not ground; y is clamped to the level
// Status: confirmed for the tables (read byte-for-byte from the exe by tools/ground_tables.py).
//         inferred: the variant seed is the level's "RandomSeed" (the original reads a field at +0x31c).
class GroundAutoTile {
public:
    static constexpr uint16_t kGround = 121;
    static bool isGround(uint16_t id) { return id == kGround || static_cast<uint16_t>(id - 184) < 71 || static_cast<uint16_t>(id - 0x300) < 6; }  // 0x300.. = our slopes (they count as ground for the neighbours' shapes)

    // Returns the display tiles for the whole level (same size as level.tiles).
    // hidden (ours, optional, same size as level.tiles): ground cells covered by something drawn over them (a pipe in front
    // of the ground) count as "no ground" for their neighbours, so the visible ground next to them gets its edge piece
    // (Anthony: a sideways pipe ending in a wall left the wall without its side). The covered cells keep their own shape.
    static std::vector<uint16_t> shape(const Level& level, int randomSeed, const std::vector<uint8_t>* hidden = nullptr);

    // Shape for one ground cell, or 0 if no rule matches.
    static uint16_t shapeAt(const Level& level, int x, int y, int randomSeed, const std::vector<uint8_t>* hidden = nullptr);
};

}  // namespace mvr
