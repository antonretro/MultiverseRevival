// Route search (ours, 2.0): finds a real button sequence that finishes a level, by playing it over and over headless. The level
// bot knows the usual ways through a level; this one knows nothing, so it also finds ways past breakable crates, bouncing blocks
// and the like. Proof that a rebuilt stage can be finished (tools/showcase).
//   build/mvr_route_search <level file> <data folder>... [--seconds N] [--toward right|left|up|down] [--seed N] [--pull PX]
//       [--via "stage:x,y;stage:x,y;..."] [--from <earlier output>]
// --before <saved game>: every try starts after that game (the areas so far).
// --via: points (tiles) to pass one after another, for stages that wind or climb. --from: goes on from the keys of an earlier run.
// Prints the keys as "from-to:KEYS;..." for the snapshot run's MVR_SHOT_INPUT (L R U D, J = jump, B = run, S = spin jump).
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
enum Keys : uint8_t { L = 1, R = 2, U = 4, D = 8, J = 16, B = 32, S = 64 };
using Tape = std::vector<uint8_t>;  // the keys held in each tick

PlayerInput toInput(uint8_t k) {
    PlayerInput in;
    in.left = k & L; in.right = k & R; in.up = k & U; in.down = k & D; in.jump = k & J; in.run = k & B; in.spin = k & S;
    return in;
}

std::string toText(const Tape& t) {
    std::string out;
    for (size_t i = 0; i < t.size();) {
        size_t e = i;
        while (e < t.size() && t[e] == t[i]) ++e;
        if (t[i]) {
            std::string keys;
            for (const auto& [bit, ch] : {std::pair{L, 'L'}, {R, 'R'}, {U, 'U'}, {D, 'D'}, {J, 'J'}, {B, 'B'}, {S, 'S'}}) if (t[i] & bit) keys += ch;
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
            for (int i = a - 1; i < b; ++i) t[static_cast<size_t>(i)] |= *c == 'L' ? L : *c == 'R' ? R : *c == 'U' ? U : *c == 'D' ? D : *c == 'J' ? J : *c == 'B' ? B : *c == 'S' ? S : 0;
    }
    return t;
}

// LevelViewer::goToSubStage is private; an explicit instantiation may name it (no header change for one tool).
bool pipeTo(LevelViewer& v, const std::string& stage, int exit);
template <auto M> struct Open { friend bool pipeTo(LevelViewer& v, const std::string& stage, int exit) { return (v.*M)(stage, exit); } };
template struct Open<&LevelViewer::goToSubStage>;

struct Spot { Tape tape; float progress = 0; int tried = 0; };
}  // namespace

int main(int argc, char** argv) {
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    if (argc < 3) { std::printf("usage: mvr_route_search <level> <data folder>... [--seconds N] [--toward right|left|up|down] [--seed N] [--pull PX]\n"); return 2; }
    std::vector<std::string> dirs;
    std::string enter;  // --enter "Sub2:1": the game begins as if a pipe had just brought Mario to that area and exit
    int form = -1;      // --form N: he comes in with that power-up (powerup::Form)
    int want = -1;       // --want N: --until only counts when he leaves with power-up N
    size_t lengthBefore = 0;
    std::string before;  // --before <saved game>: every try first plays this one (the areas so far), so what is found joins on exactly
    int until = -1;     // --until N: reaching stage N counts as the finish. Both: one area by itself; the areas' keys joined are a whole game
    std::string toward = "right";
    int seconds = 60, seed = 1;
    std::vector<std::tuple<int, float, float, int, float, int>> via;  // stage, x, y, key coins of that stage taken by then, how near (px), ON/OFF switch (0 any, 1 ON, 2 OFF)
    const auto bigAt = [](int need) { return need == -1 || need >= 100; };
    bool coins = false;
    std::string from;
    std::string script;  // --script FILE: play these steps by hand after the --from game, and print the keys (see below)
    bool wantTrace = false;
    bool check = false;  // --check: only say whether the --from game finishes the level
    float pull = 80.0f;  // px ahead that weigh as much as one try less: small = hurry on, big = look everywhere
    for (int i = 2; i < argc; ++i) {
        const std::string a = argv[i];
        if (a == "--seconds" && i + 1 < argc) seconds = std::atoi(argv[++i]);
        else if (a == "--toward" && i + 1 < argc) toward = argv[++i];
        else if (a == "--seed" && i + 1 < argc) seed = std::atoi(argv[++i]);
        else if (a == "--pull" && i + 1 < argc) pull = std::max(1.0f, static_cast<float>(std::atof(argv[++i])));
        else if (a == "--trace") wantTrace = true;
        else if (a == "--check") check = true;
        else if (a == "--form" && i + 1 < argc) form = std::atoi(argv[++i]);
        else if (a == "--want" && i + 1 < argc) want = std::atoi(argv[++i]);
        else if (a == "--enter" && i + 1 < argc) enter = argv[++i];
        else if (a == "--until" && i + 1 < argc) until = std::atoi(argv[++i]);
        else if (a == "--from" && i + 1 < argc) from = argv[++i];
        else if (a == "--before" && i + 1 < argc) before = argv[++i];
        else if (a == "--script" && i + 1 < argc) script = argv[++i];
        else if (a == "--via" && i + 1 < argc) {
            std::stringstream ss(argv[++i]);
            for (std::string one; std::getline(ss, one, ';');) {
                int st = 0;
                float x = 0, y = 0;
                int need = 0;  // "stage:x,y,coins,near": the point only counts with that many key coins (-1: big or wearing a power-up suit, -11: as Cloud Mario, form 11; -21..-23: Boom Boom hit 1..3 times; -XXYYY: a blue wisp waits at tile XX,YYY; 107: 7 key coins and big), and that near (a button to stand on)
                float close = 28.0f;
                int sw = 0;  // a sixth number: only with the ON/OFF switch ON (1) or OFF (2)
                if (std::sscanf(one.c_str(), "%d:%f,%f,%d,%f,%d", &st, &x, &y, &need, &close, &sw) >= 3) via.push_back({st, x * 16.0f, y * 16.0f, need, close, sw});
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
    const auto bossHits = [&] {  // Boom Boom: how often he was hit, 3 = beaten
        int hits = 3;
        for (const BoomBoom& b : viewer.batch3().boomBooms)
            if (!b.gone() && !b.defeated()) hits = std::min(hits, (BoomBoom::kHp - b.hp()) / BoomBoom::kStompDamage);
        return hits;
    };
    const auto wispAt = [&](float tx, float ty) {  // Malicious Mangrove: a blue wisp waits at this tile (the first star made it there)
        for (const CustomEnemy& e : viewer.batch3().customEnemies)
            if (e.alive() && e.spec().transformId == "BlueWispHop" && std::abs(e.x() / 16 - tx) < 1.2f && std::abs(e.y() / 16 - ty) < 1.0f) return true;
        return false;
    };
    const auto lacks = [&](int need) { return need <= -1000 ? !wispAt(static_cast<float>(-need / 1000), static_cast<float>(-need % 1000)) : need <= -990 ? viewer.testHearts() < -need - 990 /* -992 = two hearts */ : need <= -20 ? bossHits() < -need - 20 : need < -1 && viewer.playerForm() != -need; };
    const auto file = viewer.addLevelFile(argv[1]);
    viewer.openLevel(file);
    viewer.setStopAtGoal(true);

    std::mt19937 rng(static_cast<unsigned>(seed));
    auto roll = [&](int n) { return static_cast<int>(rng() % static_cast<unsigned>(n)); };
    auto powered = [&] { return viewer.playerForm() != 0 || viewer.playerForTests().big(); };
    bool replaying = false;  // the proof: the same keys once more (points are not counted then)
    size_t passed = 0;  // points of --via passed in this game
    auto pass = [&] {
        while (passed < via.size()) {
            const auto& [st, x, y, need, close, sw] = via[passed];
            if (viewer.stage() != st || viewer.keyCoinCount() < (need >= 100 ? need - 100 : need) || (bigAt(need) && !powered()) || lacks(need) || std::abs(viewer.playerX() - x) > close || std::abs(viewer.playerY() - y) > close || (sw && viewer.batch3().onOff.isOn != (sw == 1))) break;
            ++passed;
        }
    };
    auto progress = [&] {
        if (passed < via.size()) {
            const auto& [st, x, y, need, close, sw] = via[passed];
            float d = viewer.stage() == st ? std::hypot(viewer.playerX() - x, viewer.playerY() - y) : 1500.0f;
            if (bigAt(need) && !powered() && (passed == 0 || bigAt(std::get<3>(via[passed - 1])))) return static_cast<float>(passed) * 2000.0f - 6000.0f - std::min(d, 1500.0f);  // the suit is lost: a dead end
            if (need < -1 && need > -20 && lacks(need) && (passed == 0 || std::get<3>(via[passed - 1]) == need)) return static_cast<float>(passed) * 2000.0f - 6000.0f - std::min(d, 1500.0f);  // had it, lost it
            if (passed > 0 && viewer.stage() != st && std::get<0>(via[passed - 1]) == viewer.stage())  // by the door (the point just passed) is best
                return static_cast<float>(passed) * 2000.0f - 1500.0f - std::min(400.0f, std::hypot(viewer.playerX() - std::get<1>(via[passed - 1]), viewer.playerY() - std::get<2>(via[passed - 1])));
            if (need <= -1000 && lacks(need)) {  // the nearer a new blue wisp came to its place, the better
                float off = 700.0f;
                for (const CustomEnemy& e : viewer.batch3().customEnemies)
                    if (e.alive() && e.spec().transformId == "BlueWispHop") off = std::min(off, std::hypot(e.x() + (need / 1000) * 16.0f, e.y() - (-need % 1000) * 16.0f));
                return static_cast<float>(passed) * 2000.0f - 100.0f - off - std::min(d, 600.0f) / 2;
            }
            return static_cast<float>(passed) * 2000.0f - std::min(d, 1500.0f);
        }
        const float ahead = static_cast<float>(via.size()) * 2000.0f;
        if (!via.empty()) return ahead + viewer.playerX();
        const float x = viewer.playerX(), y = viewer.playerY();
        return viewer.stage() * 100000.0f + (toward == "left" ? -x : toward == "up" ? -y : toward == "down" ? y : x);
    };
    int fewest = 1 << 20;
    std::map<std::pair<int, int>, int> broken;  // which crates (tile), and how often seen broken
    std::map<std::tuple<int, int, int, int, int, int, int>, Spot> spots;  // the last two: rising, level or falling (a bounce passes the same place twice); wearing a power-up (1), at full speed (2)
    float lastX = 0, lastY = 0;
    auto note = [&](const Tape& t) {
        if (viewer.playerY() > static_cast<float>(viewer.level().heightTiles * 16)) return;  // falling out of the stage
        int crates = 0;
        for (const StageGizmo& g : viewer.batch3().gizmos) {
            if (g.type != 6065) continue;
            if (g.active) ++crates;
            else ++broken[{static_cast<int>(g.x) / 16, static_cast<int>(g.y) / 16}];
        }
        fewest = std::min(fewest, crates);
        const float dy = viewer.playerY() - lastY;
        const auto key = std::tuple{viewer.stage(), static_cast<int>(passed), crates, static_cast<int>(viewer.playerX()) / 24, static_cast<int>(viewer.playerY()) / 24, (dy < -0.5f ? 0 : dy > 0.5f ? 2 : 1) + (viewer.playerForTests().spinJump() ? 3 : 0) + viewer.cloudsLeft() * 6, (powered() ? 1 : 0) + (std::abs(viewer.playerX() - lastX) > 2.4f ? 2 : 0)};
        Spot& s = spots[key];
        if (s.tape.empty() || t.size() < s.tape.size()) { s.tape = t; s.progress = progress(); }
    };
    int lives0 = 0;
    bool trace = false;  // --trace: where the --from game goes, tick by tick
    // One tick; 0 = goes on, 1 = died, 2 = finished.
    auto step = [&](uint8_t k) {
        viewer.setTestInput(toInput(k));
        lastX = viewer.playerX();
        lastY = viewer.playerY();
        viewer.tick();
        if (trace) std::printf("  at %d %.1f %.1f keys %d point %zu form %d%s %.1f %s hearts %d\n", viewer.stage(), viewer.playerX(), viewer.playerY(), viewer.keyCount(), passed, viewer.playerForm(), viewer.playerForTests().big() ? "b" : "", viewer.playerX() - lastX, viewer.batch3().onOff.isOn ? "ON" : "OFF", viewer.testHearts());
        pass();
        const LevelViewer::Event ev = viewer.takeEvent();
        if (ev == LevelViewer::Event::Cleared) return 2;
        if (until >= 0 && viewer.stage() == until && !replaying && passed + 1 < via.size()) return 1;  // back out by the pipe he came from: not a way through
        if (until >= 0 && viewer.stage() == until) return want < 0 || viewer.playerForm() == want ? 2 : 1;
        return viewer.lives() < lives0 || !viewer.playing() ? 1 : 0;
    };
    Tape earlier;
    if (!before.empty()) {
        std::ifstream f(before);
        for (std::string line; std::getline(f, line);) {
            if (line.rfind("keys ", 0) == 0) earlier = fromText(line.substr(5));
            unsigned long long total = 0;  // the text leaves out the last ticks, where no key is down
            if (std::sscanf(line.c_str(), "FINISHED in %llu", &total) == 1 && total < 1000000) lengthBefore = static_cast<size_t>(total);
        }
        if (lengthBefore) earlier.resize(lengthBefore, 0);
    }
    auto atGoal = [&] { return viewer.goalSequenceRunning() || viewer.batch2().seq != Batch2State::Seq::None; };
    auto start = [&] {
        viewer.stopPlaytest();
        if (viewer.stage() != 0) viewer.switchStage(0);
        viewer.startPlaytest();
        if (const size_t c = enter.find(':'); c != std::string::npos) pipeTo(viewer, enter.substr(0, c), std::atoi(enter.c_str() + c + 1));
        if (form >= 0) viewer.setPowerState(true, form);
        for (const uint8_t k : earlier) {
            viewer.setTestInput(toInput(k));
            viewer.tick();
            viewer.takeEvent();
        }
        lives0 = viewer.lives();
        passed = 0;
    };
    auto fresh = [&] { viewer.openLevel(file); viewer.setStopAtGoal(true); start(); };
    start();
    note({0});
    Tape played;  // the --from game
    if (!from.empty()) {
        std::ifstream f(from);
        Tape t;
        for (std::string line; std::getline(f, line);) if (line.rfind("keys ", 0) == 0) t = fromText(line.substr(5));
        Tape done;
        int end = 0;
        trace = wantTrace;
        for (size_t i = 0; i < t.size() && !end; ++i) {
            done.push_back(t[i]);
            end = step(t[i]);
            if (!end && i % 6 == 5) note(done);
        }
        if (check) {  // the text leaves out the last ticks, where no key is down
            for (int i = 0; i < 1500 && !end; ++i) end = step(0);
            std::printf("%s after %zu ticks\n", end == 2 ? "CHECKED: the saved game finishes the level" : "the saved game does NOT finish the level", done.size());
            return end == 2 ? 0 : 1;
        }
        trace = false;
        played = done;
        std::printf("goes on from %zu ticks, %zu places\n", done.size(), spots.size());
    }
    // Steps by hand, for what a search does not find (a staircase of Light Blocks). One a line, x and y in tiles:
    //   walk X | run X      go there (within 2 px) and stop      face L|R       turn round with a short tap
    //   grab L|R            run that way until he carries it     keep 1|0       hold run (to go on carrying) or not
    //   leap X HOLD FROM    run up, jump off at FROM         jump X HOLD [B]     jump, jump held HOLD ticks, to X, until he stands      keys KEYS N       these keys for N ticks
    // Every step prints where he and the loose Light Blocks are. Ends with the keys of the whole game.
    if (!script.empty()) {
        std::ifstream f(script);
        int end = 0;
        uint8_t held = 0;
        const auto go = [&](uint8_t k) { played.push_back(k); if (!end) end = step(k); };
        const auto steer = [&](float x) -> uint8_t {  // brakes in time: where he would come to rest
            const float d = x - (viewer.playerX() + viewer.playerForTests().vx() * 6.0f);
            return d > 2.0f ? R : d < -2.0f ? L : 0;
        };
        for (std::string line; std::getline(f, line) && !end;) {
            std::stringstream ss(line.substr(0, line.find('#')));
            std::string what, a;
            int n = 0;
            if (!(ss >> what)) continue;
            ss >> a >> n;
            const float x = static_cast<float>(std::atof(a.c_str())) * 16.0f;
            if (what == "walk" || what == "run") {
                int still = 0;
                for (int i = 0; i < 400 && !end && still < 4; ++i) {
                    const uint8_t k = steer(x);
                    still = !k && std::fabs(viewer.playerForTests().vx()) < 0.1f ? still + 1 : 0;
                    go(static_cast<uint8_t>(k | held | (what == "run" && k ? B : 0)));
                }
            } else if (what == "grab") {
                for (int i = 0; i < 200 && !end && !viewer.holding(); ++i) go(static_cast<uint8_t>(B | (a == "L" ? L : R)));
                held = B;
            } else if (what == "keep") held = a == "1" ? B : 0;
            else if (what == "face") { for (int i = 0; i < 2; ++i) go(static_cast<uint8_t>(held | (a == "L" ? L : R))); for (int i = 0; i < 12; ++i) go(held); }
            else if (what == "keys") { const Tape k = fromText("1-1:" + a); for (int i = 0; i < n; ++i) go(static_cast<uint8_t>(held | (a == "0" ? 0 : k[0]))); }
            else if (what == "jump" || what == "leap") {
                std::string run;
                ss >> run;
                if (what == "leap") {  // leap X HOLD FROM: run up and jump off at FROM
                    const float at = static_cast<float>(std::atof(run.c_str())) * 16.0f;
                    const bool right = at > viewer.playerX();
                    for (int i = 0; i < 200 && !end && (viewer.playerX() < at) == right; ++i) go(static_cast<uint8_t>(B | (right ? R : L)));
                }
                for (int i = 0; i < 240 && !end; ++i) {
                    go(static_cast<uint8_t>(steer(x) | held | (run.empty() ? 0 : B) | (i < n ? J : 0)));
                    if (i > 6 && viewer.playerForTests().onGround()) break;
                }
            }
            std::printf("%-16s t %zu area %d at %.2f,%.2f %s%s form %d%s time %d coins %d blocks", line.c_str(), played.size(), viewer.stage(), viewer.playerX() / 16, viewer.playerY() / 16,
                        viewer.playerForTests().onGround() ? "stands" : "in the air", viewer.holding() ? " carrying" : "", viewer.playerForm(), viewer.playerForTests().big() ? "b" : "", viewer.timeLeft(), viewer.keyCoinCount());
            for (const LightBlock& b : viewer.batch3().lightBlocks) std::printf(" %.1f,%.1f", b.x() / 16, b.y() / 16);
            for (const CustomEnemy& e : viewer.batch3().customEnemies)
                if (e.alive() && e.spec().transformId.find("Wisp") != std::string::npos) std::printf(" [%s %.1f,%.1f]", e.spec().transformId.c_str(), e.x() / 16, e.y() / 16);
            std::printf("%s\n", end == 1 ? " DIED" : end == 2 ? " DONE" : "");
        }
        std::printf("keys %s\n", toText(played).c_str());
        return 0;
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
        for (int leg = 0; leg < 5 && !end; ++leg) {
            uint8_t fwd = toward == "left" ? L : R;
            if (passed < via.size() && std::get<0>(via[passed]) == viewer.stage()) fwd = std::get<1>(via[passed]) < viewer.playerX() ? L : R;  // toward the next point
            const uint8_t back = fwd == L ? R : L;
            // The next point is behind a door or pipe: step in front of it (the point just passed) and press Up or Down.
            if (passed > 0 && passed < via.size() && std::get<0>(via[passed - 1]) == viewer.stage() && roll(2) &&
                (std::get<0>(via[passed]) != viewer.stage() || std::hypot(std::get<1>(via[passed]) - viewer.playerX(), std::get<2>(via[passed]) - viewer.playerY()) > 200.0f)) {
                const float x = std::get<1>(via[passed - 1]) + static_cast<float>(roll(17) - 8);
                const int way = roll(3);  // a door or pipe in the ceiling: jump with Up held
                const uint8_t press = way == 0 ? D : way == 1 ? U : static_cast<uint8_t>(U | J);
                for (int i = 0; i < (way == 2 ? 105 : 90) && !end && !atGoal(); ++i) {
                    const float dx = x - viewer.playerX();
                    const uint8_t now = i >= 70 ? press : dx > 3 ? R : dx < -3 ? L : 0;
                    t.push_back(now);
                    end = step(now);
                    if (!end && i % 6 == 5) note(t);
                }
                continue;
            }
            const bool poles = !viewer.batch1().vines.empty();
            // Cloud Mario: jump, spin in the air (a cloud under him), land on it, jump on, and so on; at the end perhaps grab a vine.
            if (viewer.cloudsLeft() > 0 && roll(5) < 2) {
                const uint8_t side = static_cast<uint8_t>((roll(8) ? fwd : back) | (roll(4) ? B : 0));
                bool stop = false;
                int n = 0;
                const auto go = [&](uint8_t k) {
                    t.push_back(k);
                    end = step(k);
                    if (!end && ++n % 6 == 0) note(t);
                    stop = end || atGoal();
                };
                if (viewer.batch1().vine >= 0) go(0);
                for (int hop = 0, hops = 1 + roll(4); hop < hops && !stop; ++hop) {
                    const int hold = 10 + roll(35), spin = viewer.cloudsLeft() > 0 ? 14 + roll(45) : 1000, grab = poles && roll(2) ? 8 + roll(40) : 1000;
                    const uint8_t way = roll(5) ? side : 0;
                    for (int i = 0; i < 110 && !stop; ++i) {
                        go(static_cast<uint8_t>(way | (i < hold ? J : 0) | (i >= spin && i < spin + 4 ? S : 0) | (i >= grab ? U : 0)));
                        if (i > 12 && (viewer.batch1().vine >= 0 || viewer.playerForTests().onGround())) break;
                    }
                    if (stop || viewer.batch1().vine >= 0) break;
                    go(roll(2) ? way : 0);
                }
                continue;
            }
            // On a vine: climb a while (mostly toward the next point), let go of the keys, hop off and perhaps grab the next one (Up held).
            if (viewer.batch1().vine >= 0 && roll(12)) {
                const bool up = passed < via.size() && std::get<0>(via[passed]) == viewer.stage() ? std::get<2>(via[passed]) < viewer.playerY() + 24.0f : true;
                const uint8_t climb = (roll(4) ? up : !up) ? U : D;
                const int far = roll(3) ? roll(60) : roll(160), hold = 4 + roll(60), after = roll(60), grab = roll(3) ? 8 + roll(50) : 1000;
                const int tap = roll(2) ? hold + 2 + roll(40) : 1000;  // once more in the air: the spin, or a cloud's second jump
                const uint8_t tapKey = roll(2) ? S : J;
                const uint8_t side = static_cast<uint8_t>((roll(6) ? fwd : roll(3) ? back : 0) | (roll(5) ? B : 0));
                for (int i = 0; i < far + 1 + hold + after && !end && !atGoal(); ++i) {
                    const int j = i - far - 1;
                    const uint8_t now = i < far ? climb : j < 0 ? uint8_t{0} : static_cast<uint8_t>(side | (j < hold ? J : 0) | (j >= tap && j < tap + 24 ? tapKey : 0) | (j >= grab ? U : 0));
                    t.push_back(now);
                    end = step(now);
                    if (!end && i % 6 == 5) note(t);
                    if (!end && j > 14 && viewer.batch1().vine >= 0) break;  // on the next one
                }
                continue;
            }
            // A big walking creature to stomp again and again (the Giant Dry Bones over the spikes): get above it and stay over it from
            // bounce to bounce, then jump on from there.
            const auto mount = [&]() -> const CustomEnemy* {
                const CustomEnemy* near = nullptr;
                for (const CustomEnemy& e : viewer.batch3().customEnemies) {
                    const float dy = e.y() - viewer.playerY();
                    if (!e.alive() || dy < -8.0f || dy > 130.0f || std::fabs(e.x() - viewer.playerX()) > 72.0f) continue;
                    if (!near || std::fabs(e.x() - viewer.playerX()) < std::fabs(near->x() - viewer.playerX())) near = &e;
                }
                return near;
            };
            if (mount() && roll(3) == 0) {
                const int ticks = 40 + roll(roll(2) ? 120 : 460), hold = 10 + roll(34), high = roll(4) ? 0 : 4 + roll(20), off = roll(21) - 10;
                int rise = 0;
                for (int i = 0; i < ticks && !end && !atGoal(); ++i) {
                    const CustomEnemy* e = mount();
                    if (!e) break;
                    const float dx = e->x() + static_cast<float>(off) - viewer.playerX() - viewer.playerForTests().vx() * 7.0f;
                    rise = viewer.playerForTests().vy() < 0.0f ? rise + 1 : 0;
                    const bool jump = i < hold || (rise > 0 && rise < high);
                    const uint8_t now = static_cast<uint8_t>((dx > 2.0f ? R : dx < -2.0f ? L : 0) | (jump ? J : 0));
                    t.push_back(now);
                    end = step(now);
                    if (!end && i % 6 == 5) note(t);
                }
                continue;
            }
            const bool dash = roll(4) == 0;  // run at full speed with jump held: from flower to flower
            const int d = dash ? 0 : roll(10);
            uint8_t k = d < 7 ? fwd : d < 9 ? back : 0;
            if (dash || roll(10) < 6) k |= B;
            if (!dash && roll(20) == 0) k = D;
            if (!dash && roll(14) == 0) k = U;  // doors, pipes, vines
            const int wait = roll(12), hold = dash ? 30 + roll(90) : roll(2) ? 6 + roll(roll(3) ? 30 : 75) : 0;  // walk, jump, fall on
            const bool pound = hold && roll(4) == 0;                       // or ground pound (Down in the air): opens crates
            const bool flap = hold && !pound && roll(3) == 0;              // or keep jump held on the way down: the raccoon tail floats
            const bool spin = poles && hold && !pound && roll(viewer.batch3().customEnemies.empty() ? 5 : 2) == 0;     // a spin jump bounces off what a plain jump must not touch
            const bool grab = poles && !spin && !pound && roll(2);         // Up held in the air: catch a vine
            const int rest = pound ? 30 + roll(30) : flap ? 30 + roll(60) : roll(24);
            for (int i = 0; i < wait + hold + rest && !end && !atGoal(); ++i) {
                const uint8_t now = pound && i >= wait + hold ? static_cast<uint8_t>(D) : static_cast<uint8_t>(k | ((i >= wait && i < wait + hold) || (flap && i >= wait + hold) ? (!spin ? J : i < wait + 6 ? S : J) : 0) | (grab && i >= wait + 10 ? U : 0));
                t.push_back(now);
                end = step(now);
                if (!end && i % 6 == 5) note(t);
                if (grab && !end && i > wait + 10 && viewer.batch1().vine >= 0) break;
            }
        }
        // At the goal: the clear is only reported after the ending (450 ticks and more), so let it run.
        for (int i = 0; i < 1500 && !end && atGoal(); ++i) { t.push_back(0); end = step(0); }
        if (end == 2) {
            // The proof: the same keys finish the level again after it is loaded anew (red coins taken and the like stay from
            // one try to the next, so a run that needed them does not count and the search goes on).
            fresh();
            replaying = true;
            int again = 0;
            for (size_t i = 0; i < t.size() && !again; ++i) again = step(t[i]);
            replaying = false;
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
