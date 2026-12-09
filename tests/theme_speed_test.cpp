// Theme speed, step by step, on real data, driven like a player through the editor (b6-themespeed). Prints ms for:
//   (a) opening the theme picker: the open call, first picture, all pictures on screen ready (cold PNG cache, then warm)
//   (b) switching style in the editor (picker Enter: close + apply), and the first frame after it
//   (c) opening a level of another style (LevelViewer::openLevel)
//   (d) the same switch / level again (what is kept between switches)
// Run: build/mvr_theme_speed <game data folder> [more]   (writes only to MVR_PERF_DIR, default a temp folder)
// MVR_SPEED_SHOTS=<dir>: saves a few frames of the picker opening and of the switch (loading spinner) as PNG.
#include <SDL.h>
#include <SDL_image.h>
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <string>
#include <vector>
#include "engine/render/TextureCache.h"
#include "engine/ui/Loading.h"
#include "engine/ui/UiKit.h"
#include "game/editor/Editor.h"
#include "game/states/LevelViewer.h"

namespace fs = std::filesystem;
using namespace mvr;

static double nowMs() { return SDL_GetPerformanceCounter() * 1000.0 / SDL_GetPerformanceFrequency(); }
static bool gFirstPicture = false;
static bool gQuiet = true;
static void logFn(void*, int, SDL_LogPriority, const char* msg) {
    if (std::strstr(msg, "first picture drawn")) gFirstPicture = true;
    if (!gQuiet || std::strstr(msg, "setupLevel") || std::strstr(msg, "theme apply")) std::fprintf(stderr, "%s\n", msg);
}
static void key(Editor& ed, SDL_Keycode k, Uint16 mod = KMOD_NONE) {
    SDL_Event e{};
    e.type = SDL_KEYDOWN;
    e.key.keysym.sym = k;
    SDL_SetModState(static_cast<SDL_Keymod>(mod));
    ed.handleEvent(e);
    SDL_SetModState(KMOD_NONE);
}

static SDL_Renderer* gR = nullptr;
static const char* gShots = nullptr;
static void frame(LevelViewer& v, Editor& ed, bool world, const char* shot = nullptr) {
    ed.tick();
    SDL_SetRenderDrawColor(gR, 0, 0, 0, 255);
    SDL_RenderClear(gR);
    if (world) v.render(1.0);
    ed.renderUi();
    loading::drawOverlay(gR);
    if (shot && gShots) {
        int w = 0, h = 0;
        SDL_GetRendererOutputSize(gR, &w, &h);
        if (SDL_Surface* s = SDL_CreateRGBSurfaceWithFormat(0, w, h, 32, SDL_PIXELFORMAT_ARGB8888)) {
            SDL_RenderReadPixels(gR, nullptr, SDL_PIXELFORMAT_ARGB8888, s->pixels, s->pitch);
            IMG_SavePNG(s, (fs::path(gShots) / (std::string(shot) + ".png")).string().c_str());
            SDL_FreeSurface(s);
        }
    }
    SDL_RenderPresent(gR);
}

// (a): Ctrl+T, then frames until the first picture and until no picture is waiting (the "Loading previews" wait ends).
static void openPicker(LevelViewer& v, Editor& ed, const char* tag) {
    gFirstPicture = false;
    const double t0 = nowMs();
    key(ed, SDLK_t, KMOD_LCTRL);
    const double call = nowMs() - t0;
    double first = -1, ready = -1, worst = 0;
    int slow = 0;  // b6-pickerperf: frames over 33 ms (a visible stutter) while the pictures come in
    for (int i = 0; i < 2400; ++i) {
        char name[64];
        std::snprintf(name, sizeof name, "%s_open_f%02d", tag, i);
        const double f0 = nowMs();
        frame(v, ed, false, (i == 0 || i == 3 || i == 10 || i == 30) ? name : nullptr);
        const double fm = nowMs() - f0;
        worst = std::max(worst, fm);
        slow += fm > 33.0;
        if (first < 0 && gFirstPicture) first = nowMs() - t0;
        if (i > 2 && LoadingIndicator::get().active() == 0) { ready = nowMs() - t0; break; }
    }
    std::printf("(a) open picker %-22s call %8.1f  first picture %8.1f  all on screen %8.1f ms  worst frame %6.1f ms, %d over 33 ms\n",
                tag, call, first, ready, worst, slow);
}

// (a2): in the open picker, step down the style list one style at a time; per style the ms until its cards' pictures are all
// shown (no picture waiting). Esc closes the picker at the end.
static void browseStyles(LevelViewer& v, Editor& ed, int steps, const char* tag) {
    key(ed, SDLK_TAB);  // the style list
    double sum = 0, worst = 0;
    for (int s = 0; s < steps; ++s) {
        const double t0 = nowMs();
        key(ed, SDLK_DOWN);
        double ready = -1, worstFrame = 0;
        int slow = 0;
        for (int i = 0; i < 2400; ++i) {
            char name[64];
            std::snprintf(name, sizeof name, "%s_style%d_f%02d", tag, s, i);
            const double f0 = nowMs();
            frame(v, ed, false, (s == 0 && (i == 0 || i == 5 || i == 15 || i == 40)) ? name : nullptr);
            const double fm = nowMs() - f0;
            worstFrame = std::max(worstFrame, fm);
            slow += fm > 33.0;
            if (i > 2 && LoadingIndicator::get().active() == 0) { ready = nowMs() - t0; break; }
        }
        sum += ready;
        worst = std::max(worst, ready);
        std::printf("(a) browse %-26s style %2d: cards ready %8.1f ms  worst frame %6.1f ms, %d over 33 ms\n", tag, s + 1, ready,
                    worstFrame, slow);
    }
    std::printf("(a) browse %-26s avg %8.1f  worst %8.1f ms per style\n", tag, sum / std::max(1, steps), worst);
    key(ed, SDLK_ESCAPE);
    frame(v, ed, true);
}

// (b)/(d): in the open picker, move `down` styles (negative = up) in the style list, then Enter on its first theme.
static void switchStyle(LevelViewer& v, Editor& ed, int down, const char* tag) {
    key(ed, SDLK_TAB);  // the style list
    for (int i = 0; i < std::abs(down); ++i) { key(ed, down > 0 ? SDLK_DOWN : SDLK_UP); frame(v, ed, false); }
    key(ed, SDLK_RIGHT);
    for (int i = 0; i < 3; ++i) frame(v, ed, false);  // the style's theme list
    const std::string from = v.styleName() + "/" + v.themeName();
    const double t0 = nowMs();
    key(ed, SDLK_RETURN);
    const double apply = nowMs() - t0;
    const double f0 = nowMs();
    char name[64];
    std::snprintf(name, sizeof name, "%s_after", tag);
    frame(v, ed, true, name);
    const double first = nowMs() - f0;
    std::printf("(b) switch %-27s %s -> %s/%s: Enter %8.1f  first frame %7.1f  total %8.1f ms\n", tag, from.c_str(),
                v.styleName().c_str(), v.themeName().c_str(), apply, first, apply + first);
}

static void openLevel(LevelViewer& v, size_t index, const char* tag) {
    const double t0 = nowMs();
    v.openLevel(index);
    const double load = nowMs() - t0;
    const double f0 = nowMs();
    v.render(1.0);
    const double first = nowMs() - f0;
    std::printf("(c) open level %-23s #%zu %s/%s: load %8.1f  first frame %7.1f  total %8.1f ms\n", tag, index,
                v.styleName().c_str(), v.themeName().c_str(), load, first, load + first);
}

int main(int argc, char** argv) {
    if (argc < 2) { std::printf("usage: mvr_theme_speed <game data folder> [more]\n"); return 2; }
    SDL_setenv("SDL_AUDIODRIVER", "dummy", 1);
    SDL_Init(SDL_INIT_VIDEO);
    IMG_Init(IMG_INIT_PNG);
    SDL_LogSetOutputFunction(logFn, nullptr);
    gQuiet = std::getenv("MVR_SPEED_VERBOSE") == nullptr;
    gShots = std::getenv("MVR_SPEED_SHOTS");
    if (gShots) fs::create_directories(gShots);
    SDL_Window* win = SDL_CreateWindow("theme speed", 0, 0, 1248, 720, SDL_WINDOW_HIDDEN);
    gR = SDL_CreateRenderer(win, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_TARGETTEXTURE);
    if (!gR) gR = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE);
    SDL_RenderSetLogicalSize(gR, 416, 240);
    std::vector<std::string> dirs(argv + 1, argv + argc);
    const char* env = std::getenv("MVR_PERF_DIR");
    const fs::path saveDir = (env ? fs::path(env) : fs::temp_directory_path() / "mvr_theme_speed") / "Save";
    if (!env) fs::remove_all(saveDir.parent_path());
    fs::create_directories(saveDir);
    const std::string spriteDir = (fs::path(dirs.front()) / "Resources" / "Sprite").string();
    TextureCache tex(gR);
    tex.setSearchPaths({spriteDir});
    UiSkin skin = UiSkin::load(tex, spriteDir);
    double t0 = nowMs();
    LevelViewer viewer(gR, dirs);
    Editor ed(gR, viewer, skin, saveDir.string());
    ed.open();
    std::printf("start: %.1f ms, %zu levels, stage %s/%s\n", nowMs() - t0, viewer.levelCount(), viewer.styleName().c_str(),
                viewer.themeName().c_str());
    for (int i = 0; i < 3; ++i) frame(viewer, ed, true);

    ed.setBackgroundPreviews(false);  // the idle pre-builder stays out of the numbers (it only runs in Edit mode after 1.5 s idle)
    // Icons first (Anthony: the picker's pictures take a while to show up): open, browse styles, close; open again.
    openPicker(viewer, ed, "icons: 1st open");
    browseStyles(viewer, ed, std::getenv("MVR_SPEED_BROWSE") ? std::atoi(std::getenv("MVR_SPEED_BROWSE")) : 8, "icons: 1st open");
    openPicker(viewer, ed, "icons: reopen");
    browseStyles(viewer, ed, 2, "icons: reopen");
    if (std::getenv("MVR_SPEED_ICONS_ONLY")) return 0;

    openPicker(viewer, ed, "1st open");
    switchStyle(viewer, ed, 2, "1st A->B");
    openPicker(viewer, ed, "2nd open");
    switchStyle(viewer, ed, -2, "back B->A");
    openPicker(viewer, ed, "3rd open");
    switchStyle(viewer, ed, 2, "2nd A->B (same)");
    openPicker(viewer, ed, "4th open");
    switchStyle(viewer, ed, 4, "B->C (new)");

    if (viewer.levelCount() > 2) {
        const size_t last = viewer.levelCount() - 1, mid = viewer.levelCount() / 2;
        openLevel(viewer, last, "1st (last level)");
        openLevel(viewer, mid, "1st (middle level)");
        openLevel(viewer, last, "2nd (last level again)");
        openLevel(viewer, mid, "2nd (middle again)");
    }
    std::printf("cache: %s\n", saveDir.parent_path().string().c_str());
    return 0;
}
