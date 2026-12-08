// Proof frames for the horizontal look-ahead camera (parity exception, Anthony 2026-12-07; game/states/StageCamera.h).
// Mario runs right, stops, runs left, stops (input through key events, like the game), in the game's default camera
// mode (Original: decomp vertical + our horizontal look-ahead). Every 4th tick is saved with two guide lines:
// white dashes = the middle of the view, yellow = Mario. Room ahead = the gap between them on his running side.
// It uses the first level (of the first 60) where that run has no death and the view is never pinned by a clamp (level
// edge, CameraStop, a one-screen room) while Mario runs, so the clamp does not hide the lead.
// Run: build/mvr_camera_proof <out folder> <game data folder>...   (pictures show the original art: keep them local)
#include <SDL.h>
#include <SDL_image.h>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <string>
#include <vector>
#include "engine/platform/Screen.h"
#include "game/states/LevelViewer.h"
#include "game/states/StageCamera.h"

namespace fs = std::filesystem;
using namespace mvr;

int main(int argc, char** argv) {
    if (argc < 3) { std::printf("usage: mvr_camera_proof <out folder> <data folder>...\n"); return 2; }
    const std::string out = argv[1];
    const std::vector<std::string> dirs(argv + 2, argv + argc);
    fs::create_directories(out);
    SDL_Init(SDL_INIT_VIDEO);
    IMG_Init(IMG_INIT_PNG);
    SDL_Window* win = SDL_CreateWindow("camera proof", 0, 0, 416, 240, SDL_WINDOW_HIDDEN);
    SDL_Renderer* r = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE | SDL_RENDERER_TARGETTEXTURE);
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "0");
    screenLayout() = ScreenLayout{};
    screenLayout().update(416, 240);
    const int W = screenLayout().worldW, H = screenLayout().worldH;
    SDL_Texture* target = SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, W, H);
    LevelViewer v(r, dirs);
    if (v.levelCount() == 0) { std::printf("no levels\n"); return 1; }
    v.setCameraMode(StageCamera::Original);  // the game's default (GameConfig::cameraMode = 0)
    auto key = [&](SDL_Keycode k, bool down) {
        SDL_Event e{};
        e.type = down ? SDL_KEYDOWN : SDL_KEYUP;
        e.key.keysym.sym = k;
        e.key.keysym.scancode = SDL_GetScancodeFromKey(k);
        v.handleEvent(e);
    };
    int frame = 0;
    auto shoot = [&](const char* phase) {
        SDL_SetRenderTarget(r, target);
        v.render(1.0);
        v.renderHud();
        const int mid = W / 2, mx = static_cast<int>(v.playerX() - v.cameraX() + 0.5);
        SDL_SetRenderDrawColor(r, 255, 255, 255, 255);
        for (int y = 0; y < H; y += 6) SDL_RenderDrawLine(r, mid, y, mid, y + 3);
        SDL_SetRenderDrawColor(r, 255, 220, 0, 255);
        SDL_RenderDrawLine(r, mx, H - 40, mx, H - 1);
        SDL_Surface* s = SDL_CreateRGBSurfaceWithFormat(0, W, H, 32, SDL_PIXELFORMAT_ARGB8888);
        SDL_RenderReadPixels(r, nullptr, SDL_PIXELFORMAT_ARGB8888, s->pixels, s->pitch);
        SDL_SetRenderTarget(r, nullptr);
        char name[64];
        std::snprintf(name, sizeof name, "frame_%04d.png", frame++);
        IMG_SavePNG(s, (fs::path(out) / name).string().c_str());
        SDL_FreeSurface(s);
        std::printf("%s %-5s  mario screen x %3d  (middle %d: Mario %s of it by %d)\n", name, phase, mx, mid,
                    mx < mid ? "LEFT" : "RIGHT", mx < mid ? mid - mx : mx - mid);
    };
    // One try of the run; record = save frames. Returns false on a death or when the view hits the level's left edge.
    auto play = [&](size_t level, bool record) {
        v.openLevel(level);
        v.startPlaytest();
        for (int t = 0; t < 30; ++t) v.tick();  // the stage start settles
        bool ok = true, engaged = false;
        auto run = [&](SDL_Keycode dir, int ticks, const char* phase) {
            key(SDLK_x, true);  // run (B)
            key(dir, true);
            for (int t = 0; t < ticks && ok; ++t) {
                const double cam0 = v.cameraX(), px0 = v.playerX();
                v.tick();
                if (const auto ev = v.takeEvent(); ev != LevelViewer::Event::None) {
                    ok = false;
                    std::printf("  level %zu: event %d at %s tick %d\n", level, static_cast<int>(ev), phase, t);
                }
                // The view pinned by a clamp (level edge, CameraStop, a one-screen room) while Mario moves: try another level.
                // (Not before the view first moves: at the start it rests on the level's left edge until he gets going.)
                if (std::fabs(v.cameraX() - cam0) > 0.01) engaged = true;
                if (ok && engaged && std::fabs(v.playerX() - px0) > 1.0 && std::fabs(v.cameraX() - cam0) < 0.01) {
                    ok = false;
                    std::printf("  level %zu: view pinned at x %.1f (%s tick %d)\n", level, v.cameraX(), phase, t);
                }
                if (record && t % 4 == 0) shoot(phase);
                if (t % 50 == 10) key(SDLK_z, true);  // hop now and then (pipes / Goombas in the way)
                if (t % 50 == 30) key(SDLK_z, false);
            }
            key(SDLK_z, false);
            key(dir, false);
            key(SDLK_x, false);
        };
        auto stop = [&] {
            for (int t = 0; t < 40 && ok; ++t) {
                v.tick();
                if (const auto ev = v.takeEvent(); ev != LevelViewer::Event::None) {
                    ok = false;
                    std::printf("  level %zu: event %d at stop tick %d\n", level, static_cast<int>(ev), t);
                }
                if (record && t % 4 == 0) shoot("stop");
            }
        };
        run(SDLK_RIGHT, 260, "right");
        stop();
        run(SDLK_LEFT, 130, "left");
        stop();
        v.stopPlaytest();
        if (ok && !engaged) std::printf("  level %zu: the view never scrolled\n", level);
        return ok && engaged;
    };
    for (size_t i = 0; i < v.levelCount() && i < 60; ++i) {
        std::printf("level: %s  view %dx%d\n", v.levelLabel(i).c_str(), W, H);
        if (play(i, true)) break;
        for (int f = 0; f < frame; ++f) {  // not a clean run: drop its frames, try the next level
            char name[64];
            std::snprintf(name, sizeof name, "frame_%04d.png", f);
            fs::remove(fs::path(out) / name);
        }
        frame = 0;
    }
    if (frame == 0) std::printf("no level with a clean run\n");
    SDL_DestroyTexture(target);
    SDL_DestroyRenderer(r);
    SDL_DestroyWindow(win);
    SDL_Quit();
    return frame ? 0 : 1;
}
