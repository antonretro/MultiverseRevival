#include "engine/render/PipeGen.h"
#include <algorithm>
#include <cmath>
#include <map>

namespace pipegen {
namespace {

uint32_t pixelAt(const Image& im, int x, int y) {
    const uint8_t* p = &im.px[(static_cast<size_t>(y) * im.w + x) * 4];
    return static_cast<uint32_t>(p[0]) | static_cast<uint32_t>(p[1]) << 8 | static_cast<uint32_t>(p[2]) << 16 | static_cast<uint32_t>(p[3]) << 24;
}
void setPixel(Image& im, int x, int y, uint32_t v) {
    uint8_t* p = &im.px[(static_cast<size_t>(y) * im.w + x) * 4];
    p[0] = v & 255; p[1] = (v >> 8) & 255; p[2] = (v >> 16) & 255; p[3] = (v >> 24) & 255;
}
int lum(uint32_t c) { return static_cast<int>((c & 255) * 30 + ((c >> 8) & 255) * 59 + ((c >> 16) & 255) * 11); }
bool opaque(uint32_t c) { return (c >> 24) > 8; }
// A pixel of a tile (tile id, x / y inside the tile).
uint32_t tilePixel(const Image& im, int tile, int x, int y) {
    const int ts = im.tile();
    return pixelAt(im, (tile % 16) * ts + x, (tile / 16) * ts + y);
}
bool tileOk(const Image& im, int tile) {
    const int ts = im.tile();
    return ts > 0 && (tile / 16 + 1) * ts <= im.h;
}
// The collar's half width at row v (0..31, in 16 px units): a rounded band through the middle of the 2x2, tapering at both ends.
int collarHalf(int v) {
    const int e = std::min(v, 31 - v);  // distance from the nearest end
    if (e < 2) return 0;
    if (e == 2) return 3;
    if (e == 3) return 4;
    if (e == 4) return 5;
    return 6;
}
}  // namespace

bool tileEmpty(const Image& im, int tile) {
    const int ts = im.tile();
    if (!tileOk(im, tile)) return true;
    for (int y = 0; y < ts; ++y)
        for (int x = 0; x < ts; ++x)
            if (opaque(tilePixel(im, tile, x, y))) return false;
    return true;
}

bool addCrossing(Image& sheet) {
    const int ts = sheet.tile();
    if (ts <= 0) return false;
    bool anyEmpty = false;  // a sheet with only some of the four (a lone half) is built anew, so the 2x2 always matches
    for (int t : kCrossTiles) {
        if (!tileOk(sheet, t)) return false;
        anyEmpty = anyEmpty || tileEmpty(sheet, t);
    }
    if (!anyEmpty) return false;
    for (int t : {12, 28, 30, 31})
        if (!tileOk(sheet, t) || tileEmpty(sheet, t)) return false;
    // The rim colour: the darkest opaque colour on the horizontal body's outer edge (tile 12's top row).
    uint32_t rim = 0;
    int best = 1 << 30;
    for (int x = 0; x < ts; ++x)
        for (int y : {0, 1, 2}) {
            const uint32_t c = tilePixel(sheet, 12, x, y);
            if (opaque(c) && lum(c) < best) { best = lum(c); rim = c; }
        }
    if (!rim) return false;
    const int S = ts * 2;
    for (int y = 0; y < S; ++y)
        for (int x = 0; x < S; ++x) {
            const int u = x * 16 / ts, v = y * 16 / ts;  // 0..31 in 16 px units
            const int col = x / ts, row = y / ts;
            uint32_t c = tilePixel(sheet, col == 0 ? 30 : 31, x % ts, y % ts);  // the vertical body underneath
            const int half = collarHalf(v);
            const int dx = u >= 16 ? u - 16 : 15 - u;  // distance from the centre line
            if (half > 0 && dx < half) {
                const bool edge = dx == half - 1 || collarHalf(v - 1) <= dx || collarHalf(v + 1) <= dx;
                c = edge ? rim : tilePixel(sheet, row == 0 ? 12 : 28, (x + ts / 2) % ts, y % ts);
            }
            setPixel(sheet, (kCrossTiles[row * 2 + col] % 16) * ts + x % ts, (kCrossTiles[row * 2 + col] / 16) * ts + y % ts, c);
        }
    return true;
}

namespace {
// Distinct opaque colours of some tiles, darkest first.
std::vector<uint32_t> ramp(const Image& im, const std::vector<int>& tiles, int col0 = 0, int cols = 16) {
    std::map<uint32_t, int> seen;
    const int ts = im.tile();
    for (int t : tiles) {
        if (!tileOk(im, t)) continue;
        const int tc = t % 16;
        if (tc < col0 || tc >= col0 + cols) continue;
        for (int y = 0; y < ts; ++y)
            for (int x = 0; x < ts; ++x) {
                const uint32_t c = tilePixel(im, t, x, y);
                if (opaque(c)) seen[c | 0xFF000000u] = 0;
            }
    }
    std::vector<uint32_t> out;
    for (const auto& kv : seen) out.push_back(kv.first);
    std::sort(out.begin(), out.end(), [](uint32_t a, uint32_t b) { return lum(a) != lum(b) ? lum(a) < lum(b) : a < b; });
    return out;
}
}  // namespace

bool recolour(Image& sheet, const Image& ref, int color) {
    if (color < 1 || color > 3 || sheet.tile() <= 0 || ref.tile() <= 0) return false;
    const int base = (color - 1) * 5;
    std::vector<int> refTiles;
    for (int r = 0; r < 4; ++r)
        for (int c = 0; c < 5; ++c) refTiles.push_back(r * 16 + base + c);
    const std::vector<uint32_t> to = ramp(ref, refTiles, base, 5);
    // The source pipe's colours with how many pixels use each (the pipe tiles only).
    std::map<uint32_t, int> hist;
    const int ts = sheet.tile();
    for (int t : {11, 12, 13, 14, 15, 27, 28, 29, 30, 31, 46, 47, 142, 143, 158, 159}) {
        if (!tileOk(sheet, t)) continue;
        for (int y = 0; y < ts; ++y)
            for (int x = 0; x < ts; ++x) {
                const uint32_t c = tilePixel(sheet, t, x, y);
                if (opaque(c)) ++hist[c | 0xFF000000u];
            }
    }
    if (to.empty() || hist.size() < 2) return false;
    // Stretch the source's brightness range (2nd..98th percentile by pixel count, so a stray white or coin pixel cannot squash
    // it) onto the whole target ramp: a dark grey pipe still gets the shared Pipe.png colour's full brightness and saturation.
    std::vector<std::pair<int, int>> byLum;  // (luminance, pixels)
    int total = 0;
    for (const auto& kv : hist) { byLum.push_back({lum(kv.first), kv.second}); total += kv.second; }
    std::sort(byLum.begin(), byLum.end());
    int lo = byLum.front().first, hi = byLum.back().first, run = 0;
    for (const auto& e : byLum) { run += e.second; if (run * 100 >= total * 2) { lo = e.first; break; } }
    run = 0;
    for (size_t i = byLum.size(); i-- > 0;) { run += byLum[i].second; if (run * 100 >= total * 2) { hi = byLum[i].first; break; } }
    const int tgtLo = lum(to.front()), tgtHi = lum(to.back());
    std::map<uint32_t, uint32_t> remap;
    for (const auto& kv : hist) {
        // (a slight lift, t^0.75: a dark source pipe's body lands on the colour's body tone, not on its shadow)
        const double t = hi > lo ? std::pow(std::clamp((lum(kv.first) - lo) / static_cast<double>(hi - lo), 0.0, 1.0), 0.75) : 0.5;
        const double want = tgtLo + t * (tgtHi - tgtLo);
        uint32_t pick = to.front();
        double bestDiff = 1e18;
        for (uint32_t c : to)
            if (std::abs(lum(c) - want) < bestDiff) { bestDiff = std::abs(lum(c) - want); pick = c; }
        remap[kv.first] = pick;
    }
    for (size_t i = 0; i + 3 < sheet.px.size(); i += 4) {
        if (sheet.px[i + 3] <= 8) continue;
        const uint32_t c = static_cast<uint32_t>(sheet.px[i]) | static_cast<uint32_t>(sheet.px[i + 1]) << 8 | static_cast<uint32_t>(sheet.px[i + 2]) << 16 | 0xFF000000u;
        if (auto it = remap.find(c); it != remap.end()) {
            sheet.px[i] = it->second & 255; sheet.px[i + 1] = (it->second >> 8) & 255; sheet.px[i + 2] = (it->second >> 16) & 255;
        }
    }
    return true;
}

bool followsColourOrder(const Image& im) {
    const int ts = im.tile();
    if (ts <= 0 || im.h < ts * 4) return false;
    double meanHue[3];
    for (int block = 0; block < 3; ++block) {
        double sx = 0, sy = 0;
        for (int r = 0; r < 4; ++r)
            for (int c = 0; c < 5; ++c) {
                const int t = r * 16 + block * 5 + c;
                for (int y = 0; y < ts; ++y)
                    for (int x = 0; x < ts; ++x) {
                        const uint32_t p = tilePixel(im, t, x, y);
                        if (!opaque(p)) continue;
                        const double R = (p & 255) / 255.0, G = ((p >> 8) & 255) / 255.0, B = ((p >> 16) & 255) / 255.0;
                        const double mx = std::max({R, G, B}), mn = std::min({R, G, B});
                        if (mx - mn < 0.25) continue;  // grey-ish pixels carry no hue
                        double h;
                        if (mx == R) h = std::fmod((G - B) / (mx - mn) + 6.0, 6.0);
                        else if (mx == G) h = (B - R) / (mx - mn) + 2.0;
                        else h = (R - G) / (mx - mn) + 4.0;
                        const double rad = h * 60.0 * 3.14159265358979 / 180.0;
                        sx += std::cos(rad); sy += std::sin(rad);
                    }
            }
        if (sx == 0 && sy == 0) return false;
        double h = std::atan2(sy, sx) * 180.0 / 3.14159265358979;
        if (h < 0) h += 360.0;
        meanHue[block] = h;
    }
    const bool orange = meanHue[0] <= 70.0 || meanHue[0] >= 350.0;
    const bool blue = meanHue[1] >= 170.0 && meanHue[1] <= 290.0;
    const bool red = meanHue[2] >= 290.0 || meanHue[2] <= 25.0;
    return orange && blue && red;
}

}  // namespace pipegen
