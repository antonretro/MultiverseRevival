#include "engine/assets/Theme.h"
#include "engine/platform/Vfs.h"
#include "engine/assets/Codec.h"
#include "engine/assets/JsonSafe.h"
#include <algorithm>
#include <cctype>
#include <filesystem>
#include <sstream>

namespace mvr {

using nlohmann::json;
namespace fs = std::filesystem;

namespace {
std::string lower(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}
std::string trim(const std::string& s) {
    const auto a = s.find_first_not_of(" \t\r\n");
    if (a == std::string::npos) return {};
    return s.substr(a, s.find_last_not_of(" \t\r\n") - a + 1);
}
std::vector<std::string> splitList(const std::string& s) {
    std::vector<std::string> out;
    std::stringstream in(s);
    for (std::string part; std::getline(in, part, ',');)
        if (std::string t = trim(part); !t.empty()) out.push_back(t);
    return out;
}
std::string str(const json& j, const char* key) {
    auto it = j.find(key);
    return it != j.end() && it->is_string() ? it->get<std::string>() : std::string();
}

// The Demo legacy builder's 8 built-in themes (FUN_005bd550): name, BgObjectSet, Environment, BgColor. Confirmed.
struct BuiltIn { const char* name; const char* background; int environment; const char* bgColor; };
constexpr BuiltIn kBuiltIns[] = {
    {"Overworld", "Mountain", 0, "Sky"},       {"Underground", "Underground", 0, "Underground"},
    {"Castle", "Castle", 3, "Underground"},    {"Underwater", "Underwater", 1, "Water"},
    {"Ghosthouse", "Ghosthouse", 0, "Underground"}, {"AirShip", "AirShip", 2, "Sky"},
    {"Snow", "SnowFence", 0, "Sky"},           {"Athletic", "", 0, "Sky"},
};
// Per-sheet "Sprite Inheritance" keys of a ThemeDefinition (Demo property table near _global.c:32726). Confirmed names.
constexpr const char* kListSheets[] = {"Enemy", "Item", "Effect", "Hud", "MapObject", "Helmet", "NPC", "Vehicle", "Bullet", "Crate"};
constexpr const char* kSingleSheets[] = {"Tile", "Liquid", "Pipe"};
}  // namespace

const std::vector<std::string>& ResolvedTheme::suffixes(const std::string& prefix) const {
    static const std::vector<std::string> kEmpty;
    auto it = sheetSuffixes.find(prefix);
    return it != sheetSuffixes.end() ? it->second : kEmpty;
}

void ThemeSettings::load(const std::string& gameDir) {
    for (const char* name : {"ThemeSettings.sfmb_theme", "ThemeSettings.json"}) {
        fs::path p = fs::path(gameDir) / name;
        if (!vfs::exists(p)) continue;
        auto bytes = codec::readFile(p.string());
        // A damaged or odd file (cut-off download, a hand-edited one that is an array, "null", empty) is the same as no
        // file: never an exception out of here (A-86: json type_error.306 loading themes). The next name is tried.
        try {
            if (codec::isNeoarcBJson(bytes)) json_ = json::from_msgpack(codec::bJsonPayload(bytes));
            else if (codec::isNeoarcEncrypted(bytes)) json_ = json::parse(codec::decryptNeoarcJson(bytes));
            else json_ = json::parse(bytes.begin(), bytes.end());
        } catch (const std::exception&) {
            json_ = json();
        }
        if (!json_.is_object()) { json_ = json(); continue; }
        if (json_.contains("DefaultTheme") && json_["DefaultTheme"].is_string() && !json_["DefaultTheme"].get<std::string>().empty())
            defaultTheme_ = json_["DefaultTheme"].get<std::string>();
        if (auto d = json_.find("GameThemeDefinitions"); d != json_.end() && d->is_object()) defs_ = *d;
        // FUN_005bb920: ThemeVersion below 2 goes to the legacy builder even if definitions are present. Confirmed.
        auto td = defs_.find("ThemeDefinition");
        const auto tv = json_.find("ThemeVersion");  // a number; anything else (a string, null) counts as 0
        hasOwnDefinitions_ = tv != json_.end() && tv->is_number() && tv->get<double>() >= 2 && td != defs_.end() && td->is_array() && !td->empty();
        // Ours: theme add-ons. Each <style>/ThemeAddOns/*.json holds {"GameThemeDefinitions": {...}} whose entries join the
        // style's own lists (ThemeDefinition, BgLayerDefinition, ...) when no entry of that Name exists yet, so a new theme
        // (Anthony's "Flower Fields" Wonder tiles) installs as new files without editing ThemeSettings.
        if (hasOwnDefinitions_) {
            std::vector<vfs::Entry> addOns = vfs::list(fs::path(gameDir) / "ThemeAddOns");
            std::sort(addOns.begin(), addOns.end(), [](const vfs::Entry& a, const vfs::Entry& b) { return a.path().filename() < b.path().filename(); });
            for (const vfs::Entry& e : addOns) {
                if (e.is_directory() || lower(e.path().extension().string()) != ".json") continue;
                std::string text;
                if (!vfs::readText(e.path(), text)) continue;
                const json add = json::parse(text, nullptr, false);
                const auto ad = add.is_object() ? add.find("GameThemeDefinitions") : add.end();
                if (!add.is_object() || ad == add.end() || !ad->is_object()) continue;
                for (auto it = ad->begin(); it != ad->end(); ++it) {
                    if (!it->is_array()) continue;
                    json& mine = defs_[it.key()];
                    if (!mine.is_array()) mine = json::array();
                    for (const json& d : *it) {
                        if (!d.is_object() || str(d, "Name").empty()) continue;
                        const bool taken = std::any_of(mine.begin(), mine.end(), [&](const json& m) {
                            return m.is_object() && lower(str(m, "Name")) == lower(str(d, "Name"));
                        });
                        if (!taken) mine.push_back(d);
                    }
                }
            }
        }
        return;
    }
}

std::vector<std::string> ThemeSettings::themeNames(const std::vector<std::string>& styleSpriteDirs) const {
    std::vector<std::string> names;
    auto add = [&](const std::string& n) {
        if (n.empty()) return;
        for (const auto& m : names) if (lower(m) == lower(n)) return;  // theme lookups are lower-cased (wcslwr)
        names.push_back(n);
    };
    if (!legacy()) {
        for (const json& t : defs_["ThemeDefinition"]) if (t.is_object()) add(str(t, "Name"));
        return names;
    }
    for (const BuiltIn& b : kBuiltIns) add(b.name);
    // Tile<Name> files, skipping ".sprite", ".workinfo_", "@2x", ".remove" (FUN_005bd550 @005be831). Confirmed.
    std::vector<std::string> found;
    for (const std::string& dir : styleSpriteDirs) {
        std::error_code ec;
        for (const auto& e : vfs::list(dir)) {
            const std::string f = e.path().filename().string();
            const std::string lf = lower(f);
            if (lf.rfind("tile", 0) != 0 || f.size() <= 8) continue;
            if (lf.find(".sprite") != std::string::npos || lf.find(".workinfo_") != std::string::npos ||
                lf.find("@2x") != std::string::npos || lf.find(".remove") != std::string::npos) continue;
            const std::string ext = lf.substr(lf.size() - 4);
            if (ext != ".png" && ext != ".bmp") continue;
            found.push_back(f.substr(4, f.size() - 8));
        }
    }
    std::sort(found.begin(), found.end());
    for (const auto& n : found) add(n);
    return names;
}

// BgColorDefinition entries: { "Name": "Sky", "Color": <int ARGB> }. Lookup is by lower-cased name (inferred, like
// every other definition list, FUN_00614a70).
static bool lookupBgColor(const json& defs, const std::string& name, int& out) {
    if (!defs.is_array()) return false;
    for (const json& d : defs) {
        if (!d.is_object() || lower(str(d, "Name")) != lower(name)) continue;
        for (const char* key : {"Color", "Value", "BgColor"})
            if (d.contains(key) && d[key].is_number()) { out = static_cast<int>(d[key].get<int64_t>() & 0xFFFFFF); return true; }
    }
    return false;
}

// ThemeSettings ColorSky / ColorWater / ColorUnderground (ARGB ints), with the ThemeSetting constructor's defaults
// 0xFF708BFF / 0xFF4040FF / 0xFF000000 (Demo, confirmed).
void ThemeSettings::inheritDefinitions(const ThemeSettings& base) {
    if (!defs_.is_object()) defs_ = json::object();
    for (auto it = base.defs_.begin(); it != base.defs_.end(); ++it) {
        if (it.key() == "ThemeDefinition") continue;
        if (!defs_.contains(it.key())) defs_[it.key()] = it.value();
    }
    if (auto td = base.defs_.find("ThemeDefinition"); td != base.defs_.end() && td->is_array()) inheritedThemes_ = *td;
}

std::vector<std::string> ThemeSettings::stageOnlyNames() const {
    std::vector<std::string> out;
    if (auto td = defs_.find("ThemeDefinition"); td != defs_.end() && td->is_array())
        for (const json& t : *td)
            if (t.is_object() && t.contains("StageOnly") && t["StageOnly"].is_boolean() && t["StageOnly"].get<bool>()) out.push_back(str(t, "Name"));
    return out;
}

bool ThemeSettings::themeFlag(const std::string& theme, const char* key) const {
    const auto td = defs_.find("ThemeDefinition");
    if (td == defs_.end() || !td->is_array()) return false;
    for (const json& t : *td) {
        if (!t.is_object()) continue;
        const auto v = t.find(key);  // few themes have it: looked at before the name
        if (v != t.end() && v->is_boolean() && v->get<bool>() && str(t, "Name") == theme) return true;
    }
    return false;
}

std::vector<std::string> ThemeSettings::definitionNames() const {
    std::vector<std::string> out;
    if (auto td = defs_.find("ThemeDefinition"); td != defs_.end() && td->is_array())
        for (const json& t : *td) if (t.is_object() && !str(t, "Name").empty()) out.push_back(str(t, "Name"));
    return out;
}

void ThemeSettings::mergeThemes(const ThemeSettings& other, const std::vector<std::string>& otherDirs,
                                const std::vector<std::string>& ownDirs,
                                const std::function<bool(const std::string&)>& keep) {
    if (!defs_.is_object()) defs_ = json::object();
    if (legacy()) {  // this list becomes definitions, each marked to draw the legacy way
        json td = json::array();
        for (const std::string& n : themeNames(ownDirs)) td.push_back({{"Name", n}, {"MvrLegacy", true}});
        defs_["ThemeDefinition"] = td;
        hasOwnDefinitions_ = true;
        if (json_.is_null()) json_ = json::object();
    }
    json& td = defs_["ThemeDefinition"];
    auto has = [](const json& list, const std::string& name) {
        if (!list.is_array()) return false;
        for (const json& d : list) if (d.is_object() && lower(str(d, "Name")) == lower(name)) return true;
        return false;
    };
    if (!other.legacy()) {
        for (const json& t : other.defs_["ThemeDefinition"])
            if (t.is_object() && !has(td, str(t, "Name")) && (!keep || keep(str(t, "Name")))) {
                td.push_back(t);
                if (keep) td.back()["MvrSmbLayers"] = true;  // taken from a copy of SMB's settings
            }
        for (auto it = other.defs_.begin(); it != other.defs_.end(); ++it) {
            if (it.key() == "ThemeDefinition" || !it->is_array()) continue;
            json& mine = defs_[it.key()];
            if (!mine.is_array()) mine = json::array();
            for (const json& d : *it) if (d.is_object() && !has(mine, str(d, "Name"))) mine.push_back(d);
        }
    } else {
        for (const std::string& n : other.themeNames(otherDirs))
            if (!has(td, n) && (!keep || keep(n))) td.push_back({{"Name", n}, {"MvrLegacy", true}});
    }
}

bool ThemeSettings::isArtKey(const std::string& key) {
    static const char* const kArt[] = {"GameThemeDefinitions", "ThemeVersion", "ThemeStyle", "DefaultTheme", "DefaultPreviewTheme",
                                       "Theme", "UUID", "FullName", "Description", "Manager", "Contributors", "VerifyCode",
                                       "BaseTheme", "ShowThemeNameAsText", "UsePipeSprite", "UseLiquidSprite",
                                       "MvrHdUi", "MvrThemeMap", "MvrThemeDefault", "MvrExperimental"};
    for (const char* k : kArt)
        if (key == k) return true;
    const auto ends = [&](const char* tail) {
        const std::string t = tail;
        return key.size() >= t.size() && key.compare(key.size() - t.size(), t.size(), t) == 0;
    };
    return key.rfind("Color", 0) == 0 || ends("SpriteVersion");  // ColorSky / ColorPoisonDust ..., EnemySpriteVersion ...
}

void ThemeSettings::takeGameplay(const ThemeSettings& play) {
    if (!json_.is_object()) json_ = json::object();
    const json none = json::object();
    const json& src = play.json_.is_object() ? play.json_ : none;
    for (auto it = json_.begin(); it != json_.end();)  // gameplay keys the play style does not set: its default, as before
        if (!isArtKey(it.key()) && !src.contains(it.key())) it = json_.erase(it);
        else ++it;
    for (auto it = src.begin(); it != src.end(); ++it)
        if (!isArtKey(it.key())) json_[it.key()] = *it;
}

int ThemeSettings::styleColor(const std::string& key) const {
    if (auto c = json_.find(key); c != json_.end() && c->is_number()) return static_cast<int>(c->get<int64_t>() & 0xFFFFFF);
    return key == "ColorWater" ? 0x4040FF : key == "ColorUnderground" ? 0x000000 : 0x708BFF;
}

ResolvedTheme ThemeSettings::resolve(const std::string& themeName) const {
    ResolvedTheme r;
    r.name = themeName.empty() ? defaultTheme_ : themeName;
    static const json empty = json::array();
    const auto list = defs_.find("ThemeDefinition");
    const json& themes = list == defs_.end() ? empty : *list;
    const auto wanted = lower(r.name);
    const json* def = nullptr;
    for (const json& t : themes)
        if (t.is_object() && lower(str(t, "Name")) == wanted) { def = &t; break; }

    const auto ml = def ? def->find("MvrLegacy") : json::const_iterator();
    const bool legacyTheme = legacy() || (def && ml != def->end() && ml->is_boolean() && ml->get<bool>());  // a non-bool MvrLegacy: off (A-86)
    if (!legacyTheme) {
        if (def) {
            r.known = true;
            r.name = str(*def, "Name");
            r.bgColorName = str(*def, "BgColor");
            r.background = str(*def, "Background");
            r.layers = str(*def, "Layers");
            r.environment = jsonGet(*def, "Environment", 0);  // jsonGet: wrong types give the default (A-86)
            // A theme whose name says underwater (NSMBU "UnderwaterNight") is a water stage even when its definition gives
            // Environment 0 or none, like the built-in Underwater theme (Environment 1) [I].
            if (r.environment == 0 && lower(r.name).find("underwater") != std::string::npos) r.environment = 1;
            r.smbLayers = jsonGet(*def, "MvrSmbLayers", false);
            if (std::string bgm = str(*def, "BGM"); !bgm.empty()) r.bgm = bgm;
        }
        if (!r.bgColorName.empty())
            if (auto colors = defs_.find("BgColorDefinition"); colors != defs_.end())
                r.bgColorKnown = lookupBgColor(*colors, r.bgColorName, r.bgColor);
        // No (or an unknown) BgColor name: the style's ColorSky. Inferred; ColorSky's own default 0xFF708BFF is from
        // the ThemeSetting constructor (Demo @005b8fce area), confirmed.
        if (!r.bgColorKnown) r.bgColor = styleColor("ColorSky");
    } else {
        // Legacy style: built-in table, else a Tile<Name> theme {BgColor "Sky" (or "Water" for names containing
        // "CastleUnderWater"), Environment 0/1, Layers = name} (FUN_005bd550, confirmed). The colour names map to the
        // style's own ColorSky / ColorUnderground / ColorWater (as the 2019 ThemeSet presets do, FUN_00537840).
        // Status of that mapping in the Demo: inferred. Ground decorations: the inherited definitions' theme of the same
        // name when it has one, else the built-in BgObjectSet name.
        if (def) r.known = true;  // a merged legacy theme (mergeThemes)
        const json* own = def;   // the style's own definition of this theme, if any
        r.legacyBackground = true;
        // Decorations come from the base style's theme of the same name (inheritDefinitions).
        def = nullptr;
        for (const json& t : (legacy() ? themes : inheritedThemes_))
            if (t.is_object() && lower(str(t, "Name")) == lower(r.name)) { def = &t; break; }
        if (!def && legacy())
            for (const json& t : inheritedThemes_)
                if (t.is_object() && lower(str(t, "Name")) == lower(r.name)) { def = &t; break; }
        const BuiltIn* b = nullptr;
        for (const BuiltIn& x : kBuiltIns) if (lower(x.name) == lower(r.name)) { b = &x; break; }
        // FUN_005bd550 tests the name for "CastleUnderWater" [C]; here any name with "underwater" in any case is water [I]: a style's
        // "CastleUnderwater" and NSMBU's legacy-drawn "UnderwaterNight" were dry.
        const bool water = lower(r.name).find("underwater") != std::string::npos;
        r.bgColorName = b ? b->bgColor : water ? "Water" : "Sky";
        r.environment = b ? b->environment : water ? 1 : 0;
        r.background = b ? b->background : "";
        if (def && !str(*def, "Background").empty()) r.background = str(*def, "Background");
        r.layers = r.name;
        const char* key = r.bgColorName == "Water" ? "ColorWater" : r.bgColorName == "Underground" ? "ColorUnderground" : "ColorSky";
        r.bgColor = styleColor(key);
        r.bgColorKnown = json_.contains(key);
        // Ours: a style's own legacy-drawn definition may name its environment and music, so a theme named after
        // something else (the SM64 style's "JollyRogerBay") can still be underwater and play a base-style BGM.
        if (own && !legacy()) {
            if (auto e = own->find("Environment"); e != own->end() && e->is_number() && !(water && e->get<int>() == 0))
                r.environment = e->get<int>();  // an explicit 0 does not dry out a theme named underwater [I]
            if (std::string bgm = str(*own, "BGM"); !bgm.empty()) r.bgm = bgm;
        }
        def = nullptr;  // no per-sheet inheritance in the legacy themes (the builder sets none)
    }
    if (r.bgm.empty()) r.bgm = r.name;

    for (const char* p : kListSheets) {
        std::vector<std::string>& list = r.sheetSuffixes[p];
        list.push_back(r.name);
        if (def)
            for (const std::string& s : splitList(str(*def, (std::string(p) + "Sprite").c_str()))) list.push_back(s);
    }
    for (const char* p : kSingleSheets) {
        std::string s = def ? trim(str(*def, (std::string(p) + "Sprite").c_str())) : std::string();
        r.sheetSuffixes[p] = {s.empty() ? r.name : s};
    }
    r.tileSuffix = r.sheetSuffixes["Tile"].front();
    r.tileImage = "Tile" + r.tileSuffix;
    return r;
}

}  // namespace mvr
