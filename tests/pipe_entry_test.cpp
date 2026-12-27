// Every pipe that has a destination can be entered: for each vertical Pipe (MapObject 1001, upright or upside-down) with a StageName, in
// the main stage and every sub-stage of a level file, Mario stands on / under its mouth, holds Down (Up), and must end up in another
// stage (e.g. Sub1 -> "MainStage", the name the editor writes for the main stage: it used to be unknown, the pipe did nothing).
// Prints one line per pipe. Also checks the stage name rule itself.
//   build/mvr_pipe_entry_test <data folder>... --file <level file>
#include <SDL.h>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>
#include "game/states/LevelViewer.h"

using namespace mvr;

static int failed = 0, checked = 0;
#define CHECK(c, msg)                                             \
    do {                                                          \
        if (!(c)) { ++failed; std::printf("FAIL: %s\n", msg); } \
        else std::printf("PASS: %s\n", msg);                       \
    } while (0)

int main(int argc, char** argv) {
    std::vector<std::string> dirs;
    std::string file;
    for (int i = 1; i < argc; ++i) {
        const std::string a = argv[i];
        if (a == "--file" && i + 1 < argc) file = argv[++i];
        else dirs.push_back(a);
    }
    CHECK(LevelViewer::isMainStageName("MainStage") && LevelViewer::isMainStageName("Main") && LevelViewer::isMainStageName(" MainStage") &&
              LevelViewer::isMainStageName("Main Stage") && LevelViewer::isMainStageName("Mainstage") && LevelViewer::isMainStageName("Main_Stage") &&
              !LevelViewer::isMainStageName("Sub1") && !LevelViewer::isMainStageName("Bonus1") && !LevelViewer::isMainStageName(""),
          "Stage names: MainStage / Main / Main Stage / Mainstage / Main_Stage / ' MainStage' are the main stage, Sub1 / Bonus1 / empty are not");
    if (dirs.empty() || file.empty()) { std::printf("%d failed (no level given: only the name rule was checked)\n", failed); return failed ? 1 : 0; }
    SDL_Init(SDL_INIT_VIDEO);
    SDL_Window* win = SDL_CreateWindow("pipes", 0, 0, 416, 240, SDL_WINDOW_HIDDEN);
    SDL_Renderer* r = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE | SDL_RENDERER_TARGETTEXTURE);
    {
        LevelViewer v(r, dirs);
        const size_t idx = v.addLevelFile(file);
        v.setPlaying(false);
        v.openLevel(idx);
        for (int s = 0; s < LevelViewer::kStageCount; ++s) {
            v.openLevel(idx);
            if (s > 0 && !v.stageExists(s)) continue;
            if (s > 0) v.switchStage(s);
            nlohmann::json pipes = nlohmann::json::array();
            for (const auto& o : v.level().raw["MapObject"])
                if (o.is_object() && o.value("Type", 0) == 1001 && o.contains("StageName") && !o.value("StageName", std::string()).empty()) pipes.push_back(o);
            for (const auto& o : pipes) {
                const int x = o.value("X", 0), y = o.value("Y", 0), dir0 = o.value("Direction", 0);
                const int dir = dir0 == 0 ? (o.value("UpToDown", true) ? 1 : 4) : dir0;
                if (dir != 1 && dir != 4) continue;  // sideways pipes: not covered here
                v.openLevel(idx);
                if (s > 0) v.switchStage(s);
                v.startPlaytest(x * 16.0f + 16.0f, dir == 1 ? y * 16.0f : (y + 1) * 16.0f + 16.0f);
                SDL_Event e{};
                e.type = SDL_KEYDOWN;
                e.key.keysym.sym = dir == 1 ? SDLK_DOWN : SDLK_UP;
                e.key.keysym.scancode = SDL_GetScancodeFromKey(e.key.keysym.sym);
                v.handleEvent(e);
                for (int t = 0; t < 120; ++t) v.tick();
                ++checked;
                const std::string why = v.takeHopNotice();  // "its room is missing": he climbed back out
                const bool ok = v.stage() != s || v.currentLevel() != idx;  // another area of this file, or another file (the classic levels)
                if (!ok) ++failed;
                std::printf("%s %s pipe at %d,%d dir %d -> %s (PipeType %d, ExitIndex %d): %s\n", ok ? "PASS" : "FAIL", LevelViewer::stageName(s).c_str(), x, y, dir,
                            o.value("StageName", std::string()).c_str(), o.value("PipeType", 0), o.value("ExitIndex", 0), ok ? "entered" : why.empty() ? "could not enter" : why.c_str());
                e.type = SDL_KEYUP;
                v.handleEvent(e);
                v.stopPlaytest();
            }
        }
    }
    std::printf("%d pipe(s) checked, %d failed\n", checked, failed);
    std::fflush(stdout);
    std::_Exit(failed ? 1 : 0);
}
