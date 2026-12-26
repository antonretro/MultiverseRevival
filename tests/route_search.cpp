// Route search (ours, 2.0): finds a real button sequence that finishes a level, by playing it over and over headless. The level
// bot knows the usual ways through a level; this one knows nothing, so it also finds ways past breakable crates, bouncing blocks
// and the like. Proof that a rebuilt stage can be finished (tools/showcase).
//   build/mvr_route_search <level file> <data folder>... [--seconds N] [--toward right|left|up|down] [--seed N] [--pull PX]
// Prints the keys as "from-to:KEYS;..." for the snapshot run's MVR_SHOT_INPUT (L R U D, J = jump, B = run).
// How: it remembers, per 24 px cell reached (and number of crates left), the shortest input that got there alive, picks a far one that was not tried often,
// replays it from the start and goes on from there with random keys.
#include <SDL.h>
#include <SDL_image.h>
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <random>
#include <string>
#include <tuple>
#include <vector>
#include "game/states/LevelViewer.h"

using namespace mvr;

namespace {
enum Keys : uint8_t { L = 1, R = 2, U = 4, D = 8, J = 16, B = 32 };
using Tape = std::vector<uint8_t>;  // the keys held in each tick

PlayerInput toInput(uint8_t k) {
    PlayerInput in;
    in.left = k & L; in.right = k & R; in.up = k & U; in.down = k & D; in.jump = k & J; in.run = k & B;
    return in;
}

std::string toText(const Tape& t) {
    std::string out;
    for (size_t i = 0; i < t.size();) {
        size_t e = i;
        while (e < t.size() && t[e] == t[i]) ++e;
        if (t[i]) {
            std::string keys;
            for (const auto& [bit, ch] : {std::pair{L, 'L'}, {R, 'R'}, {U, 'U'}, {D, 'D'}, {J, 'J'}, {B, 'B'}}) if (t[i] & bit) keys += ch;
            if (!out.empty()) out += ';';
            out += std::to_string(i + 1) + "-" + std::to_string(e) + ":" + keys;
        }
        i = e;
    }
    return out;
}

struct Spot { Tape tape; float progress = 0; int tried = 0; };
}  // namespace

int main(int argc, char** argv) {
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    if (argc < 3) { std::printf("usage: mvr_route_search <level> <data folder>... [--seconds N] [--toward right|left|up|down] [--seed N] [--pull PX]\n"); return 2; }
    std::vector<std::string> dirs;
    std::string toward = "right";
    int seconds = 60, seed = 1;
    float pull = 80.0f;  // px ahead that weigh as much as one try less: small = hurry on, big = look everywhere
    for (int i = 2; i < argc; ++i) {
        const std::string a = argv[i];
        if (a == "--seconds" && i + 1 < argc) seconds = std::atoi(argv[++i]);
        else if (a == "--toward" && i + 1 < argc) toward = argv[++i];
        else if (a == "--seed" && i + 1 < argc) seed = std::atoi(argv[++i]);
        else if (a == "--pull" && i + 1 < argc) pull = std::max(1.0f, static_cast<float>(std::atof(argv[++i])));
        else dirs.push_back(a);
    }
    SDL_Init(SDL_INIT_VIDEO);
    IMG_Init(IMG_INIT_PNG);
    SDL_Window* win = SDL_CreateWindow("route search", 0, 0, 416, 240, SDL_WINDOW_HIDDEN);
    SDL_Renderer* r = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE);
    LevelViewer viewer(r, dirs);
    viewer.openLevel(viewer.addLevelFile(argv[1]));
    viewer.setStopAtGoal(true);

    std::mt19937 rng(static_cast<unsigned>(seed));
    auto roll = [&](int n) { return static_cast<int>(rng() % static_cast<unsigned>(n)); };
    auto progress = [&] {
        const float x = viewer.playerX(), y = viewer.playerY();
        return viewer.stage() * 100000.0f + (toward == "left" ? -x : toward == "up" ? -y : toward == "down" ? y : x);
    };
    int fewest = 1 << 20;
    std::map<std::pair<int, int>, int> broken;  // which crates (tile), and how often seen broken
    std::map<std::tuple<int, int, int, int>, Spot> spots;
    auto note = [&](const Tape& t) {
        int crates = 0;
        for (const StageGizmo& g : viewer.batch3().gizmos) {
            if (g.type != 6065) continue;
            if (g.active) ++crates;
            else ++broken[{static_cast<int>(g.x) / 16, static_cast<int>(g.y) / 16}];
        }
        fewest = std::min(fewest, crates);
        const auto key = std::tuple{viewer.stage(), crates, static_cast<int>(viewer.playerX()) / 24, static_cast<int>(viewer.playerY()) / 24};
        Spot& s = spots[key];
        if (s.tape.empty() || t.size() < s.tape.size()) { s.tape = t; s.progress = progress(); }
    };
    int lives0 = 0;
    // One tick; 0 = goes on, 1 = died, 2 = finished.
    auto step = [&](uint8_t k) {
        viewer.setTestInput(toInput(k));
        viewer.tick();
        const LevelViewer::Event ev = viewer.takeEvent();
        if (ev == LevelViewer::Event::Cleared) return 2;
        return viewer.lives() < lives0 || !viewer.playing() ? 1 : 0;
    };
    auto atGoal = [&] { return viewer.goalSequenceRunning() || viewer.batch2().seq != Batch2State::Seq::None; };
    auto start = [&] {
        viewer.stopPlaytest();
        if (viewer.stage() != 0) viewer.switchStage(0);
        viewer.startPlaytest();
        lives0 = viewer.lives();
    };
    start();
    note({0});
    const auto t0 = std::chrono::steady_clock::now();
    auto spent = [&] { return std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count(); };
    float best = -1e9f;
    int games = 0;
    double said = 0;
    while (spent() < seconds) {
        Spot* pick = nullptr;
        float top = -1e9f;
        for (auto& [k, s] : spots) {
            const float v = s.progress / pull - static_cast<float>(s.tried) + static_cast<float>(roll(300)) / 100.0f;
            if (v > top) { top = v; pick = &s; }
        }
        ++pick->tried;
        Tape t = pick->tape;
        start();
        ++games;
        int end = 0;
        for (size_t i = 0; i < t.size() && !end; ++i) end = step(t[i]);
        const uint8_t fwd = toward == "left" ? L : R, back = toward == "left" ? R : L;
        for (int leg = 0; leg < 5 && !end; ++leg) {
            const int d = roll(10);
            uint8_t k = d < 7 ? fwd : d < 9 ? back : 0;
            if (roll(10) < 6) k |= B;
            if (roll(20) == 0) k = D;
            const int wait = roll(12), hold = roll(2) ? 6 + roll(30) : 0;  // walk, jump, fall on
            const bool pound = hold && roll(4) == 0;                       // or ground pound (Down in the air): opens crates
            const int rest = pound ? 30 + roll(30) : roll(24);
            for (int i = 0; i < wait + hold + rest && !end && !atGoal(); ++i) {
                const uint8_t now = pound && i >= wait + hold ? static_cast<uint8_t>(D) : static_cast<uint8_t>(k | (i >= wait && i < wait + hold ? J : 0));
                t.push_back(now);
                end = step(now);
                if (!end && i % 6 == 5) note(t);
            }
        }
        // At the goal: the clear is only reported after the ending (450 ticks and more), so let it run.
        for (int i = 0; i < 1500 && !end && atGoal(); ++i) { t.push_back(0); end = step(0); }
        if (end == 2) {
            std::printf("FINISHED in %zu ticks (%.1f s) after %d games, %.0f s of search, seed %d\nkeys %s\n", t.size(), t.size() / 60.0, games, spent(), seed, toText(t).c_str());
            start();  // the same keys again give the same end
            int again = 0;
            for (size_t i = 0; i < t.size() && !again; ++i) again = step(t[i]);
            std::printf("replay: %s\n", again == 2 ? "finished again" : "NOT the same");
            return again == 2 ? 0 : 1;
        }
        for (const auto& [k, s] : spots) best = std::max(best, s.progress);
        if (spent() - said > 5) { said = spent(); std::printf("  %3.0f s: %d games, %zu places, farthest %.0f, %d crates left\n", said, games, spots.size(), best, fewest); }
    }
    std::printf("NOT FINISHED in %d s: %d games, farthest %.0f\nbroken crates (tile x,y: times):", seconds, games, best);
    for (const auto& [at, n] : broken) std::printf(" %d,%d:%d", at.first, at.second, n);
    std::printf("\nplaces (tile x,y):");
    std::map<std::pair<int, int>, int> seen;
    for (const auto& [k, s] : spots) ++seen[{std::get<2>(k) * 24 / 16, std::get<3>(k) * 24 / 16}];
    for (const auto& [at, n] : seen) if (at.first * 16 > best - 200) std::printf(" %d,%d", at.first, at.second);
    std::printf("\n");
    return 1;
}
