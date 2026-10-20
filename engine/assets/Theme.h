#pragma once
#include <string>
#include <nlohmann/json.hpp>

namespace mvr {

// A game style's ThemeSettings (e.g. Resources/GameThemes/SMB/ThemeSettings.sfmb_theme or .json),
// resolved for one theme name (e.g. "Overworld", "Castle").
// Status: inferred — "TileSprite" empty means "Tile" + theme name (matches files on disk, e.g. TileCastle.png).
struct ResolvedTheme {
    std::string name;        // e.g. "Castle"
    std::string tileImage;   // e.g. "TileCastle"
    std::string bgColorName; // e.g. "Sky"
    int bgColor = 0x5C94FC;  // 0xRRGGBB
    std::string background;  // BgObjectSetDefinition name (ground decorations), e.g. "Overworld"
    std::string layers;      // comma-separated BgLayerDefinition names, back to front, e.g. "Clouds,Overworld"
    // ThemeDefinition "BGM" (e.g. SMB3 Castle-style themes name "Castle", "OverworldDark"), else the theme name.
    // Status: key confirmed in v7.8 ThemeSettings; "empty = theme name" inferred (most entries are "").
    std::string bgm;
    bool legacyBackground = false;  // style has no GameThemeDefinitions: one 2019 FarBackground<name> image
};

class ThemeSettings {
public:
    // gameDir = ".../Resources/GameThemes/<Style>". Missing file = defaults.
    void load(const std::string& gameDir);
    ResolvedTheme resolve(const std::string& themeName) const;
    const std::string& defaultTheme() const { return defaultTheme_; }
    const nlohmann::json& raw() const { return json_; }
    // GameThemeDefinitions (BgLayerDefinition, BgObjectDefinition, ...). Styles without their own (e.g. 2019 SMW)
    // use their BaseTheme's: set with inheritDefinitions(). Status: inferred.
    const nlohmann::json& definitions() const { return defs_; }
    void inheritDefinitions(const ThemeSettings& base) { if (defs_.empty()) defs_ = base.defs_; }  // every setting, e.g. "EnemySpriteVersion", "PhysicsMode"

private:
    nlohmann::json json_;
    nlohmann::json defs_ = nlohmann::json::object();
    std::string defaultTheme_ = "Overworld";
};

}  // namespace mvr
