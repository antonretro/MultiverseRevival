#pragma once
// Clear conditions (ours, 1.0, Anthony: "Mario Maker 2-style clear conditions ... at the end of the level it shows
// you've got 50 coins"). A level may ask for up to kMax goals; all must be met when Mario reaches the goal (flagpole,
// Goal Box, Magic Orb, axe, goal post), else the goal does not clear and a "not met" buzzer + message plays.
//
// Level data (main stage, ours; old levels have none = clear as usual):
//   "MVRClearCondition": [{"Type": "Coins", "Target": 50, "Object": 0}, ...]
// Object: the enemy type id (DefeatType), power-up form (AsForm: -1 small, 0 Super, else powerup::Form), carried
// object (Holding: 0 any), helmet type (Wearing: 0 any), vehicle (Riding: 0 any, 1 Yoshi, 8004 Goomba's Shoe, 8003 Clown Car). The rules are pure logic
// (no SDL): LevelViewer feeds the events and the live state, tests/clear_condition_test.cpp checks them.
#include <map>
#include <string>
#include <vector>
#include <nlohmann/json.hpp>

namespace mvr::clearcond {

inline constexpr const char* kKey = "MVRClearCondition";
inline constexpr int kMax = 3;

enum class Type {
    None,
    Coins,       // collect N coins (10 / 30 / 50 coins count their value)
    KeyCoins,    // collect N key coins (2024, the pink / red coins)
    OneUps,      // collect N 1-UPs (a 3-UP Moon counts 3)
    Keys,        // collect N keys
    Stars,       // collect N Super Stars
    Enemies,     // defeat N enemies (any)
    DefeatType,  // defeat N of one enemy type (Object)
    NoJump,      // reach the goal without jumping
    NoDamage,    // ... without taking damage
    NoLanding,   // ... without landing after leaving the ground
    AsForm,      // ... as a power-up form (Object)
    Holding,     // ... carrying an object (Object: its type, 0 any): the "Carry objects" ability card (AbilityFlag 0x1)
    Riding,      // ... riding a vehicle (Object)
    TimeLeft,    // ... with at least N seconds left
    Wearing,     // ... wearing a helmet (Object: 9001 Buzzy Shell, 9002 Spiny Shell, 0 any)
};

struct Condition {
    Type type = Type::None;
    int target = 0;
    int object = 0;
    bool operator==(const Condition&) const = default;
};

const char* typeKey(Type t);           // "Coins", ...
Type typeFromKey(const std::string& key);
bool counts(Type t);                   // a number to reach (Coins ... DefeatType)
bool keepsUp(Type t);                  // fails for good the moment it breaks (NoJump, NoDamage, NoLanding)
// Up to kMax readable entries (unknown types, None and counted ones below 1 are dropped).
std::vector<Condition> parse(const nlohmann::json& level);
nlohmann::json toJson(const std::vector<Condition>& list);
// Plain words for the stage intro / clear card / editor: "Collect 50 coins", "Reach the goal without jumping".
std::string describe(const Condition& c);

// What happened during this attempt (reset on a new attempt: start, death, restart).
struct Progress {
    int coins = 0, keyCoins = 0, oneUps = 0, keys = 0, stars = 0, enemies = 0;
    std::map<int, int> enemiesOfType;  // enemy type id -> defeated
    bool jumped = false, damaged = false, landed = false;  // landed: touched down after first leaving the ground
    bool airborne = false;                                 // has left the ground at least once
    bool stood = false;                                    // has stood on the ground (a start in the air drops first)
    void defeat(int enemyType) {
        ++enemies;
        if (enemyType > 0) ++enemiesOfType[enemyType];
    }
    // Ground contact each tick: NoLanding breaks on the first landing after a take-off (the fall from the start
    // position onto the ground is not a take-off).
    void ground(bool onGround) {
        if (onGround) {
            if (airborne) landed = true;
            stood = true;
        } else if (stood) {
            airborne = true;
        }
    }
};

// Mario as he is now (read at the goal for the "reach the goal as / holding / riding / with time" kinds).
struct Live {
    int form = -1;       // -1 small, 0 Super, else powerup::Form
    int helmet = -1;     // worn helmet type, -1 none
    int held = -1;       // carried object type (a shell's enemy type ...), -1 none: the game has no carry yet
    int vehicle = -1;    // 1 Yoshi, 8004 shoe, 8003 clown car, -1 none
    int timeLeft = -1;   // seconds, -1 = the stage has no timer
};

int current(const Condition& c, const Progress& p);   // the counter's value for counted kinds, else 0
bool failed(const Condition& c, const Progress& p);   // a keep-up kind already broken (shows an X)
bool met(const Condition& c, const Progress& p, const Live& live);
bool allMet(const std::vector<Condition>& list, const Progress& p, const Live& live);

}  // namespace mvr::clearcond
