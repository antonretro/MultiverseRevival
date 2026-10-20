#pragma once
#include <cstdint>

namespace mvr {

enum class TileCollision : uint8_t {
    None,       // decoration, passes through
    Solid,      // blocks from every side
    SemiSolid,  // only blocks when landing on it from above
    Hidden,     // invisible block (tile 3): passes through, but a head-hit from below reveals it
};

// Collision class of a tile id.
// Original (v8.3): FUN_00599850 @ 0x00599850 — returns 1 (blocks) for the listed ids; ids 0x3A–0x41 only block when
// the mover is going down (direction 3); ids 0x23–0x25, 0x30–0x35, 0x37–0x39, 0x43–0x45, 0x66 are fully solid only
// when two theme flags are set (+0x30 == 1 and +0x48 == 1 of the theme object), otherwise they act like 0x3A–0x41.
// Status: confirmed (id lists copied from the switch); the two theme flags are not modelled yet (treated as off).
TileCollision tileCollision(uint16_t id, bool themeMakesPlatformsSolid = false);

}  // namespace mvr
