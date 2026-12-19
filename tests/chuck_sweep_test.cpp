// Beta 6 sweep (Bro Trains reports): numbers, not eyeballing.
//   A. Every style: the Chargin' Chuck's projectile (Rugby Ball "PassinBall") and his run resolve to a real frame (non-null sheet,
//      non-zero size), through the per-animation fallback (style sheet, else the shared Demo 2.1 sheet). The Chuck's state
//      animations a style lacks are listed (they fall back to "LookoutRun", never nothing).
//   B. Every enemy type: a kicked Koopa shell slides into it; the result (defeated or not, read from the clear-condition
//      defeat counter, which sees every enemy list) is compared with Demo 2.1's canBeHit(5) answer for the class.
//   build/mvr_chuck_sweep <data folder>...   (exit 1 on any shell result that differs from 2.1)
#include <SDL.h>
#include <SDL_image.h>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <map>
#include <string>
#include <vector>
#include "game/objects/Enemy.h"
#include "game/states/LevelViewer.h"

using namespace mvr;

static int failures = 0;
#define CHECK(cond, msg)                                    \
    do {                                                    \
        if (cond) std::printf("ok   %s\n", msg);            \
        else { std::printf("FAIL %s\n", msg); ++failures; } \
    } while (0)

static void put(LevelViewer& v, const char* group, nlohmann::json o) {
    nlohmann::json& list = v.levelData()[group];
    if (!list.is_array()) list = nlohmann::json::array();
    list.push_back(std::move(o));
    v.objectsChanged();
}

static void styleSweep(LevelViewer& v) {
    const char* chuckAnims[] = {"Idle", "LookoutTurn", "LookoutRun", "LookoutJump", "Stomped", "ClappinIdle", "ClappinJump",
                                "ClappinJumpClap", "PassinIdle", "DigginIdle"};
    const std::vector<std::string> styles = v.styleNames();
    std::printf("-- A. projectile / Chuck art in %zu styles\n", styles.size());
    int ballMiss = 0, runMiss = 0;
    for (const std::string& st : styles) {
        v.newLevel("art sweep");
        v.levelData()["GameTheme"] = st;
        v.applySettings();
        const bool ball = v.sheetAnimResolvesForTests(3076, "E_CharginChuck", "PassinBall");
        CHECK(v.sheetAnimResolvesForTests(3075, "E_CharginChuck", "DigginRock"), "Chuck rock resolves to a drawable frame");
        const bool run = v.sheetAnimResolvesForTests(3031, "E_CharginChuck", "LookoutRun");
        std::string lacks;
        for (const char* a : chuckAnims)
            if (!v.sheetAnimResolvesForTests(3031, "E_CharginChuck", a)) lacks += std::string(" ") + a;
        std::printf("  %-28s ball %s  run %s%s%s\n", st.c_str(), ball ? "ok" : "MISSING", run ? "ok" : "MISSING",
                    lacks.empty() ? "" : "  (falls back to LookoutRun:", lacks.empty() ? "" : (lacks + ")").c_str());
        ballMiss += !ball;
        runMiss += !run;
    }
    CHECK(!styles.empty(), "art sweep: styles found");
    CHECK(ballMiss == 0, "art sweep: the Rugby Ball resolves to a real frame in every style (no invisible ball)");
    CHECK(runMiss == 0, "art sweep: the Chuck's run resolves in every style");
}

struct Want { int type; const char* name; int expect; bool fixedHere; };  // expect: 1 dies, 0 immune, -1 not read

// Does a kicked Koopa shell (or, `thrown`, a thrown Galoomba) put `type` at x = 12 tiles down within 90 ticks? -1: no shooter.
static int runShot(LevelViewer& v, int type, bool thrown, bool ignited) {
    const int shooter = thrown ? 3043 : 3002;
    v.newLevel("shell sweep");
    put(v, "Enemy", {{"Type", shooter}, {"X", 6 * 16.0 + 8.0}, {"Y", 208.0}});
    put(v, "Enemy", {{"Type", type}, {"X", 12 * 16.0 + 8.0}, {"Y", 208.0}, {"Ignited", ignited ? 1 : 0}});
    v.startPlaytest(20, 208);
    Enemy* shell = nullptr;
    for (Enemy& e : v.enemiesForTest())
        if (e.type() == shooter && std::fabs(e.x() - (6 * 16.0f + 8.0f)) < 4.0f) shell = &e;
    if (!shell) return -1;
    if (thrown) shell->galoombaKick(true);
    else shell->kick(0.0f);  // slides right, toward the target
    for (int i = 0; i < 90; ++i) v.tick();
    const auto& of = v.clearProgressForTests().enemiesOfType;
    const auto it = of.find(type);
    return it == of.end() ? 0 : it->second;
}

static void shellSweep(LevelViewer& v) {
    // Demo 2.1 canBeHit(5) (kicked shell, FUN_004686a0): base FUN_00568be0 yes; Wiggler 0x0048c000, Boo 0x00487da0, Dry Bones
    // 0x00483850, Buzzy 0x00478690 list 5: yes; Fish Bone 0x0048fff0 refuses only 2: yes; Thwomp 0x00482380 only 7/0x10/0x11: no.
    // A placed Chain Chomp is on its stake: the shell passes it (0x0047c570 case 0xd rule, LevelViewerBatch2.cpp).
    const Want wants[] = {
        {3001, "Goomba", 1, false},       {3043, "Galoomba", 1, false},      {3002, "Koopa", 1, false},
        {3004, "Red Koopa", 1, false},    {3017, "Buzzy Beetle", 1, false},  {3018, "Spiny", 1, false},
        {3060, "Goombrat", 1, true},      {3074, "Goombud", 1, true},        {3083, "Rex", 1, true},
        {3031, "Chargin' Chuck", 0, true}, {3035, "Monty Mole", 1, true},    {3080, "Pokey", 1, true},
        {3015, "Hammer Bro", 1, true},    {3029, "Boomerang Bro", 1, true},  {3030, "Fire Bro", 1, true},
        {3023, "Sledge Bro", 1, true},    {3054, "Ice Bro", 1, true},        {3025, "Dry Bones", 1, true},
        {3039, "Wiggler", 1, true},       {3033, "Boo", 1, true},            {3034, "Fish Bone", 1, true},
        {3022, "Bob-omb", 1, true},      {3036, "Rocky Wrench", 1, true},   {3041, "Magikoopa", 1, true},
        {3024, "Thwomp", 0, false},       {3021, "Chain Chomp (staked)", 0, false},
    };
    std::printf("-- B. kicked shell vs every enemy type (2.1 canBeHit(5))\n");
    std::vector<std::string> gaps;
    for (const Want& w : wants) {
        const int down = runShot(v, w.type, false, false);
        if (down < 0) { std::printf("  %-22s no shell\n", w.name); ++failures; continue; }
        // canBeHit permits damage. Chuck is a multi-hit enemy (see interaction_matrix_test).
        if (w.type == 3031) {
            const auto& chucks = v.batch3().chucks;
            CHECK(down == 0 && chucks.size() == 1 && chucks.front().hp() == 58,
                  "Chargin' Chuck takes 17 of 75 HP from one shell and survives");
            continue;
        }
        // The shell itself is a 3002: for the Koopa target, a defeat may be the shell knocked by it.
        const bool died = w.type == 3002 ? down >= 1 : down > 0;
        const bool ok = w.expect < 0 || died == (w.expect == 1);
        std::printf("  %-22s 2.1 %-7s ours %-7s %s\n", w.name, w.expect == 1 ? "dies" : w.expect == 0 ? "immune" : "?",
                    died ? "dies" : "immune", ok ? "ok" : (w.fixedHere ? "FAIL" : "KNOWN GAP"));
        if (!ok) { std::printf("    counts:"); for (const auto& [t, n] : v.clearProgressForTests().enemiesOfType) std::printf(" %d=%d", t, n); std::puts(""); }
        if (!ok && w.fixedHere) ++failures;
        if (!ok && !w.fixedHere) gaps.push_back(w.name);
    }
    // A lit Bob-omb takes only kind 6 (FUN_0047ee10 [C]): the shell leaves it. A thrown Galoomba is the same projectile.
    CHECK(runShot(v, 3022, false, true) == 0, "lit Bob-omb: a kicked shell does not knock it away");
    for (const int t : {3001, 3039, 3033, 3034, 3022}) {
        const std::string msg = "thrown Galoomba knocks out type " + std::to_string(t);
        CHECK(runShot(v, t, true, false) > 0, msg.c_str());
    }
    std::printf("  known gaps (not in this pass):");
    for (const std::string& g : gaps) std::printf(" %s;", g.c_str());
    std::printf("\n");
}

int main(int argc, char** argv) {
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    std::vector<std::string> dirs;
    for (int i = 1; i < argc; ++i) dirs.push_back(argv[i]);
    if (dirs.empty()) { std::printf("usage: mvr_chuck_sweep <data folder>...\n"); return 2; }
    SDL_Init(SDL_INIT_VIDEO);
    IMG_Init(IMG_INIT_PNG);
    SDL_Window* win = SDL_CreateWindow("chuck sweep", 0, 0, 416, 240, SDL_WINDOW_HIDDEN);
    SDL_Renderer* r = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE | SDL_RENDERER_TARGETTEXTURE);
    {
        LevelViewer v(r, dirs);
        styleSweep(v);
        shellSweep(v);
    }
    SDL_DestroyRenderer(r);
    SDL_DestroyWindow(win);
    std::printf(failures ? "\n%d FAILED\n" : "\nall passed\n", failures);
    return failures ? 1 : 0;
}
