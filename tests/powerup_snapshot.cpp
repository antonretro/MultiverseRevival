// Every power-up form drawn in game: opens a real level, puts Mario into each form through the same path an item uses
// (LevelViewer::giveForm -> setForm), walks a few ticks and saves a PNG per form.
// Run: build/mvr_powerup_snapshot <out folder> <game data folder> [more folders]
// The PNGs show the original art: keep them local (build/ is git-ignored).
#include <SDL.h>
#include <SDL_image.h>
#include <cstdio>
#include <filesystem>
#include <string>
#include <vector>
#include "game/player/PowerUp.h"
#include "game/states/LevelViewer.h"

namespace fs = std::filesystem;
using namespace mvr;

int main(int argc, char** argv) {
    if (argc < 3) { std::printf("usage: mvr_powerup_snapshot <out folder> <data folder>...\n"); return 2; }
    const std::string outDir = argv[1];
    std::vector<std::string> dirs(argv + 2, argv + argc);
    SDL_Init(SDL_INIT_VIDEO);
    IMG_Init(IMG_INIT_PNG);
    SDL_Window* win = SDL_CreateWindow("power-up snapshot", 0, 0, 416, 240, SDL_WINDOW_HIDDEN);
    SDL_Renderer* r = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE | SDL_RENDERER_TARGETTEXTURE);
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "0");
    SDL_Texture* target = SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, 416, 240);
    fs::create_directories(outDir);

    LevelViewer v(r, dirs);
    // A level with flat ground right of the start: 1-1 of the newest pack when it exists, else the first level.
    size_t pick = 0;
    for (size_t i = 0; i < v.levelCount(); ++i)
        if (v.levelLabel(i).find("1-1") != std::string::npos) { pick = i; break; }
    v.openLevel(pick);
    std::printf("level: %s\n", v.levelLabel(pick).c_str());

    auto key = [&](SDL_Keycode k, bool down) {
        SDL_Event e{};
        e.type = down ? SDL_KEYDOWN : SDL_KEYUP;
        e.key.keysym.sym = k;
        e.key.keysym.scancode = SDL_GetScancodeFromKey(k);
        v.handleEvent(e);
    };
    auto shoot = [&](const std::string& name) {
        SDL_SetRenderTarget(r, target);
        v.render(1.0);
        v.renderHud();
        SDL_Surface* s = SDL_CreateRGBSurfaceWithFormat(0, 416, 240, 32, SDL_PIXELFORMAT_ARGB8888);
        SDL_RenderReadPixels(r, nullptr, SDL_PIXELFORMAT_ARGB8888, s->pixels, s->pitch);
        SDL_SetRenderTarget(r, nullptr);
        IMG_SavePNG(s, (fs::path(outDir) / (name + ".png")).string().c_str());
        SDL_FreeSurface(s);
    };

    int shots = 0;
    for (int i = 0; i < static_cast<int>(powerup::Form::Count); ++i) {
        const auto form = static_cast<powerup::Form>(i);
        v.startPlaytest();
        key(SDLK_RIGHT, true);  // walk right: the walk animation, not the idle one
        for (int t = 0; t < 40; ++t) v.tick();  // land on the ground and get moving
        v.giveForm(form);
        for (int t = 0; t < 20; ++t) v.tick();
        shoot(std::string("form_") + std::to_string(i) + "_" + powerup::info(form).name);
        key(SDLK_RIGHT, false);
        v.stopPlaytest();
        ++shots;
    }
    std::printf("%d form shots in %s\n", shots, outDir.c_str());
    SDL_DestroyRenderer(r);
    SDL_DestroyWindow(win);
    SDL_Quit();
    return 0;
}
