// G-16 ("Camera froze in Thwomp Caves"): fuzz every door pair and warp pipe of the chosen levels with Mario, Luigi, Blue
// Toad and Yellow Toad, by numbers. Each case: stand at the door / pipe mouth, take it, then run right and left; after
// every tick the player must stay inside the camera's view (a frozen camera lets the player walk off screen) unless the
// player died. Prints one line per case and a total; exit 1 if any case froze.
// Run: build/mvr_warp_camera_fuzz <name filter or "all"> <data folder>...   e.g. "Thwomp Caves"
#include <SDL.h>
#include <SDL_image.h>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>
#include "engine/platform/Screen.h"
#include "game/states/LevelViewer.h"

using namespace mvr;

namespace {
int cases = 0, frozen = 0, warped = 0;

// Player feet inside the view (a small margin: the camera's dead zone and look-ahead may trail by a few pixels).
bool inView(const LevelViewer& v) {
    const double px = v.playerX(), py = v.player().y();
    const double w = screenLayout().worldW, h = screenLayout().worldH;
    return px >= v.cameraX() - 8 && px <= v.cameraX() + w + 8 && py >= v.cameraY() - 32 && py <= v.cameraY() + h + 40;
}

// Ticks with the input; returns the first tick the player left the view (the camera froze), or -1.
int run(LevelViewer& v, const PlayerInput& in, int ticks, int lives0) {
    v.setTestInput(in);
    for (int t = 0; t < ticks; ++t) {
        v.tick();
        if (v.lives() != lives0) return -1;  // died: the camera stopping then is the death, not a freeze
        if (v.playing() && !inView(v)) return t;
    }
    return -1;
}

void report(const std::string& what, int bad, const LevelViewer& v) {
    ++cases;
    if (bad >= 0) {
        ++frozen;
        std::printf("FROZE: %s at tick %d: player %.1f,%.1f camera %.1f,%.1f stage %d\n", what.c_str(), bad, v.playerX(), v.player().y(),
                    v.cameraX(), v.cameraY(), v.stage());
    }
}

void fuzzStage(LevelViewer& v, const std::string& label, int stage, const std::string& who) {
    const std::string base = label + " stage " + std::to_string(stage) + " " + who;
    PlayerInput none, right, left, up, down;
    right.right = right.run = true;
    left.left = left.run = true;
    up.up = true;
    down.down = true;
    auto afterWarp = [&](const std::string& what, double x0, int stage0) {
        const int lives0 = v.lives();
        int bad = run(v, none, 60, lives0);  // the warp's own fade / slide / pipe walk
        if (std::fabs(v.playerX() - x0) > 48 || v.stage() != stage0) ++warped;
        if (bad < 0) bad = run(v, right, 120, lives0);
        if (bad < 0) bad = run(v, left, 120, lives0);
        report(what, bad, v);
    };
    for (size_t i = 0; i < v.doorCount(); ++i) {
        v.switchStage(stage);
        v.startPlaytest(v.doorX(i), v.doorY(i));
        const int lives0 = v.lives();
        run(v, none, 25, lives0);  // land, door cooldown over
        const double x0 = v.playerX();
        v.setTestInput(up);
        v.tick();
        afterWarp(base + " door " + std::to_string(i), x0, stage);
    }
    v.switchStage(stage);
    const auto warps = v.testWarps();
    for (size_t i = 0; i < warps.size(); ++i) {
        const auto& w = warps[i];
        v.switchStage(stage);
        const float T = 16.0f;
        float fx = w[1] * T + T, fy = w[2] * T;  // down pipe: stand on its head
        PlayerInput go = down;
        if (w[0] == 1) { fx = w[1] * T - 4; fy = (w[2] + 2) * T; go = right; }       // mouth facing left: walk right into it
        else if (w[0] == 3) { fx = w[1] * T + T + 4; fy = (w[2] + 2) * T; go = left; }  // mouth facing right: walk left into it
        else if (w[0] == 2) { fy = (w[2] + 3) * T; go = up; go.jump = true; }          // upside-down: jump up into it
        v.startPlaytest(fx, fy);
        const int lives0 = v.lives();
        run(v, none, 10, lives0);
        const double x0 = v.playerX();
        const int bad = run(v, go, 90, lives0);
        if (bad >= 0) { report(base + " pipe " + std::to_string(i) + " (going in)", bad, v); continue; }
        afterWarp(base + " pipe " + std::to_string(i) + " dir " + std::to_string(w[0]) + " at " + std::to_string(w[1]) + "," +
                      std::to_string(w[2]), x0, stage);
    }
}
}  // namespace

int main(int argc, char** argv) {
    if (argc < 3) { std::printf("usage: mvr_warp_camera_fuzz <name filter|all> <data folder>...\n"); return 2; }
    const std::string filter = argv[1];
    std::vector<std::string> dirs(argv + 2, argv + argc);
    SDL_Init(SDL_INIT_VIDEO);
    IMG_Init(IMG_INIT_PNG);
    SDL_Window* win = SDL_CreateWindow("warp fuzz", 0, 0, 416, 240, SDL_WINDOW_HIDDEN);
    SDL_Renderer* r = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE | SDL_RENDERER_TARGETTEXTURE);
    {
        LevelViewer v(r, dirs);
        v.setPlaying(false);
        int levels = 0;
        for (size_t i = 0; i < v.levelCount(); ++i) {
            const std::string label = v.levelLabel(i);
            if (filter != "all" && label.find(filter) == std::string::npos) continue;
            if (!v.openLevel(i) || v.loadFailed()) { std::printf("skip (load): %s\n", label.c_str()); continue; }
            ++levels;
            const int before = cases, frozeBefore = frozen;
            for (const char* who : {"Mario", "Luigi", "Toad", "YellowToad"}) {
                v.setCharacter(who);
                for (int st = 0; st < LevelViewer::kStageCount; ++st) {
                    if (st > 0 && !v.stageExists(st)) continue;
                    fuzzStage(v, label, st, who);
                }
            }
            std::printf("level: %s: %d cases, %d froze\n", label.c_str(), cases - before, frozen - frozeBefore);
        }
        std::printf("\n%d levels, %d cases (%d moved the player), %d froze\n", levels, cases, warped, frozen);
    }
    SDL_DestroyRenderer(r);
    SDL_DestroyWindow(win);
    return frozen ? 1 : 0;
}
