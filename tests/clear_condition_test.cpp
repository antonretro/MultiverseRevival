// Clear conditions (game/levels/ClearCondition.h): save / load round trip, every kind's counter and check, the goal
// blocked until all are met. build/mvr_clear_condition_tests
#include <cstdio>
#include <string>
#include <nlohmann/json.hpp>
#include "game/levels/ClearCondition.h"
#include "game/ui/ClearConditionUi.h"

using namespace mvr::clearcond;
static int failures = 0;
#define CHECK(c, what) do { if (!(c)) { std::printf("FAIL: %s\n", what); ++failures; } else std::printf("ok:   %s\n", what); } while (0)

int main() {
    // Round trip through the level's JSON; at most kMax; bad entries dropped; an old level has none.
    const std::vector<Condition> list = {{Type::Coins, 50, 0}, {Type::DefeatType, 3, 3001}, {Type::NoJump, 0, 0}};
    nlohmann::json level = nlohmann::json::object();
    level[kKey] = toJson(list);
    CHECK(parse(level) == list, "save / load round trip");
    level[kKey].push_back({{"Type", "Keys"}, {"Target", 1}});
    CHECK(parse(level).size() == static_cast<size_t>(kMax), "at most 3 conditions");
    nlohmann::json bad = {{kKey, {{{"Type", "Nope"}, {"Target", 3}}, {{"Type", "Coins"}, {"Target", 0}}, 5}}};
    CHECK(parse(bad).empty(), "unknown types, zero targets and junk are dropped");
    CHECK(parse(nlohmann::json::object()).empty(), "an old level has no condition (clears as usual)");
    CHECK(describe({Type::Coins, 50, 0}) == "Collect 50 coins", "describe: Collect 50 coins");

    // Counted kinds.
    Progress p;
    const Live live;
    struct Counted { Type t; int* field; const char* what; };
    const Counted counted[] = {{Type::Coins, &p.coins, "coins"}, {Type::KeyCoins, &p.keyCoins, "key coins"},
                               {Type::OneUps, &p.oneUps, "1-UPs"}, {Type::Keys, &p.keys, "keys"}, {Type::Stars, &p.stars, "stars"}};
    for (const Counted& c : counted) {
        const Condition cond{c.t, 3, 0};
        *c.field = 2;
        const bool before = met(cond, p, live) || current(cond, p) != 2;
        *c.field = 3;
        CHECK(!before && met(cond, p, live) && current(cond, p) == 3, (std::string("counter: ") + c.what).c_str());
    }
    p.defeat(3001);
    p.defeat(3001);
    p.defeat(3017);
    CHECK(met({Type::Enemies, 3, 0}, p, live) && !met({Type::Enemies, 4, 0}, p, live), "defeat N enemies (any)");
    CHECK(met({Type::DefeatType, 2, 3001}, p, live) && !met({Type::DefeatType, 2, 3017}, p, live), "defeat N of one enemy type");

    // Keep-up kinds: met until broken, and they stay failed.
    Progress k;
    CHECK(met({Type::NoJump, 0, 0}, k, live), "no jump: met before any jump");
    k.jumped = true;
    CHECK(!met({Type::NoJump, 0, 0}, k, live) && failed({Type::NoJump, 0, 0}, k), "no jump: fails on a jump");
    k.damaged = true;
    CHECK(failed({Type::NoDamage, 0, 0}, k), "no damage: fails on a hit");
    Progress g;
    g.ground(false);  // falling from the start position
    g.ground(true);
    CHECK(!g.landed, "no landing: the first fall onto the ground does not count");
    g.ground(false);  // take-off
    CHECK(!g.landed, "no landing: still in the air");
    g.ground(true);
    CHECK(g.landed && failed({Type::NoLanding, 0, 0}, g), "no landing: fails on touching down after a take-off");

    // At-the-goal kinds.
    Live l;
    l.form = 1;
    CHECK(met({Type::AsForm, 0, 1}, p, l) && !met({Type::AsForm, 0, 0}, p, l), "as a power-up form");
    l.helmet = 9001;
    CHECK(met({Type::Wearing, 0, 0}, p, l) && met({Type::Wearing, 0, 9001}, p, l) && !met({Type::Wearing, 0, 9002}, p, l), "wearing a helmet");
    CHECK(!met({Type::Holding, 0, 0}, p, l), "carrying: a helmet is not a carried item");
    l.held = 3002;
    CHECK(met({Type::Holding, 0, 0}, p, l) && met({Type::Holding, 0, 3002}, p, l) && !met({Type::Holding, 0, 3017}, p, l),
          "carrying an item (the Carry objects card)");
    CHECK(typeFromKey("Wearing") == Type::Wearing && typeFromKey("Holding") == Type::Holding, "Wearing and Holding keys");
    l.vehicle = 1;
    CHECK(met({Type::Riding, 0, 1}, p, l) && !met({Type::Riding, 0, 8004}, p, l), "riding a vehicle");
    l.timeLeft = 120;
    CHECK(met({Type::TimeLeft, 100, 0}, p, l) && !met({Type::TimeLeft, 150, 0}, p, l), "time left");

    // The goal: blocked until every condition is met, then allowed.
    Progress run;
    const std::vector<Condition> goal = {{Type::Coins, 2, 0}, {Type::NoDamage, 0, 0}};
    CHECK(!allMet(goal, run, live), "goal blocked: no coins yet");
    run.coins = 2;
    CHECK(allMet(goal, run, live), "goal allowed: 2 coins, no damage");
    run.damaged = true;
    CHECK(!allMet(goal, run, live), "goal blocked again: damaged");
    CHECK(allMet({}, Progress{}, live), "no conditions: the goal always clears");

    // What the HUD pill and the STAGE CLEAR row say.
    Progress shown;
    shown.coins = 37;
    CHECK(mvr::clearui::counterText({Type::Coins, 50, 0}, shown, live) == "37/50", "HUD pill: 37/50");
    CHECK(mvr::clearui::state({Type::Coins, 50, 0}, shown, live) == mvr::clearui::State::Going, "HUD pill: going");
    shown.jumped = true;
    CHECK(mvr::clearui::state({Type::NoJump, 0, 0}, shown, live) == mvr::clearui::State::Failed, "HUD pill: no-jump turns to an X");
    shown.coins = 50;
    const mvr::clearui::ResultRow row = mvr::clearui::resultRow({Type::Coins, 50, 0}, shown, live);
    CHECK(row.met && row.value == "50 / 50" && row.label == "Collect 50 coins", "STAGE CLEAR row: Collect 50 coins  50 / 50");

    if (failures) { std::printf("%d clear condition check(s) failed\n", failures); return 1; }
    std::printf("all clear condition checks passed\n");
    return 0;
}
