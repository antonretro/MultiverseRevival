#include "engine/assets/SlopeArt.h"
#include <algorithm>
#include <cstdlib>
#include <unordered_map>

namespace mvr::slopeart {

namespace {

constexpr int T = 16;

// Left / right surface height in pixels from the tile top (16 = bottom), per slope id 0x300 + index.
constexpr int kEdges[kSlopes][2] = {{16, 0}, {0, 16}, {16, 8}, {8, 0}, {0, 8}, {8, 16}};

// Corrections for themes the colour analysis gets wrong. Key: "<Style>__<tile image>"; rows 0 = Plain.
// Filled in from the contact sheet (tests/slope_art_test --sheet): nothing needs forcing yet.
struct Override { const char* key; Kind kind; int topRows; };
constexpr Override kOverrides[] = {
    {"", Kind::Plain, 0},
};

bool tileRect(const Image& sheet, int id, int scale, int& x0, int& y0) {
    const int ts = T * scale;
    const int perRow = sheet.w / ts;
    if (perRow <= 0 || id < 0 || id >= perRow * (sheet.h / ts)) return false;
    x0 = (id % perRow) * ts;
    y0 = (id / perRow) * ts;
    return true;
}

bool sameColour(const uint8_t* a, const uint8_t* b, int tol) {
    return std::abs(a[0] - b[0]) <= tol && std::abs(a[1] - b[1]) <= tol && std::abs(a[2] - b[2]) <= tol;
}

}  // namespace

int surfaceRow(int index, int col, int scale) {
    index = std::clamp(index, 0, kSlopes - 1);
    const int ts = T * scale;
    const float l = static_cast<float>(kEdges[index][0] * scale), r = static_cast<float>(kEdges[index][1] * scale);
    return std::clamp(static_cast<int>(l + (r - l) * (col + 0.5f) / ts), 0, ts);
}

bool overrideFor(const std::string& key, Analysis& out) {
    for (const Override& o : kOverrides)
        if (o.key[0] && key == o.key) {
            out.kind = o.kind;
            out.topRows = o.topRows;
            return true;
        }
    return false;
}

Analysis analyse(const Image& sheet, int scale) {
    Analysis a;
    int tx = 0, ty = 0, fx = 0, fy = 0;
    if (sheet.empty() || !tileRect(sheet, kTopTile, scale, tx, ty) || !tileRect(sheet, kFillTile, scale, fx, fy)) return a;
    const int ts = T * scale;
    // The fill's colours: every opaque pixel of the interior shapes 196-198 (and 197 itself).
    std::vector<uint8_t> palette;  // RGB triples
    for (int id : {kFillTile - 1, kFillTile, kFillTile + 1}) {
        int x0 = 0, y0 = 0;
        if (!tileRect(sheet, id, scale, x0, y0)) continue;
        for (int y = 0; y < ts; ++y)
            for (int x = 0; x < ts; ++x) {
                const uint8_t* p = sheet.at(x0 + x, y0 + y);
                if (p[3] < 200) continue;
                bool seen = false;
                for (size_t i = 0; i + 2 < palette.size() && !seen; i += 3) seen = sameColour(p, &palette[i], 0);
                if (!seen && palette.size() < 3 * 1024) palette.insert(palette.end(), {p[0], p[1], p[2]});
            }
    }
    if (palette.empty()) return a;
    // Share of each row of the top tile whose colours the fill also uses.
    std::vector<float> share(ts, 1.0f);
    for (int y = 0; y < ts; ++y) {
        int n = 0, hit = 0;
        for (int x = 0; x < ts; ++x) {
            const uint8_t* p = sheet.at(tx + x, ty + y);
            if (p[3] < 200) continue;
            ++n;
            for (size_t i = 0; i + 2 < palette.size(); i += 3)
                if (sameColour(p, &palette[i], 6)) { ++hit; break; }
        }
        share[y] = n ? static_cast<float>(hit) / n : 0.0f;
    }
    // The top layer: down to the last row that is mostly not fill colours (its outline row may well be a fill colour, so
    // the first rows can match); the rows under it must be the fill's again, or there is no separate top layer.
    int rows = 0;
    for (int y = 0; y < ts; ++y)
        if (share[y] < 0.6f) rows = y + 1;
    float below = 0;
    for (int y = rows; y < ts; ++y) below += share[y];
    below = rows < ts ? below / (ts - rows) : 0.0f;
    a.measuredRows = (rows + scale - 1) / scale;
    a.fillShareBelow = below;
    // Layered: a real strip (1 .. 15 px at 1x: NSMB's grass is 15 of 16 rows) over rows that do match the fill.
    if (rows >= scale && rows <= 15 * scale && below >= 0.5f) {
        a.kind = Kind::Layered;
        a.topRows = (rows + scale - 1) / scale;
    }
    return a;
}

Image makeSheet(const Image& sheet, int scale, const Analysis& a) {
    Image out;
    const int ts = T * scale;
    out.w = ts * kSlopes;
    out.h = ts * 2;  // row 0: the slopes, row 1: what spills into the cell below each one (Layered only)
    out.px.assign(static_cast<size_t>(out.w) * out.h * 4, 0);
    int tx = 0, ty = 0, fx = 0, fy = 0;
    if (sheet.empty() || !tileRect(sheet, kTopTile, scale, tx, ty) || !tileRect(sheet, kFillTile, scale, fx, fy)) return out;
    const int strip = a.topRows * scale;
    for (int s = 0; s < kSlopes; ++s)
        for (int c = 0; c < ts; ++c) {
            const int h = surfaceRow(s, c, scale);
            for (int y = h; y < ts; ++y) {
                const uint8_t* src;
                if (a.kind == Kind::Layered) {
                    // The top layer hangs from the surface (shifted down the column); the dirt below stays where the
                    // fill tile has it, so it joins the flat ground beside the slope.
                    src = y - h < strip ? sheet.at(tx + c, ty + (y - h)) : sheet.at(fx + c, fy + y);
                } else {
                    // Shaved: the ground tile cut along the diagonal, every pixel where it always was.
                    src = sheet.at(tx + c, ty + y);
                }
                std::copy(src, src + 4, out.at(s * ts + c, y));
            }
            // The top layer hangs `strip` rows from the surface; where that runs past the tile's bottom it continues in
            // the cell below (the fill tile there), so the cap does not end in a dirt wall beside the lower ground.
            if (a.kind == Kind::Layered)
                for (int y = ts; y < h + strip; ++y)
                    std::copy(sheet.at(tx + c, ty + (y - h)), sheet.at(tx + c, ty + (y - h)) + 4, out.at(s * ts + c, ts + (y - ts)));
        }
    return out;
}

}  // namespace mvr::slopeart
