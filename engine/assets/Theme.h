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
};

class ThemeSettings {
public:
    // gameDir = ".../Resources/GameThemes/<Style>". Missing file = defaults.
    void load(const std::string& gameDir);
    ResolvedTheme resolve(const std::string& themeName) const;
    const std::string& defaultTheme() const { return defaultTheme_; }
    const nlohmann::json& raw() const { return json_; }  // every setting, e.g. "EnemySpriteVersion", "PhysicsMode"

private:
    nlohmann::json json_;
    std::string defaultTheme_ = "Overworld";
};

}  // namespace mvr
