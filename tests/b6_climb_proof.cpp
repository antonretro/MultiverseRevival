// Climbing a vine in each style (Beta 6): Mario grabs with Up, climbs, then holds still; writes one strip per run.
// Run: build/mvr_b6_climb_proof <out.png> <vine level folder> <game data folder> [more folders]
// Fails if a style's Mario does not get onto the vine and climb. The PNG shows the original art: keep it local.
#include <SDL.h>
#include <SDL_image.h>
#include <cstdio>
#include <filesystem>
#include <string>
#include <vector>
#include "game/states/LevelViewer.h"

namespace fs = std::filesystem;
using namespace mvr;

int main(int argc, char** argv) {
    if (argc < 4) { std::printf("usage: mvr_b6_climb_proof <out.png> <vine level folder> <data folder>...\n"); return 2; }
    const std::vector<std::string> dirs(argv + 3, argv + argc);
    SDL_Init(SDL_INIT_VIDEO);
    IMG_Init(IMG_INIT_PNG);
    SDL_Window* win = SDL_CreateWindow("climb", 0, 0, 416, 240, SDL_WINDOW_HIDDEN);
    SDL_Renderer* r = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE | SDL_RENDERER_TARGETTEXTURE);
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "0");
    SDL_Texture* target = SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, 416, 240);
    LevelViewer v(r, dirs);
    std::vector<std::string> files;
    for (const auto& e : fs::directory_iterator(argv[2]))
        if (e.path().filename().string().rfind("vine_", 0) == 0) files.push_back(e.path().string());
    constexpr int kCell = 80;
    SDL_Surface* strip = SDL_CreateRGBSurfaceWithFormat(0, 4 * kCell, kCell * static_cast<int>(files.size()), 32, SDL_PIXELFORMAT_ARGB8888);
    int failed = 0;
    for (size_t i = 0; i < files.size(); ++i) for (int big = 0; big < 2; ++big) {
        if (!v.openLevel(v.addLevelFile(files[i]))) { std::printf("FAIL open %s\n", files[i].c_str()); ++failed; continue; }
        v.setPlaying(true);
        PlayerInput in;
        for (int t = 0; t < 400; ++t) { v.setTestInput(in); v.tick(); }  // the level start
        v.setPowerState(big != 0, 0);
        const float startY = v.playerY();
        in.up = true;
        for (int t = 0; t < 40; ++t) { v.setTestInput(in); v.tick(); }
        const bool climbed = v.batch1().vine >= 0 && v.playerY() < startY - 16.0f;
        if (!climbed) { std::printf("FAIL climb %s (vine %d, y %.0f -> %.0f)\n", files[i].c_str(), v.batch1().vine, startY, v.playerY()); ++failed; }
        const auto& pic = v.lastPlayerPicture();
        for (int shot = 0; shot < 2; ++shot) {  // 0 climbing, 1 holding still
            in.up = shot == 0;
            for (int t = 0; t < 7; ++t) { v.setTestInput(in); v.tick(); }
            SDL_SetRenderTarget(r, target);
            v.render(1.0);
            SDL_Surface* s = SDL_CreateRGBSurfaceWithFormat(0, 416, 240, 32, SDL_PIXELFORMAT_ARGB8888);
            SDL_RenderReadPixels(r, nullptr, SDL_PIXELFORMAT_ARGB8888, s->pixels, s->pitch);
            SDL_SetRenderTarget(r, nullptr);
            // The vine stands at x 40, so the camera is at its left edge: crop around Mario.
            SDL_Rect src{0, static_cast<int>(v.playerY()) - 48 - 0, kCell, kCell};
            if (shot == 1) std::printf("DRAW big %d: picture centre %+.1f px from the vine, flip %d\n", big,
                                       pic.x + pic.w / 2 - v.playerX(), pic.flip ? 1 : 0);
            SDL_Rect dst{(big * 2 + shot) * kCell, static_cast<int>(i) * kCell, kCell, kCell};
            SDL_BlitSurface(s, &src, strip, &dst);
            SDL_FreeSurface(s);
        }
        std::printf("%s\n", files[i].c_str());
    }
    IMG_SavePNG(strip, argv[1]);
    SDL_FreeSurface(strip);
    SDL_Quit();
    return failed ? 1 : 0;
}
