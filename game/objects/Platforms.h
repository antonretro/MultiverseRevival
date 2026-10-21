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

// 1021 MapObjectSemiSolid (v5.22 ctor @ 0x005f6450, size vf6 @ 0x005f6670, place vf4 @ 0x005f69c0, draw vf9 @ 0x005f6b50,
// piece picker FUN_005f6760, tile table FUN_005f6920).
//   Width    tiles, default 3, at least 2                                                   (confirmed)
//   SubType  0..2 picks the art column set (tiles 0x37-0x39 / 0x3A-0x3C / 0x3D-0x3F); clamped (confirmed)
//   height   1 + the rows below (up to 256) until a whole row of the width is blocked, or the stage ends: the stem
//            runs down to the ground; "blocked" = the tile class is not None, or it is a River Bridge deck 0x31
//            (vf6 + MapObjectBase::vf10; confirmed). A level's own "Height" (newer builds) wins (inferred).
//   pieces   12 per sub type: row 0 left / middle / right (0x37 0x38 0x39 + 3 * SubType), the middle rows alternate two
//            checker rows (0x47-0x49 and 0x57-0x59, picked by (column + row) odd / even), the last row 0x67-0x69
//            (confirmed). Only the top row is written to the collision layer (FUN_0049c100); the rows below go to the
//            decoration layer (FUN_0049b830): the top row stands on from above, the stem is only drawn (confirmed).
//   IsBodyPartOnly   in the levels of newer builds; read as "no top cap": the first row is a body row and nothing
//                    collides (guess).
constexpr int kSemiTop = 0x37, kSemiRow1 = 0x47, kSemiRow2 = 0x57, kSemiBottom = 0x67;

inline int semiSolidTile(int piece, int subType) {
    static constexpr int kBase[12] = {0x37, 0x38, 0x39, 0x47, 0x48, 0x49, 0x57, 0x58, 0x59, 0x67, 0x68, 0x69};
    return kBase[piece] + 3 * std::clamp(subType, 0, 2);
}

// FUN_005f6760: the piece (0..11) for the cell at (col, row) of a width x height platform.
inline int semiSolidPiece(int col, int row, int width, int height) {
    if (row == 0) return col == 0 ? 0 : col == width - 1 ? 2 : 1;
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
            const int effRow = bodyOnly ? row + 1 : row;
            const int effH = bodyOnly ? height + 1 : height;
            const int tile = semiSolidTile(semiSolidPiece(col, effRow, width, effH), subType);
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
//   cells          every cell of the rectangle, solid, except where the stage already has ground (0x79 or 0xB8..0xFE),
//                  which stays; pieces: corners, edges, middle (confirmed). The demo first writes a 0x240 marker, which
//                  has no collision in our table and is dropped (inferred).
inline std::vector<PlatformCell> solidCells(int x, int y, int width, int height, int subType, const std::function<int(int, int)>& tileAt) {
    static constexpr int kArt[2][9] = {{242, 243, 244, 245, 246, 247, 248, 249, 250}, {8, 9, 10, 24, 25, 26, 40, 41, 42}};
    if (width < 2) width = 2;
    if (height < 2) height = 2;
    const int* art = kArt[std::clamp(subType, 0, 1)];
    std::vector<PlatformCell> v;
    for (int row = 0; row < height; ++row)
        for (int col = 0; col < width; ++col) {
            const int e = tileAt(x + col, y + row);
            if (e == 0x79 || (e >= 0xB8 && e <= 0xFE)) continue;
            const int r = row == 0 ? 0 : row == height - 1 ? 2 : 1;
            const int c = col == 0 ? 0 : col == width - 1 ? 2 : 1;
            v.push_back({x + col, y + row, art[r * 3 + c], PlatformCell::Coll::Solid});
        }
    return v;
}

}  // namespace mvr
