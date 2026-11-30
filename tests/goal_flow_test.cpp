// Clear sequences never stall (docs/gameflow_parity.md, castle soft-lock plan).
// Run: build/mvr_goal_flow_tests <game data folder> [more folders]   (each needs Resources/Map)
// A shipped level that a scripted autoplay clears with the clear-check start (stop at goal) is played again in FREE PLAY (stop at
// goal off, like a level opened from Levels / Stage Select). The old code restarted the level at the end of the sequence or, with a
// goal box, reported a Cleared nobody handled. Now the sequence must end within N seconds with Event::Cleared, or by loading the
// level's next stage, and it must never end by restarting the same level.
#include <SDL.h>
#include <SDL_image.h>
#include <algorithm>
#include <cstdio>
#include <string>
#include <vector>
#include "game/states/LevelViewer.h"

using namespace mvr;

static int failures = 0;
static void check(bool ok, const std::string& what) {
    if (!ok) {
        ++failures;
        std::printf("FAIL %s\n", what.c_str());
    }
}

static PlayerInput script(int t) {
    PlayerInput in;
    in.right = true;
    in.run = true;
    in.jump = (t % 50) < 25;
    return in;
}

static void start(LevelViewer& v, size_t idx, bool stopAtGoal) {
    v.newGame();
    v.setStopAtGoal(stopAtGoal);
    v.openLevel(idx);
    v.setPlaying(true);
    v.releaseInput();
}

// Ticks the script on `idx` for at most `maxTicks`; returns the tick of the first Cleared (or -1) and fills `how`.
static int clearTick(LevelViewer& v, size_t idx, bool stopAtGoal, int maxTicks, bool& movedOn) {
    start(v, idx, stopAtGoal);
    movedOn = false;
    for (int t = 0; t < maxTicks; ++t) {
        v.setTestInput(script(t));
        v.tick();
        const LevelViewer::Event ev = v.takeEvent();
        if (ev == LevelViewer::Event::Cleared) return t;
        if (ev != LevelViewer::Event::None) return -1;
        if (v.currentLevel() != idx) { movedOn = true; return t; }  // the level's next stage was loaded
    }
    return -1;
}

int main(int argc, char** argv) {
    if (argc < 2) {
        std::printf("usage: mvr_goal_flow_tests <game data folder> [more folders]\n");
        return 2;
    }
    std::vector<std::string> dirs(argv + 1, argv + argc);
    SDL_Init(SDL_INIT_VIDEO);
    IMG_Init(IMG_INIT_PNG);
    SDL_Window* win = SDL_CreateWindow("goal flow test", 0, 0, 416, 240, SDL_WINDOW_HIDDEN);
    SDL_Renderer* r = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE | SDL_RENDERER_TARGETTEXTURE);
    LevelViewer v(r, dirs);

    constexpr int kSequenceTicks = 60 * 50;  // N: the whole sequence (watchdog 45 s) plus slack
    int tried = 0, passed = 0;
    const size_t n = std::min<size_t>(v.levelCount(), 120);
    for (size_t i = 0; i < n && passed < 6; ++i) {
        bool moved = false;
        const int t = clearTick(v, i, true, 3000, moved);
        if (t < 0) continue;  // not cleared by the simple autoplay: not a candidate
        ++tried;
        bool movedFree = false;
        const int tf = clearTick(v, i, false, t + kSequenceTicks, movedFree);
        check(tf >= 0, "level " + std::to_string(i) + " (" + v.levelPath(i) + "): free play ended its clear sequence (Cleared or next stage) within " +
                           std::to_string(kSequenceTicks / 60) + " s after the goal");
        if (tf >= 0) ++passed;
    }
    std::printf("%d cleared levels tried, %d moved on in free play\n", tried, passed);
    check(tried > 0, "at least one shipped level is cleared by the scripted autoplay");

    SDL_DestroyRenderer(r);
    SDL_DestroyWindow(win);
    std::printf(failures ? "goal flow tests: %d FAILED\n" : "goal flow tests passed\n", failures);
    return failures ? 1 : 0;
}
