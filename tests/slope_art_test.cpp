// Slope art generated from the theme's own ground tiles (ours, Inferred; engine/assets/SlopeArt).
// Run: build/mvr_slope_art_tests                                   (synthetic sheets, no data needed)
//      build/mvr_slope_art_tests --sheet <out folder> <data folder>...   also writes contact sheets + a legend
//      build/mvr_slope_art_tests --all <data folder>...                  prints the detected kind of every tile sheet
// The contact sheets contain original theme art: keep them local (build/, scratch).
#define SDL_MAIN_HANDLED
#include <SDL.h>
#include <SDL_image.h>
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <map>
#include <set>
#include <string>
#include <vector>
#include "engine/assets/SlopeArt.h"
#include "engine/platform/Vfs.h"

using namespace mvr;
using namespace mvr::slopeart;
namespace fs = std::filesystem;

static int failures = 0;
#define CHECK(cond, what)                                                                    \
    do {                                                                                     \
        if (cond) std::printf("ok:   %s\n", what);                                           \
        else { std::printf("FAIL: %s (%s:%d)\n", what, __FILE__, __LINE__); ++failures; }      \
    } while (0)

// A 256-tile sheet at `scale` with a ground top (id 194) and interior (ids 196-198).
// layered: the top tile has `strip` rows of a green layer over the fill; plain: the top tile is the fill itself.
static Image syntheticSheet(int scale, bool layered, int strip) {
    Image im;
    im.w = im.h = 16 * 16 * scale;
    im.px.assign(static_cast<size_t>(im.w) * im.h * 4, 0);
    const int ts = 16 * scale;
    auto fillPx = [](int x, int y, uint8_t* p) {  // brown with a pattern, so stretching would show
        const bool dark = ((x / 2 + y / 2) % 3) == 0;
        p[0] = dark ? 110 : 160; p[1] = dark ? 70 : 100; p[2] = dark ? 30 : 50; p[3] = 255;
    };
    for (int id : {194, 196, 197, 198})
        for (int y = 0; y < ts; ++y)
            for (int x = 0; x < ts; ++x) {
                uint8_t* p = im.at((id % 16) * ts + x, (id / 16) * ts + y);
                fillPx(x, y, p);
                if (id == 194 && layered && y < strip * scale) { p[0] = 40; p[1] = 190 - y; p[2] = 40; }
            }
    return im;
}

static void unitTests() {
    for (int scale : {1, 2}) {
        const Image lay = syntheticSheet(scale, true, 4);
        const Analysis al = analyse(lay, scale);
        CHECK(al.kind == Kind::Layered && al.topRows == 4, scale == 1 ? "A grass strip over a dirt fill is Layered (4 rows)" : "Same at @2x (rows in 1x pixels)");
        const Image plain = syntheticSheet(scale, false, 0);
        CHECK(analyse(plain, scale).kind == Kind::Plain, scale == 1 ? "A ground tile like its fill is Plain" : "Same at @2x");

        const int ts = 16 * scale;
        const Image sh = makeSheet(lay, scale, al);
        CHECK(sh.w == ts * 6 && sh.h == ts * 2, "Six slope tiles in a row, a spill row under them");
        // 45 deg "/" (slope 0): column c has its surface at row 15 - c (centre sample); above it nothing, then the strip
        // hangs from the surface, then the fill's pixels at the same place as in the fill tile.
        bool shape = true, strip = true, fill = true, above = true;
        for (int c = 0; c < ts; ++c) {
            const int h = surfaceRow(0, c, scale);
            for (int y = 0; y < ts; ++y) {
                const uint8_t* p = sh.at(c, y);
                if (y < h) { above = above && p[3] == 0; continue; }
                shape = shape && p[3] == 255;
                if (y - h < 4 * scale) strip = strip && p[0] == 40;  // green
                else {
                    const uint8_t* f = lay.at((197 % 16) * ts + c, (197 / 16) * ts + y);
                    fill = fill && std::memcmp(p, f, 4) == 0;
                }
            }
        }
        CHECK(above && shape, "Nothing above the slope line, opaque below it");
        CHECK(strip, "The top layer hangs from the slope line");
        CHECK(fill, "The fill below the top layer is the fill tile's own pixels, unshifted");

        // Spill: the top layer's rows past the tile bottom continue in the row under the slope tile.
        bool spill = true, noSpill = true;
        for (int c = 0; c < ts; ++c) {
            const int h = surfaceRow(0, c, scale);
            for (int y = 0; y < ts; ++y) {
                const uint8_t* p = sh.at(c, ts + y);
                if (ts + y < h + 4 * scale) spill = spill && p[3] == 255 && p[0] == 40;
                else noSpill = noSpill && p[3] == 0;
            }
        }
        CHECK(spill && noSpill, "Layered: the part of the top layer past the tile bottom spills into the cell below");
        const Analysis ap = analyse(plain, scale);
        const Image shp = makeSheet(plain, scale, ap);
        bool shaved = true;
        for (int s = 0; s < 6; ++s)
            for (int c = 0; c < ts; ++c)
                for (int y = surfaceRow(s, c, scale); y < ts; ++y)
                    shaved = shaved && std::memcmp(shp.at(s * ts + c, y), plain.at((194 % 16) * ts + c, (194 / 16) * ts + y), 4) == 0;
        CHECK(shaved, "Plain: the ground tile is cut along the diagonal, pixels where they were");
    }
    // The gentle halves meet: right edge of "/" low (slope 2) = left edge of "/" high (slope 3), same for "\".
    CHECK(surfaceRow(2, 15) <= 9 && surfaceRow(3, 0) >= 7, "Gentle slope halves meet at the join (/)");
    CHECK(surfaceRow(4, 15) >= 7 && surfaceRow(5, 0) <= 9, "Gentle slope halves meet at the join (\\)");
    CHECK(surfaceRow(0, 0) == 15 && surfaceRow(0, 15) == 0 && surfaceRow(1, 0) == 0 && surfaceRow(1, 15) == 15, "45 deg: one pixel per column");
    Analysis o;
    CHECK(!overrideFor("NoSuchStyle__TileOverworld", o), "No override for an unlisted theme");
}

// ---- contact sheets ----

static Image loadImage(const std::string& path) {
    Image im;
    SDL_Surface* raw = vfs::loadSurface(path);
    if (!raw) return im;
    SDL_Surface* s = SDL_ConvertSurfaceFormat(raw, SDL_PIXELFORMAT_RGBA32, 0);
    SDL_FreeSurface(raw);
    if (!s) return im;
    im.w = s->w;
    im.h = s->h;
    im.px.resize(static_cast<size_t>(s->w) * s->h * 4);
    for (int y = 0; y < s->h; ++y) std::memcpy(&im.px[static_cast<size_t>(y) * s->w * 4], static_cast<uint8_t*>(s->pixels) + y * s->pitch, static_cast<size_t>(s->w) * 4);
    SDL_FreeSurface(s);
    return im;
}

static void blit(const Image& src, int sx, int sy, int w, int h, Image& dst, int dx, int dy) {
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            const uint8_t* p = src.at(sx + x, sy + y);
            if (p[3] == 0 || dx + x < 0 || dy + y < 0 || dx + x >= dst.w || dy + y >= dst.h) continue;
            std::copy(p, p + 4, dst.at(dx + x, dy + y));
        }
}

// A little landscape: flat, 45 up, plateau, 45 down, flat, gentle up, plateau, gentle down, flat (24 x 5 tiles).
static Image scene(const Image& sheet, const Image& slopes) {
    const int T = 16;
    Image im;
    im.w = 24 * T;
    im.h = 5 * T;
    im.px.assign(static_cast<size_t>(im.w) * im.h * 4, 0);
    for (int i = 0; i < im.w * im.h; ++i) { im.px[i * 4] = 92; im.px[i * 4 + 1] = 148; im.px[i * 4 + 2] = 252; im.px[i * 4 + 3] = 255; }
    auto tile = [&](int id, int x, int y) { blit(sheet, (id % 16) * T, (id / 16) * T, T, T, im, x * T, y * T); };
    auto slope = [&](int s, int x, int y) {
        blit(slopes, s * T, 0, T, T, im, x * T, y * T);
        blit(slopes, s * T, T, T, T, im, x * T, (y + 1) * T);  // the top layer's spill into the cell below
    };
    for (int x = 0; x < 24; ++x) { tile(kTopTile, x, 3); tile(kFillTile, x, 4); }
    auto plateau = [&](int x0, int x1, int row) {
        for (int x = x0; x <= x1; ++x) {
            for (int y = row + 1; y <= 3; ++y) tile(kFillTile, x, y);
            tile(kTopTile, x, row);
        }
    };
    tile(kFillTile, 4, 3); slope(0, 4, 2);               // 45 up
    plateau(5, 7, 2);
    tile(kFillTile, 8, 3); slope(1, 8, 2);               // 45 down
    tile(kFillTile, 12, 3); slope(2, 12, 2); tile(kFillTile, 13, 3); slope(3, 13, 2);  // gentle up
    plateau(14, 16, 2);
    tile(kFillTile, 17, 3); slope(4, 17, 2); tile(kFillTile, 18, 3); slope(5, 18, 2);  // gentle down
    return im;
}

static bool savePng(const Image& im, int zoom, const std::string& path) {
    SDL_Surface* s = SDL_CreateRGBSurfaceWithFormat(0, im.w * zoom, im.h * zoom, 32, SDL_PIXELFORMAT_RGBA32);
    if (!s) return false;
    for (int y = 0; y < im.h * zoom; ++y)
        for (int x = 0; x < im.w * zoom; ++x)
            std::memcpy(static_cast<uint8_t*>(s->pixels) + y * s->pitch + x * 4, im.at(x / zoom, y / zoom), 4);
    const bool ok = IMG_SavePNG(s, path.c_str()) == 0;
    SDL_FreeSurface(s);
    return ok;
}

struct Pick { std::string style, image, path; };

// Every style's tile sheets, newest data folder first (the first folder that has the file wins).
static std::map<std::string, std::map<std::string, std::string>> findSheets(const std::vector<std::string>& dirs) {
    std::map<std::string, std::map<std::string, std::string>> out;  // style -> image -> path
    for (const std::string& d : dirs) {
        const fs::path themes = fs::path(d) / "Resources" / "GameThemes";
        if (!fs::exists(themes)) continue;
        for (const auto& st : fs::directory_iterator(themes)) {
            if (!st.is_directory()) continue;
            const fs::path sprite = st.path() / "Sprite";
            if (!fs::exists(sprite)) continue;
            for (const auto& f : fs::directory_iterator(sprite)) {
                const std::string n = f.path().filename().string();
                if (n.rfind("Tile", 0) != 0 || f.path().extension() != ".png" || n.find("@2x") != std::string::npos) continue;
                out[st.path().filename().string()].emplace(f.path().stem().string(), f.path().string());
            }
        }
    }
    return out;
}

static int contactSheets(const std::string& outDir, const std::vector<std::string>& dirs) {
    const auto sheets = findSheets(dirs);
    // One TileOverworld per style, then a few other themes of the styles with the most variety.
    std::vector<Pick> picks;
    for (const auto& [style, images] : sheets) {
        auto it = images.find("TileOverworld");
        if (it == images.end()) it = images.begin();
        picks.push_back({style, it->first, it->second});
    }
    for (const char* extra : {"TileSnow", "TileUnderground", "TileCastle", "TileDesert", "TileIceCave", "TileForest"})
        for (const char* style : {"SMW", "NSMB", "SMB3", "SMB1", "SMB1E", "NSMBWii"}) {
            const auto s = sheets.find(style);
            if (s == sheets.end()) continue;
            const auto it = s->second.find(extra);
            if (it != s->second.end()) { picks.push_back({style, it->first, it->second}); break; }
        }
    fs::create_directories(outDir);
    FILE* legend = std::fopen((fs::path(outDir) / "legend.txt").string().c_str(), "w");
    const size_t perSheet = 16;
    int sheetNo = 0;
    std::map<Kind, int> counts;
    for (size_t base = 0; base < picks.size(); base += perSheet) {
        const size_t n = std::min(perSheet, picks.size() - base);
        const int zoom = 2, cols = 2, cw = 24 * 16 + 8, ch = 5 * 16 + 8;
        Image page;
        page.w = cols * cw;
        page.h = static_cast<int>((n + cols - 1) / cols) * ch;
        page.px.assign(static_cast<size_t>(page.w) * page.h * 4, 0);
        for (int i = 0; i < page.w * page.h; ++i) { page.px[i * 4] = 24; page.px[i * 4 + 1] = 24; page.px[i * 4 + 2] = 24; page.px[i * 4 + 3] = 255; }
        for (size_t k = 0; k < n; ++k) {
            const Pick& p = picks[base + k];
            const Image sheet = loadImage(p.path);
            Analysis a = analyse(sheet, 1);
            overrideFor(p.style + "__" + p.image, a);
            ++counts[a.kind];
            const Image sl = makeSheet(sheet, 1, a);
            const Image sc = scene(sheet, sl);
            blit(sc, 0, 0, sc.w, sc.h, page, static_cast<int>(k % cols) * cw + 4, static_cast<int>(k / cols) * ch + 4);
            if (legend) std::fprintf(legend, "sheet %d pos %zu: %s / %s  -> %s%s\n", sheetNo + 1, k + 1, p.style.c_str(), p.image.c_str(),
                                     a.kind == Kind::Layered ? "Layered, top rows " : "Plain", a.kind == Kind::Layered ? std::to_string(a.topRows).c_str() : "");
        }
        const std::string path = (fs::path(outDir) / ("slopes_" + std::to_string(++sheetNo) + ".png")).string();
        savePng(page, zoom, path);
        std::printf("wrote %s\n", path.c_str());
    }
    if (legend) std::fclose(legend);
    std::printf("%zu themes: %d Layered, %d Plain (legend.txt next to the sheets)\n", picks.size(), counts[Kind::Layered], counts[Kind::Plain]);
    return 0;
}

static int listAll(const std::vector<std::string>& dirs) {
    int layered = 0, plain = 0;
    for (const auto& [style, images] : findSheets(dirs))
        for (const auto& [image, path] : images) {
            const Image sheet = loadImage(path);
            Analysis a = analyse(sheet, 1);
            overrideFor(style + "__" + image, a);
            (a.kind == Kind::Layered ? layered : plain)++;
            std::printf("%s / %s: %s %d (rows %d, below %.2f)\n", style.c_str(), image.c_str(), a.kind == Kind::Layered ? "Layered" : "Plain", a.topRows, a.measuredRows, a.fillShareBelow);
        }
    std::printf("%d Layered, %d Plain\n", layered, plain);
    return 0;
}

int main(int argc, char** argv) {
    SDL_Init(0);
    IMG_Init(IMG_INIT_PNG);
    if (argc >= 4 && std::string(argv[1]) == "--sheet") return contactSheets(argv[2], std::vector<std::string>(argv + 3, argv + argc));
    if (argc >= 3 && std::string(argv[1]) == "--all") return listAll(std::vector<std::string>(argv + 2, argv + argc));
    unitTests();
    std::printf(failures ? "%d check(s) FAILED\n" : "all checks passed\n", failures);
    return failures ? 1 : 0;
}
