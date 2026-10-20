#pragma once
#include <cstdint>
#include <string>
#include <vector>
#include <nlohmann/json.hpp>

namespace mvr {

// One placed object (enemy, item, map object, event…) as stored in the level file.
struct PlacedObject {
    std::string group;  // "Enemy", "Item", "MapObject", "EventObject", "Vehicle", "Helmet"
    int type = 0;       // numeric type id (e.g. 3001 = Goomba family, 1001 = map object)
    double x = 0, y = 0;
};

// A stage loaded from any supported version:
//   .map       v0.9–v1.6 JSON (optionally "Neoarc's Json Encrypted"), 8-bit ids, TileData one of:
//              one base64-alphabet char per tile (v0.9), hex "0606…" (≤v1.2),
//              run-length "NxV,NxV,…", or base64(zlib(bytes)) (v1.6)
//   .sfmb_map  v2.1–v2.4 "Neoarc's bJson" (MessagePack), TileData = base64(zlib(uint16 LE ids))
// Grid: pages of 16x16 tiles; width = MaxPage*16 (default 16 pages), height = MaxVerticalPage*16 (default 1), row-major.
// Status: inferred — sizes match TileData length on every level tested; row order to be confirmed visually.
struct Level {
    static constexpr int kTileSize = 16;
    static constexpr int kPageTiles = 16;

    std::string path, version, title, creator, gameTheme, theme;
    int widthTiles = 0, heightTiles = 0;
    std::vector<uint16_t> tiles;   // widthTiles * heightTiles, 0 = empty
    std::vector<PlacedObject> objects;
    int backgroundColor = -1;      // 0xRRGGBB from the level, or -1 = use theme
    nlohmann::json raw;            // everything, for fields not modelled yet

    uint16_t tileAt(int tx, int ty) const {
        if (tx < 0 || ty < 0 || tx >= widthTiles || ty >= heightTiles) return 0;
        return tiles[static_cast<size_t>(ty) * widthTiles + tx];
    }
};

// Loads a level from disk. Throws std::runtime_error with a readable message on failure.
Level loadLevel(const std::string& path);
// Re-reads lv.objects from lv.raw (after the editor changed the object lists).
void refreshObjects(Level& lv);

}  // namespace mvr
