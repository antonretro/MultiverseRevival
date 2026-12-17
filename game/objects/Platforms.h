#pragma once
#include <algorithm>
#include <functional>
#include <vector>
#include "game/physics/TileCollision.h"

namespace mvr {

// The tile-placing platform map objects: 1021 Semi Solid, 1016 River Bridge, 1027 Solid. Each one writes tiles into the
// stage (like the pipes); the tile ids decide how they collide (game/physics/TileCollision), so slopes, enemies and
// items need nothing extra. Moving platforms (6003 Lift, 6010 Sky Lift) are game/objects/Lift.h.
//
// Status labels: confirmed = read from the decompile, inferred = structure clear, guess = ours.
struct PlatformCell {
    enum class Coll : uint8_t { None, Solid, Semi };
    int tx, ty, tile;
    Coll coll;  // how the cell blocks (None = drawn only: the decoration layer)
};

// Draw priority of a platform cell (docs/layer_order.md). Semi Solid / island bodies (the decoration layer) 14, their tops
// 15 (SemiSolid::draw @005f6b50 [C 2019]). Solid 1027 cells are main-layer tiles: Demo 2.1 FUN_0051f430 writes each piece
// straight into the stage's main tile array (stage + 0x174, the array FUN_00595a60 reads for ground) [C], so they draw
// at the main tile priority 15, over any body. They were 14 (tied with bodies, placement order decided): a Semi Solid
// body placed after the Solid steps covered them (Beta 6, "Construct SMW-NSMBWII 1-1").
inline int platformCellPriority(const PlatformCell& c) { return c.coll == PlatformCell::Coll::None ? 14 : 15; }

// 1021 MapObjectSemiSolid (v5.22 ctor @ 0x005f6450, size vf6 @ 0x005f6670, place vf4 @ 0x005f69c0, draw vf9 @ 0x005f6b50,
// piece picker FUN_005f6760, tile table FUN_005f6920).
//   Width    tiles, default 3, at least 2                                                   (confirmed)
//   SubType  0..2 picks the art column set (tiles 0x37-0x39 / 0x3A-0x3C / 0x3D-0x3F); clamped (confirmed).
//            Absent from the level = 1 [C]: the constructor sets it (v7.8 recovery/export/Mario78/decomp/
//            MapObjectSemiSolid.c:28, field +0x50 = SubType, the key read at line 86), and Demo 2.1 loads all 38 built-in
//            Semi Solids without the key as SubType 1. Beginner Brothers 1's tower is SubType 1 (dark teal bricks in
//            Athletic); reading it as 0 drew the tree set.
//   height   1 + the rows below (up to 256) until a whole row of the width is blocked, or the stage ends: the stem
//            runs down to the ground; "blocked" = the tile class is not None, or it is a River Bridge deck 0x31
//            (vf6 + MapObjectBase::vf10; confirmed). A level's own "Height" (newer builds) wins (inferred).
//   pieces   12 per sub type: row 0 left / middle / right (0x37 0x38 0x39 + 3 * SubType), the middle rows alternate two
//            checker rows (0x47-0x49 and 0x57-0x59, picked by (column + row) odd / even), the last row 0x67-0x69
//            (confirmed). Only the top row is written to the collision layer (FUN_0049c100); the rows below go to the
//            decoration layer (FUN_0049b830): the top row stands on from above, the stem is only drawn (confirmed).
//   IsBodyPartOnly   in the levels of newer builds; read as "no top cap": the first row is a body row and nothing
//                    collides (guess).
constexpr int kSemiDefaultSubType = 1;
constexpr int kSemiTop = 0x37, kSemiRow1 = 0x47, kSemiRow2 = 0x57, kSemiBottom = 0x67;

inline int semiSolidTile(int piece, int subType) {
    static constexpr int kBase[12] = {0x37, 0x38, 0x39, 0x47, 0x48, 0x49, 0x57, 0x58, 0x59, 0x67, 0x68, 0x69};
    return kBase[piece] + 3 * std::clamp(subType, 0, 2);
}

// FUN_005f6760: the piece (0..11) for the cell at (col, row) of a width x height platform.
inline int semiSolidPiece(int col, int row, int width, int height, bool bodyOnly = false) {
    if (row == 0 && !bodyOnly) return col == 0 ? 0 : col == width - 1 ? 2 : 1;
    if (row == height - 1) return col == 0 ? 9 : col == width - 1 ? 11 : 10;
    const bool odd = ((col + row) & 1) == 1;
    return col == 0 ? (odd ? 3 : 6) : col == width - 1 ? (odd ? 5 : 8) : (odd ? 4 : 7);
}

// tileAt(tx, ty) = the stage's tile id (0 = empty, out of the stage = 0).
inline std::vector<PlatformCell> semiSolidCells(int x, int y, int width, int heightProp, int subType, bool bodyOnly,
                                                int stageHeightTiles, const std::function<int(int, int)>& tileAt) {
    if (width < 2) width = 2;
    int height = 1;
    if (heightProp > 0) {
        height = heightProp;
    } else {
        for (int row = y + 1; row < y + 0x100; ++row) {
            int blocked = 0;
            for (int tx = x; tx < x + width; ++tx) {
                const int t = tileAt(tx, row);
                if (tileCollision(static_cast<uint16_t>(t)) != TileCollision::None || t == 0x31) ++blocked;
            }
            if (blocked == width || row >= stageHeightTiles) break;
            ++height;
        }
    }
    std::vector<PlatformCell> v;
    for (int row = 0; row < height; ++row)
        for (int col = 0; col < width; ++col) {
            // Demo 2.1 (Sewernamic): omitting the cap keeps the checker anchored at row zero.
            const int tile = semiSolidTile(semiSolidPiece(col, row, width, height, bodyOnly), subType);
            const bool top = row == 0 && !bodyOnly;
            v.push_back({x + col, y + row, tile, top ? PlatformCell::Coll::Semi : PlatformCell::Coll::None});
        }
    return v;
}

// 1016 MapObjectRiverBridge (v5.22 ctor @ 0x005f4760, size vf6 @ 0x005f4950, place vf4 @ 0x005f4a50, draw vf9 @ 0x005f4c20).
//   Width    tiles; absent / -1 = the empty tiles to the right of X, at most 16 (confirmed). It is a plain deck: no
//            sag or fall in the 2019 code (the class has no update, only these tile writes) (confirmed).
//   deck     tile 0x30 left end, 0x31 middle, 0x32 right end (0x31 alone when 1 wide), written at (X, Y) only where the
//            stage tile is empty (confirmed); the rail above it at (X, Y - 1) is 0x20 / 0x21 / 0x22, decoration (confirmed).
inline std::vector<PlatformCell> riverBridgeCells(int x, int y, int width, const std::function<int(int, int)>& tileAt) {
    if (width <= 0 && width != -1) width = 0;
    if (width == -1) {
        width = 0;
        for (int tx = x; tx < x + 0x10 && tileAt(tx, y) == 0; ++tx) ++width;
    }
    std::vector<PlatformCell> v;
    for (int i = 0; i < width; ++i) {
        const int rail = width == 1 ? 0x21 : i == 0 ? 0x20 : i == width - 1 ? 0x22 : 0x21;
        const int deck = rail + 0x10;
        v.push_back({x + i, y - 1, rail, PlatformCell::Coll::None});
        if (tileCollision(static_cast<uint16_t>(tileAt(x + i, y))) == TileCollision::None)
            v.push_back({x + i, y, deck, PlatformCell::Coll::Semi});
    }
    return v;
}

// 1027 MapObjectSolid (Demo 2.1 only: map-object factory 0x00511360 case 0x403, place FUN_0051f430, size floor FUN_0051f590,
// piece picker FUN_0051f640; v5.22 / v7.8 have no class for it, the levels still carry it).
//   Width, Height  tiles, default 3 x 3, at least 2 x 2                                     (confirmed)
//   SubType        0 or 1: the 3x3 art (tiles 242..250 / 8 9 10 24 25 26 40 41 42), clamped (confirmed)
//   cells          EVERY cell of the rectangle, solid, its piece replacing whatever the stage has there; pieces: corners,
//                  edges, middle (confirmed). FUN_0051f430 writes the 0x240 marker into every cell first (pass 0 / 0x13), so
//                  its pass 0x14 ground check (0x79 / 0xB8..0xFE) reads the marker and writes the piece everywhere: the 2.1
//                  draw dump of Fertilzed Fields has piece 248 as a tile draw (33) on a cell the file holds ground 0x79 in, and
//                  BeginnerBrothers 2 Sub1 (65,11) / BeginnerBrothers 1 (water 85 under (151,10) / (155,8)) show the block
//                  with no ground / water / surface in it (running 2.1). [The BB2 load dump without pieces: the main stage,
//                  not Sub1, I.] Ours: the tile layer skips the cells, the pieces draw right after it (kSolidDrawPriority,
//                  2.1's 0x22 default of FUN_0051f5b0), liquid skips them, the liquid row under one stays body (drawLiquids).
//                  tileAt stays for the call sites; the ground skip it served is gone.
inline constexpr int kSolidDrawPriority = 0x22;
inline std::vector<PlatformCell> solidCells(int x, int y, int width, int height, int subType, const std::function<int(int, int)>& tileAt) {
    (void)tileAt;
    static constexpr int kArt[2][9] = {{242, 243, 244, 245, 246, 247, 248, 249, 250}, {8, 9, 10, 24, 25, 26, 40, 41, 42}};
    if (width < 2) width = 2;
    if (height < 2) height = 2;
    const int* art = kArt[std::clamp(subType, 0, 1)];
    std::vector<PlatformCell> v;
    for (int row = 0; row < height; ++row)
        for (int col = 0; col < width; ++col) {
            const int r = row == 0 ? 0 : row == height - 1 ? 2 : 1;
            const int c = col == 0 ? 0 : col == width - 1 ? 2 : 1;
            v.push_back({x + col, y + row, art[r * 3 + c], PlatformCell::Coll::Solid});
        }
    return v;
}

// 1019 MapObjectMushroomIsland (v5.22 ctor @ 0x005f5590, ctor 78 006a3b10, vftable 0x007e957c,
// size vf6 @ 0x005f5750, place vf4 @ 0x005f5970, draw vf9 @ 0x005f5ca0, piece FUN_005f5880 / FUN_005f5910).
// Status: confirmed
//   Width: default 3, min 2; SubType: 0..2
//   Cap: row 0 left 0x23, mid 0x24, right 0x25 (+ 16 * SubType), one-way semi-solid
//   Stem: rows below down to ground / stage bottom; odd width = 1 col at X + Width/2 (top 0x36, lower 0x46);
//         even width = 2 cols at X + Width/2 - 1 and X + Width/2 (top 0x16/0x17, lower 0x26/0x27), decoration
//   Height (Demo 2.1 levels): rows including the cap; > 0 = exactly that many (1 = the cap only), the stem never runs further
//         and is not stopped by solid tiles (2.1 returns the set Height before its ground scan). 2.1 keeps the
//         key for 1019 and 1013 like 1021 (its memory dump of every Discord / built-in level: 824 kept as written, absent
//         = 0 = down to the ground). Rolla Koopa Lane: Height 5 stops the stem at the bridge; without it the stem ran on
//         under the bridge into the poison (the light strip at the water's edge).
inline std::vector<PlatformCell> mushroomIslandCells(int x, int y, int width, int subType, int stageHeightTiles,
                                                     const std::function<int(int, int)>& tileAt, int heightProp = 0,
                                                     bool bodyOnly = false) {
    if (width < 2) width = 2;
    subType = std::clamp(subType, 0, 2);
    if (heightProp > 0) stageHeightTiles = std::min(stageHeightTiles, y + heightProp);
    std::vector<PlatformCell> v;
    // IceBrosCave (Demo 2.1): a decoration-only stem starts at Y without a one-way floor.
    const int capBase = subType * 16;
    for (int col = 0; !bodyOnly && col < width; ++col) {
        const int piece = (col == 0) ? 0x23 : (col == width - 1) ? 0x25 : 0x24;
        v.push_back({x + col, y, capBase + piece, PlatformCell::Coll::Semi});
    }
    // Stalk / stem rows:
    const bool odd = (width & 1) == 1;
    const int firstStem = bodyOnly ? y : y + 1;
    for (int row = firstStem; row < stageHeightTiles; ++row) {
        if (odd) {
            const int sx = x + width / 2;
            const int t = tileAt(sx, row);
            if (heightProp <= 0 && (tileCollision(static_cast<uint16_t>(t)) != TileCollision::None || t == 0x31)) break;
            const int tile = (row == firstStem) ? 0x36 : 0x46;
            v.push_back({sx, row, tile, PlatformCell::Coll::None});
        } else {
            const int sx1 = x + width / 2 - 1;
            const int sx2 = x + width / 2;
            const int t1 = tileAt(sx1, row);
            const int t2 = tileAt(sx2, row);
            const bool b1 = tileCollision(static_cast<uint16_t>(t1)) != TileCollision::None || t1 == 0x31;
            const bool b2 = tileCollision(static_cast<uint16_t>(t2)) != TileCollision::None || t2 == 0x31;
            if (heightProp <= 0 && b1 && b2) break;  // a set Height is not scanned (2.1 returns before the scan)
            const int tile1 = (row == firstStem) ? 0x16 : 0x26;
            const int tile2 = (row == firstStem) ? 0x17 : 0x27;
            v.push_back({sx1, row, tile1, PlatformCell::Coll::None});
            v.push_back({sx2, row, tile2, PlatformCell::Coll::None});
        }
    }
    return v;
}

// 1013 MapObjectIsland (v5.22 ctor @ 0x005f3770, ctor 78 006a1af0, vftable 0x007e9174,
// size vf6 @ 0x005f3900, place vf4 @ 0x005f3a40, draw vf9 @ 0x005f3c20).
// Status: confirmed
//   Width: default 3, min 2
//   Cap: row 0 left 0x37, mid 0x38, right 0x39, one-way semi-solid
//   Body: rows below down to ground; left 0x47, mid 0x48, right 0x49, decoration
inline std::vector<PlatformCell> islandCells(int x, int y, int width, int stageHeightTiles,
                                             const std::function<int(int, int)>& tileAt, int heightProp = 0,
                                             bool bodyOnly = false) {
    if (width < 2) width = 2;
    if (heightProp > 0) stageHeightTiles = std::min(stageHeightTiles, y + heightProp);  // Height: as 1019 above
    std::vector<PlatformCell> v;
    // Body-only islands are background decoration, like the stems above.
    for (int col = 0; !bodyOnly && col < width; ++col) {
        const int tile = (col == 0) ? 0x37 : (col == width - 1) ? 0x39 : 0x38;
        v.push_back({x + col, y, tile, PlatformCell::Coll::Semi});
    }
    // Body rows:
    for (int row = bodyOnly ? y : y + 1; row < y + 0x100; ++row) {
        int blocked = 0;
        for (int col = 0; col < width; ++col) {
            const int t = tileAt(x + col, row);
            if (tileCollision(static_cast<uint16_t>(t)) != TileCollision::None || t == 0x31) ++blocked;
        }
        if ((heightProp <= 0 && blocked == width) || row >= stageHeightTiles) break;  // a set Height is not scanned
        for (int col = 0; col < width; ++col) {
            const int tile = (col == 0) ? 0x47 : (col == width - 1) ? 0x49 : 0x48;
            v.push_back({x + col, row, tile, PlatformCell::Coll::None});
        }
    }
    return v;
}

}  // namespace mvr
