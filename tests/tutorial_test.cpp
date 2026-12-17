// The first-time tutorial completes: Ours/Tutorial/Tutorial.map loads, a simple scripted player (hold right + run, jump
// now and then) reaches the flagpole without dying, every tip box shows once on the way, and the pipe room (Sub1) is in
// the level. Run: build/mvr_tutorial_tests <repo data/ours folder> <game data folder> [more folders]
#include <SDL.h>
#include <SDL_image.h>
#include <cstdio>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>
#include "engine/platform/Teardown.h"
#include "game/levels/Tutorial.h"
#include "game/states/LevelViewer.h"

using namespace mvr;

static int failures = 0;
static void check(bool ok, const std::string& what) {
    if (!ok) {
        ++failures;
        std::printf("FAIL %s\n", what.c_str());
    }
}

int main(int argc, char** argv) {
    if (argc < 3) {
        std::printf("usage: mvr_tutorial_tests <data/ours folder> <game data folder> [more folders]\n");
        return 2;
    }
    tutorial::Script script;
    std::string levelPath;
    check(tutorial::load({argv[1]}, script, levelPath), "Tutorial/tutorial.json + its level load");
    if (failures) return 1;

    std::vector<std::string> dirs(argv + 2, argv + argc);
    if (SDL_Init(SDL_INIT_VIDEO) != 0 || !(IMG_Init(IMG_INIT_PNG) & IMG_INIT_PNG)) {
        std::fprintf(stderr, "FAIL tutorial initialization: %s\n", SDL_GetError());
        return 1;
    }
    struct Cleanup {
        ~Cleanup() { IMG_Quit(); SDL_Quit(); }
    } cleanup;
    // The viewer owns textures. Destroy it before SDL destroys the renderer and its textures.
    std::unique_ptr<SDL_Window, decltype(&SDL_DestroyWindow)> win(
        SDL_CreateWindow("tutorial test", 0, 0, 416, 240, SDL_WINDOW_HIDDEN), SDL_DestroyWindow);
    const auto closeRenderer = [](SDL_Renderer* r) {
        shutdownBeforeRenderer();
        SDL_DestroyRenderer(r);
    };
    std::unique_ptr<SDL_Renderer, decltype(closeRenderer)> renderer(
        win ? SDL_CreateRenderer(win.get(), -1, SDL_RENDERER_SOFTWARE | SDL_RENDERER_TARGETTEXTURE) : nullptr,
        closeRenderer);
    if (!renderer) {
        std::fprintf(stderr, "FAIL tutorial renderer setup: %s\n", SDL_GetError());
        return 1;
    }
    LevelViewer v(renderer.get(), dirs);
    const size_t idx = v.addLevelFile(levelPath);
    v.newGame();
    v.setStopAtGoal(true);
    v.openLevel(idx);
    check(v.level().widthTiles == 128, "tutorial is 8 pages wide");
    check(v.stageExists(1), "the pipe room (Sub1) is in the level");
    v.setPlaying(true);
    v.releaseInput();

    tutorial::Tracker tracker;
    bool cleared = false;
    std::string ended = "time ran out";
    int jumpHold = 0, jumpGap = 0;
    for (int t = 0; t < 60 * 90; ++t) {
        // A player who jumps at each obstacle: the wall, the pit, the Goomba stretch, the pipes and the flagpole.
        const int tx = static_cast<int>(v.playerX()) / 16;
        const bool zone = (tx >= 32 && tx <= 35) || (tx >= 43 && tx <= 45) || (tx >= 56 && tx <= 66) || (tx >= 94 && tx <= 97) ||
                          (tx >= 104 && tx <= 107) || (tx >= 113 && tx <= 116);
        if (jumpHold > 0) --jumpHold;
        else if (zone && ++jumpGap > 6) { jumpHold = 22; jumpGap = 0; }
        PlayerInput in;
        in.right = true;
        in.run = true;
        in.jump = jumpHold > 0;
        v.setTestInput(in);
        v.tick();
        tracker.update(script, static_cast<int>(v.playerX()) / 16);
        const LevelViewer::Event ev = v.takeEvent();
        if (ev == LevelViewer::Event::Cleared) { cleared = true; break; }
        if (ev == LevelViewer::Event::Died) { ended = "died at x " + std::to_string(static_cast<int>(v.playerX()) / 16); break; }
        if (ev != LevelViewer::Event::None) { ended = "event " + std::to_string(static_cast<int>(ev)); break; }
    }
    check(cleared, "the scripted player clears the tutorial (" + ended + ")");
    check(tracker.seen().size() == script.tips.size(),
          "every tip showed once (" + std::to_string(tracker.seen().size()) + " of " + std::to_string(script.tips.size()) + ")");
    for (size_t i = 0; i < tracker.seen().size(); ++i)
        check(tracker.seen()[i] == static_cast<int>(i), "tips show in order");

    std::printf(failures ? "tutorial tests: %d FAILED\n" : "tutorial tests passed\n", failures);
    return failures ? 1 : 0;
}
