#include "game/profile/Stats.h"
#include <algorithm>

namespace mvr::stats {

namespace {
constexpr uint64_t kMax = 999999999;
struct Info {
    const char* key;
    const char* title;
};
constexpr Info kInfo[kCount] = {{"Doors", "Doors entered"},     {"Stomps", "Enemies stomped"},  {"Deaths", "Deaths"},
                                {"Fireballs", "Fireballs thrown"}, {"Coins", "Total coins"},      {"StagesCleared", "Stages cleared"},
                                {"YoshiRides", "Yoshi rides"},  {"StagesLiked", "Stages liked"}, {"Comments", "Comments"},
                                {"StagesMade", "Stages made"}};
Stats& storage() {
    static Stats s;
    return s;
}
bool& dirty() {
    static bool d = false;
    return d;
}
}  // namespace

const char* title(Counter c) { return kInfo[c].title; }
const char* key(Counter c) { return kInfo[c].key; }
const Stats& current() { return storage(); }
void setCurrent(const Stats& s) { storage() = s; }
uint64_t get(Counter c) { return storage().n[static_cast<size_t>(c)]; }

namespace {
bool& frozenRef() {
    static bool f = false;
    return f;
}
}  // namespace
void setFrozen(bool on) { frozenRef() = on; }
bool frozen() { return frozenRef(); }

void bump(Counter c, int by) {
    if (by <= 0 || frozenRef()) return;  // the title's scenery counts nothing (setFrozen)
    uint64_t& v = storage().n[static_cast<size_t>(c)];
    v = std::min<uint64_t>(kMax, v + static_cast<uint64_t>(by));
    dirty() = true;
}

bool takeDirty() {
    const bool d = dirty();
    dirty() = false;
    return d;
}

nlohmann::json toJson(const Stats& s) {
    nlohmann::json j = nlohmann::json::object();
    for (int i = 0; i < kCount; ++i) j[kInfo[i].key] = s.n[static_cast<size_t>(i)];
    return j;
}

Stats fromJson(const nlohmann::json& j) {
    Stats s;
    if (!j.is_object()) return s;
    for (int i = 0; i < kCount; ++i) {
        auto it = j.find(kInfo[i].key);
        if (it == j.end() || !it->is_number()) continue;
        const double v = it->get<double>();
        s.n[static_cast<size_t>(i)] = v <= 0 ? 0 : std::min<uint64_t>(kMax, static_cast<uint64_t>(v));
    }
    return s;
}

}  // namespace mvr::stats
