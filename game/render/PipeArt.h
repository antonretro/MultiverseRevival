#pragma once
// Pipe art rules shared by the viewer, the editor and the tests (no SDL here, so a test can include it).
//
// Colours: the "Color" key of a pipe (MapObject 1001 / 1009 / 1010) is the int 0..3 the original stores. 0 = green (the
// theme's own tile sheet), 1 / 2 / 3 = orange / blue / red, the blocks of Pipe.png: orange columns 0-4, blue 5-9, red 10-14
// [C] (Demo 2.1 Sprite/Pipe.png, looked at; MapObjectPipe stage write FUN_00512c10 picks tile 512 + 0x1X..0x3X + 5 * (colour - 1)).
//
// Crossings (Demo 2.1 [C]): when a horizontal pipe's run of body pieces ends against a vertical pipe's body, the vertical
// body's two cells beside it are replaced by half of a 2x2 "crossing" picture: FUN_00512c10 (body runs right, ends on the
// vertical body's LEFT column 30,30) writes 0x8f / 0x9f there; FUN_005134c0 (body runs left, ends on the RIGHT column 31,31)
// writes 0x8e / 0x9e; MapObjectPipeHorz FUN_00516ec0 does the rightward one. Green crossing = tiles 0x8e 0x8f / 0x9e 0x9f of the
// theme's tile sheet; coloured ones are Pipe.png rows 2-3, columns 0-1 (+ 5 per colour).
#include <cstdint>
#include <cstring>

namespace pipeart {

inline constexpr int kBodyLeft = 30, kBodyRight = 31;  // vertical pipe body (tile sheet ids)
inline constexpr int kCrossLeftTop = 0x8e, kCrossRightTop = 0x8f, kCrossLeftBottom = 0x9e, kCrossRightBottom = 0x9f;

struct Colour { const char* name; uint32_t rgb; };
inline constexpr Colour kColours[4] = {{"Green", 0x30B030}, {"Orange", 0xFFA040}, {"Blue", 0x3040F0}, {"Red", 0xF03818}};

inline const char* colourName(int value) { return value >= 0 && value < 4 ? kColours[value].name : "Green"; }
// The stored int for a colour name (case-insensitive); -1 when it is not one of the four.
inline int colourFromName(const char* name) {
    for (int i = 0; i < 4; ++i) {
        const char* a = kColours[i].name;
        const char* b = name;
        while (*a && *b && (*a | 32) == (*b | 32)) { ++a; ++b; }
        if (!*a && !*b) return i;
    }
    return -1;
}

inline bool isCrossing(int tile) { return tile == kCrossLeftTop || tile == kCrossRightTop || tile == kCrossLeftBottom || tile == kCrossRightBottom; }
// The plain body piece a crossing tile stands in for (what to draw when the art has no crossing).
inline int plainBodyFor(int crossing) { return crossing == kCrossRightTop || crossing == kCrossRightBottom ? kBodyLeft : kBodyRight; }

// A horizontal body run ends on the cells (topTile, bottomTile) of the column just past its last piece. True when those
// are a vertical pipe's body beside the run: left column (30, 30) when the run goes right, right column (31, 31) when it
// goes left; the crossing pieces for the two cells come back in outTop / outBottom.
inline bool crossingFor(bool runsRight, int topTile, int bottomTile, int& outTop, int& outBottom) {
    const int body = runsRight ? kBodyLeft : kBodyRight;
    if (topTile != body || bottomTile != body) return false;
    outTop = runsRight ? kCrossRightTop : kCrossLeftTop;
    outBottom = runsRight ? kCrossRightBottom : kCrossLeftBottom;
    return true;
}

// Where a pipe tile id lives in Pipe.png (column / row inside the colour's 5-column block); false when Pipe.png has none.
inline bool atlasPiece(int tileId, int& col, int& row) {
    col = -1; row = 0;
    switch (tileId) {
        case 11: col = 0; break;
        case 27: col = 0; row = 1; break;
        case 12: col = 1; break;
        case 28: col = 1; row = 1; break;
        case 13: col = 2; break;
        case 29: col = 2; row = 1; break;
        case 14: col = 3; break;
        case 15: col = 4; break;
        case 30: col = 3; row = 1; break;
        case 31: col = 4; row = 1; break;
        case 46: col = 3; row = 2; break;
        case 47: col = 4; row = 2; break;
        case kCrossLeftTop: col = 0; row = 2; break;
        case kCrossRightTop: col = 1; row = 2; break;
        case kCrossLeftBottom: col = 0; row = 3; break;
        case kCrossRightBottom: col = 1; row = 3; break;
    }
    return col >= 0;
}

}  // namespace pipeart
