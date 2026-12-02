#include "game/levels/ClearCondition.h"

namespace mvr::clearcond {

namespace {
struct Name {
    Type type;
    const char* key;
};
constexpr Name kNames[] = {
    {Type::Coins, "Coins"},         {Type::KeyCoins, "KeyCoins"},   {Type::OneUps, "OneUps"},       {Type::Keys, "Keys"},
    {Type::Stars, "Stars"},         {Type::Enemies, "Enemies"},     {Type::DefeatType, "DefeatType"}, {Type::NoJump, "NoJump"},
    {Type::NoDamage, "NoDamage"},   {Type::NoLanding, "NoLanding"}, {Type::AsForm, "AsForm"},       {Type::Holding, "Holding"},
    {Type::Riding, "Riding"},       {Type::TimeLeft, "TimeLeft"},   {Type::Wearing, "Wearing"},
};

std::string plural(int n, const char* one, const char* many) { return std::to_string(n) + " " + (n == 1 ? one : many); }

std::string formName(int f) {
    switch (f) {  // powerup::Form order (game/player/PowerUp.h)
        case -1: return "small Mario";
        case 0: return "Super Mario";
        case 1: return "Fire Mario";
        case 2: return "Boomerang Mario";
        case 3: return "Ice Mario";
        case 4: return "Raccoon Mario";
        case 5: return "Tanooki Mario";
        default: return "a power-up form";
    }
}

std::string vehicleName(int v) {
    switch (v) {
        case 1: return "Yoshi";
        case 8004: return "a Goomba's Shoe";
        case 8003: return "a Clown Car";
        default: return "a vehicle";
    }
}
}  // namespace

const char* typeKey(Type t) {
    for (const Name& n : kNames)
        if (n.type == t) return n.key;
    return "None";
}

Type typeFromKey(const std::string& key) {
    for (const Name& n : kNames)
        if (key == n.key) return n.type;
    return Type::None;
}

bool counts(Type t) { return t >= Type::Coins && t <= Type::DefeatType; }
bool keepsUp(Type t) { return t == Type::NoJump || t == Type::NoDamage || t == Type::NoLanding; }

std::vector<Condition> parse(const nlohmann::json& level) {
    std::vector<Condition> out;
    if (!level.is_object()) return out;
    const auto it = level.find(kKey);
    if (it == level.end() || !it->is_array()) return out;
    for (const auto& e : *it) {
        if (!e.is_object() || static_cast<int>(out.size()) >= kMax) continue;
        Condition c;
        const auto t = e.find("Type");
        if (t == e.end() || !t->is_string()) continue;
        c.type = typeFromKey(t->get<std::string>());
        const auto n = e.find("Target");
        if (n != e.end() && n->is_number()) c.target = n->get<int>();
        const auto o = e.find("Object");
        if (o != e.end() && o->is_number()) c.object = o->get<int>();
        if (c.type == Type::None || ((counts(c.type) || c.type == Type::TimeLeft) && c.target < 1)) continue;
        out.push_back(c);
    }
    return out;
}

nlohmann::json toJson(const std::vector<Condition>& list) {
    nlohmann::json a = nlohmann::json::array();
    for (const Condition& c : list) {
        if (c.type == Type::None) continue;
        a.push_back({{"Type", typeKey(c.type)}, {"Target", c.target}, {"Object", c.object}});
    }
    return a;
}

std::string describe(const Condition& c) {
    switch (c.type) {
        case Type::Coins: return "Collect " + plural(c.target, "coin", "coins");
        case Type::KeyCoins: return "Collect " + plural(c.target, "key coin", "key coins");
        case Type::OneUps: return "Collect " + plural(c.target, "1-UP", "1-UPs");
        case Type::Keys: return "Collect " + plural(c.target, "key", "keys");
        case Type::Stars: return "Collect " + plural(c.target, "Super Star", "Super Stars");
        case Type::Enemies: return "Defeat " + plural(c.target, "enemy", "enemies");
        case Type::DefeatType: return "Defeat " + std::to_string(c.target) + " of enemy #" + std::to_string(c.object);
        case Type::NoJump: return "Reach the goal without jumping";
        case Type::NoDamage: return "Reach the goal without taking damage";
        case Type::NoLanding: return "Reach the goal without landing after leaving the ground";
        case Type::AsForm: return "Reach the goal as " + formName(c.object);
        case Type::Holding: return "Reach the goal carrying a shell";
        case Type::Wearing: return "Reach the goal wearing a helmet";
        case Type::Riding: return "Reach the goal riding " + vehicleName(c.object);
        case Type::TimeLeft: return "Reach the goal with " + plural(c.target, "second", "seconds") + " left";
        default: return {};
    }
}

int current(const Condition& c, const Progress& p) {
    switch (c.type) {
        case Type::Coins: return p.coins;
        case Type::KeyCoins: return p.keyCoins;
        case Type::OneUps: return p.oneUps;
        case Type::Keys: return p.keys;
        case Type::Stars: return p.stars;
        case Type::Enemies: return p.enemies;
        case Type::DefeatType: {
            const auto it = p.enemiesOfType.find(c.object);
            return it == p.enemiesOfType.end() ? 0 : it->second;
        }
        default: return 0;
    }
}

bool failed(const Condition& c, const Progress& p) {
    switch (c.type) {
        case Type::NoJump: return p.jumped;
        case Type::NoDamage: return p.damaged;
        case Type::NoLanding: return p.landed;
        default: return false;
    }
}

bool met(const Condition& c, const Progress& p, const Live& live) {
    if (counts(c.type)) return current(c, p) >= c.target;
    if (keepsUp(c.type)) return !failed(c, p);
    switch (c.type) {
        case Type::AsForm: return live.form == c.object;
        case Type::Holding: return live.held >= 0 && (c.object == 0 || live.held == c.object);
        case Type::Wearing: return live.helmet >= 0 && (c.object == 0 || live.helmet == c.object);
        case Type::Riding: return live.vehicle >= 0 && (c.object == 0 || live.vehicle == c.object);
        case Type::TimeLeft: return live.timeLeft < 0 || live.timeLeft >= c.target;  // no timer: nothing to fail
        default: return true;
    }
}

bool allMet(const std::vector<Condition>& list, const Progress& p, const Live& live) {
    for (const Condition& c : list)
        if (!met(c, p, live)) return false;
    return true;
}

}  // namespace mvr::clearcond
