#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace mvr::slopeart {

// Slope tile art generated from a theme's own ground tiles (ours: no build we have has slope art; the 9.6 official
// slopes are not in our data). Pure pixel code, no SDL: a sheet is RGBA8, 16 tiles wide, tile size 16 * scale
// (scale 2 = an @2x HD sheet). Status: Inferred (the look is ours, the tile ids come from GroundAutoTile).
//
// The ground's flat top is shape 194 (middle of 193-195) and its interior shape 197 (middle of 196-198): the shapes the
// auto-tiler gives a ground row with ground left, right and below / on every side.
constexpr int kTopTile = 194;
constexpr int kFillTile = 197;
constexpr int kSlopes = 6;  // ids 0x300-0x305: 45 "/", 45 "\", gentle "/" low + high, gentle "\" high + low

struct Image {
    int w = 0, h = 0;
    std::vector<uint8_t> px;  // RGBA8, w * h * 4
    bool empty() const { return w <= 0 || h <= 0 || px.size() < static_cast<size_t>(w) * h * 4; }
    const uint8_t* at(int x, int y) const { return &px[(static_cast<size_t>(y) * w + x) * 4]; }
    uint8_t* at(int x, int y) { return &px[(static_cast<size_t>(y) * w + x) * 4]; }
};

// How a theme's ground is built.
//   Layered: a distinct top layer (grass, snow, sand crust, a bevel cap) over a dirt / rock fill. The slope's top layer
//            follows the diagonal; the fill keeps its own texture, tiled under the line (no stretching or shearing).
//   Plain:   solid brick / rock with no separate top layer (SMB1 style). The ground tile is cut ("shaved") along the
//            diagonal and keeps its own texture.
enum class Kind { Layered, Plain };

struct Analysis {
    Kind kind = Kind::Plain;
    int topRows = 0;  // Layered: rows (in 1x pixels) of the top layer, counted from the tile's top edge
    int measuredRows = 0;     // diagnostics: leading rows that are mostly not fill colours (any count)
    float fillShareBelow = 0;  // diagnostics: how much of the rest of the tile uses the fill's colours (0-1)
};

// Compares the rows of the ground-top tile with the fill tile by colour: the leading rows whose colours are not in the
// fill are the top layer. Ids: kTopTile and kFillTile. `scale` = sheet pixels per 1x pixel (1 or 2).
Analysis analyse(const Image& sheet, int scale);

// Per-theme corrections for the automatic detection: "<Style>__<tile image>" (the texture-cache key, e.g.
// "SMW__TileOverworld") -> forced kind / top rows. Empty means "trust the analysis". See kOverrides in SlopeArt.cpp.
bool overrideFor(const std::string& key, Analysis& out);

// The six slope tiles in a row (96 * scale wide), then under them a second row of 'spill' tiles: the part of the top layer
// that runs past the slope tile's bottom into the cell below (transparent elsewhere; none for Plain). Height 32 * scale.
// From the sheet's own ground tiles. `a` from analyse()
// (the 1x analysis also drives an @2x sheet: topRows is in 1x pixels).
Image makeSheet(const Image& sheet, int scale, const Analysis& a);

// The surface row of slope `index` (0-5) at column `col` of a tile drawn at `scale` (0 = tile top, 16 * scale = tile
// bottom: nothing drawn). The collision line (slopeHeights in game/physics/TileCollision.h) sampled at the column centre.
int surfaceRow(int index, int col, int scale = 1);

}  // namespace mvr::slopeart
