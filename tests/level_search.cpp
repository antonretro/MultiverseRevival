// Can this level be finished? (GitHub #69) A search on the real engine, for the levels the bots (beat_bot, LevelBot) get stuck in.
// It remembers one way to every place it has reached (the buttons held on each tick), goes back to a promising place by playing
// those buttons again from the start, and tries something else from there: the editor's bot, or random runs and jumps. A level
// counts as CLEARED only when verifyReplay() (the clear check's own proof) reaches the goal on the same tick with those buttons,
// from a fresh start, small, without dying. NOT FOUND means the search ran out of time, never that the level is impossible.
//   mvr_level_search <level file> <data folder>... [--seconds N] [--ticks N] [--seed N] [--save <file.replay>]
// Prints one RESULT line. Exit code: 0 cleared, 1 not found, 2 could not open, 3 no goal anywhere in the level (a bonus room, a demo).
#include <SDL.h>
#include <SDL_image.h>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <map>
#include <memory>
#include <random>
#include <set>
#include <string>
#include <tuple>
#include <vector>
#include "game/editor/LevelBot.h"
#include "game/levels/ClearReplay.h"
#include "game/states/LevelViewer.h"

using namespace mvr;
using Inputs = std::vector<uint8_t>;
using Clock = std::chrono::steady_clock;

namespace {
constexpr float kNoWay = 100000.0f;  // LevelBot: from here on only its run-right fallback, no known way
constexpr int kSurvive = 40;         // a place counts once he lived this long after it (else: the air over a pit)

struct Place {
    Inputs inputs;      // from the start of the level to here
    int depth = 0;      // stage changes so far
    float cost = 1e30f; // the bot map's cost to the goal / the right exit, lower = nearer
    float x = 0;
    int visits = 0;
};
using Key = std::tuple<int, int, int, int, int>;  // depth, stage, x cell, y cell, big

struct Search {
    LevelViewer& v;
    size_t index;
    std::mt19937 rng;
    std::map<Key, Place> places;
    std::map<int, std::pair<int, std::vector<float>>> costs;  // stage -> width in tiles, cost per tile
    std::map<std::string, int> deaths;
    long long ticks = 0;
    int rollouts = 0;
    std::set<int> stagesSeen;

    // The room he is in: the level file too, as an exit pipe can lead to another file whose main stage is also number 0.
    int room() const { return static_cast<int>(v.currentLevel()) * 100 + v.stage(); }
    int rnd(int n) { return static_cast<int>(rng() % static_cast<uint32_t>(std::max(1, n))); }

    void start() {  // the same start as verifyReplay
        v.setInputRecorder(nullptr);
        v.setAlwaysRun(false);
        v.setSkipDialogue(true);  // like verifyReplay: a message box takes no time
        v.setInputLock(LevelViewer::kLockApp, false);
        v.setInputLock(LevelViewer::kLockEditor, false);
        v.newGame();
        v.setStopAtGoal(true);
        v.openLevel(index);
        v.setPlaying(true);
        v.releaseInput();
    }
    // 0 plays on, 1 cleared, -1 dead / out of time
    int step(uint8_t m) {
        for (int box = 0; box < 100; ++box) {
            v.setTestInput(inputFromMask(m));
            v.tick();
            ++ticks;
            if (!v.lastTickWasDialogue()) break;
        }
        switch (v.takeEvent()) {
            case LevelViewer::Event::None: return 0;
            case LevelViewer::Event::Cleared: return 1;
            default: return -1;
        }
    }
    float costHere() {
        const int s = room();
        auto it = costs.find(s);
        if (it == costs.end()) {
            LevelBot b;
            BotSettings set;
            b.begin(set, 0);
            b.think(v, 1);
            it = costs.emplace(s, std::make_pair(v.level().widthTiles, b.costMap())).first;
        }
        const int w = it->second.first;
        const int tx = static_cast<int>(v.playerX()) / 16, ty = static_cast<int>(v.playerY() - 1) / 16;
        float best = 1e30f;
        for (int dy = 0; dy < 5; ++dy) {  // in the air: the floor below him
            const long long i = static_cast<long long>(ty + dy) * w + tx;
            if (tx < 0 || tx >= w || ty + dy < 0 || i >= static_cast<long long>(it->second.second.size())) continue;
            if (it->second.second[static_cast<size_t>(i)] < 1e29f) { best = it->second.second[static_cast<size_t>(i)] + dy * 4.0f; break; }
        }
        return best;
    }
    void remember(const Inputs& in, size_t len, const Key& k, float cost, float x) {
        Place& p = places[k];
        if (!p.inputs.empty() && p.inputs.size() <= len) return;
        p.inputs.assign(in.begin(), in.begin() + static_cast<std::ptrdiff_t>(len));
        p.depth = std::get<0>(k);
        p.cost = cost;
        p.x = x;
    }
    Place* pick() {
        if (places.empty()) return nullptr;
        int deepest = 0;
        for (const auto& [k, p] : places) deepest = std::max(deepest, p.depth);
        const int mode = rnd(10);
        Place* best = nullptr;
        double bestScore = -1e300;
        for (auto& [k, p] : places) {
            const double u = (static_cast<double>(rng() % 100000) + 1.0) / 100001.0;
            double score;
            if (mode < 4) score = (p.depth == deepest ? 0.0 : -1e7) - std::min(p.cost, 2e6f) - 60.0 * p.visits - 80.0 * u;  // nearest to the goal
            else if (mode < 6) score = (p.depth == deepest ? 0.0 : -1e7) + p.x - 40.0 * p.visits - 60.0 * u;                 // furthest right
            else score = std::pow(u, 1.0 + p.visits * p.visits * 0.5) + (p.depth == deepest ? 0.3 : 0.0);                     // least tried
            if (score > bestScore) { bestScore = score; best = &p; }
        }
        return best;
    }
    // One go: back to a place, then something new. True when the level is cleared (inputs in `out`).
    bool go(int maxTicks, Inputs& out) {
        ++rollouts;
        Inputs in;
        int depth = 0;
        if (Place* p = pick(); p && rollouts > 6) {
            ++p->visits;
            in = p->inputs;
            if (rnd(3) == 0 && in.size() > 40) in.resize(in.size() - static_cast<size_t>(rnd(36)));  // a little earlier: other timing
        }
        start();
        int stage = room();
        for (size_t t = 0; t < in.size(); ++t) {
            const int e = step(in[t]);
            if (e != 0) { if (e == 1) { in.resize(t + 1); out = in; return true; } return false; }
            if (room() != stage) { stage = room(); ++depth; }
        }
        LevelBot bot;
        BotSettings set;
        set.skill = 2;
        set.spin = set.pound = set.wall = true;
        const bool useBot = rollouts <= 6 || rnd(4) == 0;
        if (useBot) bot.begin(set, rollouts <= 6 ? rollouts - 1 : rnd(8));
        struct Wait { size_t len; Key k; float cost, x; };
        std::vector<Wait> waiting;
        int left = 0, quiet = 0, jumpLeft = 0, tick = 0;
        uint8_t held = 0;
        const int dirWanted = rnd(5) == 0 ? 1 : 2;  // mostly to the right
        const int quietMax = useBot ? 420 : 200;
        while (static_cast<int>(in.size()) < maxTicks && quiet < quietMax) {
            uint8_t m;
            if (useBot && left <= 0 && (rollouts <= 6 || rnd(140) != 0)) {
                m = inputMask(bot.think(v, tick));
            } else {
                if (left <= 0) {  // a new random move
                    left = 4 + rnd(rnd(4) == 0 ? 70 : 26);
                    const int d = rnd(12);
                    held = static_cast<uint8_t>(d < 7 ? dirWanted : d < 9 ? 3 - dirWanted : 0);
                    if (rnd(4) != 0) held |= 16;
                    if (rnd(14) == 0) held = static_cast<uint8_t>((held & ~4) | 8);       // down: a pipe, a crouch
                    else if (rnd(14) == 0) held |= 4;                                      // up: a door, a vine
                    jumpLeft = rnd(5) < 3 ? 1 + rnd(32) : 0;
                }
                m = held;
                if (jumpLeft > 0) { m |= 32; --jumpLeft; }
                --left;
            }
            ++tick;
            in.push_back(m);
            const float x0 = v.playerX(), y0 = v.playerY();
            const int e = step(m);
            if (e == 1) { out = in; return true; }
            if (e < 0) {
                std::string why = y0 > v.level().heightTiles * 16 - 24 ? "fell" : "hit at x tile " + std::to_string(static_cast<int>(x0) / 16);
                ++deaths[why];
                return false;
            }
            ++quiet;
            if (room() != stage) { stage = room(); ++depth; stagesSeen.insert(stage); quiet = 0; }
            if (tick % 4 == 0 && depth < 40 && v.playerY() < v.level().heightTiles * 16 + 4) {  // never inside a pit
                const Key k{depth, stage, static_cast<int>(v.playerX()) / 24, static_cast<int>(v.playerY()) / 24, v.playerBig() ? 1 : 0};
                if (!places.count(k)) quiet = 0;
                waiting.push_back({in.size(), k, costHere(), v.playerX()});
            }
            while (!waiting.empty() && waiting.front().len + kSurvive <= in.size()) {
                const Wait w = waiting.front();
                waiting.erase(waiting.begin());
                remember(in, w.len, w.k, w.cost, w.x);
            }
        }
        return false;
    }
};
}  // namespace

int main(int argc, char** argv) {
    std::string level, save;
    std::vector<std::string> dirs;
    int seconds = 40, maxTicks = 18000;
    uint32_t seed = 1;
    for (int i = 1; i < argc; ++i) {
        const std::string a = argv[i];
        if (a == "--seconds" && i + 1 < argc) seconds = std::atoi(argv[++i]);
        else if (a == "--ticks" && i + 1 < argc) maxTicks = std::atoi(argv[++i]);
        else if (a == "--seed" && i + 1 < argc) seed = static_cast<uint32_t>(std::atoi(argv[++i]));
        else if (a == "--save" && i + 1 < argc) save = argv[++i];
        else if (level.empty()) level = a;
        else dirs.push_back(a);
    }
    if (level.empty() || dirs.empty()) { std::printf("usage: mvr_level_search <level> <data folder>... [--seconds N] [--ticks N] [--seed N] [--save f]\n"); return 2; }
    SDL_Init(SDL_INIT_VIDEO);
    IMG_Init(IMG_INIT_PNG);
    SDL_Window* win = SDL_CreateWindow("level search", 0, 0, 416, 240, SDL_WINDOW_HIDDEN);
    SDL_Renderer* r = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE);
    auto done = [](int code) { std::fflush(stdout); std::_Exit(code); };  // the viewer's pictures belong to the renderer: no teardown order to get wrong
    LevelViewer v(r, dirs);
    const size_t index = v.addLevelFile(level);
    if (!v.openLevel(index)) { std::printf("RESULT OPEN FAILED %s\n", v.loadError().c_str()); done(2); }
    int goals = 0, stages = 0;
    for (int s = 0; s < LevelViewer::kStageCount; ++s) {
        if (!v.stageExists(s)) continue;
        ++stages;
        v.switchStage(s);
        for (const LevelBot::Mark& m : LevelBot::marks(v)) goals += m.ch == 'G';
    }
    v.switchStage(0);
    Search s{v, index, std::mt19937(seed), {}, {}, {}, 0, 0, {}};
    const auto t0 = Clock::now();
    auto elapsed = [&] { return std::chrono::duration<double>(Clock::now() - t0).count(); };
    int unverified = 0;
    std::string lastWhy;
    while (elapsed() < seconds) {
        Inputs in;
        if (!s.go(maxTicks, in)) continue;
        std::string why;
        if (!verifyReplay(v, index, in, why)) { ++unverified; lastWhy = why; continue; }
        if (!save.empty()) std::ofstream(save, std::ios::binary) << encodeReplay(in);
        std::printf("RESULT CLEARED ticks %zu goals %d stages %d goes %d seconds %.1f unverified %d\n", in.size(), goals, stages, s.rollouts, elapsed(), unverified);
        done(0);
    }
    const Place* far = nullptr;
    for (const auto& [k, p] : s.places)
        if (!far || p.depth > far->depth || (p.depth == far->depth && p.cost < far->cost)) far = &p;
    if (far) {
        s.start();
        for (uint8_t m : far->inputs) s.step(m);
    }
    std::string top;
    int most = 0;
    for (const auto& [why, n] : s.deaths) if (n > most) { most = n; top = why; }
    std::printf("RESULT NOT FOUND goals %d stages %d seen %zu goes %d ticks/s %.0f places %zu nearest s%d %.0f,%.0f of %d x %d cost %.0f; most deaths: %s (%d); unverified %d %s\n",
                goals, stages, s.stagesSeen.size() + 1, s.rollouts, s.ticks / std::max(0.1, elapsed()), s.places.size(), v.stage(), v.playerX(), v.playerY(),
                v.level().widthTiles * 16, v.level().heightTiles * 16, far ? far->cost : 0.0f, top.c_str(), most, unverified, lastWhy.c_str());
    done(goals == 0 ? 3 : 1);
}
