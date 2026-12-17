#pragma once
#include <functional>
#include <vector>

namespace mvr {

// The tile-shaped map objects of batch 2: 1020 Wall, 1023 Water, and the cannon stack of 1018 Bill Blaster. Each places
// cells (tile id at a tile position) that the viewer draws like the pipes; "solid" cells block.
//
// 1020 Wall (MapObjectWallV1, deprecated; the new one is 1026): a castle wall block.
// Original: MapObjectWall (MapObjectFactory 1020) ctor @ 0x005f5f40, size vf7 @ 0x005f5fe0, placement vf4 @ 0x005f6020,
// draw vf9 @ 0x005f6100. Status: confirmed unless marked.
//   property   Width (tiles, default 1)                                                                      (confirmed)
//   cells      the top row (tile 113, Castle_head1) at Y, then 12 rows of tile 114 (Castle_brick) below it:
//              Width x 13, all PASSABLE scenery                                                              (confirmed: placement vf4 only writes tiles 0x71 / 0x72
//                                                                                                             and neither is in the solid tile table, TileCollision.cpp)
//              (This was "solid" on a guess until the Spooky Large Mansion check: its first stage is one 45-wide Wall with Mario's
//              start and the exit pipe inside it, so a solid Wall made the level impossible.)
//
// 1023 Water (MapObjectWater): a pool of water.
// Original: MapObjectWater ctor @ 0x005f6fb0 (top tile 0x55, body tile 0x65), MapObjectWaterBase vf6 @ 0x00637cc0 (size
// scan), vf4 @ 0x00637e20 (placement), vf9 @ 0x00638090 (draw). Status: confirmed unless marked.
//   size       width: from X to the right while the cell is empty or already a water-top tile, at most 16 wide;
//              height: from Y down while every cell of those columns is empty or a water-top tile, at most 16
//              tall; both counted as the original counts them (width starts at 1, height starts at 1)        (confirmed)
//   cells      the top row is tile 85 (River_t), the rows below tile 101 (River_b); neither blocks             (confirmed ids; passable inferred)
//   swimming   the rectangle x * 16, y * 16 + 8, width * 16, (height * 16 - 8) is a water zone (FUN_00489b60 call
//              with y + 8)                                                                                   (confirmed offset; extent inferred)
//
// 1018 Bill Blaster stack: tile 119 on top, 135 below it, 151 for the rest; 1 + Height tall (Height -1: down to the
// first non-empty tile, at most 16 more).
struct MapCell {
    int tx, ty, tile;
    bool solid;
};

struct WaterRect {
    float left, top, right, bottom;
    bool contains(float x, float y) const { return x >= left && x < right && y >= top && y < bottom; }
};

constexpr int kWallTop = 113, kWallBody = 114, kWaterTop = 85, kWaterBody = 101;
constexpr int kWallRows = 13;

// Cells of a Wall at tile (x, y), `width` wide.
inline std::vector<MapCell> wallCells(int x, int y, int width, int height = kWallRows, bool bodyOnly = false) {
    std::vector<MapCell> v;
    if (width < 1) width = 1;
    if (height <= 0) height = kWallRows;
    for (int dy = 0; dy < height; ++dy)
        for (int dx = 0; dx < width; ++dx) v.push_back({x + dx, y + dy, dy == 0 && !bodyOnly ? kWallTop : kWallBody, false});
    return v;
}

// The other liquids of the same family (MapObject factory): 1024 Poison Water (top 0x52, body 0x62), 1025 Lava
// (top 0x53, body 0x63). Both derive from MapObjectWaterBase and only change the two tile ids and the flags:
// ctor 2019 @0x005f7050 / @0x005f70f0, vftable 0x007e97d0 / 0x007e9800.  Status: confirmed.
constexpr int kPoisonTop = 82, kPoisonBody = 98, kLavaTop = 83, kLavaBody = 99;
// 1014 River (MapObjectRiver ctor @0x005f3e60, vfunction6 @0x005f4070, vfunction4 @0x005f41d0): same scan as water but
// it only fills body cells that are still empty, and it is inert unless its CanSwim / CanHurt properties are set.
constexpr int kRiverTop = 85, kRiverBody = 101;

// Shared size scan of MapObjectWaterBase::vfunction6 @0x00637cc0 and MapObjectRiver::vfunction6 @0x005f4070:
// width runs right while the cell is empty or the class's top tile (max 16); height runs down while every cell of
// those columns is empty or the top tile (max 16). `top` is the class's own top tile.  Status: confirmed.
inline WaterRect liquidCells(int x, int y, const std::function<int(int, int)>& tileAt, std::vector<MapCell>& cells,
                             int top, int body, bool bodyOnlyEmpty = false) {
    auto free = [&](int tx, int ty) { const int t = tileAt(tx, ty); return t == 0 || t == top; };
    int w = 1;
    for (int tx = x + 1; tx < x + 16 && free(tx, y); ++tx) ++w;
    int h = 1;
    for (int ty = y + 1; ty < y + 16; ++ty) {
        bool blocked = false;
        for (int tx = x; tx < x + w && !blocked; ++tx) blocked = !free(tx, ty);
        if (blocked) break;
        ++h;
    }
    for (int dy = 0; dy < h; ++dy)
        for (int dx = 0; dx < w; ++dx) {
            if (dy > 0 && bodyOnlyEmpty && tileAt(x + dx, y + dy) != 0) continue;
            cells.push_back({x + dx, y + dy, dy == 0 ? top : body, false});
        }
    return {static_cast<float>(x * 16), static_cast<float>(y * 16 + 8), static_cast<float>((x + w) * 16), static_cast<float>((y + h) * 16)};
}

// Water at tile (x, y). tileAt(tx, ty) is the stage's tile id (0 = empty). Fills size and cells; returns the swim zone.
inline WaterRect waterCells(int x, int y, const std::function<int(int, int)>& tileAt, std::vector<MapCell>& cells) {
    return liquidCells(x, y, tileAt, cells, kWaterTop, kWaterBody);
}

// River at tile (x, y): the same shape, but body cells already holding a tile are left alone.
inline WaterRect riverCells(int x, int y, const std::function<int(int, int)>& tileAt, std::vector<MapCell>& cells) {
    return liquidCells(x, y, tileAt, cells, kRiverTop, kRiverBody, true);
}

// How many tiles tall a Bill Blaster at (x, y) is: 1 + Height, or with Height -1 1 + the empty tiles below (at most 16).
inline int blasterLength(int x, int y, int height, const std::function<int(int, int)>& tileAt) {
    if (height < -1) height = -1;
    if (height == -1) {
        int n = 0;
        for (int ty = y + 1; ty < y + 17 && tileAt(x, ty) == 0; ++ty) ++n;
        height = n;
    }
    return 1 + height;
}

inline std::vector<MapCell> blasterCells(int x, int y, int length) {
    std::vector<MapCell> v;
    for (int i = 0; i < length; ++i) v.push_back({x, y + i, i == 0 ? 119 : i == 1 ? 135 : 151, true});
    return v;
}

}  // namespace mvr
