// Theme picker frame times: opens the editor's theme menu on real data and drives it like a player (open, wait for the
// pictures, step through every style, scroll the cards). Prints per-phase frame-time statistics (tick + draw).
// Run: build/mvr_theme_perf <game data folder> [more]   (writes only to a temp folder; set MVR_PERF_DIR to reuse one)
#include <SDL.h>
#include <SDL_image.h>
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <vector>
#include "engine/platform/Screen.h"
#include "engine/render/TextureCache.h"
#include "engine/ui/UiKit.h"
#include "game/editor/Editor.h"
#include "game/states/LevelViewer.h"

namespace fs = std::filesystem;
using namespace mvr;

static double nowMs() { return SDL_GetPerformanceCounter() * 1000.0 / SDL_GetPerformanceFrequency(); }
static void keyPress(Editor& ed, SDL_Keycode k, Uint16 mod = KMOD_NONE) {
    SDL_Event e{};
    e.type = SDL_KEYDOWN;
    e.key.keysym.sym = k;
    SDL_SetModState(static_cast<SDL_Keymod>(mod));
    ed.handleEvent(e);
    SDL_SetModState(KMOD_NONE);
}
static void wheel(Editor& ed, int dy) {
    SDL_Event e{};
    e.type = SDL_MOUSEWHEEL;
    e.wheel.y = dy;
    ed.handleEvent(e);
}
struct Stats {
    std::vector<double> ms;
    void frame(Editor& ed) {
        const double t = nowMs();
        ed.tick();
        ed.renderUi();
        ms.push_back(nowMs() - t);
    }
    void report(const char* what) {
        if (ms.empty()) return;
        std::vector<double> s = ms;
        std::sort(s.begin(), s.end());
        double sum = 0;
        int over = 0;
        for (double v : s) { sum += v; over += v > 16.7; }
        std::printf("%-34s frames %4zu  avg %6.2f  p95 %6.2f  max %7.2f ms  frames>16.7ms: %d\n", what, s.size(), sum / s.size(),
                    s[static_cast<size_t>(s.size() * 0.95)], s.back(), over);
        ms.clear();
    }
};

static void scenario(Editor& ed, const char* tag) {
    Stats st;
    char buf[96];
    keyPress(ed, SDLK_t, KMOD_LCTRL);
    for (int i = 0; i < 20; ++i) st.frame(ed);
    std::snprintf(buf, sizeof buf, "[%s] open, first 20 frames", tag);
    st.report(buf);
    for (int i = 0; i < 400; ++i) st.frame(ed);  // hands off: pictures fill in (first the cards, then idle fill)
    std::snprintf(buf, sizeof buf, "[%s] hands off, 400 frames", tag);
    st.report(buf);
    keyPress(ed, SDLK_TAB);  // style list
    for (int s = 0; s < 40; ++s) {  // down through the styles, 12 frames each (a key repeat is ~30 ms)
        keyPress(ed, SDLK_DOWN);
        for (int i = 0; i < 12; ++i) st.frame(ed);
    }
    std::snprintf(buf, sizeof buf, "[%s] step through styles", tag);
    st.report(buf);
    keyPress(ed, SDLK_RIGHT);
    for (int s = 0; s < 30; ++s) {  // scroll cards
        wheel(ed, s < 15 ? -1 : 1);
        for (int i = 0; i < 4; ++i) st.frame(ed);
    }
    std::snprintf(buf, sizeof buf, "[%s] scroll cards", tag);
    st.report(buf);
    keyPress(ed, SDLK_ESCAPE);
    ed.tick();
}

int main(int argc, char** argv) {
    if (argc < 2) { std::printf("usage: mvr_theme_perf <game data folder> [more]\n"); return 2; }
    SDL_Init(SDL_INIT_VIDEO);
    IMG_Init(IMG_INIT_PNG);
    SDL_Window* win = SDL_CreateWindow("theme perf", 0, 0, 1248, 720, SDL_WINDOW_HIDDEN);
    SDL_Renderer* r = SDL_CreateRenderer(win, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_TARGETTEXTURE);
    if (!r) r = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE);
    SDL_RenderSetLogicalSize(r, 416, 240);
    std::vector<std::string> dirs(argv + 1, argv + argc);
    const char* env = std::getenv("MVR_PERF_DIR");
    const fs::path saveDir = (env ? fs::path(env) : fs::temp_directory_path() / "mvr_theme_perf") / "Save";
    if (!env) fs::remove_all(saveDir.parent_path());
    fs::create_directories(saveDir);
    const std::string spriteDir = (fs::path(dirs.front()) / "Resources" / "Sprite").string();
    for (int run = 0; run < 2; ++run) {  // run 0: no pictures on disk; run 1: a new session with the PNG cache
        TextureCache tex(r);
        tex.setSearchPaths({spriteDir});
        UiSkin skin = UiSkin::load(tex, spriteDir);
        LevelViewer viewer(r, dirs);
        Editor ed(r, viewer, skin, saveDir.string());
        ed.open();
        scenario(ed, run == 0 ? "cold: no PNGs" : "warm: PNGs on disk");
        if (run == 1) scenario(ed, "second open, same session");
    }
    std::printf("cache: %s\n", saveDir.parent_path().string().c_str());
    return 0;
}
