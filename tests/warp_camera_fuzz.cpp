// G-16 ("Camera froze in Thwomp Caves"): fuzz every door pair and warp pipe of the chosen levels with Mario, Luigi, Blue
// Toad and Yellow Toad, by numbers. Main-stage warps are taken from the main stage; every warp of the sub-stage they lead
// to is then taken from there (so a sub-stage's way back works, as in play). After each warp the player waits, runs right
// and runs left; after every tick the player must stay inside the camera's view (a frozen camera lets the player walk
// off screen) unless the player died or fell below the stage. One line per frozen case, per-level totals; exit 1 if any.
// Run: build/mvr_warp_camera_fuzz <name filter or "all"> <data folder>...   e.g. "Thwomp Caves"   (-v: every case)
#include <SDL.h>
#include <SDL_image.h>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
#include "engine/platform/Screen.h"
#include "game/states/LevelViewer.h"

using namespace mvr;

namespace {
int cases = 0, frozen = 0, warped = 0;
bool verbose = false;

// Player feet inside the view (a margin: the camera's dead zone and look-ahead may trail by a few pixels).
bool inView(const LevelViewer& v) {
    const double px = v.playerX(), py = v.player().y();
    if (py > v.level().heightTiles * 16.0) return true;  // fell below the stage: a death, the camera stops there on purpose
    const double w = screenLayout().worldW, h = screenLayout().worldH;
    return px >= v.cameraX() - 8 && px <= v.cameraX() + w + 8 && py >= v.cameraY() - 32 && py <= v.cameraY() + h + 40;
}

// Ticks with the input; returns the first tick the player left the view (the camera froze), or -1.
int run(LevelViewer& v, const PlayerInput& in, int ticks) {
    const int lives0 = v.lives();
    v.setTestInput(in);
    for (int t = 0; t < ticks; ++t) {
        v.tick();
        if (v.lives() != lives0) return -1;  // died: the camera stopping then is the death, not a freeze
        if (v.playing() && !inView(v)) return t;
    }
    return -1;
}

void report(const std::string& what, int bad, LevelViewer& v, bool moved) {
    ++cases;
    if (moved) ++warped;
    if (bad >= 0) {
        ++frozen;
        std::printf("FROZE: %s at tick %d: player %.1f,%.1f camera %.1f,%.1f stage %d\n", what.c_str(), bad, v.playerX(), v.player().y(),
                    v.cameraX(), v.cameraY(), v.stage());
        // Does the camera ever catch up? (a slow catch-up or a warp still fading vs a real freeze)
        v.setTestInput({});
        int back = -1;
        for (int t = 1; t <= 300 && back < 0; ++t) {
            v.tick();
            if (inView(v)) back = t;
        }
        if (back >= 0) std::printf("       back in view %d ticks later (camera %.1f,%.1f)\n", back, v.cameraX(), v.cameraY());
        else std::printf("       STILL out of view after 300 ticks: player %.1f,%.1f camera %.1f,%.1f playing %d\n", v.playerX(), v.player().y(),
                         v.cameraX(), v.cameraY(), v.playing() ? 1 : 0);
    } else if (verbose) {
        std::printf("ok:    %s%s: player %.1f,%.1f camera %.1f,%.1f stage %d\n", what.c_str(), moved ? "" : " (did not warp)", v.playerX(),
                    v.player().y(), v.cameraX(), v.cameraY(), v.stage());
    }
}

// Stand at warp pipe w and take it: true when the player was carried somewhere (another stage or far away).
bool takePipe(LevelViewer& v, const std::array<int, 3>& w) {
    const float T = 16.0f;
    float fx = w[1] * T + T, fy = w[2] * T;  // down pipe: stand on its head
    PlayerInput go;
    go.down = true;
    if (w[0] == 1) { fx = w[1] * T - 6; fy = (w[2] + 2) * T; go = {}; go.right = true; }           // mouth facing left
    else if (w[0] == 3) { fx = (w[1] + 1) * T + 6; fy = (w[2] + 2) * T; go = {}; go.left = true; }  // mouth facing right
    else if (w[0] == 2) { fy = (w[2] + 1) * T + 26; go = {}; go.up = true; }                     // upside-down: just below
    const int stage0 = v.stage();
    v.testPlacePlayer(fx, fy);
    const double x0 = fx, y0 = fy;
    v.setTestInput(go);
    for (int t = 0; t < 140; ++t) {
        if (w[0] == 2) v.testPlacePlayer(fx, fy);  // hold under the mouth (no ground there): the pipe takes him on Up
        v.tick();
        if (v.stage() != stage0 || std::fabs(v.playerX() - x0) > 64 || std::fabs(v.player().y() - y0) > 96) return true;
    }
    return false;
}

void afterWarp(LevelViewer& v, const std::string& what, bool moved) {
    PlayerInput none, right, left;
    right.right = right.run = true;
    left.left = left.run = true;
    int bad = run(v, none, 60);  // the warp's own fade / slide / pipe walk
    if (bad < 0) bad = run(v, right, 120);
    if (bad < 0) bad = run(v, left, 120);
    report(what, bad, v, moved);
}

void fuzzLevel(LevelViewer& v, const std::string& label, const std::string& who) {
    const std::string base = label + " " + who;
    PlayerInput up;
    up.up = true;
    auto fresh = [&]() { v.switchStage(0); v.startPlaytest(); run(v, {}, 10); };
    fresh();
    for (size_t i = 0; i < v.doorCount(); ++i) {
        fresh();
        v.testPlacePlayer(v.doorX(i), v.doorY(i));
        run(v, {}, 25);  // land, door cooldown over
        const double x0 = v.playerX();
        v.setTestInput(up);
        v.tick();
        afterWarp(v, base + " main door " + std::to_string(i), std::fabs(v.playerX() - x0) > 48);
    }
    fresh();
    const auto mainWarps = v.testWarps();
    for (size_t i = 0; i < mainWarps.size(); ++i) {
        fresh();
        const std::string w = base + " main pipe " + std::to_string(i) + " (dir " + std::to_string(mainWarps[i][0]) + " at " +
                              std::to_string(mainWarps[i][1]) + "," + std::to_string(mainWarps[i][2]) + ")";
        const bool moved = takePipe(v, mainWarps[i]);
        afterWarp(v, w, moved);
        if (!moved || v.stage() == 0) continue;
        // Into a sub-stage: take each of its warps from there (its way back now works), and its doors.
        const int sub = v.stage();
        fresh();
        takePipe(v, mainWarps[i]);
        run(v, {}, 60);
        const auto subWarps = v.testWarps();
        const size_t subDoors = v.doorCount();
        for (size_t j = 0; j < subWarps.size(); ++j) {
            fresh();
            if (!takePipe(v, mainWarps[i]) || v.stage() != sub) break;
            run(v, {}, 60);
            const bool m = takePipe(v, subWarps[j]);
            afterWarp(v, w + " -> stage " + std::to_string(sub) + " pipe " + std::to_string(j), m);
        }
        for (size_t j = 0; j < subDoors; ++j) {
            fresh();
            if (!takePipe(v, mainWarps[i]) || v.stage() != sub) break;
            run(v, {}, 60);
            v.testPlacePlayer(v.doorX(j), v.doorY(j));
            run(v, {}, 25);
            const double x0 = v.playerX();
            v.setTestInput(up);
            v.tick();
            afterWarp(v, w + " -> stage " + std::to_string(sub) + " door " + std::to_string(j), std::fabs(v.playerX() - x0) > 48);
        }
    }
}
}  // namespace

int main(int argc, char** argv) {
    std::vector<std::string> args(argv + 1, argv + argc);
    if (!args.empty() && args[0] == "-v") { verbose = true; args.erase(args.begin()); }
    if (args.size() < 2) { std::printf("usage: mvr_warp_camera_fuzz [-v] <name filter|all> <data folder>...\n"); return 2; }
    const std::string filter = args[0];
    std::vector<std::string> dirs(args.begin() + 1, args.end());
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
            const int before = cases, frozeBefore = frozen, warpedBefore = warped;
            for (const char* who : {"Mario", "Luigi", "Toad", "YellowToad"}) {
                v.setCharacter(who);
                fuzzLevel(v, label, who);
            }
            std::printf("level: %s: %d cases, %d warped, %d froze\n", label.c_str(), cases - before, warped - warpedBefore, frozen - frozeBefore);
        }
        std::printf("\n%d levels, %d cases (%d warped), %d froze\n", levels, cases, warped, frozen);
    }
    SDL_DestroyRenderer(r);
    SDL_DestroyWindow(win);
    return frozen ? 1 : 0;
}
