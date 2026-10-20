#pragma once
#include <set>
#include <string>
#include <nlohmann/json.hpp>

namespace mvr {

// What a game style allows, from its ThemeSettings:
//   "SupportedPowerUps"  comma list of power-up names, "<Character>:<Name>" for characters other than Mario,
//                        e.g. "Raccoon,Shell,Luigi:Ice". Stored at ThemeSetting +0x74 (Demo 2.1, FUN_005c3e80) /
//                        +0x14 (v5.22). Confirmed as data. A missing key allows every power-up; "" allows none.
//   "UnsupportedTypes"   comma list of object type ids the style can't use, e.g. "2042,3049".
//                        +0x1d0 (Demo 2.1). Confirmed as data; the editor blocks them (docs/editor.md).
// Power-up names: the v5.22 power-state table (FUN_00408790: Shell 0xc, Raccoon 7, Weird 6, Propeller 0xf, Frog 8,
// Hammer 9, Tanooki 10, Penguin 0xd, Ice 0x10, Cloud 0x11; confirmed). Which item gives which power-up is taken from the
// palette names (Super Leaf -> Raccoon, …): inferred. Hiding unsupported entries from the palette: inferred.
struct StyleRules {
    bool allPowerUps = true;
    std::set<std::string> powerUps;  // "Raccoon" (Mario), "Luigi:Ice", …
    std::set<int> unsupportedTypes;

    static StyleRules from(const nlohmann::json& themeSettings);

    // The power-up an item type gives ("Raccoon" for 2022 Super Leaf and 2101 "Super Leaf or Mushroom"), or nullptr for
    // items every style has (coins, Mushroom, Fire Flower, Star, 1UP, …).
    static const char* powerUpOf(int itemType);

    bool supportsPowerUp(const std::string& name, const std::string& character = "Mario") const;
    // Can the style use this object type (palette, placing)? Characters other than Mario are not checked.
    bool allows(int type) const;
};

}  // namespace mvr
