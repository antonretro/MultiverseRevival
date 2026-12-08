#pragma once
// Generated pipe art (Beta 6, ours), composed at load time from a sheet's OWN pipe tiles; nothing is written to disk.
//
// 1. addCrossing: a tile sheet whose crossing tiles (142 143 / 158 159, Demo 2.1 [C]) are empty gets them built: the vertical
//    body (tiles 30 / 31) with a collar through it, drawn with the sheet's own horizontal body (12 / 28), outlined in that
//    pipe's own rim colour. The collar's outline is a plain geometric shape (no Nintendo pixels are copied or stored).
// 2. recolour: the pipe tiles' colours, sorted by brightness, are mapped rank by rank onto the brightness-sorted colours of the
//    shared Pipe.png's orange / blue / red block, so a style without its own Pipe.png gets coloured pipes in its own look.
#include <cstdint>
#include <vector>

namespace pipegen {

struct Image {  // RGBA8, row after row; 16 tile columns (the tile size is w / 16)
    int w = 0, h = 0;
    std::vector<uint8_t> px;
    int tile() const { return w >= 16 ? w / 16 : 0; }
};

inline constexpr int kCrossTiles[4] = {142, 143, 158, 159};  // left top, right top, left bottom, right bottom

bool tileEmpty(const Image& im, int tile);
// Builds the crossing when its four tiles are all empty and 11..13 / 27 / 28 / 30 / 31 have art. True when it wrote them.
bool addCrossing(Image& sheet);
// Recolours the pipe pieces of `sheet` (and its crossing) to colour 1 / 2 / 3 using the block of `ref` (Pipe.png). True when done.
bool recolour(Image& sheet, const Image& ref, int color);
// True when a Pipe.png follows Demo 2.1's colour order: block 1 (columns 0-4) orange / yellow, block 2 (5-9) blue, block 3 (10-14)
// red / pink (mean hue of its saturated pixels). A Pipe.png from another version can order them differently (Classic 2019 /
// v7.8: green, red, blue; v7.25 WarioLand: yellow, green, pink), which would make Color 2 draw green.
bool followsColourOrder(const Image& pipePng);

}  // namespace pipegen
