// Every pipe that has a destination can be entered: for each vertical Pipe (MapObject 1001, upright or upside-down) of a level file with a
// StageName, Mario stands on / under its mouth, holds Down (Up), and must end up in another stage. Prints one line per pipe.
//   build/mvr_pipe_entry_test <data folder>... --file <level file>
#include <SDL.h>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>
#include "game/states/LevelViewer.h"

using namespace mvr;

int main(int argc, char** argv) {
    std::vector<std::string> dirs;
    std::string file;
    for (int i = 1; i < argc; ++i) {
        const std::string a = argv[i];
        if (a == "--file" && i + 1 < argc) file = argv[++i];
        else dirs.push_back(a);
    }
    if (dirs.empty() || file.empty()) { std::printf("usage: mvr_pipe_entry_test <data folder>... --file <level>\n"); return 2; }
    SDL_Init(SDL_INIT_VIDEO);
    SDL_Window* win = SDL_CreateWindow("pipes", 0, 0, 416, 240, SDL_WINDOW_HIDDEN);
    SDL_Renderer* r = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE | SDL_RENDERER_TARGETTEXTURE);
    int failed = 0, checked = 0;
    {
        LevelViewer v(r, dirs);
        const size_t idx = v.addLevelFile(file);
        v.setPlaying(false);
        v.openLevel(idx);
        const nlohmann::json pipes = [&] {
            nlohmann::json out = nlohmann::json::array();
            for (const auto& o : v.level().raw["MapObject"])
                if (o.is_object() && o.value("Type", 0) == 1001 && o.contains("StageName")) out.push_back(o);
            return out;
        }();
        for (const auto& o : pipes) {
            const int x = o.value("X", 0), y = o.value("Y", 0), dir0 = o.value("Direction", 0);
            const int dir = dir0 == 0 ? (o.value("UpToDown", true) ? 1 : 4) : dir0;
            if (dir != 1 && dir != 4) continue;  // sideways pipes: not covered here
            v.openLevel(idx);
            v.startPlaytest(dir == 1 ? x * 16.0f + 16.0f : x * 16.0f + 16.0f, dir == 1 ? y * 16.0f : (y + 1) * 16.0f + 16.0f);
            SDL_Event e{};
            e.type = SDL_KEYDOWN;
            e.key.keysym.sym = dir == 1 ? SDLK_DOWN : SDLK_UP;
            e.key.keysym.scancode = SDL_GetScancodeFromKey(e.key.keysym.sym);
            v.handleEvent(e);
            for (int t = 0; t < 120; ++t) v.tick();
            ++checked;
            const bool ok = v.stage() != 0;
            if (!ok) ++failed;
            std::printf("%s pipe at %d,%d dir %d -> %s (PipeType %d, ExitIndex %d): %s\n", ok ? "PASS" : "FAIL", x, y, dir, o.value("StageName", std::string()).c_str(),
                        o.value("PipeType", 0), o.value("ExitIndex", 0), ok ? "entered" : "could not enter");
            e.type = SDL_KEYUP;
            v.handleEvent(e);
            v.stopPlaytest();
        }
    }
    std::printf("%d pipe(s) checked, %d failed\n", checked, failed);
    std::fflush(stdout);
    std::_Exit(failed ? 1 : 0);
}
