// Proof shots for "Mario's New Adventure! 2-3" (Anthony, 2026-12-10): the crate's coins through the level-list path, and the
// Environment 3 storm tint with no flash and mid-flash. Offscreen, software renderer.
// Run: build/mvr_mna23_proof <out folder> <level file> <game data folder>...
// Writes crate_menu_path.png (opened while not playing, then setPlaying(true): AppContext::startLevel), storm_noflash.png and
// storm_midflash.png (flash timer 40 of 70). The pictures show the original art: keep them local.
#include <SDL.h>
#include <SDL_image.h>
#include <cstdio>
#include <filesystem>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>
#include "engine/platform/Screen.h"
#include "game/states/LevelViewer.h"

namespace fs = std::filesystem;
using namespace mvr;

int main(int argc, char** argv) {
    if (argc < 4) { std::printf("usage: mvr_mna23_proof <out folder> <level file> <data folder>...\n"); return 2; }
    const std::string out = argv[1];
    const std::string level = argv[2];
    const std::vector<std::string> dirs(argv + 3, argv + argc);
    fs::create_directories(out);
    SDL_Init(SDL_INIT_VIDEO);
    IMG_Init(IMG_INIT_PNG);
    SDL_Window* win = SDL_CreateWindow("mna23 proof", 0, 0, 416, 240, SDL_WINDOW_HIDDEN);
    SDL_Renderer* r = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE | SDL_RENDERER_TARGETTEXTURE);
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "0");
    screenLayout() = ScreenLayout{};
    screenLayout().update(416, 240);
    const int W = screenLayout().worldW, H = screenLayout().worldH;
    SDL_Texture* target = SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, W, H);
    LevelViewer v(r, dirs);
    auto shoot = [&](const char* name) {
        SDL_SetRenderTarget(r, target);
        v.render(1.0);
        v.renderHud();
        SDL_Surface* s = SDL_CreateRGBSurfaceWithFormat(0, W, H, 32, SDL_PIXELFORMAT_ARGB8888);
        SDL_RenderReadPixels(r, nullptr, SDL_PIXELFORMAT_ARGB8888, s->pixels, s->pitch);
        SDL_SetRenderTarget(r, nullptr);
        IMG_SavePNG(s, (fs::path(out) / name).string().c_str());
        SDL_FreeSurface(s);
        std::printf("wrote %s\n", name);
    };
    const size_t idx = v.addLevelFile(level);
    v.setPlaying(false);  // the title / list: not playing while the level opens
    if (!v.openLevel(idx)) { std::printf("cannot open %s\n", level.c_str()); return 1; }
    v.setPlaying(true);  // AppContext::startLevel
    for (int t = 0; t < 30; ++t) v.tick();
    std::printf("crate contents held: %zu items\n", v.batch3().crateItems.size());
    v.setStormFlashForShots(0);
    shoot("crate_menu_path.png");
    shoot("storm_noflash.png");
    v.setStormFlashForShots(40);
    shoot("storm_midflash.png");
    SDL_DestroyTexture(target);
    SDL_DestroyRenderer(r);
    SDL_DestroyWindow(win);
    SDL_Quit();
    return 0;
}
