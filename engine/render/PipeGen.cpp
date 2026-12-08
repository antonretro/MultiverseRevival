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
int distinctColours(const Image& im, const std::vector<int>& tiles) {
    std::map<uint32_t, int> seen;
    const int ts = im.tile();
    for (int t : tiles) {
        if (!tileOk(im, t)) continue;
        for (int y = 0; y < ts; ++y)
            for (int x = 0; x < ts; ++x) {
                const uint32_t c = tilePixel(im, t, x, y);
                if (opaque(c)) seen[c | 0xFF000000u] = 0;
            }
    }
    return static_cast<int>(seen.size());
}
// Coverage (0..1) of the horizontal pipe's end at a pixel of a crossing piece (ts wide, 2 * ts tall: both cells of the pipe), for a run
// entering from the LEFT edge: the horizontal body runs from x = 0 to a rounded end about 45% across, the vertical body shows on the
// right. `fromRight` mirrors it (the run entering from the right edge). 4x4 samples; x / y outside the piece cover nothing.
double collarCover(int x, int y, int ts, bool fromRight) {
    if (x < 0 || y < 0 || x >= ts || y >= ts * 2) return 0;
    int in = 0;
    for (int j = 0; j < 4; ++j)
        for (int i = 0; i < 4; ++i) {
            double sx = x + (i + 0.5) / 4;
            const double sy = y + (j + 0.5) / 4;
            if (fromRight) sx = ts - sx;
            const double u = std::clamp((sy - ts) / ts, -1.0, 1.0);  // -1 .. 1 down the two cells
            if (sx <= ts * 0.40 + ts * 0.14 * std::sqrt(std::max(0.0, 1 - u * u))) ++in;
        }
    return in / 16.0;
}
uint32_t shade(uint32_t c, double f) {
    auto ch = [&](int s) { return static_cast<uint32_t>(std::clamp(static_cast<int>(((c >> s) & 255) * f), 0, 255)); };
    return ch(0) | ch(8) << 8 | ch(16) << 16 | (c & 0xFF000000u);
}
uint32_t mix(uint32_t a, uint32_t b, double t) {
    auto ch = [&](int s) { return static_cast<uint32_t>(((a >> s) & 255) * (1 - t) + ((b >> s) & 255) * t + 0.5); };
    return ch(0) | ch(8) << 8 | ch(16) << 16 | 0xFF000000u;
}
struct Hsl { double h, s, l; };  // h in degrees
Hsl toHsl(uint32_t c) {
    const double R = (c & 255) / 255.0, G = ((c >> 8) & 255) / 255.0, B = ((c >> 16) & 255) / 255.0;
    const double mx = std::max({R, G, B}), mn = std::min({R, G, B}), l = (mx + mn) / 2, d = mx - mn;
    double h = 0, s = 0;
    if (d > 1e-9) {
        s = d / (1 - std::abs(2 * l - 1));
        if (mx == R) h = std::fmod((G - B) / d + 6.0, 6.0);
        else if (mx == G) h = (B - R) / d + 2.0;
        else h = (R - G) / d + 4.0;
        h *= 60.0;
    }
    return {h, s, l};
}
uint32_t fromHsl(Hsl v) {
    const double c = (1 - std::abs(2 * v.l - 1)) * v.s, hp = std::fmod(v.h, 360.0) / 60.0;
    const double x = c * (1 - std::abs(std::fmod(hp, 2.0) - 1)), m = v.l - c / 2;
    double r = 0, g = 0, b = 0;
    if (hp < 1) { r = c; g = x; } else if (hp < 2) { r = x; g = c; } else if (hp < 3) { g = c; b = x; }
    else if (hp < 4) { g = x; b = c; } else if (hp < 5) { r = x; b = c; } else { r = c; b = x; }
    auto ch = [&](double q) { return static_cast<uint32_t>(std::clamp(static_cast<int>((q + m) * 255 + 0.5), 0, 255)); };
    return ch(r) | ch(g) << 8 | ch(b) << 16 | 0xFF000000u;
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
    // Two separate pieces, as in the original (each one is a 1 x 2 cell pair at the end of a run): column 1 (tiles 143 / 159) is the
    // body-LEFT cell where a run enters from the left, column 0 (142 / 158) the body-RIGHT cell where a run enters from the right
    // (its mirror). Each is the vertical pipe's own body cell with the horizontal pipe's rounded end over the entry side; the other
    // side is the vertical body untouched, so nothing dark is ever filled in where the vertical pipe should show.
    // A smooth (HD / gradient) sheet repeats the horizontal body's middle column (a straight cylinder: no tile-edge wrap) and
    // anti-aliases the end with a soft dark outline; a pixel-art sheet keeps hard pixels and its own rim colour.
    const bool smooth = distinctColours(sheet, {12, 28, 30, 31}) > 24;
    for (int piece = 0; piece < 2; ++piece) {
        const bool fromRight = piece == 0;  // column 0 = right-entry
        const int baseTile = fromRight ? 31 : 30;
        for (int y = 0; y < ts * 2; ++y)
            for (int x = 0; x < ts; ++x) {
                const int row = y / ts;
                const uint32_t base = tilePixel(sheet, baseTile, x, y % ts);
                const double cov = collarCover(x, y, ts, fromRight);
                const int nx = fromRight ? x - 1 : x + 1;  // the neighbour on the end's side
                uint32_t c = base;
                if (cov > 0) {
                    const uint32_t fill = tilePixel(sheet, row == 0 ? 12 : 28, smooth ? ts / 2 : x, y % ts);
                    if (opaque(fill)) {
                        if (smooth) {
                            const bool edge = cov < 1 || collarCover(nx, y, ts, fromRight) < 1;
                            c = mix(base, edge ? shade(fill, 0.55) : fill, cov);
                        } else if (cov >= 0.5) {
                            c = collarCover(nx, y, ts, fromRight) < 0.5 ? rim : fill;
                        }
                    }
                }
                const int tile = kCrossTiles[row * 2 + (fromRight ? 0 : 1)];
                setPixel(sheet, (tile % 16) * ts + x, (tile / 16) * ts + y % ts, c);
            }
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
    // A smooth sheet (many shades: HD / gradient art) is shifted in hue and saturation instead, keeping every pixel's own lightness
    // gradient, so it is not squashed into the few flat bands of the Pipe.png's ramp. The target hue / saturation / lightness are the
    // mean of the ramp's saturated colours; the source's saturation and lightness are rescaled around their own means.
    if (hist.size() > 40) {
        double sx = 0, sy = 0, tS = 0, tL = 0, tN = 0;
        for (uint32_t c : to) {
            const Hsl v = toHsl(c);
            if (v.s < 0.35) continue;
            const double rad = v.h * 3.14159265358979 / 180.0;
            sx += std::cos(rad) * v.s; sy += std::sin(rad) * v.s; tS += v.s; tL += v.l; tN += 1;
        }
        double sS = 0, sL = 0, sN = 0;
        for (const auto& kv : hist) {
            const Hsl v = toHsl(kv.first);
            if (v.s < 0.2) continue;
            sS += v.s * kv.second; sL += v.l * kv.second; sN += kv.second;
        }
        if (tN > 0 && sN > 0) {
            double th = std::atan2(sy, sx) * 180.0 / 3.14159265358979;
            if (th < 0) th += 360.0;
            tS /= tN; tL /= tN; sS /= sN; sL /= sN;
            std::map<uint32_t, uint32_t> shift;
            for (const auto& kv : hist) {
                Hsl v = toHsl(kv.first);
                if (v.s >= 0.2) {
                    v.h = th;
                    v.s = std::clamp(v.s * tS / std::max(sS, 0.05), 0.0, 1.0);
                    v.l = std::clamp(v.l + (tL - sL) * 0.6, 0.0, 1.0);
                    shift[kv.first] = fromHsl(v);
                }
            }
            for (size_t i = 0; i + 3 < sheet.px.size(); i += 4) {
                if (sheet.px[i + 3] <= 8) continue;
                const uint32_t c = static_cast<uint32_t>(sheet.px[i]) | static_cast<uint32_t>(sheet.px[i + 1]) << 8 | static_cast<uint32_t>(sheet.px[i + 2]) << 16 | 0xFF000000u;
                if (auto it = shift.find(c); it != shift.end()) {
                    sheet.px[i] = it->second & 255; sheet.px[i + 1] = (it->second >> 8) & 255; sheet.px[i + 2] = (it->second >> 16) & 255;
                }
            }
            return true;
        }
    }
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
