#pragma once
#include <map>
#include <string>
#include <vector>
#include <nlohmann/json.hpp>

namespace mvr {

// A game style's ThemeSettings (e.g. Resources/GameThemes/SMB/ThemeSettings.sfmb_theme or .json),
// resolved for one theme name (e.g. "Overworld", "Castle").
struct ResolvedTheme {
    std::string name;        // e.g. "Castle" (as the style spells it when the theme is known)
    // Tile sheet suffix: the ThemeDefinition "TileSprite" when set, else the theme name (Demo FUN_00611980). Confirmed.
    std::string tileSuffix;
    std::string tileImage;   // the image actually used, e.g. "TileCastle" (set by the level from the sheet lookup)
    std::string bgColorName; // e.g. "Sky"
    int bgColor = 0x708BFF;  // 0xRRGGBB (ThemeSetting default ColorSky)
    bool bgColorKnown = false;  // false: the BgColor name had no definition (default sky blue)
    std::string background;  // BgObjectSetDefinition name (ground decorations), e.g. "Overworld"
    std::string layers;      // comma-separated BgLayerDefinition names, back to front, e.g. "Clouds,Overworld"
    // ThemeDefinition "Environment": 0 normal, 1 water, 2 airship, 3 castle (Demo legacy builder constants). Confirmed.
    int environment = 0;
    bool known = false;      // the name is one of the style's themes
    // ThemeDefinition "BGM" (e.g. SMB3 Castle-style themes name "Castle", "OverworldDark"), else the theme name.
    // Status: key confirmed in v7.8 ThemeSettings; "empty = theme name" inferred (most entries are "").
    std::string bgm;
    bool legacyBackground = false;  // style has no GameThemeDefinitions: one 2019 FarBackground<name> image
    // "Sprite Inheritance" lists per sheet prefix ("Enemy", "Item", "Effect", "Hud", "MapObject", "Helmet", "NPC",
    // "Vehicle", "Bullet", "Crate"): the theme name, then the ThemeDefinition <Prefix>Sprite entries (comma list,
    // e.g. EnemySprite "GhostHouse,Underground"). Demo FUN_00612280 / FUN_00612430 / FUN_006125e0 build exactly this
    // for Item / Enemy / Vehicle (confirmed); the other prefixes go through FUN_00612790 with one field (inferred same).
    // "Tile", "Liquid", "Pipe": one entry, the <Prefix>Sprite value when set, else the theme name (confirmed).
    std::map<std::string, std::vector<std::string>> sheetSuffixes;
    const std::vector<std::string>& suffixes(const std::string& prefix) const;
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
    void inheritDefinitions(const ThemeSettings& base) { if (defs_.empty()) defs_ = base.defs_; }
    // ThemeVersion < 2 (or none): no ThemeDefinition list of its own. The Demo then builds the themes itself
    // (FUN_005bd550): 8 built-ins + one per Tile<Name> image in the style's Sprite folder. Confirmed.
    bool legacy() const { return !hasOwnDefinitions_; }
    // The style's theme names, in list order. styleSpriteDirs: the style's own Sprite folder(s) (legacy styles only).
    std::vector<std::string> themeNames(const std::vector<std::string>& styleSpriteDirs) const;
    int styleColor(const std::string& key) const;  // "ColorSky" / "ColorWater" / "ColorUnderground", 0xRRGGBB

private:
    nlohmann::json json_;
    nlohmann::json defs_ = nlohmann::json::object();
    std::string defaultTheme_ = "Overworld";
    bool hasOwnDefinitions_ = false;
};

}  // namespace mvr
