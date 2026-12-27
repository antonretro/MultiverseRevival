#pragma once
#include <functional>
#include <map>
#include <string>
#include <vector>
#include <nlohmann/json.hpp>

namespace mvr {

// BackgroundTheme int -> BgObjectSet name (docs: backgrounds_2019.md section 4; FUN_00542ab0) [C]. "" = no decorations
// (2 = Athletic), nullptr for an unknown class.
inline const char* backgroundSetName(int cls) {
    switch (cls) {
        case 0: case 6: return "Mountain";
        case 1: return "Cloud";
        case 2: return "";
        case 3: return "UnderWater";
        case 4: return "Fence";
        case 5: case 7: return "SnowFence";
        case 8: return "RedCloud";
        case 9: return "Underground";
        case 10: return "Castle";
        case 11: return "GhostHouse";
        case 12: return "AirShip";
        default: return nullptr;
    }
}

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
    // The level's 2019 "BackgroundTheme" int (-1 = key absent): picks the ground-decoration set instead of the theme's own
    // (FUN_00542ab0 factory, Mario2019 Stage key +0x180) [C]. See backgroundSetName().
    int backgroundClass = -1;
    bool legacyBackground = false;  // style has no GameThemeDefinitions: one 2019 FarBackground<name> image
    // The theme came from a copy of SMB's settings (v7.25 pack): its layers are SMB's, so they may come from SMB's
    // pictures (the shared Resources/Sprite) after the style's own and BaseTheme's (ours).
    bool smbLayers = false;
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
    // value() of a top-level key that is safe on a theme with no ThemeSettings (json_ is then null and value() throws
    // type_error.306 "cannot use value() with null": Anthony #86 build 7). Never use raw().value(...) directly.
    template <class T> T rawValue(const char* key, T def) const {
        if (!json_.is_object()) return def;
        const auto it = json_.find(key);
        if (it == json_.end() || it->is_null()) return def;
        try { return it->get<T>(); } catch (const nlohmann::json::exception&) { return def; }
    }
    // GameThemeDefinitions (BgLayerDefinition, BgObjectDefinition, ...). Styles without their own (e.g. 2019 SMW)
    // use their BaseTheme's: set with inheritDefinitions(). Status: inferred.
    const nlohmann::json& definitions() const { return defs_; }
    // Copies the definition lists this one lacks (BgLayer / BgObject / BgObjectSet / BgColor); the base's
    // ThemeDefinitions are kept aside for the legacy themes' ground decorations (same-name theme's Background).
    void inheritDefinitions(const ThemeSettings& base);
    bool needsBaseDefinitions() const { return !defs_.contains("BgObjectSetDefinition"); }
    // Another version of the same style (ours, "keep every theme"): its themes that this list lacks are added after
    // this list, with the definitions they use. A legacy list (this one or the other) is turned into definitions
    // marked "MvrLegacy", which keep drawing the 2019 way (one FarBackground<Theme>). Dirs: each version's own
    // Sprite folder(s), for the legacy Tile<Name> scan.
    // keep (optional): which of the other version's themes to take.
    void mergeThemes(const ThemeSettings& other, const std::vector<std::string>& otherDirs,
                     const std::vector<std::string>& ownDirs,
                     const std::function<bool(const std::string&)>& keep = {});
    // Ours (b6-styledupe): these settings (the folder that DRAWS a level) play with `play`'s gameplay keys (the style the
    // level is saved as, StyleCatalog::playStyle): every top-level key that is not art is play's value, or removed when play
    // lacks it (its default then, as before). Art keys stay this one's: the theme list and format (ThemeVersion,
    // GameThemeDefinitions, DefaultTheme), sprite formats (*SpriteVersion, UsePipeSprite, UseLiquidSprite), colours
    // (Color*), BaseTheme, HD UI / theme-map keys and the pack's identity (names, UUID). isArtKey says which.
    void takeGameplay(const ThemeSettings& play);
    static bool isArtKey(const std::string& key);
    // The ThemeDefinition names, in list order (empty for a legacy list).
    std::vector<std::string> definitionNames() const;
    // Ours: the definitions marked "StageOnly": the look of one rebuilt stage (its ground is part of the picture). It draws like any
    // other theme, but is no choice for other levels.
    std::vector<std::string> stageOnlyNames() const;
    // Ours: a yes/no setting written in one theme's own definition (GradationLightInDarkStage: soft light in this theme only).
    bool themeFlag(const std::string& theme, const char* key) const;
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
    nlohmann::json inheritedThemes_ = nlohmann::json::array();  // the base style's ThemeDefinitions (legacy decorations)
};

}  // namespace mvr
