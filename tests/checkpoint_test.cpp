// Where a lost life starts again when the level has sub-areas (GitHub #83). Made-up levels and our own data only, so it runs on GitHub.
// Run: build/mvr_checkpoint_tests <repo>/data/ours
#define SDL_MAIN_HANDLED
#include <SDL.h>
#include <SDL_image.h>

#include <cmath>
#include <cstdio>

#include "game/states/LevelViewer.h"

using namespace mvr;

static int failures = 0;
#define CHECK(ok, what) do { if (!(ok)) { ++failures; std::printf("FAIL: %s (stage %d, x %.2f)\n", what, v.stage(), v.playerX()); } else std::printf("ok   %s\n", what); } while (0)

static void play(LevelViewer& v, int ticks) {
    for (int i = 0; i < ticks; ++i) v.tick();
}

int main(int argc, char** argv) {
    if (argc < 2) { std::printf("usage: mvr_checkpoint_tests <data folder>\n"); return 2; }
    SDL_SetHint(SDL_HINT_VIDEODRIVER, "dummy");
    SDL_Init(SDL_INIT_VIDEO);
    IMG_Init(IMG_INIT_PNG);
    SDL_Window* win = SDL_CreateWindow("checkpoint test", 0, 0, 416, 240, SDL_WINDOW_HIDDEN);
    SDL_Renderer* r = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE);
    {
        LevelViewer v(r, {argv[1]});
        // GitHub #83: a checkpoint in a sub-area brings him back there, one in the main area also after a death in a sub-area,
        // no checkpoint = the main area's start, and a new play forgets it.
        const auto dieAndGoOn = [&] {
            v.giveUpLife();
            for (int i = 0; i < 400 && v.takeEvent() == LevelViewer::Event::None; ++i) v.tick();
            v.continueAfterDeath();
        };
        const auto at = [&](int stage, float x) { return v.stage() == stage && std::fabs(v.playerX() - x) < 0.01f; };
        v.newLevel("batch1sub");
        v.switchStage(1);
        v.addObject("EventObject", 6018, 56, 200);
        v.switchStage(0);
        v.startPlaytest(100, 208);
        play(v, 2);
        v.switchStage(1);
        play(v, 5);
        dieAndGoOn();
        CHECK(at(1, 56), "Checkpoint in a sub-area: Mario comes back in that area, at the flag");
        play(v, 5);
        dieAndGoOn();
        CHECK(at(1, 56), "Checkpoint in a sub-area: also after a second death");
        v.switchStage(0);
        play(v, 5);
        dieAndGoOn();
        CHECK(at(1, 56), "Checkpoint in a sub-area: also when the life is lost back in the main area");
        v.stopPlaytest();
        v.switchStage(0);
        v.startPlaytest(100, 208);
        play(v, 2);
        dieAndGoOn();
        CHECK(at(0, 100), "Checkpoint: a new play forgets the old one");
        v.stopPlaytest();

        v.newLevel("batch1main");
        v.addObject("EventObject", 6018, 200, 200);
        v.switchStage(1);
        v.switchStage(0);
        v.startPlaytest(190, 208);
        play(v, 3);
        v.switchStage(1);
        play(v, 3);
        dieAndGoOn();
        CHECK(at(0, 200), "Checkpoint in the main area: kept when the life is lost in a sub-area");
        v.stopPlaytest();

        v.newLevel("batch1none");
        v.switchStage(1);
        v.switchStage(0);
        v.startPlaytest(-1, -1);
        const float startX = v.playerX();
        play(v, 2);
        v.switchStage(1);
        play(v, 3);
        dieAndGoOn();
        CHECK(at(0, startX), "No checkpoint: a life lost in a sub-area starts the level again");
        v.stopPlaytest();
    }
    SDL_DestroyRenderer(r);
    SDL_DestroyWindow(win);
    SDL_Quit();
    std::printf("checkpoint tests: %s\n", failures ? "FAILED" : "all passed");
    return failures ? 1 : 0;
}
