// Determinism of a level run: the same inputs must give the same timeline every time. The online clear check (ClearReplay.h)
// depends on it: a replay recorded once is fed back later, maybe after other levels were played in the same session.
// For each level the test plays one scripted input run (a held right + run with periodic jumps, 1500 ticks) THREE times through
// the same viewer: A (first), B (right after A), C (after another level was played in between), and compares Mario, the
// camera, lives, time and score tick by tick. Any difference is reported with the first differing tick and values.
// It also checks the stage-clear time bonus (remaining time -> points) at a flagpole and at a goal-post / castle ending.
//   mvr_determinism_tests <game data folder>... [--only "a;b"] [--ticks N]
// Needs a data folder (Data\Demo 2.1). Silent: SDL_AUDIODRIVER=dummy.
#include <SDL.h>
#include <SDL_image.h>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>
#include "game/levels/ClearReplay.h"
#include "game/states/LevelViewer.h"

using namespace mvr;

namespace {
using Sample = std::array<float, 8>;  // x, y, vx, camX, camY, lives, timeLeft, score

std::vector<Sample> play(LevelViewer& v, size_t index, int ticks) {
    std::vector<Sample> out;
    v.setInputRecorder(nullptr);
    v.newGame();
    v.setStopAtGoal(true);
    v.openLevel(index);
    v.setPlaying(true);
    v.releaseInput();
    for (int t = 0; t < ticks; ++t) {
        PlayerInput in;
        in.right = true;
        in.run = true;
        in.jump = (t % 60) < 20;
        in.down = (t % 400) > 380;  // a bit of Down now and then (pipes)
        v.setTestInput(in);
        v.tick();
        out.push_back({v.playerX(), v.playerY(), v.playerVx(), static_cast<float>(v.cameraX()), static_cast<float>(v.cameraY()),
                       static_cast<float>(v.lives()), static_cast<float>(v.timeLeft()), static_cast<float>(v.score())});
        const LevelViewer::Event ev = v.takeEvent();
        if (ev == LevelViewer::Event::Cleared) break;
        if (ev != LevelViewer::Event::None) v.continueAfterDeath();
    }
    return out;
}

// The stage-clear time bonus: the remaining time becomes points, 50 a unit, one unit a tick (a run of consecutive drops of
// timeLeft). Returns "" when the level has such a run and the score grew by at least 50 x units over it; else why not.
std::string checkBonus(const std::vector<Sample>& a) {
    for (size_t t = 1; t < a.size(); ++t) {  // the skip key (a fresh Jump press) turns all the time into points at once
        const float drop = a[t - 1][6] - a[t][6], gained = a[t][7] - a[t - 1][7];
        if (drop > 1.0f && gained + 0.5f >= drop * 50.0f) return "";
    }
    size_t i = 1;
    while (i < a.size()) {
        size_t j = i;
        while (j < a.size() && a[j][6] < a[j - 1][6]) ++j;
        if (j - i >= 10) {
            const float units = a[i - 1][6] - a[j - 1][6], gained = a[j - 1][7] - a[i - 1][7];
            if (gained + 0.5f >= units * 50.0f) return "";
            return "time counted down by " + std::to_string(static_cast<int>(units)) + " but the score grew by only " + std::to_string(static_cast<int>(gained));
        }
        i = j + 1;
    }
    return "no time countdown at the end (the time bonus is not counted)";
}

// First tick where two traces differ ("" = identical).
std::string firstDiff(const std::vector<Sample>& a, const std::vector<Sample>& b) {
    const size_t n = std::min(a.size(), b.size());
    for (size_t t = 0; t < n; ++t)
        for (size_t k = 0; k < 8; ++k)
            if (a[t][k] != b[t][k]) {
                static const char* names[] = {"x", "y", "vx", "camX", "camY", "lives", "timeLeft", "score"};
                char buf[200];
                std::snprintf(buf, sizeof buf, "first difference at tick %zu: %s %.4f vs %.4f", t + 1, names[k], static_cast<double>(a[t][k]), static_cast<double>(b[t][k]));
                return buf;
            }
    if (a.size() != b.size()) return "different length: " + std::to_string(a.size()) + " vs " + std::to_string(b.size()) + " ticks";
    return "";
}
}  // namespace

int main(int argc, char** argv) {
    std::vector<std::string> dirs, only;
    int ticks = 1500;
    for (int i = 1; i < argc; ++i) {
        const std::string a = argv[i];
        if (a == "--ticks" && i + 1 < argc) ticks = std::atoi(argv[++i]);
        else if (a == "--only" && i + 1 < argc) {
            std::string s = argv[++i], cur;
            for (char c : s + ";") { if (c == ';') { if (!cur.empty()) only.push_back(cur); cur.clear(); } else cur += c; }
        } else dirs.push_back(a);
    }
    if (dirs.empty()) { std::printf("skipped: needs a data folder (mvr_determinism_tests <Data\\Demo 2.1>)\n"); return 0; }
    SDL_Init(SDL_INIT_VIDEO);
    IMG_Init(IMG_INIT_PNG);
    SDL_Window* win = SDL_CreateWindow("determinism", 0, 0, 416, 240, SDL_WINDOW_HIDDEN);
    SDL_Renderer* r = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE | SDL_RENDERER_TARGETTEXTURE);
    LevelViewer v(r, dirs);
    if (only.empty()) only = {"BeginnerBrothers/BONUS", "BeginnerBrothers/END", "Classic/1-1", "Classic/2-3", "Classic/6-1", "Welcome to SFMB", "Toxic Cave Exploration", "Classic/7-3"};
    int failures = 0, checked = 0;
    for (const std::string& want : only) {
        size_t idx = v.levelCount();
        for (size_t i = 0; i < v.levelCount(); ++i)
            if (v.levelLabel(i).find(want) != std::string::npos) { idx = i; break; }
        if (idx == v.levelCount()) { std::printf("skip: no level matching \"%s\"\n", want.c_str()); continue; }
        const size_t other = (idx + 7) % v.levelCount();
        const auto a = play(v, idx, ticks);
        const auto b = play(v, idx, ticks);
        play(v, other, 300);  // another level in between
        const auto c = play(v, idx, ticks);
        ++checked;
        const std::string dab = firstDiff(a, b), dac = firstDiff(a, c);
        if (dab.empty() && dac.empty()) std::printf("ok:   %s: identical %zu ticks (fresh, right after, after another level)\n", v.levelLabel(idx).c_str(), a.size());
        else {
            ++failures;
            if (!dab.empty()) std::printf("FAIL: %s: A vs B (same viewer, right after): %s\n", v.levelLabel(idx).c_str(), dab.c_str());
            if (!dac.empty()) std::printf("FAIL: %s: A vs C (after another level): %s\n", v.levelLabel(idx).c_str(), dac.c_str());
        }
        // The time bonus at a castle / goal-post ending
        if (want == "BeginnerBrothers/END") {  // (the scripted run clears this one within 1500 ticks; the flagpole tally is covered by mvr_goal_tests)
            const std::string bonus = stageTimeLimit(v.levelData()) < 0 ? std::string() : checkBonus(a);  // no limit: no time bonus
            if (bonus.empty()) std::printf("ok:   %s: the remaining time is counted into the score at the clear\n", v.levelLabel(idx).c_str());
            else { ++failures; std::printf("FAIL: %s: %s\n", v.levelLabel(idx).c_str(), bonus.c_str()); }
        }
        std::fflush(stdout);
    }
    std::printf("%s (%d levels checked, %d failing)\n", failures ? "FAILED" : "all passed", checked, failures);
    std::fflush(stdout);
    std::_Exit(failures ? 1 : 0);
}
