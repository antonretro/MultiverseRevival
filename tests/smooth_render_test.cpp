// Options > Pixel grid / Frame rate (ours): draw interpolation and Smooth rendering must never change the game.
// Run: build/mvr_smooth_tests [game data folder ...] [--shots <out folder>]
//   Without folders: the interpolation maths and the tile-edge snapping only. With folders: real levels played three
//   times with the same input (no drawing, Retro drawing, Smooth drawing at several alphas per tick) must give
//   identical logic every tick; a Smooth frame at a fractional camera has no seams between tiles; --shots saves that
//   frame and its Retro twin as PNGs.
#include <SDL.h>
#include <SDL_image.h>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
#include "engine/core/Interp.h"
#include "engine/platform/Teardown.h"
#include "engine/platform/Screen.h"
#include "engine/render/TextureCache.h"
#include "game/states/LevelViewer.h"

using namespace mvr;

static int failures = 0;
#define CHECK(cond, msg)                                                                         \
    do {                                                                                         \
        if (!(cond)) { std::printf("FAIL: %s (%s:%d)\n", msg, __FILE__, __LINE__); ++failures; } \
        else std::printf("ok:   %s\n", msg);                                                     \
    } while (0)

static bool near(double a, double b) { return std::fabs(a - b) < 1e-9; }

static void interpMaths() {
    double ox = 0, oy = 0;
    interpOffset(10, 20, 12, 16, 0.25, ox, oy);  // drawn at prev + (cur - prev) * 0.25 = (10.5, 19)
    CHECK(near(12 + ox, 10.5) && near(16 + oy, 19), "interpOffset: a quarter of the way from the last tick");
    interpOffset(10, 20, 12, 16, 1.0, ox, oy);
    CHECK(near(ox, 0) && near(oy, 0), "interpOffset: alpha 1 draws the newest position");
    interpOffset(10, 20, 12 + kSnapPx, 20, 0.5, ox, oy);
    CHECK(near(ox, 0) && near(oy, 0), "interpOffset: a jump longer than kSnapPx (warp, pipe, respawn) snaps");
    interpOffset(NAN, NAN, 5, 5, 0.5, ox, oy);
    CHECK(near(ox, 0) && near(oy, 0), "interpOffset: no previous position: drawn where it is");

    struct P { float x, y; };
    std::vector<P> v = {{0, 0}, {100, 50}};
    Interpolator in;
    in.save(v);
    v[0].x = 4;
    v[1].y = 48;
    in.offset(v, v[0], 0.5, ox, oy);
    CHECK(near(4 + ox, 2) && near(oy, 0), "Interpolator: each element from its own last position");
    in.offset(v, v[1], 0.5, ox, oy);
    CHECK(near(ox, 0) && near(48 + oy, 49), "Interpolator: by index, by address");
    v.erase(v.begin());
    in.offset(v, v[0], 0.5, ox, oy);
    CHECK(near(ox, 0) && near(oy, 0), "Interpolator: a list that lost an element this tick snaps (no mixed-up objects)");
    std::vector<P> other = {{1, 1}};
    in.offset(other, other[0], 0.5, ox, oy);
    CHECK(near(ox, 0) && near(oy, 0), "Interpolator: a list never saved draws as is");
}

// Smooth tiles: both edges of a picture go through one rounding, so the right edge of tile n is the left edge of
// tile n + 1 at any scale and sub-pixel camera: no gaps, no overlaps.
static void noSeams() {
    bool ok = true;
    for (float scale : {1.0f, 1.5f, 2.0f, 2.25f, 3.0f, 1440.0f / 416.0f, 2560.0f / 416.0f, 1080.0f / 240.0f})
        for (double sub : {0.0, -0.01, -0.25, -0.37, -0.5, -0.63, -0.99})
            for (double lerp : {0.0, 0.3})
                for (int t = -2; t < 40; ++t) {
                    float x0 = 0, y0 = 0, w0 = 0, h0 = 0, x1 = 0, y1 = 0, w1 = 0, h1 = 0;
                    snapWorldRect(static_cast<float>(t * 16), 0, 16, 16, scale, scale, sub + lerp, sub, x0, y0, w0, h0);
                    snapWorldRect(static_cast<float>((t + 1) * 16), 0, 16, 16, scale, scale, sub + lerp, sub, x1, y1, w1, h1);
                    // As a renderer that truncates the scaled rect (SDL's software one) would place them.
                    const long right0 = std::lround(std::floor(x0 * scale)) + std::lround(std::floor(w0 * scale));
                    const long left1 = std::lround(std::floor(x1 * scale));
                    if (right0 != left1 || w0 <= 0) {
                        if (ok) std::printf("      scale %.4f sub %.2f lerp %.1f tile %d: right %ld, next left %ld\n", scale, sub, lerp, t, right0, left1);
                        ok = false;
                    }
                }
    CHECK(ok, "Smooth: neighbouring tiles share their edge pixel at every scale and camera fraction");
}

static void key(LevelViewer& v, SDL_Keycode k, bool down) {
    SDL_Event e{};
    e.type = down ? SDL_KEYDOWN : SDL_KEYUP;
    e.key.keysym.sym = k;
    e.key.keysym.scancode = SDL_GetScancodeFromKey(k);
    v.handleEvent(e);
}

// Everything the logic decides that a test can see, folded into one number.
static uint64_t stateHash(const LevelViewer& v) {
    uint64_t h = 1469598103934665603ull;
    auto mix = [&](const void* p, size_t n) {
        const auto* b = static_cast<const unsigned char*>(p);
        for (size_t i = 0; i < n; ++i) h = (h ^ b[i]) * 1099511628211ull;
    };
    auto f = [&](float x) { mix(&x, sizeof x); };
    auto d = [&](double x) { mix(&x, sizeof x); };
    auto i = [&](int x) { mix(&x, sizeof x); };
    f(v.playerX()); f(v.playerY()); f(v.playerVx());
    d(v.cameraX()); d(v.cameraY());
    i(v.score()); i(v.coins()); i(v.lives());
    for (const Enemy& e : v.enemies()) { f(e.x()); f(e.y()); i(static_cast<int>(e.state())); }
    for (const Lift& l : v.platforms().lifts) { f(l.x()); f(l.y()); }
    return h;
}

struct Target {
    SDL_Texture* tex = nullptr;
    int w = 0, h = 0;
};

// One frame into `t` the way Window::beginWorld does it: Retro = a 416x240 target, Smooth = the window-size target with
// the fractional scale and the free transform.
static void drawFrame(SDL_Renderer* r, LevelViewer& v, const Target& t, bool smooth, double alpha) {
    screenLayout().pixelPerfect = !smooth;
    SDL_SetRenderTarget(r, t.tex);
    SDL_RenderSetViewport(r, nullptr);
    if (smooth) {
        SDL_RenderSetScale(r, static_cast<float>(t.w) / ScreenLayout::kWorldW, static_cast<float>(t.h) / ScreenLayout::kWorldH);
        setWorldFree(true, t.tex);
    } else {
        SDL_RenderSetScale(r, 1, 1);
        setWorldFree(false, nullptr);
    }
    setWorldTarget(t.tex);
    v.render(alpha);
    setWorldTarget(nullptr);
    setWorldFree(false, nullptr);
    SDL_RenderSetScale(r, 1, 1);
    SDL_SetRenderTarget(r, nullptr);
    screenLayout().pixelPerfect = true;
}

static std::vector<uint32_t> readPixels(SDL_Renderer* r, const Target& t) {
    std::vector<uint32_t> px(static_cast<size_t>(t.w) * t.h);
    SDL_SetRenderTarget(r, t.tex);
    SDL_RenderReadPixels(r, nullptr, SDL_PIXELFORMAT_ARGB8888, px.data(), t.w * 4);
    SDL_SetRenderTarget(r, nullptr);
    return px;
}

static void savePng(const std::vector<uint32_t>& px, int w, int h, const std::string& path) {
    SDL_Surface* s = SDL_CreateRGBSurfaceWithFormatFrom(const_cast<uint32_t*>(px.data()), w, h, 32, w * 4, SDL_PIXELFORMAT_ARGB8888);
    if (s && IMG_SavePNG(s, path.c_str()) == 0) std::printf("      saved %s\n", path.c_str());
    if (s) SDL_FreeSurface(s);
}

static void inGame(const std::vector<std::string>& dirs, const std::string& shots) {
    SDL_Init(SDL_INIT_VIDEO);
    IMG_Init(IMG_INIT_PNG);
    SDL_Window* win = SDL_CreateWindow("smooth test", 0, 0, 416, 240, SDL_WINDOW_HIDDEN);
    SDL_Renderer* r = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE | SDL_RENDERER_TARGETTEXTURE);
    Target retro{SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, 416, 240), 416, 240};
    Target smooth{SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, 1440, 830), 1440, 830};
    {
        // The same level and input three times: no drawing / Retro drawing / Smooth drawing (several frames per tick).
        LevelViewer a(r, dirs), b(r, dirs), c(r, dirs);
        CHECK(a.levelCount() > 0, "game data has levels");
        const size_t levels[] = {0, a.levelCount() / 3, a.levelCount() / 2};
        bool same = a.levelCount() > 0;
        int ticks = 0;
        for (size_t li : levels) {
            if (li >= a.levelCount()) continue;
            for (LevelViewer* v : {&a, &b, &c}) {
                v->setStopAtGoal(true);
                v->openLevel(li);
                v->startPlaytest();
            }
            for (int t = 0; t < 900 && same; ++t, ++ticks) {
                const bool right = (t / 120) % 4 != 3, jump = t % 50 < 18, run = t % 200 < 140;
                for (LevelViewer* v : {&a, &b, &c}) {
                    key(*v, SDLK_RIGHT, right);
                    key(*v, SDLK_LEFT, !right);
                    key(*v, SDLK_z, jump);
                    key(*v, SDLK_x, run);
                    v->tick();
                }
                drawFrame(r, b, retro, false, 0.4);
                for (double alpha : {0.0, 0.33, 0.71, 1.0}) drawFrame(r, c, smooth, true, alpha);
                same = stateHash(a) == stateHash(b) && stateHash(a) == stateHash(c);
                if (!same) std::printf("      logic differs at level %zu tick %d\n", li, t);
            }
        }
        std::printf("      %d ticks compared\n", ticks);
        CHECK(same, "Logic is identical with no drawing, Retro and Smooth (alphas 0 / .33 / .71 / 1 between ticks)");

        // A Smooth frame at a fractional camera on a blank level: the two ground rows have no background pixels.
        LevelViewer s(r, dirs);
        s.newLevel("smooth scrolling");
        s.levelData()["AutoScroll"] = 3;  // one world pixel per tick
        s.startPlaytest(160, 208);
        for (int t = 0; t < 20; ++t) s.tick();
        bool halfStep = false;
        for (int attempt = 0; attempt < 4 && !halfStep; ++attempt) {
            const double before = s.cameraX();
            s.tick();
            const double after = s.cameraX();
            // Draw immediately after tick. Render treats a >50 ms OS stall as a pause.
            drawFrame(r, s, smooth, true, 0.5);
            const auto& draw = s.lastPlayerDraw();
            halfStep = draw.valid && std::fabs(after - before - 1.0) < 0.001 &&
                       std::fabs(draw.camExact - before - 0.5) < 0.001;
            if (halfStep) std::printf("      scrolling camera %.2f -> %.2f -> %.2f\n", before, draw.camExact, after);
        }
        CHECK(halfStep, "GH-54: smooth scrolling draws a half-pixel camera step between auto-scroll ticks");
        s.newLevel("smoothseams");
        s.startPlaytest();
        for (int t = 0; t < 30; ++t) s.tick();
        s.setCamera(37.43, 0);
        drawFrame(r, s, smooth, true, 1.0);
        const std::vector<uint32_t> px = readPixels(r, smooth);
        const uint32_t bg = px[static_cast<size_t>(smooth.w) * 4 + smooth.w / 2];  // sky, top middle
        const double k = static_cast<double>(smooth.h) / 240.0;
        int seams = 0;
        for (int y = static_cast<int>(std::ceil(209 * k)); y < static_cast<int>(239 * k); ++y)
            for (int x = 0; x < smooth.w; ++x)
                if (px[static_cast<size_t>(y) * smooth.w + x] == bg) ++seams;
        std::printf("      sky colour %08X, %d sky pixels inside the ground\n", bg, seams);
        CHECK(seams == 0, "Smooth at camera x = 37.43 (window 1440x830): no gaps between ground tiles");
        if (!shots.empty()) {
            savePng(px, smooth.w, smooth.h, shots + "/smooth_cam37.43_1440x830.png");
            drawFrame(r, s, retro, false, 1.0);
            savePng(readPixels(r, retro), retro.w, retro.h, shots + "/retro_cam37.43_416x240.png");
        }

        // A pulley pair (Lift types 7 / 8) moving under Mario: between ticks the lift is drawn interpolated, but the pulley
        // wheel is fixed (pulleyY = y - anchor, the anchor pays out with y), so frames at different alphas of the same tick
        // must draw the wheel on the same pixels (review of the smooth-lifts change: it shook at 120 / 144 Hz).
        bool tested = false;
        for (size_t li = 0; li < s.levelCount() && !tested; ++li) {
            s.setStopAtGoal(true);
            s.openLevel(li);
            s.startPlaytest();
            int idx = -1;
            for (size_t i = 0; i < s.platforms().lifts.size(); ++i)
                if (s.platforms().lifts[i].type() == 7 && s.platforms().lifts[i].partner() >= 0) { idx = static_cast<int>(i); break; }
            if (idx < 0) continue;
            const Lift l0 = s.platforms().lifts[static_cast<size_t>(idx)];
            s.startPlaytest(l0.x(), l0.top() - 1);
            bool moving = false;
            for (int t = 0; t < 30; ++t) {
                s.tick();
                const Lift& l = s.platforms().lifts[static_cast<size_t>(idx)];
                if (t >= 5 && std::fabs(l.dy()) >= 1.0f && !l.fallen()) { moving = true; break; }
            }
            if (!moving) continue;
            const Lift& l = s.platforms().lifts[static_cast<size_t>(idx)];
            s.setCamera(std::floor(l.x() - 208), std::floor(l.pulleyY() - 60));
            const int wx = static_cast<int>(std::lround(l.x() - s.cameraX())) - 3, wy = static_cast<int>(std::lround(l.pulleyY() - s.cameraY())) - 3;
            auto wheel = [&](double alpha) {
                drawFrame(r, s, retro, false, alpha);
                const std::vector<uint32_t> px = readPixels(r, retro);
                std::vector<uint32_t> w;
                for (int y = wy; y < wy + 7; ++y)
                    for (int x = wx; x < wx + 7; ++x)
                        w.push_back(x >= 0 && y >= 0 && x < retro.w && y < retro.h ? px[static_cast<size_t>(y) * retro.w + x] : 0);
                return w;
            };
            const std::vector<uint32_t> w1 = wheel(0.0), w2 = wheel(0.5), w3 = wheel(0.9);
            std::printf("      level %zu: pulley lift moving %.1f px a tick, wheel at (%d, %d)\n", li, l.dy(), wx + 3, wy + 3);
            CHECK(w1 == w2 && w1 == w3, "Pulley wheel stays put between ticks while its lift moves (alphas 0 / .5 / .9, Retro)");
            tested = true;
        }
        if (!tested) std::printf("      (no level with a moving pulley lift: pulley check skipped)\n");
    }
    SDL_DestroyTexture(retro.tex);
    SDL_DestroyTexture(smooth.tex);
    shutdownBeforeRenderer();
    SDL_DestroyRenderer(r);
    SDL_DestroyWindow(win);
}

int main(int argc, char** argv) {
    interpMaths();
    noSeams();
    std::vector<std::string> dirs;
    std::string shots;
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--shots") == 0 && i + 1 < argc) shots = argv[++i];
        else dirs.emplace_back(argv[i]);
    }
    if (!dirs.empty()) inGame(dirs, shots);
    std::printf("\n%s (%d failures)\n", failures ? "FAILED" : "all passed", failures);
    return failures ? 1 : 0;
}
