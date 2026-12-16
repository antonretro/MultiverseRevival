// Web player proof (Emscripten): one built-in CandyArcade stage, play only. No title, menus, editor, online or profile.
// The page (platform/web/shell.html) starts main() after a click, so the browser lets the audio start.
// Data: the free base data (no Nintendo assets) preloaded at /data/Base and /data/Ours (CMakeLists, MVR_WEB_DATA).
// Stage: ?level=<file in Base/Resources/Map/CandyNights> (default 1-1.map), passed in by the page as argv[1].
#include <SDL.h>
#include <SDL_image.h>
#include <emscripten.h>
#include <cstdio>
#include <memory>
#include <string>
#include <vector>
#include "engine/audio/Audio.h"
#include "engine/core/GameLoop.h"
#include "engine/platform/Window.h"
#include "game/states/LevelViewer.h"

using namespace mvr;

namespace {
// Heap objects: GameLoop::run never returns in the browser and main's stack is abandoned.
Window* g_window = nullptr;
LevelViewer* g_viewer = nullptr;
GameLoop* g_loop = nullptr;
int g_frames = 0;
double g_fpsT0 = 0;
}  // namespace

extern "C" EMSCRIPTEN_KEEPALIVE int mvr_web_fps() { return g_frames; }

int main(int argc, char** argv) {
    const std::string level = argc > 1 && argv[1] && *argv[1] ? argv[1] : "1-1.map";
    const std::vector<std::string> dataDirs = {"/data/Base", "/data/Ours"};

    g_window = new Window;
    if (!g_window->open("Multiverse Revival", 2, /*vsync=*/true)) { std::printf("web: window failed\n"); return 1; }
    IMG_Init(IMG_INIT_PNG);
    Audio::get().init();

    g_viewer = new LevelViewer(g_window->renderer(), dataDirs);
    LevelViewer& viewer = *g_viewer;
    const std::string path = "/data/Base/Resources/Map/CandyNights/" + level;
    const size_t idx = viewer.addLevelFile(path);
    viewer.newGame();  // as the app's play start: a new game, then the stage
    if (!viewer.openLevel(idx)) std::printf("web: could not open %s: %s\n", path.c_str(), viewer.status().c_str());
    viewer.setPlaying(true);
    viewer.releaseInput();
    std::printf("web: %s\n", viewer.status().c_str());

    g_loop = new GameLoop;
    g_fpsT0 = emscripten_get_now();
    GameLoop::Callbacks cb;
    cb.pollEvents = [] {
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_KEYDOWN || e.type == SDL_KEYUP) g_viewer->handleEvent(e);
        }
        return true;
    };
    cb.tick = [] {
        g_viewer->tick();
        Audio::get().pump();
    };
    cb.render = [](double alpha) {
        Window& w = *g_window;
        w.beginWorld();
        g_viewer->render(alpha);
        w.endWorld();
        w.beginUi();
        g_viewer->renderHud();
        w.endUi();
        w.present();
        static int count = 0;
        ++count;
        const double now = emscripten_get_now();
        if (now - g_fpsT0 >= 1000.0) { g_frames = count; count = 0; g_fpsT0 = now; }
    };
    g_loop->run(cb);
    return 0;
}
