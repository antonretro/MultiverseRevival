// Theme settings (Stage > Theme settings): the style's own settings, its characters with their power-ups, and its themes, for a
// copy the player made (Theme Packs > Make copy). Rules: ThemeSettingsEdit.h. Every change is written at once and shown in the level.
#include <filesystem>
#include "engine/assets/Codec.h"
#include "engine/assets/LevelWriter.h"
#include "engine/assets/StyleCatalog.h"
#include "engine/platform/Vfs.h"
#include "game/editor/Editor.h"
#include "game/editor/Palette.h"
#include "game/editor/ThemeSettingsEdit.h"

namespace fs = std::filesystem;
using nlohmann::json;

namespace mvr {

namespace {
// The Objects page (the original editor's "supported types" window, names from its class list [C]; ours in look): one kind of object at a
// time, by its palette name. Tiles have no such rule in StyleRules, and a "Custom" button is the player's own creature.
const std::vector<std::string>& objectKinds() {
    static const std::vector<std::string> v{"Enemies", "Items", "Gizmos", "Events", "Vehicles", "Helmets"};
    return v;
}
std::vector<std::pair<std::string, int>> objectsOf(int kind) {
    static const ObjectGroup groups[] = {ObjectGroup::Enemy, ObjectGroup::Item, ObjectGroup::MapObject, ObjectGroup::EventObject,
                                         ObjectGroup::Vehicle, ObjectGroup::Helmet};
    const ObjectGroup g = groups[std::clamp(kind, 0, 5)];
    std::vector<std::pair<std::string, int>> out;
    for (const PaletteTab& tab : paletteTabs())
        for (const PalettePanel& panel : tab.panels)
            for (const PaletteButton& b : panel.buttons)
                for (const PaletteEntry& e : b.variants) {
                    if (*e.tpl || groupOfType(e.type) != g || e.type == 1003) continue;  // the start is always there
                    if (std::any_of(out.begin(), out.end(), [&](const auto& o) { return o.second == e.type; })) continue;
                    std::string name = e.name;
                    if (std::any_of(out.begin(), out.end(), [&](const auto& o) { return o.first == name; })) name += " " + std::to_string(e.type);
                    out.push_back({name, e.type});
                }
    return out;
}
int objectNamed(int kind, const std::string& name) {
    for (const auto& [n, type] : objectsOf(kind))
        if (n == name) return type;
    return 0;
}
}  // namespace

// The open level's style as a folder the player may change ("" = not a copy).
fs::path Editor::ownThemeFile() const {
    const StyleCatalog::PackInfo* p = StyleCatalog::packFor(viewer_.level().gameTheme);
    if (!p || p->id.rfind("My ", 0) != 0) return {};
    std::error_code ec;
    for (const char* name : {"ThemeSettings.sfmb_theme", "ThemeSettings.json"})
        if (const fs::path f = fs::u8path(p->folder) / name; fs::is_regular_file(f, ec)) return f;
    return {};
}

void Editor::openThemeSettings() {
    const fs::path file = ownThemeFile();
    if (file.empty()) {
        toast("Only your own copy of a style can be changed: Theme Packs > Make copy, then pick it for this level");
        return;
    }
    ThemeSettings s;
    s.load(file.parent_path().string());
    if (!s.raw().is_object()) { toast("This style's settings could not be read"); return; }
    ts_ = {};
    ts_.file = file;
    ts_.settings = s.raw();
    ts_.view = {{"Page", 0}, {"Who", 0}, {"Kind", 0}, {"Object", ""}, {"MvrTheme", viewer_.level().theme}};
    themeSettingsView();
    mode_ = Mode::ThemeSettings;
}

std::vector<Editor::Field> Editor::themeSettingsFields() const {
    std::vector<Field> f;
    json& s = const_cast<json&>(ts_.settings);
    f.push_back({"Page", "Show", Field::Enum, {"The style", "Characters", "Themes", "Objects"}});
    const int page = ts_.view.value("Page", 0);
    if (page == 0) {
        f.push_back({"FullName", "Name", Field::Text});
        f.push_back({"PhysicsMode", "Mario moves like", Field::Enum, {"Super Mario Bros.", "Super Mario Bros. 3", "Super Mario World"}});
        f.push_back({"DefaultTheme", "First theme", Field::Choice, themeedit::names(s, "ThemeDefinition")});
        f.push_back({"MarioMinimumSpeedForRun", "Running pose from speed", Field::Float, {}, {}, 0.1, 0.5, 8});
        f.push_back({"ObjectShadow", "Shadows", Field::Bool});
        f.push_back({"GradationLightInDarkStage", "Soft light in the dark", Field::Bool});
        f.push_back({"UseClimbBackForVine", "Climbs seen from behind", Field::Bool});
    } else if (page == 1) {
        f.push_back({"Who", "Character", Field::Enum, themeedit::characters()});
        f.push_back({"Playable", "Can be played", Field::Bool});
        for (const std::string& p : themeedit::powers()) f.push_back({"Power:" + p, p, Field::Bool});
    } else if (page == 3) {
        std::vector<std::string> names;
        for (const auto& o : objectsOf(ts_.view.value("Kind", 0))) names.push_back(o.first);
        f.push_back({"Kind", "Kind", Field::Enum, objectKinds()});
        f.push_back({"Object", "Object", Field::Choice, names});
        f.push_back({"Has", "This style has it", Field::Bool});
    } else {
        f.push_back({"MvrTheme", "Theme", Field::Choice, themeedit::names(s, "ThemeDefinition")});
        f.push_back({"Sky", "Sky colour (#RRGGBB)", Field::Text});
        f.push_back({"BGM", "Music", Field::Text});
        f.push_back({"Layers", "Far background", Field::Text});
        std::vector<std::string> sets = themeedit::names(s, "BgObjectSetDefinition");
        sets.insert(sets.begin(), "");
        f.push_back({"Background", "Ground decorations", Field::Choice, sets});
        f.push_back({"Environment", "Kind of place", Field::Enum, {"Land", "Water", "Airship", "Castle"}});
        f.push_back({"TileSprite", "Ground tiles from", Field::Text});
        f.push_back({"EnemySprite", "Enemies also from", Field::Text});
        f.push_back({"Action", "This theme", Field::Enum, {"-", "Copy it", "Take this copy out"}});
    }
    return f;
}

// The rows' values, read out of the settings.
void Editor::themeSettingsView() {
    json& s = ts_.settings;
    json& v = ts_.view;
    v["FullName"] = themeedit::str(s, "FullName");
    const std::string mode = themeedit::str(s, "PhysicsMode");
    v["PhysicsMode"] = mode == "SMB3" ? 1 : mode == "SMW" ? 2 : 0;
    v["DefaultTheme"] = themeedit::str(s, "DefaultTheme", "Overworld");
    v["MarioMinimumSpeedForRun"] = s.contains("MarioMinimumSpeedForRun") && s["MarioMinimumSpeedForRun"].is_number() ? s["MarioMinimumSpeedForRun"] : json(3.5);
    for (const char* k : {"ObjectShadow", "GradationLightInDarkStage", "UseClimbBackForVine"})
        v[k] = s.contains(k) && s[k].is_boolean() && s[k].get<bool>();
    const std::string who = themeedit::characters()[static_cast<size_t>(std::clamp(v.value("Who", 0), 0, 3))];
    v["Playable"] = themeedit::has(s, "SupportedCharacters", who);
    for (const std::string& p : themeedit::powers()) v["Power:" + p] = themeedit::has(s, "SupportedPowerUps", themeedit::powerId(who, p));
    const int kind = v.value("Kind", 0);
    int type = objectNamed(kind, v.value("Object", ""));
    if (type == 0)
        if (const auto objects = objectsOf(kind); !objects.empty()) { v["Object"] = objects.front().first; type = objects.front().second; }
    v["Has"] = !themeedit::has(s, "UnsupportedTypes", std::to_string(type));
    const std::vector<std::string> all = themeedit::names(s, "ThemeDefinition");
    if (std::find(all.begin(), all.end(), v.value("MvrTheme", "")) == all.end()) v["MvrTheme"] = all.empty() ? "" : all.front();
    const json* t = themeedit::byName(themeedit::list(s, "ThemeDefinition"), v.value("MvrTheme", ""));
    const json none = json::object();
    const json& th = t ? *t : none;
    v["Sky"] = themeedit::hex(themeedit::colourOf(s, th));
    for (const char* k : {"BGM", "Layers", "Background", "TileSprite", "EnemySprite"}) v[k] = themeedit::str(th, k);
    v["Environment"] = th.contains("Environment") && th["Environment"].is_number() ? th["Environment"] : json(0);
    v["Action"] = 0;
}

void Editor::themeSettingsChanged(const std::string& key) {
    json& s = ts_.settings;
    json& v = ts_.view;
    if (key == "Page" || key == "Who" || key == "MvrTheme" || key == "Kind" || key == "Object") { themeSettingsView(); return; }
    const std::string who = themeedit::characters()[static_cast<size_t>(std::clamp(v.value("Who", 0), 0, 3))];
    json* t = themeedit::byName(themeedit::list(s, "ThemeDefinition"), v.value("MvrTheme", ""));
    const std::string openTheme = viewer_.level().theme;
    if (key == "PhysicsMode") {
        static const char* const kModes[] = {"", "SMB3", "SMW"};
        s[key] = kModes[std::clamp(v.value(key, 0), 0, 2)];
    } else if (key == "Playable") {
        if (who == "Mario" && !v.value(key, true)) { toast("Mario always plays"); themeSettingsView(); return; }
        themeedit::setListed(s, "SupportedCharacters", who, v.value(key, true));
    } else if (key == "Has") {
        const int type = objectNamed(v.value("Kind", 0), v.value("Object", ""));
        if (type == 0) return;
        themeedit::setListed(s, "UnsupportedTypes", std::to_string(type), !v.value("Has", true));
    } else if (key.rfind("Power:", 0) == 0) {
        themeedit::setListed(s, "SupportedPowerUps", themeedit::powerId(who, key.substr(6)), v.value(key, true));
    } else if (key == "Action") {
        const int a = v.value("Action", 0);
        const std::string name = v.value("MvrTheme", "");
        if (a == 1) {
            const std::string made = themeedit::cloneTheme(s, name);
            if (!made.empty()) { v["MvrTheme"] = made; toast("New theme: " + made + ". Pick it in Style & Theme"); }
        } else if (a == 2) {
            if (name == openTheme) { toast("This level uses that theme"); themeSettingsView(); return; }
            if (!themeedit::removeTheme(s, name)) { toast("Only a theme you copied can be taken out"); themeSettingsView(); return; }
        } else return;
    } else if (key == "Sky") {
        int rgb = 0;
        if (!t || !themeedit::parseHex(v.value("Sky", ""), rgb)) { toast("A colour looks like #70A0FF"); themeSettingsView(); return; }
        themeedit::setColour(s, *t, rgb);
    } else if (key == "BGM" || key == "Layers" || key == "Background" || key == "TileSprite" || key == "EnemySprite" || key == "Environment") {
        if (!t) return;
        (*t)[key] = v[key];
    } else {
        s[key] = v[key];
    }
    saveThemeSettings();
    themeSettingsView();
}

void Editor::saveThemeSettings() {
    // The first change keeps the file as it was beside it, once.
    std::error_code ec;
    fs::path first = ts_.file;
    first += ".original";
    if (!fs::exists(first, ec)) fs::copy_file(ts_.file, first, ec);
    bool ok = !ec;
    if (ok && ts_.file.extension() == ".json") ok = vfs::writeFileAtomic(ts_.file, ts_.settings.dump(1));
    else if (ok) {
        const std::vector<uint8_t> b = encodeBJson(ts_.settings);
        ok = vfs::writeFileAtomic(ts_.file, b.data(), b.size());
    }
    if (!ok) { toast("The style's settings could not be saved"); return; }
    viewer_.packsChanged();   // the catalog reads the folder again
    viewer_.applySettings();  // and the open level is drawn and played with it
}

}  // namespace mvr
