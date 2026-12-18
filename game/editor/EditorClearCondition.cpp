// Stage settings > Clear condition (ours, 1.0, MM2-style; rules in game/levels/ClearCondition.h). The level's
// "MVRClearCondition" list is shown as ordinary property rows, so mouse, touch and pad all work the way every other
// row does (left / right or a click steps a value, Enter / a click on a number types it):
//   Condition N   the kind (None removes it)
//     Number      how many (counted kinds, time left), with a warning when the level holds fewer
//     Which       the enemy / form / helmet / vehicle (kinds that need one)
//   + Add condition   (while there are fewer than 3)
// The rows use virtual keys "MVRCC<slot>Type / Target / Object" and "MVRCCAdd"; only the main stage has them.
#include "game/editor/Editor.h"
#include <algorithm>
#include <cctype>
#include <set>
#include "game/editor/Palette.h"
#include "engine/assets/AbilityFlag.h"

namespace mvr {

using clearcond::Condition;
using clearcond::Type;

namespace {

struct Kind {
    Type type;
    const char* label;
};
constexpr Kind kKinds[] = {
    {Type::None, "None (remove)"},           {Type::Coins, "Collect coins"},          {Type::KeyCoins, "Collect key coins"},
    {Type::OneUps, "Collect 1-UPs"},         {Type::Keys, "Collect keys"},            {Type::Stars, "Collect Super Stars"},
    {Type::Enemies, "Defeat enemies"},       {Type::DefeatType, "Defeat one enemy kind"}, {Type::NoJump, "Goal without jumping"},
    {Type::NoDamage, "Goal without damage"}, {Type::NoLanding, "Goal without landing"}, {Type::AsForm, "Goal as a power-up form"},
    {Type::Holding, "Goal carrying a shell"},  {Type::Wearing, "Goal wearing a helmet"}, {Type::Riding, "Goal riding"},
    {Type::TimeLeft, "Goal with time left"},
};

bool needsNumber(Type t) { return clearcond::counts(t) || t == Type::TimeLeft; }
bool needsObject(Type t) {
    return t == Type::DefeatType || t == Type::AsForm || t == Type::Holding || t == Type::Wearing || t == Type::Riding;
}

// "MVRCC<slot><Part>": slot 0..2, Part Type / Target / Object; "MVRCCAdd": slot -1.
bool ccKey(const std::string& key, int& slot, std::string& part) {
    if (key.rfind("MVRCC", 0) != 0) return false;
    if (key == "MVRCCAdd") { slot = -1; part = "Add"; return true; }
    if (key.size() < 7 || !std::isdigit(static_cast<unsigned char>(key[5]))) return false;
    slot = key[5] - '0';
    part = key.substr(6);
    return true;
}

void writeList(nlohmann::json& data, const std::vector<Condition>& list) {
    if (list.empty()) data.erase(clearcond::kKey);
    else data[clearcond::kKey] = clearcond::toJson(list);
}

// The level's list, the None entries a "None" pick leaves kept out (parse drops them).
std::vector<Condition> readList(const nlohmann::json& data) { return clearcond::parse(data); }

}  // namespace

// The choices for a kind's "Which" row: labels and the values stored in Object.
void Editor::clearCondObjects(Type t, std::vector<std::string>& labels, std::vector<int>& values) const {
    labels.clear();
    values.clear();
    switch (t) {
        case Type::AsForm:
            labels = {"Small Mario", "Super Mario", "Fire Mario", "Boomerang Mario", "Ice Mario", "Raccoon Mario", "Tanooki Mario"};
            values = {-1, 0, 1, 2, 3, 4, 5};
            break;
        case Type::Wearing:
            labels = {"Any helmet", "Buzzy Shell", "Spiny Shell"};
            values = {0, 9001, 9002, 9004};
            break;
        case Type::Holding:  // carriable so far: Koopa and Buzzy shells (the carried shell's enemy type)
            labels = {"Any shell", "Green Koopa shell", "Red Koopa shell", "Buzzy Beetle shell"};
            values = {0, 3002, 3004, 3017};
            break;
        case Type::Riding:
            labels = {"Anything", "Yoshi", "Goomba's Shoe", "Clown Car"};
            values = {0, 1, 8004, 8003};
            break;
        case Type::DefeatType: {  // the enemy kinds placed in this level, by their palette names
            std::set<int> types;
            const nlohmann::json& d = viewer_.levelData();
            if (auto it = d.find("Enemy"); it != d.end() && it->is_array())
                for (const auto& e : *it)
                    if (e.is_object()) types.insert(e.value("Type", 0));
            types.erase(0);
            if (types.empty()) types = {3001};  // Goomba until one is placed
            for (int type : types) {
                const PaletteEntry* pe = paletteEntry(type);
                labels.push_back(pe ? pe->name : "Enemy " + std::to_string(type));
                values.push_back(type);
            }
            break;
        }
        default: break;
    }
}

// How many the level can give for a counted kind (-1 = not counted here). Coins: placed coins and coin items, the
// 10 / 30 / 50 coins by value, and every ? block (they give a coin unless they hold something) - so "about".
int Editor::clearCondPlaced(const Condition& c) const {
    const nlohmann::json& d = viewer_.levelData();
    auto items = [&](auto&& pred) {
        int n = 0;
        if (auto it = d.find("Item"); it != d.end() && it->is_array())
            for (const auto& o : *it)
                if (o.is_object()) n += pred(o.value("Type", 0));
        return n;
    };
    switch (c.type) {
        case Type::Coins: {
            int n = items([](int t) {
                return t == 2001 || t == 2023 || t == 2036 ? 1 : t == 2037 ? 10 : t == 2038 ? 30 : t == 2039 ? 50 : 0;
            });
            for (uint16_t tile : viewer_.level().tiles) n += tile == 2;  // ? blocks
            return n;
        }
        case Type::KeyCoins: return items([](int t) { return t == 2024 ? 1 : 0; });
        case Type::OneUps: return items([](int t) { return t == 2003 ? 1 : t == 2051 ? 3 : 0; });
        case Type::Keys: return items([](int t) { return t == 2025 ? 1 : 0; });
        case Type::Stars: return items([](int t) { return t == 2005 ? 1 : 0; });
        case Type::Enemies: case Type::DefeatType: {
            int n = 0;
            if (auto it = d.find("Enemy"); it != d.end() && it->is_array())
                for (const auto& e : *it)
                    if (e.is_object() && (c.type == Type::Enemies || e.value("Type", 0) == c.object)) ++n;
            return n;
        }
        default: return -1;
    }
}

void Editor::addClearConditionFields(std::vector<Field>& f) const {
    if (viewer_.stage() != 0) return;  // the conditions belong to the whole level: the main stage's settings
    const std::vector<Condition> list = readList(viewer_.levelData());
    std::vector<std::string> kindLabels;
    std::vector<int> kindValues;
    for (const Kind& k : kKinds) {
        kindLabels.push_back(k.label);
        kindValues.push_back(static_cast<int>(k.type));
    }
    for (size_t i = 0; i < list.size(); ++i) {
        const std::string slot = std::to_string(i);
        f.push_back({"MVRCC" + slot + "Type", "Condition " + std::to_string(i + 1), Field::Enum, kindLabels, kindValues});
        const Condition& c = list[i];
        if (needsNumber(c.type)) {
            std::string label = c.type == Type::TimeLeft ? "  Seconds left" : "  Number";
            const int placed = clearCondPlaced(c);
            if (placed >= 0 && c.target > placed)  // the level cannot give that many
                label += c.type == Type::Coins ? " (about " + std::to_string(placed) + " in the level!)"
                                               : " (only " + std::to_string(placed) + " in the level!)";
            f.push_back({"MVRCC" + slot + "Target", label, Field::Int, {}, {}, 1, 1, 999});
        }
        if (needsObject(c.type)) {
            std::string which = c.type == Type::DefeatType ? "  Which enemy" : c.type == Type::Riding ? "  Riding" : "  Which";
            // Carrying needs the "Carry objects" ability card on this level, else it can never be met.
            if (c.type == Type::Holding && !ability::has(abilityValue(viewer_.levelData()), ability::CarryObject))
                which += " (turn on the Carry objects card!)";
            Field w{"MVRCC" + slot + "Object", which, Field::Enum};
            clearCondObjects(c.type, w.options, w.values);
            f.push_back(std::move(w));
        }
    }
    if (static_cast<int>(list.size()) < clearcond::kMax) f.push_back({"MVRCCAdd", "+ Add condition", Field::Bool});
}

bool Editor::clearCondValue(const Field& f, const nlohmann::json& data, std::string& out) const {
    int slot = 0;
    std::string part;
    if (!ccKey(f.key, slot, part)) return false;
    if (part == "Add") { out = "Add"; return true; }
    const std::vector<Condition> list = readList(data);
    if (slot < 0 || slot >= static_cast<int>(list.size())) { out.clear(); return true; }
    const Condition& c = list[static_cast<size_t>(slot)];
    if (part == "Type") {
        for (const Kind& k : kKinds)
            if (k.type == c.type) out = k.label;
        if (out.empty()) out = clearcond::describe(c);  // a kind the list does not offer yet (carrying), from a file
    } else if (part == "Target") {
        out = std::to_string(c.target);
    } else {  // Object
        std::vector<std::string> labels;
        std::vector<int> values;
        clearCondObjects(c.type, labels, values);
        out = std::to_string(c.object);
        for (size_t i = 0; i < values.size(); ++i)
            if (values[i] == c.object) out = labels[i];
    }
    return true;
}

bool Editor::clearCondStep(const Field& f, nlohmann::json& data, int dir, bool big) {
    int slot = 0;
    std::string part;
    if (!ccKey(f.key, slot, part)) return false;
    std::vector<Condition> list = readList(data);
    if (part == "Add") {  // a new condition: 10 coins (the first kind), changed from there
        if (static_cast<int>(list.size()) < clearcond::kMax) list.push_back({Type::Coins, 10, 0});
        writeList(data, list);
        return true;
    }
    if (slot < 0 || slot >= static_cast<int>(list.size())) return true;
    Condition& c = list[static_cast<size_t>(slot)];
    if (part == "Type") {
        const int n = static_cast<int>(std::size(kKinds));
        int i = 0;
        for (int k = 0; k < n; ++k)
            if (kKinds[k].type == c.type) i = k;
        i = ((i + dir) % n + n) % n;
        if (kKinds[i].type == Type::None) {  // None removes it (one more step goes on to the next kind)
            list.erase(list.begin() + slot);
        } else {
            c.type = kKinds[i].type;
            if (needsNumber(c.type) && c.target < 1) c.target = c.type == Type::TimeLeft ? 100 : 1;
            std::vector<std::string> labels;
            std::vector<int> values;
            clearCondObjects(c.type, labels, values);
            c.object = values.empty() ? 0 : values[0];
        }
    } else if (part == "Target") {
        c.target = std::clamp(c.target + dir * (big ? 10 : 1), 1, 999);
    } else {  // Object
        std::vector<std::string> labels;
        std::vector<int> values;
        clearCondObjects(c.type, labels, values);
        if (!values.empty()) {
            const int n = static_cast<int>(values.size());
            int i = 0;
            for (int k = 0; k < n; ++k)
                if (values[static_cast<size_t>(k)] == c.object) i = k;
            c.object = values[static_cast<size_t>(((i + dir) % n + n) % n)];
        }
    }
    writeList(data, list);
    return true;
}

// A value picked from the row's list (kind / which) or typed (number). False: not a clear condition row.
bool Editor::clearCondSet(const std::string& key, nlohmann::json& data, int value) {
    int slot = 0;
    std::string part;
    if (!ccKey(key, slot, part)) return false;
    std::vector<Condition> list = readList(data);
    if (part == "Add") return clearCondStep({key, "", Field::Bool}, data, 1, false);
    if (slot < 0 || slot >= static_cast<int>(list.size())) return true;
    Condition& c = list[static_cast<size_t>(slot)];
    if (part == "Type") {
        if (static_cast<Type>(value) == Type::None) {
            list.erase(list.begin() + slot);
        } else if (static_cast<Type>(value) != c.type) {
            c.type = static_cast<Type>(value);
            if (needsNumber(c.type) && c.target < 1) c.target = c.type == Type::TimeLeft ? 100 : 1;
            std::vector<std::string> labels;
            std::vector<int> values;
            clearCondObjects(c.type, labels, values);
            c.object = values.empty() ? 0 : values[0];
        }
    } else if (part == "Target") {
        c.target = std::clamp(value, 1, 999);
    } else {
        c.object = value;
    }
    writeList(data, list);
    return true;
}

bool Editor::clearCondEdit(const Field& f, nlohmann::json* data, std::function<void(const std::string&)> changed) {
    int slot = 0;
    std::string part;
    if (!ccKey(f.key, slot, part)) return false;
    if (part != "Target") {  // Enter on a kind / which / add row steps it, like a click
        pushUndo();
        clearCondStep(f, *data, 1, false);
        changed(f.key);
        return true;
    }
    std::string now;
    clearCondValue(f, *data, now);
    const std::string key = f.key;
    prompt("Number", now, [this, data, slot, key, changed](const std::string& text) {
        std::vector<Condition> list = readList(*data);
        if (slot < 0 || slot >= static_cast<int>(list.size())) return;
        int n = 0;
        for (char ch : text)
            if (std::isdigit(static_cast<unsigned char>(ch))) n = std::min(999, n * 10 + (ch - '0'));
        pushUndo();
        list[static_cast<size_t>(slot)].target = std::max(1, n);
        writeList(*data, list);
        changed(key);
    });
    return true;
}

}  // namespace mvr
