#pragma once
// Player statistics (D3, ours): the ten counters behind the profile screen's cards. The 2019 / 7.x profile card shows the
// same kinds of totals (doors, stomps, deaths, coins, cleared / liked / made stages); the original keeps them on the server
// (UserProfile [C]), so here they live in the local save: the settings file, key "Stats" (GameConfig::toJson).
// Every counter is a real count of something that happened in this install: no sample numbers. The ones the game cannot
// produce yet (Comments, until the online comment box exists) simply stay 0.
#include <array>
#include <cstdint>
#include <nlohmann/json.hpp>

namespace mvr::stats {

enum Counter { Doors, Stomps, Deaths, Fireballs, Coins, StagesCleared, YoshiRides, StagesLiked, Comments, StagesMade, kCount };

struct Stats {
    std::array<uint64_t, kCount> n{};
};

// The card title ("Doors entered") and the JSON key ("Doors").
const char* title(Counter c);
const char* key(Counter c);

const Stats& current();
void setCurrent(const Stats& s);
uint64_t get(Counter c);
// Adds `by` (never overflows past 999,999,999) and marks the stats as changed (for the autosave).
void bump(Counter c, int by = 1);
// Frozen: bump() counts nothing (the title's living background, LevelViewer::setScenery: no player, nothing is the player's).
void setFrozen(bool on);
bool frozen();
// True once after a change: the caller saves the config.
bool takeDirty();

// {"Doors": 12, ...}; unknown keys are ignored, negative / missing / non-numeric values read as 0.
nlohmann::json toJson(const Stats& s);
Stats fromJson(const nlohmann::json& j);

}  // namespace mvr::stats
