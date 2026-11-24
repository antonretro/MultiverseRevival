// The SM64 style (ours, docs/game_styles.md "Our own styles: SM64"): listed, power meter on, Mario full size, a hit
// costs one wedge without shrinking. Needs the style's data folder (tools/build_sm64_style.py, made from the user's own
// ROM; never in git), so without it the test only says it was skipped.
//   mvr_sm64_style_tests <data folder>... [--shot <png>]     e.g. Data\Demo 2.1 Data\SM64
#include <SDL.h>
#include <SDL_image.h>
#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <string>
#include <vector>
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
    for (int i = 1; i < argc; ++i) {
        std::string a = argv[i];
        if (a == "--shot" && i + 1 < argc) shot = argv[++i];
        else dirs.push_back(a);
    }
    const bool have = std::any_of(dirs.begin(), dirs.end(), [](const std::string& d) {
        return fs::exists(fs::path(d) / "Resources" / "GameThemes" / "SM64" / "ThemeSettings.json");
    });
    if (!have) { std::printf("skipped: no SM64 data folder given (python -I tools/build_sm64_style.py)\n"); return 0; }

    SDL_Init(SDL_INIT_VIDEO);
    IMG_Init(IMG_INIT_PNG);
    SDL_Window* win = SDL_CreateWindow("sm64", 0, 0, 416, 240, SDL_WINDOW_HIDDEN);
    SDL_Renderer* r = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE | SDL_RENDERER_TARGETTEXTURE);
    SDL_Texture* target = SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, 416, 240);
    {
        LevelViewer v(r, dirs);
        const std::vector<std::string> styles = v.catalog().styles();
        CHECK(std::find(styles.begin(), styles.end(), "SM64") != styles.end(), "SM64 is in the style list (editor + catalog)");
        CHECK(v.catalog().settings("SM64").raw().value("PowerMeter", 0) == 8, "SM64 ThemeSettings: PowerMeter 8");

        v.newLevel("SM64 test");
        v.levelData()["GameTheme"] = "SM64";
        v.levelData()["Theme"] = "Overworld";
        v.applySettings();
        v.objectsChanged();
        v.startPlaytest();
        for (int i = 0; i < 60; ++i) v.tick();
        CHECK(v.status().find("ERROR") == std::string::npos, "SM64 level plays without a load error");
        CHECK(v.health().meter && v.health().hp == 8, "Power meter on, 8 wedges");
        CHECK(v.playerBig(), "64 Mario starts full size");
        v.testHit();
        CHECK(v.health().hp == 7 && v.playerBig(), "A hit costs one wedge, Mario does not shrink");
        for (int i = 0; i < 300; ++i) v.tick();  // past the 240 blinking ticks

        if (!shot.empty()) {
            SDL_SetRenderTarget(r, target);
            v.render(1.0);
            v.renderHud();
            SDL_Surface* s = SDL_CreateRGBSurfaceWithFormat(0, 416, 240, 32, SDL_PIXELFORMAT_ARGB8888);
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
