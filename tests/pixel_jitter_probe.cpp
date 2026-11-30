// A8 probe: Mario's whole-pixel screen X frame to frame in pixel mode, before (lround(x) - lround(cam)) vs after
// (one rounding of x - cam), measured from real play (physics, easing camera, interpolation alphas).
// Run: build/mvr_jitter_probe <game data folder> [more folders]
// "steady" frames = Mario's exact screen offset (x - camera) did not change by more than 0.01 px (a slower drift that crosses a half pixel is a real one-pixel step) since the last frame:
// he must then not move on screen at all. "tile error" = how far the drawn pixel is from the exact screen position
// (tiles are at round(camera), so this is how far Mario drifts against them; the best any rounding can do is 0.5).
#include <SDL.h>
#include <SDL_image.h>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>
#include "engine/platform/Screen.h"
#include "engine/render/TextureCache.h"
#include "game/states/LevelViewer.h"

using namespace mvr;

static int failures = 0;

static void key(LevelViewer& v, SDL_Keycode k, bool down) {
    SDL_Event e{};
    e.type = down ? SDL_KEYDOWN : SDL_KEYUP;
    e.key.keysym.sym = k;
    e.key.keysym.scancode = SDL_GetScancodeFromKey(k);
    v.handleEvent(e);
}

struct Stat { long steady = 0, wobbles = 0, frames = 0; double maxErr = 0; };

int main(int argc, char** argv) {
    std::vector<std::string> dirs;
    for (int i = 1; i < argc; ++i) dirs.push_back(argv[i]);
    SDL_Init(SDL_INIT_VIDEO);
    IMG_Init(IMG_INIT_PNG);
    SDL_Window* win = SDL_CreateWindow("probe", 0, 0, 416, 240, SDL_WINDOW_HIDDEN);
    SDL_Renderer* r = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE | SDL_RENDERER_TARGETTEXTURE);
    struct Layout { const char* name; int w, h; bool n3ds; };
    const Layout layouts[] = {{"2x 832x480", 832, 480, false}, {"3x 1248x720", 1248, 720, false}, {"4x 1664x960", 1664, 960, false}, {"3DS 400x240", 400, 240, true}};
    struct Scn { const char* name; bool run; int alphas; };
    const Scn scns[] = {{"walk, 60 Hz frames", false, 1}, {"walk, 144 Hz frames", false, 3}, {"run, 60 Hz frames", true, 1}};
    std::printf("%-12s %-20s %7s %8s | %-24s | %-24s\n", "layout", "scenario", "frames", "steady", "BEFORE wobbles / max err", "AFTER wobbles / max err");
    for (const Layout& L : layouts) {
        screenLayout() = ScreenLayout();
        screenLayout().pixelPerfect = true;
        screenLayout().update(L.w, L.h);
        if (L.n3ds) { screenLayout().viewW = screenLayout().worldW = 400; screenLayout().viewH = screenLayout().worldH = 240; }
        const ScreenLayout& S = screenLayout();
        SDL_Texture* tex = SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, S.worldW, S.worldH);
        for (const Scn& sc : scns) {
            LevelViewer v(r, dirs);
            if (v.levelCount() == 0) { std::printf("no levels\n"); return 1; }
            Stat before, after;
            double lastB = 0, lastA = 0, lastExact = 0;
            bool have = false;
            for (size_t li : {size_t(0), v.levelCount() / 3}) {
                v.setStopAtGoal(true);
                v.openLevel(li);
                v.startPlaytest();
                have = false;
                key(v, SDLK_RIGHT, true);
                key(v, SDLK_x, sc.run);
                for (int t = 0; t < 600; ++t) {
                    v.tick();
                    for (int a = 0; a < sc.alphas; ++a) {
                        const double alpha = sc.alphas == 1 ? 1.0 : (a + 1) / static_cast<double>(sc.alphas);
                        SDL_SetRenderTarget(r, tex);
                        SDL_RenderSetScale(r, 1, 1);
                        v.render(alpha);
                        SDL_SetRenderTarget(r, nullptr);
                        const auto& d = v.lastPlayerDraw();
                        if (!d.valid || t < 40) continue;
                        const double exact = d.worldX - d.camExact;
                        const double b = static_cast<double>(std::lround(d.worldX)) - d.camPx, af = d.dstX;  // already screen space (worldDst subtracts the camera)
                        if (have && std::fabs(exact - lastExact) < 0.01) {
                            ++before.steady;
                            if (b != lastB) ++before.wobbles;
                            if (af != lastA) ++after.wobbles;
                        }
                        before.maxErr = std::fmax(before.maxErr, std::fabs(b - exact));
                        after.maxErr = std::fmax(after.maxErr, std::fabs(af - exact));
                        ++before.frames;
                        lastB = b; lastA = af; lastExact = exact; have = true;
                    }
                }
                key(v, SDLK_RIGHT, false);
            }
            std::printf("%-12s %-20s %7ld %8ld | %6ld / %-14.2f | %6ld / %-14.2f\n", L.name, sc.name, before.frames, before.steady,
                        before.wobbles, before.maxErr, after.wobbles, after.maxErr);
            if (after.wobbles > 0 || after.maxErr > 0.51) ++failures;
        }
        SDL_DestroyTexture(tex);
    }
    std::printf(failures ? "FAIL: wobbles or tile drift remain\n" : "ok: no wobble in steady frames, drift within 1 px\n");
    return failures ? 1 : 0;
}
