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
    int layer = 0;      // "Layer" (ours): 0 the type's own layer, 1 behind the ground, 2 in front of the ground, 3 over Mario
};

// A stage loaded from any supported version:
//   .map       v0.9–v1.6 JSON (optionally "Neoarc's Json Encrypted"), 8-bit ids, TileData one of:
//              one base64-alphabet char per tile (v0.9), hex "0606…" (≤v1.2),
//              run-length "NxV,NxV,…", or base64(zlib(bytes)) (v1.6)
//   .sfmb_map  v2.1–v2.4 "Neoarc's bJson" (MessagePack), TileData = base64(zlib(uint16 LE ids))
// Grid: pages of 16x16 tiles; width = MaxPage*16 (default 16 pages), height = MaxVerticalPage*16 (default 1), row-major.
// Status: inferred — sizes match TileData length on every level tested; row order to be confirmed visually.
// A stage's clock: "Time", or 400 when nothing is written; -1 and 2000 or more = no limit (returned as -1), never under 10
// (Demo 2.1 Stage ctor @ 0x577620 +0x31c = 400, its property check _global.c l.302200 and the load l.282588 [C]).
inline int stageTimeLimit(const nlohmann::json& raw) {
    const int t = raw.is_object() ? raw.value("Time", 400) : 400;
    return t < 0 || t >= 2000 ? -1 : t < 10 ? 10 : t;
}

struct Level {
    static constexpr int kTileSize = 16;
    static constexpr int kPageTiles = 16;

    std::string path, version, title, creator, gameTheme, theme;
    int widthTiles = 0, heightTiles = 0;
    std::vector<uint16_t> tiles;   // widthTiles * heightTiles, 0 = empty
    std::vector<PlacedObject> objects;
    // 2019 maps (v0.8-v1.4) keep the theme as ints: "ThemeSet" 1..8 picks a preset, else "Theme" indexes the legacy
    // names; "CustomThemeName" counts when neither picked a preset (ThemeSet 0). themeSet = that preset (0 = none). See resolveLegacyTheme.
    int themeSet = 0;
    int backgroundColor = -1;      // 0xRRGGBB from the level, or -1 = use theme
    int abilityFlag = -1;          // "AbilityFlag" as loaded (engine/assets/AbilityFlag.h), -1 = the stage has none;
                                   // play and the editor read raw (it may change after loading)
    bool legacyAbilityDefault = false;  // no key and ours (ability::ourLevelFile, a new editor level): a missing key
                                        // means ability::legacyDefaultFlags, not ability::defaultFlags
    nlohmann::json raw;            // everything, for fields not modelled yet

    uint16_t tileAt(int tx, int ty) const {
        if (tx < 0 || ty < 0 || tx >= widthTiles || ty >= heightTiles) return 0;
        return tiles[static_cast<size_t>(ty) * widthTiles + tx];
    }
};

// Loads a level from disk. Throws std::runtime_error with a readable message on failure. A damaged file with a
// "<path>.bak" (the copy before its last save, vfs::writeFileSafe) loads that copy instead (save safety, ours).
Level loadLevel(const std::string& path);
// Same decoder for a session-only stage. The logical path selects legacy rules and is never opened.
Level loadLevelBytes(const std::vector<uint8_t>& bytes, const std::string& path);
// True when these file bytes decode as a level (any version). The save check: a damaged file never becomes the .bak.
bool levelBytesReadable(const void* data, size_t size);
// The file's "Version" ("Neoarc's Mario Map v2.4"): decoded the same way as loadLevel, no level built. "" when unreadable.
std::string readLevelVersion(const std::string& path);
// The same from already-parsed level JSON (e.g. one entry of a level's "SubStage" list). `path` is only for messages.
Level levelFromJson(nlohmann::json data, const std::string& path = {});
// Re-reads lv.objects from lv.raw (after the editor changed the object lists).
void refreshObjects(Level& lv);

// Sets lv.theme / lv.themeSet from lv.raw: a string "Theme" as is; otherwise the 2019 rules (FUN_00537840: CustomThemeName,
// else ThemeSet 1..8 -> Theme 0,1,2,3,8,9,10,11, else the int Theme) and names (FUN_00537ea0: Overworld, Underground,
// Castle, Underwater, CastleUnderwater, ClassicSnow, Mushroom, Gray, GhostHouse, AirShip, Snow, Athletic). Confirmed.
void resolveLegacyTheme(Level& lv);

}  // namespace mvr
