#pragma once
#include <string>
#include <vector>

namespace mvr {

// One placeable thing on the original MapEditor's palette.
struct PaletteEntry {
    int type;          // tile id (< 1000, and 256) or object type id (1xxx MapObject, 2xxx Item, 3xxx Enemy, …)
    const char* name;  // the original's name
    int icon;          // slot in DesignPalette.png (16 per row, 32x32 each)
};
// A button: several types can share one (the original shows them in a drop-down).
struct PaletteButton { std::vector<PaletteEntry> variants; };
struct PalettePanel { const char* name; std::vector<PaletteButton> buttons; };
struct PaletteTab { const char* name; const char* longName; std::vector<PalettePanel> panels; };

// The original palette, in order (game/editor/PaletteData.cpp, generated).
const std::vector<PaletteTab>& paletteTabs();

// Where a type lives in a level file. Status: confirmed (docs/editor.md "Stored data").
enum class ObjectGroup { Tile, MapObject, Item, Enemy, EventObject, Vehicle, Helmet };
inline ObjectGroup groupOfType(int type) {
    if (type < 1000) return ObjectGroup::Tile;
    if (type < 2000) return ObjectGroup::MapObject;
    if (type < 3000) return ObjectGroup::Item;
    if (type < 4000) return ObjectGroup::Enemy;
    if (type >= 6000 && type < 7000) return ObjectGroup::EventObject;
    if (type >= 8000 && type < 9000) return ObjectGroup::Vehicle;
    if (type >= 9000 && type < 10000) return ObjectGroup::Helmet;
    return ObjectGroup::EventObject;
}
inline const char* groupName(ObjectGroup g) {
    switch (g) {
        case ObjectGroup::MapObject: return "MapObject";
        case ObjectGroup::Item: return "Item";
        case ObjectGroup::Enemy: return "Enemy";
        case ObjectGroup::EventObject: return "EventObject";
        case ObjectGroup::Vehicle: return "Vehicle";
        case ObjectGroup::Helmet: return "Helmet";
        default: return "";
    }
}

// Name and icon for a type from the palette (nullptr if the palette doesn't have it).
inline const PaletteEntry* paletteEntry(int type) {
    for (const auto& tab : paletteTabs())
        for (const auto& panel : tab.panels)
            for (const auto& button : panel.buttons)
                for (const auto& v : button.variants)
                    if (v.type == type) return &v;
    return nullptr;
}

}  // namespace mvr
