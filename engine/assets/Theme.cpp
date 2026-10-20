#include "engine/assets/Theme.h"
#include "engine/assets/Codec.h"
#include <filesystem>

namespace mvr {

using nlohmann::json;
namespace fs = std::filesystem;

void ThemeSettings::load(const std::string& gameDir) {
    for (const char* name : {"ThemeSettings.sfmb_theme", "ThemeSettings.json"}) {
        fs::path p = fs::path(gameDir) / name;
        if (!fs::exists(p)) continue;
        auto bytes = codec::readFile(p.string());
        if (codec::isNeoarcBJson(bytes)) json_ = json::from_msgpack(codec::bJsonPayload(bytes));
        else if (codec::isNeoarcEncrypted(bytes)) json_ = json::parse(codec::decryptNeoarcJson(bytes));
        else json_ = json::parse(bytes.begin(), bytes.end());
        if (json_.contains("DefaultTheme") && json_["DefaultTheme"].is_string() && !json_["DefaultTheme"].get<std::string>().empty())
            defaultTheme_ = json_["DefaultTheme"].get<std::string>();
        if (auto d = json_.find("GameThemeDefinitions"); d != json_.end() && d->is_object()) defs_ = *d;
        return;
    }
}

// BgColorDefinition entries: { "Name": "Sky", "Color": <int> } (field names inferred; falls back to SMB sky blue)
static int lookupBgColor(const json& defs, const std::string& name, int fallback) {
    if (!defs.is_array()) return fallback;
    for (const json& d : defs) {
        if (!d.is_object() || d.value("Name", "") != name) continue;
        for (const char* key : {"Color", "Value", "BgColor"})
            if (d.contains(key) && d[key].is_number()) return d[key].get<int>() & 0xFFFFFF;
    }
    return fallback;
}

ResolvedTheme ThemeSettings::resolve(const std::string& themeName) const {
    ResolvedTheme r;
    r.name = themeName.empty() ? defaultTheme_ : themeName;
    r.tileImage = "Tile" + r.name;
    r.bgm = r.name;
    const json& defs = defs_;
    const json themes = defs.value("ThemeDefinition", json::array());
    for (const json& t : themes) {
        if (!t.is_object() || t.value("Name", "") != r.name) continue;
        std::string tile = t.value("TileSprite", "");
        if (!tile.empty()) r.tileImage = tile;
        r.bgColorName = t.value("BgColor", "");
        r.background = t.value("Background", "");
        r.layers = t.value("Layers", "");
        if (std::string bgm = t.value("BGM", ""); !bgm.empty()) r.bgm = bgm;
        break;
    }
    if (!r.bgColorName.empty()) r.bgColor = lookupBgColor(defs.value("BgColorDefinition", json::array()), r.bgColorName, r.bgColor);
    return r;
}

}  // namespace mvr
