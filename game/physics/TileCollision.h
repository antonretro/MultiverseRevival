#pragma once
#include <cstdint>

namespace mvr {

enum class TileCollision : uint8_t {
    None,       // decoration, passes through
    Solid,      // blocks from every side
    SemiSolid,  // only blocks when landing on it from above
    Hidden,     // invisible block (tile 3): passes through, but a head-hit from below reveals it
    // Slopes (our own addition, not in any build we have; see slopeHeights): walkable diagonal surfaces.
    SlopeSteepUp,       // 45 deg "/" (rises to the right), 1 tile
    SlopeSteepDown,     // 45 deg "\"
    SlopeGentleUpLow,   // 26.6 deg "/", 2 tiles wide: the left (low) half
    SlopeGentleUpHigh,  //                              the right (high) half
    SlopeGentleDownHigh,  // 26.6 deg "\": the left (high) half
    SlopeGentleDownLow,   //                the right (low) half
};

// Slope tile ids. Status: Inferred / invented: the original builds we have (v5.22, Demo 2.1, v7.8) contain no slopes;
// slopes were added in a later official version (9.6, docs/official_wiki_notes.md) that we do not have. The ids are
// outside every original tile sheet (256 tiles), and the art is skewed from the theme's own ground (LevelViewer).
constexpr uint16_t kSlopeFirstTile = 0x300;
constexpr uint16_t kSlopeLastTile = 0x305;
inline bool isSlopeTile(uint16_t id) { return id >= kSlopeFirstTile && id <= kSlopeLastTile; }
inline bool isSlope(TileCollision c) { return c >= TileCollision::SlopeSteepUp; }
// Surface height at the tile's left and right edge, in pixels from the tile top (0 = top, 16 = bottom).
inline void slopeHeights(TileCollision c, int& left, int& right) {
    static constexpr int kH[6][2] = {{16, 0}, {0, 16}, {16, 8}, {8, 0}, {0, 8}, {8, 16}};
    const int i = static_cast<int>(c) - static_cast<int>(TileCollision::SlopeSteepUp);
    left = kH[i][0];
    right = kH[i][1];
}
// World Y of a slope tile's surface at world x (tile ty, 16 px tiles); x is clamped into the tile.
inline float slopeSurfaceY(TileCollision c, int tx, int ty, float x) {
    int l = 0, r = 0;
    slopeHeights(c, l, r);
    float f = (x - static_cast<float>(tx * 16)) / 16.0f;
    f = f < 0.0f ? 0.0f : (f > 1.0f ? 1.0f : f);
    return static_cast<float>(ty * 16) + static_cast<float>(l) + static_cast<float>(r - l) * f;
}

// Collision class of a tile id.
// Original (v8.3): FUN_00599850 @ 0x00599850 — returns 1 (blocks) for the listed ids; ids 0x3A–0x41 only block when
// the mover is going down (direction 3); ids 0x23–0x25, 0x30–0x35, 0x37–0x39, 0x43–0x45, 0x66 are fully solid only
// when two theme flags are set (+0x30 == 1 and +0x48 == 1 of the theme object), otherwise they act like 0x3A–0x41.
// Status: confirmed (id lists copied from the switch); the two theme flags are not modelled yet (treated as off).
TileCollision tileCollision(uint16_t id, bool themeMakesPlatformsSolid = false);

// A solid box that is not on the tile grid: a Crate (6065). Demo 2.1 moves every object through one sweep, GameObjectBase
// vtable slot 0x60 = FUN_00561b80, which stops a mover at any other object whose "solid on this side" query (slot 0x3dc)
// says yes [C]; the Crate's (FUN_00503db0) says yes on every side while it is whole (+0x12c > 0), except while it is
// carried / thrown (states 0x47 / 0x93 / 0x94: only from above and below) [C]. So enemies and items stand on crates and
// bounce off their sides like a wall. World pixels, l < r, t < b.
struct SolidBox {
    float l = 0, t = 0, r = 0, b = 0;
};
// A walker / item whose feet are no more than this above a box's top this tick stands on it (moveY) instead of hitting its
// side (moveX): a crate falls at most 4 px a tick (GizmosBatch4.h kCrateMaxFall) [ours].
inline constexpr float kSolidBoxStep = 4.0f;
// The solid side of a sideways One-Way Wall (6025). The original asks the wall "are you solid from this side?" for every
// object, not only Mario (OneWayWall::vfunction189 @00459430 [C]): a shell or a walker turns there too.
struct OneWayFace {
    float x = 0, t = 0, b = 0;
    bool stopsLeftward = true;  // true: the wall's right edge (Direction 0); false: its left edge (Direction 2)
};

}  // namespace mvr
