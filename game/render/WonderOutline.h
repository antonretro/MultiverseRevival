#pragma once
// Wonder ground, step 1a (ours): the level's ground tiles traced into Super Mario Bros. Wonder style outlines.
//
// Wonder does not draw its ground from tiles. A course's BgUnits hold Walls (a closed ExternalRail per ground mass plus
// InternalRails for holes) and BeltRails (the edges that get the grass lip), and the game builds the terrain mesh from
// those outlines with the theme's skin [C: course file format, BancMapUnit/*.bcett.byml, read from Course001_Main]. Revival
// keeps the original tile grid (the level file does not change) and makes the same outlines from it, so painting ground
// in the editor gives the finished Wonder look automatically (Anthony 2026-12-08: "as you paint the things, it
// automatically sort of makes it look nice ... kinda like what NSMBU does").
//
// Units: tile units in level space, y DOWN (1 = one 16 px tile = one Wonder unit [I: a Wonder brick is 1 unit, measured on
// Anthony's recording, 69.5 px = 1 brick = 1 unit]). Wonder's own outlines are y UP; flip y when comparing.
// Orientation: every rail walks with the solid ground on its RIGHT (on screen). Outer walls have positive shoelace area
// (y down), holes negative. An edge whose x increases (b.x > a.x) faces up: that is a walkable top (flat or slope).
//
// Pure code (no SDL): tests/wonder_outline_test.cpp checks it.
#include <cstdint>
#include <vector>

namespace mvr::wonder {

enum class Cell : uint8_t {
    Empty = 0,
    Solid,   // ground (the logical ground tile 121, its drawn shapes 184-254)
    Semi,    // one-way platform tile: an open belt rail on its top, no wall
    // Our slopes (game/physics/TileCollision.h, same order as TileCollision::SlopeSteepUp..): the cell's solid part is
    // below the surface line between its left and right surface heights.
    SlopeSteepUp,
    SlopeSteepDown,
    SlopeGentleUpLow,
    SlopeGentleUpHigh,
    SlopeGentleDownHigh,
    SlopeGentleDownLow,
};
inline bool isSlopeCell(Cell c) { return c >= Cell::SlopeSteepUp; }
inline bool isGroundCell(Cell c) { return c == Cell::Solid || isSlopeCell(c); }

struct Pt {
    float x = 0, y = 0;
};
struct Rail {
    bool closed = true;
    bool semisolid = false;  // belts only: the top of a one-way platform
    std::vector<Pt> pts;     // closed: last point joins the first (not repeated)
};
struct Wall {
    Rail external;               // positive area
    std::vector<Rail> internal;  // holes, negative area
};
struct Outlines {
    std::vector<Wall> walls;
    std::vector<Rail> belts;  // open: the walls' walkable top runs, then the semisolid tops
};

struct CellGrid {
    int w = 0, h = 0;
    int y0 = 0;  // level row of cells[0] (negative when padding rows were added above the level)
    std::vector<Cell> cells;
    Cell at(int x, int y) const {  // grid coordinates (not level rows)
        if (x < 0 || y < 0 || x >= w || y >= h) return Cell::Empty;
        return cells[static_cast<size_t>(y) * w + x];
    }
};

// Cell kind of a level tile id (ground, slope, one-way platform, anything else empty).
Cell cellOfTile(uint16_t levelTileId);
// The level grid as cells, with `pad` extra rows above and below that continue the top / bottom row's full ground
// (ours: Wonder's outlines run down below the screen, Course001 to y = -11, so no rim shows at the level's bottom edge).
// Outside the level left / right is empty, like the original's ground lookup (GroundAutoTile, FUN_005993d0).
CellGrid gridFromTiles(const std::vector<uint16_t>& tiles, int widthTiles, int heightTiles, int pad = 2);

// The cell's solid shape in tile-local units (0..1, y down), walked with the solid on the right; empty for Empty / Semi.
std::vector<Pt> cellPolygon(Cell c);
double signedArea(const std::vector<Pt>& poly);  // shoelace, y down: outer walls > 0, holes < 0
inline bool isTopEdge(const Pt& a, const Pt& b) { return b.x > a.x; }

// Traces walls (outer + holes) and belts. Two ground masses that only touch at a corner stay separate walls.
// Cost: linear in the number of edge cells (inside cells of a solid mass add nothing), fine to rerun per edit.
Outlines trace(const CellGrid& g);

}  // namespace mvr::wonder
