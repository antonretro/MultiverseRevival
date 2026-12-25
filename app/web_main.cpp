// Browser-only player. The page mounts selected resources and the requested level in MEMFS.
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

#include "engine/assets/StyleCatalog.h"
#include <filesystem>
#include "game/levels/ClearReplay.h"
#include <fstream>
#include <cstdlib>

EM_JS(int, stageInput, (), { return Module.input(); });
static int unavailable() {
    EM_ASM({ Module.error("This stage could not be opened. Try the desktop version."); });
    return 1;
}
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
    const std::string path = "/shared.sfmb_map";
    std::vector<std::string> dataDirs;
    for (int i = 1; i < argc; ++i) {
        std::string dir(argv[i]);
        if (dir.starts_with("/data/Data/") && dir.find("..") == std::string::npos)
            dataDirs.push_back(dir);
    }
    dataDirs.push_back("/data/Base");
    dataDirs.push_back("/data/Ours");
    StyleCatalog::addPackDir("/data/Data/Styles");
    try {
        auto level = loadLevel(path);
        if (!level.raw.is_object()) return unavailable();
    } catch (...) { return unavailable(); }
    g_window = new Window;
    if (!g_window->open("Multiverse Revival", 2, /*vsync=*/true)) { std::printf("web: window failed\n"); return 1; }
    IMG_Init(IMG_INIT_PNG);
    Audio::get().init();

    g_viewer = new LevelViewer(g_window->renderer(), dataDirs);
    LevelViewer& viewer = *g_viewer;

    const size_t idx = viewer.addLevelFile(path);
    viewer.newGame();  // as the app's play start: a new game, then the stage
    if (!viewer.openLevel(idx)) return unavailable();
    viewer.setStopAtGoal(true);
    viewer.setPlaying(true);
    viewer.releaseInput();
    std::printf("web: %s\n", viewer.status().c_str());

    EM_ASM({ Module.started(); });
    g_loop = new GameLoop;
    g_fpsT0 = emscripten_get_now();
    GameLoop::Callbacks cb;
    cb.pollEvents = [] {
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            // Keyboard, controller and touch all go through stageInput().
        }
        return true;
    };
    cb.tick = [] {
        const int mask = stageInput();
        if (mask < 0) return;
        if (mask & 256) g_viewer->dismissBrowserDialogue();
        if (g_viewer->dialogueBlocking()) g_viewer->setDialogueLayout(DialogueLayout{});
        auto pad = inputFromMask(static_cast<uint8_t>(mask));
        pad.spin = (mask & 128) != 0;
        g_viewer->setTestInput(pad);
        g_viewer->tick();
        switch (g_viewer->takeEvent()) {
            case LevelViewer::Event::Died: g_viewer->continueAfterDeath(); break;
            case LevelViewer::Event::Cleared: EM_ASM({ Module.finish("Stage clear!"); }); break;
            case LevelViewer::Event::GameOver: EM_ASM({ Module.finish("Game over"); }); break;
            case LevelViewer::Event::TimeUp: EM_ASM({ Module.finish("Time is up"); }); break;
            default: break;
        }
        Audio::get().pump();
    };
    cb.render = [](double alpha) {
        Window& w = *g_window;
        w.beginWorld();
        g_viewer->render(alpha);
        w.endWorld();
        w.beginUi();
        g_viewer->renderHud();
        // The browser displays a scrollable, immediately readable page. Feed
        // the layout back to the simulation so a press can dismiss the box.
        const auto& box = g_viewer->dialogue();
        static bool visible = false;
        static std::string lastText, lastSpeaker;
        if (box.on && (!visible || lastText != box.text || lastSpeaker != box.speaker)) {
            lastText = box.text;
            lastSpeaker = box.speaker;
            g_viewer->setDialogueLayout(DialogueLayout{});
            EM_ASM({ Module.dialogue(UTF8ToString($0), UTF8ToString($1), !!$2); },
                   box.speaker.c_str(), box.text.c_str(), int(box.blocking));
        } else if (!box.on && visible) {
            EM_ASM({ Module.dialogue(null); });
        }
        visible = box.on;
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
