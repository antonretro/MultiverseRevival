// GPU texture size limit (row 41, ours): Android GLES boxes stop at 4096 / 2048 px, and the NSMBWii / NSMBU layer
// pictures are up to 12238 px wide. A picture over the limit is stored smaller but keeps its file's size as its logical
// size, so every rect stays in file pixels. This forces a small limit (setMaxTextureSizeOverride) on the software
// renderer and checks that the right part of each sheet lands on screen:
//   * a 600x200 sheet stored at 256 px: each 200x200 cell draws its own colour, the whole sheet keeps its layout;
//   * textureSize reports the file's size, SDL_QueryTexture the stored one;
//   * an @2x partner over the limit (also shrunk) still draws the asked-for cell;
//   * the partner takes the 1x picture's colour mod (row 3: the derived Marimba Block's tint in HD styles);
//   * adjacent cells of a shrunk sheet tile edge to edge and never bleed into each other (review);
//   * an RGB-only 1x picture (blend NONE) does not take away its @2x partner's transparency (review).
// Pictures are generated here (plain colour cells); nothing from the game's data.
// Run: build/mvr_texture_limit_tests   (exit code 0 = all passed)
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <vector>
#define SDL_MAIN_HANDLED  // plain console main(), no SDL2main
#include <SDL.h>
#include <SDL_image.h>
#include "engine/render/TextureCache.h"

using namespace mvr;
namespace fs = std::filesystem;

static int failures = 0;
static void check(bool ok, const std::string& what) {
    if (!ok) { ++failures; std::printf("FAIL %s\n", what.c_str()); }
    else std::printf("ok   %s\n", what.c_str());
}

namespace {
struct Rgb { int r, g, b; };

// A sheet of side-by-side square cells, one solid colour each, saved as a PNG where TextureCache looks.
bool writeSheet(const fs::path& file, int cell, const std::vector<Rgb>& colours) {
    SDL_Surface* s = SDL_CreateRGBSurfaceWithFormat(0, cell * static_cast<int>(colours.size()), cell, 32, SDL_PIXELFORMAT_ARGB8888);
    if (!s) return false;
    for (size_t i = 0; i < colours.size(); ++i) {
        const SDL_Rect r{static_cast<int>(i) * cell, 0, cell, cell};
        SDL_FillRect(s, &r, SDL_MapRGBA(s->format, static_cast<Uint8>(colours[i].r), static_cast<Uint8>(colours[i].g),
                                        static_cast<Uint8>(colours[i].b), 255));
    }
    const bool ok = IMG_SavePNG(s, file.string().c_str()) == 0;
    SDL_FreeSurface(s);
    return ok;
}

Rgb pixelAt(SDL_Renderer* r, int x, int y) {
    Uint32 p = 0;
    const SDL_Rect one{x, y, 1, 1};
    SDL_RenderReadPixels(r, &one, SDL_PIXELFORMAT_ARGB8888, &p, 4);
    return {static_cast<int>((p >> 16) & 255), static_cast<int>((p >> 8) & 255), static_cast<int>(p & 255)};
}

bool near(Rgb a, Rgb b) { return std::abs(a.r - b.r) <= 8 && std::abs(a.g - b.g) <= 8 && std::abs(a.b - b.b) <= 8; }

std::string str(Rgb c) { return "(" + std::to_string(c.r) + "," + std::to_string(c.g) + "," + std::to_string(c.b) + ")"; }

void clear(SDL_Renderer* r) {
    SDL_SetRenderDrawColor(r, 0, 0, 0, 255);
    SDL_RenderClear(r);
}
}  // namespace

int main() {
    SDL_SetMainReady();
    if (SDL_Init(0) != 0) { std::printf("SDL_Init: %s\n", SDL_GetError()); return 1; }
    const fs::path dir = fs::temp_directory_path() / "mvr_texture_limit_test";
    std::error_code ec;
    fs::create_directories(dir, ec);
    const Rgb red{255, 0, 0}, green{0, 255, 0}, blue{0, 0, 255}, white{255, 255, 255}, yellow{255, 255, 0};
    if (!writeSheet(dir / "BigSheet.png", 200, {red, green, blue}) || !writeSheet(dir / "Pair.png", 32, {red, green}) ||
        !writeSheet(dir / "Pair@2x.png", 64, {yellow, white})) {
        std::printf("could not write the test pictures in %s\n", dir.string().c_str());
        return 1;
    }
    SDL_Surface* screen = SDL_CreateRGBSurfaceWithFormat(0, 128, 64, 32, SDL_PIXELFORMAT_ARGB8888);
    SDL_Renderer* r = screen ? SDL_CreateSoftwareRenderer(screen) : nullptr;
    if (!r) { std::printf("software renderer: %s\n", SDL_GetError()); return 1; }

    {
        setMaxTextureSizeOverride(256);
        check(maxTextureSize(r) == 256, "the override sets the limit");
        TextureCache cache(r);
        cache.setSearchPaths({dir.string()});
        SDL_Texture* tex = cache.get("BigSheet");
        check(tex != nullptr, "a 600x200 sheet over a 256 px limit still loads");
        int lw = 0, lh = 0, rw = 0, rh = 0;
        textureSize(tex, &lw, &lh);
        SDL_QueryTexture(tex, nullptr, nullptr, &rw, &rh);
        check(lw == 600 && lh == 200, "textureSize keeps the file's size (" + std::to_string(lw) + "x" + std::to_string(lh) + ")");
        check(rw <= 256 && rh <= 256 && textureShrunk(tex), "the stored picture fits the limit (" + std::to_string(rw) + "x" + std::to_string(rh) + ")");
        setWorldHdScale(1);
        const Rgb want[] = {red, green, blue};
        for (int cell = 0; cell < 3; ++cell) {
            clear(r);
            const SDL_Rect src{cell * 200, 0, 200, 200}, dst{0, 0, 32, 32};
            drawTexture(r, tex, &src, &dst);
            const Rgb got = pixelAt(r, 16, 16);
            check(near(got, want[cell]), "cell " + std::to_string(cell) + " draws its own colour " + str(want[cell]) + ", got " + str(got));
            clear(r);
            drawTextureEx(r, tex, &src, &dst, 0, 0);
            check(near(pixelAt(r, 16, 16), want[cell]), "drawTextureEx: cell " + std::to_string(cell));
            clear(r);
            drawUiPicture(r, tex, &src, &dst, false);
            check(near(pixelAt(r, 16, 16), want[cell]), "drawUiPicture: cell " + std::to_string(cell));
        }
        clear(r);
        const SDL_Rect whole{0, 0, 120, 40};
        drawTexture(r, tex, nullptr, &whole);  // the whole sheet keeps its layout: red | green | blue
        check(near(pixelAt(r, 20, 20), red) && near(pixelAt(r, 60, 20), green) && near(pixelAt(r, 100, 20), blue),
              "the whole sheet keeps its three cells in order");
    }
    {
        // Review: adjacent cells of a shrunk sheet tile exactly (no seam, no overlap) for many sheet / limit sizes.
        // Rounding x and w separately (the first version) left 1 px gaps or overlaps (counted for comparison).
        int bad = 0, oldBad = 0;
        for (int cell : {16, 30, 37, 200})
            for (int limit : {100, 256, 333, 1000}) {
                const int W = cell * 7;
                if (W <= limit) continue;
                const double sx = static_cast<double>(limit) / W;
                int prevEnd = 0;
                for (int i = 0; i < 7; ++i) {
                    int x = 0, y = 0, w = 0, h = 0;
                    scaleRectEdges(i * cell, 0, cell, cell, sx, sx, x, y, w, h);
                    if (x != prevEnd) ++bad;
                    prevEnd = x + w;
                    if (i > 0 && std::lround(i * cell * sx) != std::lround((i - 1) * cell * sx) + std::lround(cell * sx)) ++oldBad;
                }
                if (prevEnd != limit) ++bad;
            }
        check(bad == 0, "shrunk cells tile edge to edge (" + std::to_string(bad) + " seams / overlaps; separate rounding had " +
                            std::to_string(oldBad) + ")");

        // Drawn: 7 alternating red / blue 30 px cells (210 px) stored at 100 px. Every drawn column of a cell is its own
        // colour (closer to it than to the neighbour's).
        if (!writeSheet(dir / "Stripes.png", 30, {red, blue, red, blue, red, blue, red})) ++failures;
        setMaxTextureSizeOverride(100);
        TextureCache cache(r);
        cache.setSearchPaths({dir.string()});
        SDL_Texture* tex = cache.get("Stripes");
        int rw = 0, rh = 0;
        if (tex) SDL_QueryTexture(tex, nullptr, nullptr, &rw, &rh);
        int bleed = 0;
        for (int i = 0; tex && i < 7; ++i) {
            int x = 0, y = 0, w = 0, h = 0;
            scaleRectEdges(i * 30, 0, 30, 30, static_cast<double>(rw) / 210, static_cast<double>(rh) / 30, x, y, w, h);
            clear(r);
            const SDL_Rect src{i * 30, 0, 30, 30}, dst{0, 0, w * 4, 8};
            drawTexture(r, tex, &src, &dst);
            const bool ownRed = i % 2 == 0;
            for (int px = 0; px < w * 4; ++px) {
                const Rgb c = pixelAt(r, px, 4);
                if (ownRed ? c.r <= c.b : c.b <= c.r) ++bleed;
            }
        }
        check(tex && bleed == 0, "no drawn column of a shrunk cell shows its neighbour (" + std::to_string(bleed) + " bled)");
    }
    {
        setMaxTextureSizeOverride(100);  // Pair@2x.png is 128x64: stored at 100x50, Pair.png (64x32) fits
        TextureCache cache(r);
        cache.setHd(true);
        cache.setSearchPaths({dir.string()});
        SDL_Texture* tex = cache.get("Pair");
        check(tex && TextureCache::hasHdPartner(tex) && !textureShrunk(tex), "the @2x partner over the limit still loads");
        setWorldHdScale(2);
        clear(r);
        const SDL_Rect left{0, 0, 32, 32}, right{32, 0, 32, 32}, dst{0, 0, 32, 32};
        drawTexture(r, tex, &left, &dst);
        check(near(pixelAt(r, 16, 16), yellow), "HD: the first cell comes from the partner (yellow), got " + str(pixelAt(r, 16, 16)));
        clear(r);
        drawTexture(r, tex, &right, &dst);
        check(near(pixelAt(r, 16, 16), white), "HD: the second cell from the shrunk partner (white), got " + str(pixelAt(r, 16, 16)));
        // Row 3: a colour mod set on the 1x picture reaches the partner (white * red mod = red).
        SDL_SetTextureColorMod(tex, 255, 0, 0);
        clear(r);
        drawTexture(r, tex, &right, &dst);
        check(near(pixelAt(r, 16, 16), red), "HD: the partner takes the 1x colour mod (red), got " + str(pixelAt(r, 16, 16)));
        SDL_SetTextureColorMod(tex, 255, 255, 255);
        setWorldHdScale(1);
    }
    {
        // Review: a 1x PNG with no alpha channel loads as BLENDMODE_NONE; its @2x partner with alpha must stay transparent.
        setMaxTextureSizeOverride(0);
        bool wrote = false;
        if (SDL_Surface* s = SDL_CreateRGBSurfaceWithFormat(0, 16, 16, 24, SDL_PIXELFORMAT_RGB24)) {
            SDL_FillRect(s, nullptr, SDL_MapRGB(s->format, 255, 0, 0));
            wrote = IMG_SavePNG(s, (dir / "Opaque.png").string().c_str()) == 0;
            SDL_FreeSurface(s);
        }
        if (SDL_Surface* s = SDL_CreateRGBSurfaceWithFormat(0, 32, 32, 32, SDL_PIXELFORMAT_ARGB8888)) {
            SDL_FillRect(s, nullptr, SDL_MapRGBA(s->format, 0, 0, 0, 0));  // fully transparent
            wrote = wrote && IMG_SavePNG(s, (dir / "Opaque@2x.png").string().c_str()) == 0;
            SDL_FreeSurface(s);
        }
        TextureCache cache(r);
        cache.setHd(true);
        cache.setSearchPaths({dir.string()});
        SDL_Texture* tex = wrote ? cache.get("Opaque") : nullptr;
        // GPU renderers store an RGB-only PNG in an RGB format with blend NONE; the software renderer only has ARGB, so
        // set the mode such a renderer gives it.
        if (tex) SDL_SetTextureBlendMode(tex, SDL_BLENDMODE_NONE);
        SDL_BlendMode bm = SDL_BLENDMODE_BLEND;
        if (tex) SDL_GetTextureBlendMode(tex, &bm);
        setWorldHdScale(2);
        SDL_SetRenderDrawColor(r, 0, 255, 0, 255);
        SDL_RenderClear(r);
        const SDL_Rect src{0, 0, 16, 16}, dst{0, 0, 16, 16};
        if (tex) drawTexture(r, tex, &src, &dst);
        setWorldHdScale(1);
        check(tex && bm == SDL_BLENDMODE_NONE && TextureCache::hasHdPartner(tex) && near(pixelAt(r, 8, 8), green),
              "an RGB-only 1x picture's alpha partner stays transparent, got " + str(pixelAt(r, 8, 8)));
    }
    // N-30: a themed sheet drawn with a frame table skips the folders the caller's check rejects (another layout). Folder a
    // (Demo 2.1) has EnemyOverworld, b (Classic 2019, other layout) EnemySnow, c (a style's other copy, same layout) ItemSnow.
    // Tiles pass no check and still take any folder's Snow picture.
    {
        const fs::path a = dir / "a", b = dir / "b", c = dir / "c";
        for (const fs::path& d : {a, b, c}) fs::create_directories(d, ec);
        const bool wrote = writeSheet(a / "EnemyOverworld.png", 8, {red}) && writeSheet(b / "EnemySnow.png", 8, {blue}) &&
                           writeSheet(b / "TileSnow.png", 8, {blue}) && writeSheet(a / "TileOverworld.png", 8, {red}) &&
                           writeSheet(a / "ItemOverworld.png", 8, {red}) && writeSheet(c / "ItemSnow.png", 8, {blue});
        TextureCache cache(r);
        cache.setSearchPaths({a.string(), b.string(), c.string()});
        const std::vector<std::string> snow{"Snow"};
        const TextureCache::DirCheck notB = [&](const std::string& d) { return d != b.string(); };
        const std::string got = cache.findThemed("Enemy", snow, "Enemy", "", "a/Enemy", notB).image;
        check(wrote && got == "EnemyOverworld", "frame table: a folder with another layout is skipped (no 2019 EnemySnow), got " + got);
        check(cache.findThemed("Item", snow, "Item", "", "a/Item", notB).image == "ItemSnow",
              "frame table: a folder with the same layout still gives its ItemSnow");
        check(cache.findThemed("Tile", snow, "Tile").image == "TileSnow", "no check (tiles): a later folder's TileSnow is still found");
        check(cache.findThemed("Enemy", snow, "Enemy").image == "EnemySnow", "no check: the old answer (any folder's theme first)");
        const TextureCache::DirCheck none = [](const std::string&) { return false; };
        check(cache.findThemed("Enemy", snow, "Enemy", "", "none/Enemy", none).image == "EnemySnow",
              "no fitting folder has a picture (SMWE): the old answer, never an invisible sheet");
    }
    setMaxTextureSizeOverride(0);
    SDL_DestroyRenderer(r);
    SDL_FreeSurface(screen);
    fs::remove_all(dir, ec);
    SDL_Quit();
    std::printf(failures ? "%d FAILED\n" : "all passed\n", failures);
    return failures ? 1 : 0;
}
