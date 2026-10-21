// Behaviour checks for "batch 3" objects (Enemy Generator 6012, Grinder V1 3027, Loop Handler 6014, Loop Flag 6015) against the
// decomp numbers quoted in each class header.
// Run: build/mvr_batch3_tests [game data folder ...]   (exit code 0 = all passed; the folders add the in-game checks)
#include <SDL.h>
#include <SDL_image.h>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>
#include "game/objects/EnemyGenerator.h"
#include "game/objects/GrinderV1.h"
#include "game/objects/LoopFlag.h"
#include "game/objects/LoopHandler.h"
#include "game/states/LevelViewer.h"

using namespace mvr;

static int failures = 0;
#define CHECK(cond, msg)                                                                         \
    do {                                                                                         \
        if (!(cond)) { std::printf("FAIL: %s (%s:%d)\n", msg, __FILE__, __LINE__); ++failures; } \
        else std::printf("ok:   %s\n", msg);                                                     \
    } while (0)

static bool nearf(float a, float b, float eps = 0.01f) { return std::fabs(a - b) < eps; }

static void generator() {
    EnemyGenerator::Params p;
    p.enemyType = 19;
    EnemyGenerator g(100, 200, p);
    CHECK(g.spawnId() == 3019, "Generator: EnemyType 19 makes enemy 3019");
    CHECK(g.period() == 24, "Generator: Interval 1 = 24 ticks");
    int spawns = 0;
    for (int i = 0; i < 100; ++i) spawns += g.tick(0, 0);
    CHECK(spawns == 5, "Generator: ticks 0, 24, 48, 72, 96 spawn (5 in 100)");
    EnemyGenerator full(0, 0, p);
    CHECK(!full.tick(0, 3), "Generator: MaxCount 3 alive blocks the spawn");
    p.chance = 40;
    EnemyGenerator c(0, 0, p);
    CHECK(!c.tick(41, 0), "Generator: rand % 100 > Chance blocks");
    for (int i = 0; i < 23; ++i) c.tick(0, 0);
    CHECK(c.tick(40, 0), "Generator: rand % 100 == Chance still spawns (<=)");
    EnemyGenerator::Params q;
    q.interval = 3;
    q.generateType = 5;
    EnemyGenerator it(0, 0, q);
    CHECK(it.spawnId() == 2018 && it.period() == 72, "Generator: GenerateType 5 -> item 2018; Interval 3 = 72 ticks");
    q.generateType = -1;
    CHECK(EnemyGenerator(0, 0, q).spawnId() == 0, "Generator: nothing set makes nothing");
    q.interval = 0;
    CHECK(EnemyGenerator(0, 0, q).period() == 24, "Generator: Interval < 1 counts as 1");
    EnemyGenerator::Params r;
    r.enemyType = 19; r.range = 1; r.position = 2;
    EnemyGenerator rg(496, 64, r);
    rg.place(100, 0, 516, 240, 3000, 5, 7);
    CHECK(nearf(rg.x(), 228) && nearf(rg.spawnX(), 548), "Generator: Range 1 rides at camera + 128; position 2 spawns 32 px past the right edge");
    rg.place(2900, 0, 3316, 240, 3000, 5, 7);
    CHECK(nearf(rg.x(), 3000), "Generator: Range 1 stops at the stage width");
    r.position = 1;
    EnemyGenerator top(0, 0, r);
    top.place(100, 16, 516, 240, 3000, 10, 0);
    CHECK(nearf(top.spawnX(), 110) && nearf(top.spawnY(), 16), "Generator: position 1 spawns along the top edge");
}

static void grinderV1() {
    GrinderV1 g(100, 200);
    for (int i = 0; i < 10; ++i) g.tick();
    CHECK(nearf(g.angle(), 30) && nearf(g.x(), 100) && nearf(g.y(), 200), "Grinder V1: spins 3 deg a tick, never moves");
    CHECK(g.touches(95, 170, 105, 190), "Grinder V1: hurts on contact");
}

static void loops() {
    LoopHandler wrong(1064, 208, 1, 0);  // 4-4: needs nothing = always the wrong way
    CHECK(wrong.page() == 4 && nearf(wrong.shift(), -1024), "Loop Handler at x 1064, NextPage 1: page 4, Mario goes back 1024 px");
    CHECK(!wrong.tick(false) && wrong.tick(true), "Handler: a touch loops");
    CHECK(!wrong.tick(true), "...then the 36-tick cooldown holds");
    for (int i = 0; i < 40; ++i) wrong.tick(false);
    CHECK(wrong.tick(true), "...and it loops again after the cooldown");
    LoopHandler off(1064, 96, -1, 0);
    CHECK(!off.tick(true), "Handler: NextPage -1 does nothing");
    LoopHandler right(1064, 96, 1, 1);
    CHECK(right.tick(true), "Handler needing 1 flag with none: loops");
    LoopHandler right2(1064, 96, 1, 1);
    CHECK(right2.addFlag(7) && !right2.addFlag(7) && right2.flagCount() == 1, "Handler: a flag counts once");
    CHECK(!right2.tick(true), "Handler: with its flag Mario passes");
    LoopHandler none(1064, 96, 5, -1);
    CHECK(!none.tick(true), "Handler: a negative need never loops");
    LoopHandler b(2080, 96, 5, 0);
    CHECK(nearf(b.shift(), (5 - 9) * 256.0f), "Handler at x 2080, NextPage 5: shift -1024");

    std::vector<LoopHandler> hs;
    hs.emplace_back(1064, 208, 1, 0);  // needs 0: not a candidate
    hs.emplace_back(1064, 96, 1, 1);
    hs.emplace_back(2080, 96, 5, 1);
    LoopFlag f(584, 96);
    CHECK(f.findHandler(hs) == 1, "Flag: finds the nearest handler to its right that needs flags");
    LoopFlag past(3000, 96);
    CHECK(past.findHandler(hs) == -1, "Flag: no handler right of it, no handler");
    CHECK(f.tick(true) && !f.tick(true), "Flag: one touch counts, then 36 ticks of cooldown");
}

// --- Inside the game: a blank level (ground top at y = 208) ---
static void put(LevelViewer& v, const char* group, nlohmann::json o) {
    nlohmann::json& list = v.levelData()[group];
    if (!list.is_array()) list = nlohmann::json::array();
    list.push_back(std::move(o));
    v.objectsChanged();
}

static void inGame(const std::vector<std::string>& dirs) {
    SDL_Init(SDL_INIT_VIDEO);
    IMG_Init(IMG_INIT_PNG);
    SDL_Window* win = SDL_CreateWindow("batch 3 test", 0, 0, 416, 240, SDL_WINDOW_HIDDEN);
    SDL_Renderer* r = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE | SDL_RENDERER_TARGETTEXTURE);
    {
        LevelViewer v(r, dirs);
        v.setStopAtGoal(true);

        // Enemy Generator: Bullet Bills from the right edge, at most MaxCount alive.
        v.newLevel("b3gen");
        put(v, "EventObject", {{"Type", 6012}, {"X", 200.0}, {"Y", 100.0}, {"EnemyType", 19}, {"GeneratePosition", 2}, {"Range", 1}, {"MaxCount", 2}});
        v.startPlaytest(60, 208);
        for (int i = 0; i < 120; ++i) v.tick();
        int bills = 0;
        for (const Enemy& e : v.enemies()) bills += e.type() == 3019 && e.state() != Enemy::State::Gone;
        CHECK(v.batch3().generators.size() == 1, "Generator: read from the level");
        CHECK(bills >= 1 && bills <= 2, "Generator: Bullet Bills appear and stay within MaxCount 2");

        // Loop maze: no flag -> back; flag first -> passes.
        v.newLevel("b3loop");
        put(v, "EventObject", {{"Type", 6014}, {"X", 800.0}, {"Y", 208.0}, {"NextPage", 1}, {"RequiredCorrectWayCount", 1}});
        put(v, "EventObject", {{"Type", 6015}, {"X", 600.0}, {"Y", 208.0}});
        v.startPlaytest(800, 208);
        v.tick();
        CHECK(v.batch3().loops == 1 && v.playerX() < 100, "Loop: no flag touched, Mario is sent back 768 px");
        v.newLevel("b3loop2");
        put(v, "EventObject", {{"Type", 6014}, {"X", 800.0}, {"Y", 208.0}, {"NextPage", 1}, {"RequiredCorrectWayCount", 1}});
        put(v, "EventObject", {{"Type", 6015}, {"X", 790.0}, {"Y", 208.0}});
        v.startPlaytest(800, 208);
        v.tick();
        CHECK(v.batch3().loops == 0 && v.playerX() > 700, "Loop: the flag was touched first, Mario passes");

        // Grinder V1 hurts.
        v.newLevel("b3grind");
        put(v, "Enemy", {{"Type", 3027}, {"X", 200.0}, {"Y", 208.0}});
        v.startPlaytest(200, 208);
        LevelViewer::Event ev = LevelViewer::Event::None;
        for (int i = 0; i < 600 && ev == LevelViewer::Event::None; ++i) { v.tick(); ev = v.takeEvent(); }
        CHECK(ev == LevelViewer::Event::Died, "Grinder V1: touching the saw kills small Mario");
    }
    SDL_DestroyRenderer(r);
    SDL_DestroyWindow(win);
}

int main(int argc, char** argv) {
    generator();
    grinderV1();
    loops();
    if (argc > 1) inGame(std::vector<std::string>(argv + 1, argv + argc));
    std::printf("\n%s (%d failures)\n", failures ? "FAILED" : "all passed", failures);
    return failures ? 1 : 0;
}
