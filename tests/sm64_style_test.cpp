// The SM64 style (ours, docs/game_styles.md "Our own styles: SM64"): listed, power meter on, Mario full size, a hit
// costs one wedge without shrinking. Needs the style's data folder (tools/build_sm64_style.py, made from the user's own
// ROM; never in git), so without it the test only says it was skipped.
//   mvr_sm64_style_tests <data folder>... [--shot <png>]     e.g. Data\Demo 2.1 Data\SM64
#include <SDL.h>
#include <SDL_image.h>
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <vector>
#include "engine/render/TextureCache.h"
#include "game/states/LevelViewer.h"

namespace fs = std::filesystem;
using namespace mvr;

static int failures = 0;
#define CHECK(cond, msg)                                    \
    do {                                                    \
        if (cond) std::printf("ok:   %s\n", msg);           \
        else { std::printf("FAIL: %s\n", msg); ++failures; } \
    } while (0)

int main(int argc, char** argv) {
    std::vector<std::string> dirs;
    std::string shot;
    int scale = 1;  // --scale N: the shot at N x with HD pictures (the game's HD world target goes up to 4x)
    for (int i = 1; i < argc; ++i) {
        std::string a = argv[i];
        if (a == "--shot" && i + 1 < argc) shot = argv[++i];
        else if (a == "--scale" && i + 1 < argc) scale = std::clamp(std::atoi(argv[++i]), 1, 4);
        else dirs.push_back(a);
    }
    const bool have = std::any_of(dirs.begin(), dirs.end(), [](const std::string& d) {
        const fs::path style = fs::path(d) / "Resources" / "GameThemes" / "SM64";
        return fs::exists(style / "ThemeSettings.sfmb_theme") || fs::exists(style / "ThemeSettings.json");
    });
    if (!have) { std::printf("skipped: no SM64 data folder given (python -I tools/build_sm64_style.py)\n"); return 0; }

    SDL_Init(SDL_INIT_VIDEO);
    IMG_Init(IMG_INIT_PNG);
    SDL_Window* win = SDL_CreateWindow("sm64", 0, 0, 416, 240, SDL_WINDOW_HIDDEN);
    SDL_Renderer* r = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE | SDL_RENDERER_TARGETTEXTURE);
    SDL_Texture* target = SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, 416 * scale, 240 * scale);
    {
        LevelViewer v(r, dirs);
        v.setHdTextures(scale > 1);
        const std::vector<std::string> styles = v.catalog().styles();
        CHECK(std::find(styles.begin(), styles.end(), "SM64") != styles.end(), "SM64 is in the style list (editor + catalog)");
        CHECK(v.catalog().settings("SM64").raw().value("PowerMeter", 0) == 8, "SM64 ThemeSettings: PowerMeter 8");

        v.newLevel("SM64 test");
        v.levelData()["GameTheme"] = "SM64";
        v.levelData()["Theme"] = "Overworld";
        {  // 64 enemies ahead of Mario: Goomba, Koopa, Bob-omb, Piranha, Chain Chomp, Thwomp, Boo, Bullet Bill (E_ sheets from tools/sm64/make_sm64_enemies.py)
            const int feet = (v.level().heightTiles - 3) * Level::kTileSize;
            auto at = [&](int type, int tx, int lift = 0) { return nlohmann::json{{"Type", type}, {"X", tx * 16 + 8}, {"Y", feet - lift}}; };
            v.levelData()["Enemy"] = nlohmann::json::array({at(3001, 6), at(3002, 8), at(3022, 10), at(3003, 12), at(3021, 15),
                                                            at(3024, 19, 64), at(3033, 22, 40), at(3019, 25, 24),
                                                            at(3017, 28)});  // Buzzy Beetle: no 64 art, hidden
        }
        v.applySettings();
        v.objectsChanged();
        v.startPlaytest();
        for (int i = 0; i < 60; ++i) v.tick();
        CHECK(v.status().find("ERROR") == std::string::npos, "SM64 level plays without a load error");
        // Enemy-class objects placed: Goomba, Koopa, Piranha, Bullet Bill (64 art) + Buzzy Beetle (hidden: not spawned)
        CHECK(v.liveEnemyCount() == 4, "Hidden types (Buzzy Beetle) are not spawned in the SM64 style");
        {   // release check: nothing in SM64 draws from an SMB (shared / base style) sheet
            const LevelViewer::ThemeReport rep = v.themeReport();
            bool own = rep.tile.tier == 0;
            for (const auto& sh : rep.sheets)
                if (sh.prefix != "Hud" && !sh.found.image.empty() && sh.found.tier != 0) {
                    own = false;
                    std::printf("  from another folder: %s -> %s (tier %d)\n", sh.prefix.c_str(), sh.found.image.c_str(), sh.found.tier);
                }
            CHECK(own, "Every SM64 sheet (tiles, enemies, items, objects, effects) comes from the SM64 folder");
        }
        CHECK(v.health().meter && v.health().hp == 8, "Power meter on, 8 wedges");
        CHECK(v.playerBig(), "64 Mario starts full size");
        if (const std::string& song = v.stageMusicFile(); !song.empty())  // only when tools/sm64/music.py has run here
            CHECK(song.find("Bob-omb Battlefield") != std::string::npos, "Bob-omb Battlefield theme plays 64's Bob-omb Battlefield song");
        v.testHit();
        CHECK(v.health().hp == 7 && v.playerBig(), "A hit costs one wedge, Mario does not shrink");
        for (int i = 0; i < 250; ++i) v.tick();  // past the 240 blinking ticks

        if (!shot.empty()) {
            SDL_SetRenderTarget(r, target);
            SDL_RenderSetScale(r, static_cast<float>(scale), static_cast<float>(scale));
            setWorldHdScale(scale);
            v.render(1.0);
            setWorldHdScale(1);
            v.renderHud();
            SDL_RenderSetScale(r, 1, 1);
            SDL_Surface* s = SDL_CreateRGBSurfaceWithFormat(0, 416 * scale, 240 * scale, 32, SDL_PIXELFORMAT_ARGB8888);
            SDL_RenderReadPixels(r, nullptr, SDL_PIXELFORMAT_ARGB8888, s->pixels, s->pitch);
            IMG_SavePNG(s, shot.c_str());
            SDL_FreeSurface(s);
            SDL_SetRenderTarget(r, nullptr);
            std::printf("shot: %s\n", shot.c_str());
        }

        v.newLevel("SMB after SM64");
        v.levelData()["GameTheme"] = "SMB";
        v.applySettings();
        v.startPlaytest();
        v.tick();
        CHECK(!v.health().meter, "Back in SMB: no power meter");
    }
    SDL_DestroyRenderer(r);
    SDL_DestroyWindow(win);
    IMG_Quit();
    SDL_Quit();
    std::printf(failures ? "%d failed\n" : "all passed\n", failures);
    return failures ? 1 : 0;
}
