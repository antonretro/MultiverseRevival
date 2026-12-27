#pragma once
// The Theme settings window's rules, kept pure so tests can run them (game/editor/EditorThemeSettings.cpp draws it).
// The original's MapEditor has "Theme definitions", "Character definitions" and "Clone selected theme" (menu texts in
// MarioMapEditor.exe [C]; how its windows look is not known). Ours is one panel with three pages. It only offers settings the game
// reads, and only for the player's own copies of a style (Theme Packs > Make copy, "My <Style>").
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <sstream>
#include <string>
#include <vector>
#include <nlohmann/json.hpp>

namespace mvr::themeedit {

using nlohmann::json;

inline const std::vector<std::string>& powers() {  // SupportedPowerUps names, in the original's order (Demo 2.1 SMB)
    static const std::vector<std::string> v{"Shell", "Raccoon", "Weird", "Propeller", "Frog", "Hammer", "Tanooki", "Penguin", "Ice", "Cloud",
                                            "Boomerang", "Bubble"};
    return v;
}
inline const std::vector<std::string>& characters() {
    static const std::vector<std::string> v{"Mario", "Luigi", "Toad", "Peach"};
    return v;
}
// The sheets a theme can borrow. single: one name; the rest are lists ("GhostHouse,Underground") tried after the theme's own.
struct Sheet { const char* key; bool single; };
inline constexpr Sheet kSheets[] = {{"TileSprite", true},     {"LiquidSprite", true},  {"PipeSprite", true},   {"EnemySprite", false},
                                    {"ItemSprite", false},    {"EffectSprite", false}, {"HudSprite", false},   {"MapObjectSprite", false},
                                    {"HelmetSprite", false},  {"NPCSprite", false},    {"VehicleSprite", false}, {"BulletSprite", false},
                                    {"CrateSprite", false}};

inline std::string str(const json& j, const char* key, const std::string& def = {}) {
    if (!j.is_object()) return def;
    const auto it = j.find(key);
    return it != j.end() && it->is_string() ? it->get<std::string>() : def;
}
inline std::vector<std::string> split(const std::string& list) {
    std::vector<std::string> out;
    std::stringstream s(list);
    for (std::string p; std::getline(s, p, ',');) {
        p.erase(0, p.find_first_not_of(' '));
        p.erase(p.find_last_not_of(' ') + 1);
        if (!p.empty() && std::find(out.begin(), out.end(), p) == out.end()) out.push_back(p);
    }
    return out;
}
inline std::string join(const std::vector<std::string>& v) {
    std::string out;
    for (const std::string& s : v) out += (out.empty() ? "" : ",") + s;
    return out;
}

inline json* list(json& settings, const char* name) {  // GameThemeDefinitions' list, null when the style has none
    const auto d = settings.find("GameThemeDefinitions");
    if (d == settings.end() || !d->is_object()) return nullptr;
    const auto l = d->find(name);
    return l != d->end() && l->is_array() ? &*l : nullptr;
}
inline json* byName(json* l, const std::string& name) {
    if (l)
        for (json& t : *l)
            if (str(t, "Name") == name) return &t;
    return nullptr;
}
inline std::vector<std::string> names(json& settings, const char* which) {
    std::vector<std::string> out;
    if (json* l = list(settings, which))
        for (const json& t : *l)
            if (!str(t, "Name").empty()) out.push_back(str(t, "Name"));
    return out;
}

// A list setting where a missing key means "everything" (StyleRules.h): the full list is written at the first change.
inline std::string powerId(const std::string& who, const std::string& power) { return who == "Mario" ? power : who + ":" + power; }
inline std::vector<std::string> listOf(const json& settings, const char* key) {
    if (settings.contains(key) && settings[key].is_string()) return split(settings[key].get<std::string>());
    std::vector<std::string> all;
    if (std::string(key) == "UnsupportedTypes") return all;  // the one list of what a style does NOT have: missing = nothing left out
    if (std::string(key) == "SupportedCharacters") {
        all = characters();
        all.push_back("Costume");
    } else {
        for (const std::string& c : characters())
            for (const std::string& p : powers()) all.push_back(powerId(c, p));
    }
    return all;
}
inline bool has(const json& settings, const char* key, const std::string& name) {
    const std::vector<std::string> v = listOf(settings, key);
    return std::find(v.begin(), v.end(), name) != v.end();
}
inline void setListed(json& settings, const char* key, const std::string& name, bool on) {
    std::vector<std::string> v = listOf(settings, key);
    const auto it = std::find(v.begin(), v.end(), name);
    if (on && it == v.end()) v.push_back(name);
    if (!on && it != v.end()) v.erase(it);
    settings[key] = join(v);
}

inline std::string hex(int rgb) {
    char b[8];
    std::snprintf(b, sizeof b, "#%06X", static_cast<unsigned>(rgb) & 0xFFFFFFu);
    return b;
}
inline bool parseHex(std::string s, int& rgb) {
    s.erase(std::remove(s.begin(), s.end(), ' '), s.end());
    if (!s.empty() && s[0] == '#') s.erase(0, 1);
    if (s.size() != 6 || s.find_first_not_of("0123456789abcdefABCDEF") != std::string::npos) return false;
    rgb = static_cast<int>(std::stoul(s, nullptr, 16));
    return true;
}
inline int colourOf(json& settings, const json& theme) {
    if (const json* c = byName(list(settings, "BgColorDefinition"), str(theme, "BgColor")); c && c->contains("Color") && (*c)["Color"].is_number())
        return static_cast<int>((*c)["Color"].get<int64_t>() & 0xFFFFFF);
    return 0x708BFF;
}
// A theme's own sky colour. The named colour is changed only when no other theme uses it; otherwise this theme gets a new name.
inline void setColour(json& settings, json& theme, int rgb) {
    json& defs = settings["GameThemeDefinitions"];
    if (!defs["BgColorDefinition"].is_array()) defs["BgColorDefinition"] = json::array();
    const int64_t argb = static_cast<int32_t>(0xFF000000u | static_cast<uint32_t>(rgb));
    std::string name = str(theme, "BgColor");
    int users = 0;
    if (const json* l = list(settings, "ThemeDefinition"))
        for (const json& t : *l) users += str(t, "BgColor") == name;
    json* c = byName(&defs["BgColorDefinition"], name);
    if (name.empty() || !c || users > 1) {
        name = str(theme, "Name") + "Colour";
        c = byName(&defs["BgColorDefinition"], name);
        if (!c) {
            defs["BgColorDefinition"].push_back({{"Name", name}});
            c = &defs["BgColorDefinition"].back();
        }
        theme["BgColor"] = name;
    }
    (*c)["Color"] = argb;
}

// "Clone selected theme": the same look and music under a new name. The game finds a theme's sheets and song by its NAME unless the
// definition says otherwise, so the copy names the first theme wherever that was left out. Returns the new name ("" = no such theme).
inline std::string cloneTheme(json& settings, const std::string& from) {
    json* l = list(settings, "ThemeDefinition");
    const json* src = byName(l, from);
    if (!src) return {};
    json t = *src;
    std::string name;
    for (int i = 2; name.empty() || byName(l, name); ++i) name = from + " " + std::to_string(i);
    t["Name"] = name;
    t["DisplayName"] = "";
    if (str(t, "BGM").empty()) t["BGM"] = from;
    for (const Sheet& s : kSheets) {
        std::vector<std::string> v = split(str(t, s.key));
        if (s.single) { if (v.empty()) t[s.key] = from; continue; }
        if (std::find(v.begin(), v.end(), from) == v.end()) v.insert(v.begin(), from);
        t[s.key] = join(v);
    }
    t["MvrCopyOf"] = from;  // ours: only a copy can be taken out again
    l->push_back(std::move(t));
    return name;
}
inline bool removeTheme(json& settings, const std::string& name) {
    json* l = list(settings, "ThemeDefinition");
    const json* t = byName(l, name);
    if (!t || !t->contains("MvrCopyOf")) return false;
    l->erase(static_cast<size_t>(t - &(*l)[0]));
    return true;
}

}  // namespace mvr::themeedit
