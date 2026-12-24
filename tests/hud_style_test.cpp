// Per-style HUD snapshot test (Beta 5): renders every game style's HUD, Per game and Multiverse, and checks its art.
// Run: build/mvr_hud_style_tests <data folder>... [--out <dir>]   (exit code 0 = all passed)
// Data folders are given newest first, like data_folders.txt. For each style found in any of them:
//  - a style with its own Hud.sprite must draw from it (never the shared sheet, never another game's);
//  - a style without one draws from a same-game BaseTheme's sheet or the shared Multiverse one;
//  - both modes must put something on screen.
// Writes <out>/hud_styles_pergame.png and <out>/hud_styles_multiverse.png (every style's HUD, labelled) — the
// contact sheets for eyeballing. These pictures contain original art: keep them out of git.
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <set>
#include <string>
#include <vector>
#define SDL_MAIN_HANDLED  // plain console main(), no SDL2main
#include <SDL.h>
#include <SDL_image.h>
#include "engine/assets/Theme.h"
#include "engine/platform/Vfs.h"
#include "engine/render/TextureCache.h"
#include "engine/ui/BitmapFont.h"
#include "game/ui/StyleHud.h"

using namespace mvr;
namespace fs = std::filesystem;

static int failures = 0;
#define CHECK(cond, msg)                                                                         \
    do {                                                                                         \
        if (!(cond)) { std::printf("FAIL: %s\n", (msg).c_str()); ++failures; }                 \
    } while (0)

namespace {

int kW = Hud::kScreenW;  // --width N: 400 (3DS top), 416 (original), 427 (16:9 at 720p / 1080p)
constexpr int kH = Hud::kScreenH;

int changedPixels(SDL_Surface* s, Uint32 bg) {
    int n = 0;
    SDL_LockSurface(s);
    for (int y = 0; y < s->h; ++y) {
        const auto* row = reinterpret_cast<const Uint32*>(static_cast<const Uint8*>(s->pixels) + y * s->pitch);
        for (int x = 0; x < s->w; ++x) n += (row[x] | 0xFF000000u) != (bg | 0xFF000000u);
    }
    SDL_UnlockSurface(s);
    return n;
}

}  // namespace

int main(int argc, char** argv) {
    std::vector<std::string> roots;
    std::string outDir = "build";
    int outlineMode = 0;  // 0 Auto, 1 On, 2 Off
    for (int i = 1; i < argc; ++i) {
        const std::string a = argv[i];
        if (a == "--out" && i + 1 < argc) outDir = argv[++i];
        else if (a == "--width" && i + 1 < argc) kW = std::atoi(argv[++i]);
        else if (a == "--outline" && i + 1 < argc) outlineMode = std::atoi(argv[++i]);
        else roots.push_back(a);
    }
    if (roots.empty()) {
        std::printf("usage: mvr_hud_style_tests <data folder>... [--out dir]\n");
        return 2;
    }
    SDL_SetMainReady();
    if (SDL_Init(0) != 0) { std::printf("SDL_Init: %s\n", SDL_GetError()); return 1; }
    IMG_Init(IMG_INIT_PNG);
    for (const char* st : {"SMB", "SMAS", "SMBLL", "SML1"}) CHECK(!StyleHud::showsClearBanner(st), std::string("no clear text in ") + st);
    for (const char* st : {"SMB3", "SMW", "NSMBU", "Stickman"}) CHECK(StyleHud::showsClearBanner(st), std::string("clear text stays in ") + st);
    CHECK(Hud::fit("CommonExit", 6) == "Comm..", std::string("A long HUD name is cut with .. to its slot"));
    CHECK(Hud::fit("1-1", 6) == "1-1" && Hud::fit("abcdef", 6) == "abcdef", std::string("A name that fits is left alone"));
    CHECK(Hud::fit("[DEMO] A very long level name", 6).size() == 6 && Hud::fit("abc", 2) == "ab" && Hud::fit("abc", 0).empty(), std::string("fit never exceeds its slot"));
    {  // standard HUD layout check (packs whose Hud.sprite has other frame numbers fall back to the shared sheet)
        SpriteSheet s;
        s.frames.assign(44, SpriteFrame{0, 0, 7, 7, 0, 0});
        s.frames[27] = SpriteFrame{0, 0, 28, 28, 14, 28};
        CHECK(StyleHud::standardLayout(s), std::string("a 44-frame sheet with 7x7 digits and a 28x28 box is standard"));
        {  // reserve item centre = box centre: the 28x28 box anchored (14, 28) at (208, 40) spans y 12..40, middle (208, 26)
            int cx = 0, cy = 0;
            StyleHud::frameCenter(s.frames[27], 208, 40, cx, cy);
            CHECK(cx == 208 && cy == 26, std::string("the standard reserve box's middle is (W/2, 26)"));
            const SDL_Rect item{cx - 8, cy - 8, 16, 16};  // a 16x16 mushroom drawn centred there
            CHECK(item.x - 194 == 222 - (item.x + item.w) && item.y - 12 == 40 - (item.y + item.h),
                  std::string("a 16x16 item centred on it has equal margins on all four sides"));
            StyleHud::frameCenter(SpriteFrame{0, 0, 32, 30, 16, 30}, 208, 40, cx, cy);  // a pack's bigger box keeps its own middle
            CHECK(cx == 208 && cy == 25, std::string("a 32x30 pack box anchored at its bottom middle has its middle at y 25"));
        }
        SpriteSheet big = s;
        for (int k = 0; k < 10; ++k) big.frames[static_cast<size_t>(k)] = SpriteFrame{0, 0, 16, 15, 0, 7};
        CHECK(StyleHud::standardLayout(big), std::string("16x15 digits (NSMBU-sized) are still standard"));
        SpriteSheet few = s;
        few.frames.resize(20);
        CHECK(!StyleHud::standardLayout(few), std::string("a sheet with too few frames is not standard"));
        SpriteSheet odd = s;
        odd.frames[3] = SpriteFrame{0, 0, 30, 7, 0, 0};
        CHECK(!StyleHud::standardLayout(odd), std::string("digits of different sizes are not standard"));
    }

    // Every style in every folder, in first-seen order.
    std::vector<std::string> styles;
    std::set<std::string> seen;
    std::vector<std::string> sharedDirs;
    for (const auto& root : roots) {
        const fs::path shared = fs::path(root) / "Resources" / "Sprite";
        if (vfs::exists(shared / "Hud.sprite")) sharedDirs.push_back(shared.string());
        std::error_code ec;
        for (const auto& e : fs::directory_iterator(fs::path(root) / "Resources" / "GameThemes", ec))
            if (e.is_directory() && seen.insert(e.path().filename().string()).second) styles.push_back(e.path().filename().string());
    }
    if (sharedDirs.empty()) { std::printf("no Resources/Sprite/Hud.sprite in the data folders\n"); return 1; }

    SDL_Surface* frame = SDL_CreateRGBSurfaceWithFormat(0, kW, kH, 32, SDL_PIXELFORMAT_ARGB8888);
    SDL_Renderer* r = SDL_CreateSoftwareRenderer(frame);
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
    {  // everything that owns textures of `r` lives in this block: it is destroyed before the renderer below
    TextureCache sharedTex(r);
    sharedTex.setSearchPaths(sharedDirs);
    const Hud shared = Hud::load(sharedDirs.front());
    const BitmapFont font = BitmapFont::load(sharedDirs.front());

    constexpr int kCols = 3, kLabelH = 12;
    const int rows = (static_cast<int>(styles.size()) + kCols - 1) / kCols;
    SDL_Surface* sheets[2];
    for (auto& s : sheets) {
        s = SDL_CreateRGBSurfaceWithFormat(0, kCols * (kW + 4), rows * (kH + kLabelH + 4), 32, SDL_PIXELFORMAT_ARGB8888);
        SDL_FillRect(s, nullptr, 0xFF202020);
    }

    HudValues v;
    v.lives = 3; v.coins = 12; v.score = 1200; v.time = 300; v.worldName = "1-1"; v.pMeter = 30;
    int ownSheets = 0;
    for (size_t i = 0; i < styles.size(); ++i) {
        const std::string& style = styles[i];
        StyleHud hud;
        hud.setShared(&shared, &sharedTex);
        hud.configure(r, roots, style);
        hud.setOutlineMode(outlineMode);

        // Expectations from the data itself.
        std::string ownDir, base;
        int bg = 0x708BFF;
        for (const auto& root : roots) {
            const fs::path dir = fs::path(root) / "Resources" / "GameThemes" / style;
            if (!vfs::exists(dir)) continue;
            if (ownDir.empty() && vfs::exists(dir / "Sprite" / "Hud.sprite")) ownDir = (dir / "Sprite").string();
            if (base.empty()) {
                ThemeSettings ts;
                ts.load(dir.string());
                if (ts.raw().is_object()) {
                    base = ts.raw().value("BaseTheme", std::string());
                    bg = ts.resolve(ts.defaultTheme()).bgColor;
                }
            }
        }
        if (((bg >> 16) & 0xFF) + ((bg >> 8) & 0xFF) + (bg & 0xFF) > 0x2A0) bg = 0x404040;  // white-art styles (SML2Color): draw on grey
        const std::string tag = style + ": ";
        if (!ownDir.empty()) {
            ++ownSheets;
            CHECK(hud.hasOwnSheet() && hud.sheetDir() == ownDir, tag + "draws its own Hud.sprite (" + ownDir + "), got '" + hud.sheetDir() + "'");
        } else if (hud.hasOwnSheet()) {
            const std::string from = fs::path(hud.sheetDir()).parent_path().filename().string();
            CHECK(from == base && StyleHud::lookFor(base) == StyleHud::lookFor(style) && StyleHud::lookFor(style) != HudLook::Multiverse,
                  tag + "borrows " + from + "'s HUD, which is not the same game");
        }

        // SM64's power meter comes from the style's own PowerMeter pictures.
        TextureCache styleTex(r);
        std::vector<std::string> styleDirs;
        for (const auto& root : roots) styleDirs.push_back((fs::path(root) / "Resources" / "GameThemes" / style / "Sprite").string());
        styleTex.setSearchPaths(styleDirs);
        HudValues sv = v;
        if (StyleHud::lookFor(style) == HudLook::SM64) sv.powerMeter = styleTex.get("PowerMeter6");

        for (int m = 0; m < 2; ++m) {
            const auto mode = m == 0 ? StyleHud::Mode::PerGame : StyleHud::Mode::Multiverse;
            SDL_SetRenderDrawColor(r, (bg >> 16) & 0xFF, (bg >> 8) & 0xFF, bg & 0xFF, 0xFF);
            SDL_RenderClear(r);
            hud.draw(r, sv, 0, mode, kW);
            hud.drawBanner(r, Hud::Banner::StageClear, kW / 2, kH / 2 + 30);  // the clear banner, as in play
            SDL_RenderPresent(r);
            {  // nothing is cut by the screen edge: the HUD never touches the first pixel row of its canvas (safe area)
                SDL_LockSurface(frame);
                int edge = 0;
                for (int x = 0; x < frame->w; ++x) edge += (reinterpret_cast<const Uint32*>(static_cast<const Uint8*>(frame->pixels))[x] | 0xFF000000u) != (static_cast<Uint32>(bg) | 0xFF000000u);
                SDL_UnlockSurface(frame);
                CHECK(edge == 0, tag + "HUD does not touch the top edge (" + std::to_string(edge) + " px)");
            }
            {  // the reserve item is centred on the box picture this mode draws (Multiverse always has the box)
                int bx = -1, by = -1;
                int bottom = -1;
                const bool box = hud.reserveBoxCenter(mode, kW, bx, by, &bottom);
                if (mode != StyleHud::Mode::Multiverse && hud.look() == HudLook::Wonder)  // its circle sits at the left, clear of the counters
                    CHECK(box && bx < 60 && by > 30 && by < 90 && bottom == -1, tag + " Wonder's item circle is under the lives at the left");
                else
                    CHECK(box ? bottom > by && bottom < 90 : bottom == -1, tag + " reserve box clearance for goal counters");
                if (mode == StyleHud::Mode::Multiverse || hud.look() == HudLook::SMW)
                    CHECK(box && bx > kW / 2 - 4 && bx < kW / 2 + 4 && by > 8 && by < 60,
                          tag + (m == 0 ? "Per game" : "Multiverse") + " reserve box centre at the top middle (" + std::to_string(bx) + ", " + std::to_string(by) + ")");
            }
            const int changed = changedPixels(frame, static_cast<Uint32>(bg));
            CHECK(changed > 150, tag + (m == 0 ? "Per game" : "Multiverse") + " HUD draws (" + std::to_string(changed) + " px)");
            // Label under the picture, then copy into the contact sheet.
            const SDL_Rect cell{static_cast<int>(i % kCols) * (kW + 4) + 2, static_cast<int>(i / kCols) * (kH + kLabelH + 4) + 2, kW, kH};
            SDL_SetSurfaceBlendMode(frame, SDL_BLENDMODE_NONE);
            SDL_Rect dst = cell;
            SDL_BlitSurface(frame, nullptr, sheets[m], &dst);
        }
        std::printf("%-12s %-16s pitch %2d  %s%s\n", style.c_str(), StyleHud::lookName(hud.look()), hud.pitch(),
                    hud.hasOwnSheet() ? (hud.sheetDir() + " [" + hud.sheetImage() + "]").c_str() : "shared Multiverse HUD",
                    hud.tint() != 0xFFFFFFFF ? "  (Game Boy tint)" : (hud.bakedOutline() ? "  (art has its own outline)" : ""));
        std::printf("             text treatment: %s (letters: %s)\n", StyleHud::treatmentName(hud.treatment()), StyleHud::treatmentName(hud.letters()));
        if (hud.bakedOutline())  // the pictures carry their own outline; the shared-font letters must still get a treatment
            CHECK(hud.letters() != HudTreatment::None, tag + "baked-outline art: the letters still get a treatment"); 
        if (hud.treatment() == HudTreatment::None && !hud.bakedOutline() && hud.tint() == 0xFFFFFFFF) {  // flat white HUD
            hud.setSky(0xF6F4EC);
            CHECK(hud.treatment() == HudTreatment::Outline, tag + "light sky: the flat white HUD gets an outline");
            hud.setSky(0x5C94FC);
            CHECK(hud.treatment() == HudTreatment::None, tag + "SMB1's blue sky: unchanged");
            hud.setOutlineMode(2);  // the game's default (Options > Text outline Off)
            hud.setSky(0xF6F4EC);
            CHECK(hud.treatment() == HudTreatment::Outline && hud.letters() == HudTreatment::Outline, tag + "light sky wins over Off");
            hud.setOutlineMode(0);
        }
    }
    CHECK(StyleHud::isLightSky(0xF6F4EC) && !StyleHud::isLightSky(0x5C94FC) && !StyleHud::isLightSky(0x000000), std::string("light sky rule"));
    CHECK(ownSheets > 0, std::string("at least one style ships its own Hud.sprite"));

    // Labels: drawn with the software renderer onto each sheet.
    for (int m = 0; m < 2; ++m) {
        SDL_Renderer* sr = SDL_CreateSoftwareRenderer(sheets[m]);
        {  // labelTex must be gone before its renderer: destroying a texture after its renderer is a use-after-free (the intermittent crash)
        TextureCache labelTex(sr);
        labelTex.setSearchPaths(sharedDirs);
        for (size_t i = 0; i < styles.size(); ++i) {
            const int x = static_cast<int>(i % kCols) * (kW + 4) + 4, y = static_cast<int>(i / kCols) * (kH + kLabelH + 4) + kH + 3;
            const std::string text = styles[i] + "  -  " + (m == 0 ? StyleHud::lookName(StyleHud::lookFor(styles[i])) : "Multiverse");
            font.draw(sr, labelTex, text, x, y, 0xFFFFFFFF);
        }
        SDL_RenderPresent(sr);
        }
        SDL_DestroyRenderer(sr);
        const std::string path = outDir + (m == 0 ? "/hud_styles_pergame_" : "/hud_styles_multiverse_") + std::to_string(kW) + ".png";
        if (IMG_SavePNG(sheets[m], path.c_str()) == 0) std::printf("wrote %s\n", path.c_str());
        SDL_FreeSurface(sheets[m]);
    }
    }  // sharedTex, shared, font and the sheets' users are gone: now the renderer
    SDL_DestroyRenderer(r);
    SDL_FreeSurface(frame);
    if (failures) std::printf("\n%d check(s) FAILED\n", failures);
    else std::printf("\nall checks passed (%zu styles)\n", styles.size());
    IMG_Quit();
    SDL_Quit();
    return failures ? 1 : 0;
}
