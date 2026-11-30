// Profile stats checks (D3, ours): the ten counters, clamping, JSON, the config round trip (save / load) and the stats
// screen's navigation keys. Writes only to the temp folder.
// Run: build/mvr_stats_tests
#define SDL_MAIN_HANDLED
#include <SDL.h>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <nlohmann/json.hpp>
#include "game/profile/Stats.h"
#include "game/states/GameConfig.h"
#include "game/states/StatsScreen.h"

namespace fs = std::filesystem;
using namespace mvr;

static int failures = 0;
#define CHECK(cond, what)                                                        \
    do {                                                                         \
        if (cond) std::printf("ok:   %s\n", what);                               \
        else { std::printf("FAIL: %s (%s:%d)\n", what, __FILE__, __LINE__); ++failures; } \
    } while (0)

int main() {
    stats::setCurrent({});
    CHECK(stats::kCount == 10, "ten counters");
    bool allZero = true;
    for (int i = 0; i < stats::kCount; ++i) allZero = allZero && stats::get(static_cast<stats::Counter>(i)) == 0;
    CHECK(allZero, "a new profile starts at zero (no sample numbers)");
    CHECK(!stats::takeDirty(), "nothing changed yet");

    stats::bump(stats::Doors);
    stats::bump(stats::Coins, 50);
    stats::bump(stats::Stomps, 0);   // ignored
    stats::bump(stats::Deaths, -3);  // ignored
    CHECK(stats::get(stats::Doors) == 1 && stats::get(stats::Coins) == 50, "bump adds");
    CHECK(stats::get(stats::Stomps) == 0 && stats::get(stats::Deaths) == 0, "zero / negative bumps are ignored");
    CHECK(stats::takeDirty() && !stats::takeDirty(), "dirty flag is raised once per change");
    stats::bump(stats::Coins, 2000000000);
    stats::bump(stats::Coins, 2000000000);
    CHECK(stats::get(stats::Coins) == 999999999, "counters stop at 999,999,999");

    // JSON: every key present, bad values read as 0, unknown keys ignored.
    stats::setCurrent({});
    stats::bump(stats::StagesMade, 3);
    stats::bump(stats::Fireballs, 7);
    const nlohmann::json j = stats::toJson(stats::current());
    CHECK(j.size() == stats::kCount && j["StagesMade"] == 3 && j["Fireballs"] == 7 && j["Doors"] == 0, "toJson has all ten keys");
    const stats::Stats back = stats::fromJson(j);
    CHECK(back.n == stats::current().n, "JSON round trip");
    const stats::Stats bad = stats::fromJson(nlohmann::json::parse(R"({"Doors":-5,"Stomps":"x","Deaths":12.9,"Zzz":4})"));
    CHECK(bad.n[stats::Doors] == 0 && bad.n[stats::Stomps] == 0 && bad.n[stats::Deaths] == 12, "bad values read as 0, floats floor");
    CHECK(stats::fromJson(nlohmann::json(5)).n == stats::Stats{}.n, "a non-object is an empty set of stats");

    // Config save / load: the counters ride along in the settings file.
    stats::setCurrent({});
    stats::bump(stats::Doors, 6120);
    stats::bump(stats::YoshiRides, 269);
    const fs::path file = fs::temp_directory_path() / "mvr_stats_test_config.json";
    GameConfig c;
    CHECK(c.save(file.string()), "config saves");
    stats::setCurrent({});
    GameConfig loaded;
    CHECK(loaded.load(file.string()), "config loads");
    CHECK(stats::get(stats::Doors) == 6120 && stats::get(stats::YoshiRides) == 269 && stats::get(stats::Coins) == 0,
          "the counters come back from the save file");
    fs::remove(file);

    // The screen: Enter opens the details, Esc leaves them, arrows move inside the 5 x 2 grid, F8 / Esc closes.
    StatsScreen s;
    CHECK(!s.active(), "closed at first");
    s.open();
    CHECK(s.active() && s.selected() == 0 && !s.detailsOpen(), "open: first card, no details");
    s.key(SDLK_LEFT);
    CHECK(s.selected() == 0, "left stops at the first column");
    s.key(SDLK_RIGHT);
    s.key(SDLK_RIGHT);
    CHECK(s.selected() == 2, "right moves along the row");
    s.key(SDLK_DOWN);
    CHECK(s.selected() == 7, "down goes to the short row, same column");
    s.key(SDLK_DOWN);
    CHECK(s.selected() == 7, "down stops at the last row");
    s.key(SDLK_UP);
    CHECK(s.selected() == 2, "up goes back");
    s.key(SDLK_RETURN);
    CHECK(s.detailsOpen(), "Enter opens the details");
    CHECK(!s.key(SDLK_ESCAPE) && !s.detailsOpen() && s.active(), "Esc closes only the details first");
    CHECK(s.key(SDLK_ESCAPE) && !s.active(), "Esc again closes the screen");
    s.open();
    CHECK(s.key(SDLK_F8) && !s.active(), "F8 closes the screen");

    std::printf("\n%s (%d failure%s)\n", failures ? "FAILED" : "ALL PASSED", failures, failures == 1 ? "" : "s");
    return failures ? 1 : 0;
}
