#include "game/physics/TileCollision.h"

namespace mvr {

TileCollision tileCollision(uint16_t id, bool themeMakesPlatformsSolid) {
    if (isSlopeTile(id)) return static_cast<TileCollision>(static_cast<int>(TileCollision::SlopeSteepUp) + (id - kSlopeFirstTile));
    if (id == 0x79 || id == 0x100) return TileCollision::Solid;           // ground (logical) / special solid
    if (static_cast<uint16_t>(id - 0xB8) < 0x47) return TileCollision::Solid;  // shaped ground 184–254

    switch (id) {
        // Solid blocks (bricks, ?-blocks, hard blocks, pipes …)
        case 0x01: case 0x02: case 0x04: case 0x05: case 0x06: case 0x08: case 0x09: case 0x0A:
        case 0x0B: case 0x0C: case 0x0D: case 0x0E: case 0x0F: case 0x14: case 0x15: case 0x18:
        case 0x19: case 0x1A: case 0x1B: case 0x1C: case 0x1D: case 0x1E: case 0x1F: case 0x28:
        case 0x29: case 0x2A: case 0x2E: case 0x2F: case 0x42: case 0x50: case 0x77: case 0x78:
        case 0x87: case 0x88: case 0x8A: case 0x8E: case 0x8F: case 0x97: case 0x98: case 0x9E:
        case 0x9F: case 0xA1: case 0xA2: case 0xA4: case 0xA5: case 0xA6: case 0xA7: case 0xA8: case 0xA9: case 0xAA: case 0xAB:
        case 0xB0: case 0xB2: case 0xB6:
            return TileCollision::Solid;

        // Platforms that are solid only when the theme says so, else one-way
        case 0x23: case 0x24: case 0x25: case 0x30: case 0x31: case 0x32: case 0x33: case 0x34:
        case 0x35: case 0x37: case 0x38: case 0x39: case 0x43: case 0x44: case 0x45: case 0x66:
            return themeMakesPlatformsSolid ? TileCollision::Solid : TileCollision::SemiSolid;

        // One-way platforms
        case 0x3A: case 0x3B: case 0x3C: case 0x3D: case 0x3E: case 0x3F: case 0x40: case 0x41:
            return TileCollision::SemiSolid;
        default: break;
    }

    // 0x200 range (v8.3 additions): solid except the gaps in the original list
    if (id >= 0x200 && id <= 0x23B) {
        switch (id) {
            case 0x20F: case 0x21F: case 0x222: case 0x227: case 0x22C: case 0x22F:
            case 0x232: case 0x233: case 0x234: case 0x237: case 0x238: case 0x239:
                return TileCollision::None;
            default:
                return TileCollision::Solid;
        }
    }
    // 145 (0x91) Vertical Line and the other unlisted ids: no entry above, so passable (the Vertical Line is a guide).
    return TileCollision::None;
}

}  // namespace mvr
