// Route search (ours, 2.0): finds a real button sequence that finishes a level, by playing it over and over headless. The level
// bot knows the usual ways through a level; this one knows nothing, so it also finds ways past breakable crates, bouncing blocks
// and the like. Proof that a rebuilt stage can be finished (tools/showcase).
//   build/mvr_route_search <level file> <data folder>... [--seconds N] [--toward right|left|up|down] [--seed N] [--pull PX]
//       [--via "stage:x,y;stage:x,y;..."] [--from <earlier output>]
// --via: points (tiles) to pass one after another, for stages that wind or climb. --from: goes on from the keys of an earlier run.
// Prints the keys as "from-to:KEYS;..." for the snapshot run's MVR_SHOT_INPUT (L R U D, J = jump, B = run).
// How: it remembers, per 24 px cell reached (and number of crates left), the shortest input that got there alive, picks a far one that was not tried often,
// replays it from the start and goes on from there with random keys.
#include <SDL.h>
#include <SDL_image.h>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <map>
#include <random>
#include <sstream>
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

Tape fromText(const std::string& text) {
    Tape t;
    std::stringstream ss(text);
    for (std::string one; std::getline(ss, one, ';');) {
        int a = 0, b = 0;
        char k[16] = "";
        if (std::sscanf(one.c_str(), "%d-%d:%15s", &a, &b, k) < 2 || b < a) continue;
        if (t.size() < static_cast<size_t>(b)) t.resize(static_cast<size_t>(b), 0);
        for (const char* c = k; *c; ++c)
            for (int i = a - 1; i < b; ++i) t[static_cast<size_t>(i)] |= *c == 'L' ? L : *c == 'R' ? R : *c == 'U' ? U : *c == 'D' ? D : *c == 'J' ? J : *c == 'B' ? B : 0;
    }
    return t;
}

struct Spot { Tape tape; float progress = 0; int tried = 0; };
}  // namespace

int main(int argc, char** argv) {
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    if (argc < 3) { std::printf("usage: mvr_route_search <level> <data folder>... [--seconds N] [--toward right|left|up|down] [--seed N] [--pull PX]\n"); return 2; }
    std::vector<std::string> dirs;
    std::string toward = "right";
    int seconds = 60, seed = 1;
    std::vector<std::tuple<int, float, float, int>> via;  // stage, x, y, key coins of that stage taken by then
    bool coins = false;
    std::string from;
    float pull = 80.0f;  // px ahead that weigh as much as one try less: small = hurry on, big = look everywhere
    for (int i = 2; i < argc; ++i) {
        const std::string a = argv[i];
        if (a == "--seconds" && i + 1 < argc) seconds = std::atoi(argv[++i]);
        else if (a == "--toward" && i + 1 < argc) toward = argv[++i];
        else if (a == "--seed" && i + 1 < argc) seed = std::atoi(argv[++i]);
        else if (a == "--pull" && i + 1 < argc) pull = std::max(1.0f, static_cast<float>(std::atof(argv[++i])));
        else if (a == "--from" && i + 1 < argc) from = argv[++i];
        else if (a == "--via" && i + 1 < argc) {
            std::stringstream ss(argv[++i]);
            for (std::string one; std::getline(ss, one, ';');) {
                int st = 0;
                float x = 0, y = 0;
                int need = 0;  // "stage:x,y,coins": the point only counts with that many key coins
                if (std::sscanf(one.c_str(), "%d:%f,%f,%d", &st, &x, &y, &need) >= 3) via.push_back({st, x * 16.0f, y * 16.0f, need});
                coins = coins || need > 0;
            }
        }
        else dirs.push_back(a);
    }
    SDL_Init(SDL_INIT_VIDEO);
    IMG_Init(IMG_INIT_PNG);
    SDL_Window* win = SDL_CreateWindow("route search", 0, 0, 416, 240, SDL_WINDOW_HIDDEN);
    SDL_Renderer* r = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE);
    LevelViewer viewer(r, dirs);
    const auto file = viewer.addLevelFile(argv[1]);
    viewer.openLevel(file);
    viewer.setStopAtGoal(true);

    std::mt19937 rng(static_cast<unsigned>(seed));
    auto roll = [&](int n) { return static_cast<int>(rng() % static_cast<unsigned>(n)); };
    size_t passed = 0;  // points of --via passed in this game
    auto pass = [&] {
        while (passed < via.size()) {
            const auto& [st, x, y, need] = via[passed];
            if (viewer.stage() != st || viewer.keyCoinCount() < need || std::abs(viewer.playerX() - x) > 28.0f || std::abs(viewer.playerY() - y) > 28.0f) break;
            ++passed;
        }
    };
    auto progress = [&] {
        if (passed < via.size()) {
            const auto& [st, x, y, need] = via[passed];
            const float d = viewer.stage() == st ? std::hypot(viewer.playerX() - x, viewer.playerY() - y) : 1500.0f;
            return static_cast<float>(passed) * 2000.0f - std::min(d, 1500.0f);
        }
        const float ahead = static_cast<float>(via.size()) * 2000.0f;
        if (!via.empty()) return ahead + viewer.playerX();
        const float x = viewer.playerX(), y = viewer.playerY();
        return viewer.stage() * 100000.0f + (toward == "left" ? -x : toward == "up" ? -y : toward == "down" ? y : x);
    };
    int fewest = 1 << 20;
    std::map<std::pair<int, int>, int> broken;  // which crates (tile), and how often seen broken
    std::map<std::tuple<int, int, int, int, int>, Spot> spots;
    auto note = [&](const Tape& t) {
        if (viewer.playerY() > static_cast<float>(viewer.level().heightTiles * 16)) return;  // falling out of the stage
        int crates = 0;
        for (const StageGizmo& g : viewer.batch3().gizmos) {
            if (g.type != 6065) continue;
            if (g.active) ++crates;
            else ++broken[{static_cast<int>(g.x) / 16, static_cast<int>(g.y) / 16}];
        }
        fewest = std::min(fewest, crates);
        const auto key = std::tuple{viewer.stage(), static_cast<int>(passed), crates, static_cast<int>(viewer.playerX()) / 24, static_cast<int>(viewer.playerY()) / 24};
        Spot& s = spots[key];
        if (s.tape.empty() || t.size() < s.tape.size()) { s.tape = t; s.progress = progress(); }
    };
    int lives0 = 0;
    // One tick; 0 = goes on, 1 = died, 2 = finished.
    auto step = [&](uint8_t k) {
        viewer.setTestInput(toInput(k));
        viewer.tick();
        pass();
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
        passed = 0;
    };
    auto fresh = [&] { viewer.openLevel(file); viewer.setStopAtGoal(true); start(); };
    start();
    note({0});
    if (!from.empty()) {
        std::ifstream f(from);
        Tape t;
        for (std::string line; std::getline(f, line);) if (line.rfind("keys ", 0) == 0) t = fromText(line.substr(5));
        Tape done;
        int end = 0;
        for (size_t i = 0; i < t.size() && !end; ++i) {
            done.push_back(t[i]);
            end = step(t[i]);
            if (!end && i % 6 == 5) note(done);
        }
        std::printf("goes on from %zu ticks, %zu places\n", done.size(), spots.size());
    }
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
        if (coins || games % 25 == 24) fresh(); else start();  // taken key coins stay taken from game to game: load anew
        ++games;
        int end = 0;
        for (size_t i = 0; i < t.size() && !end; ++i) end = step(t[i]);
        const uint8_t fwd = toward == "left" ? L : R, back = toward == "left" ? R : L;
        for (int leg = 0; leg < 5 && !end; ++leg) {
            const int d = roll(10);
            uint8_t k = d < 7 ? fwd : d < 9 ? back : 0;
            if (roll(10) < 6) k |= B;
            if (roll(20) == 0) k = D;
            if (roll(14) == 0) k = U;  // doors, pipes, vines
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
            // The proof: the same keys finish the level again after it is loaded anew (red coins taken and the like stay from
            // one try to the next, so a run that needed them does not count and the search goes on).
            fresh();
            int again = 0;
            for (size_t i = 0; i < t.size() && !again; ++i) again = step(t[i]);
            if (again == 2) {
                std::printf("FINISHED in %zu ticks (%.1f s) after %d games, %.0f s of search, seed %d\nkeys %s\nreplay: finished again\n", t.size(), t.size() / 60.0, games, spent(), seed, toText(t).c_str());
                return 0;
            }
            std::printf("  a finish that did not repeat (%zu ticks), going on\n", t.size());
        }
        for (const auto& [k, s] : spots) best = std::max(best, s.progress);
        if (spent() - said > 5) { said = spent(); std::printf("  %3.0f s: %d games, %zu places, farthest %.0f, %d crates left\n", said, games, spots.size(), best, fewest); }
    }
    std::printf("NOT FINISHED in %d s: %d games, farthest %.0f\nbroken crates (tile x,y: times):", seconds, games, best);
    for (const auto& [at, n] : broken) std::printf(" %d,%d:%d", at.first, at.second, n);
    std::printf("\nplaces (tile x,y):");
    std::map<std::pair<int, int>, int> seen;
    for (const auto& [k, s] : spots) ++seen[{std::get<3>(k) * 24 / 16, std::get<4>(k) * 24 / 16}];
    for (const auto& [at, n] : seen) if (at.first * 16 > best - 200) std::printf(" %d,%d", at.first, at.second);
    std::printf("\n");
    const Spot* far = nullptr;
    for (const auto& [k, s] : spots) if (!far || s.progress > far->progress) far = &s;
    if (far) std::printf("keys %s\n", toText(far->tape).c_str());
    return 1;
}
