#include "engine/assets/OriginalCompat.h"
#include <algorithm>
#include <set>
#include "engine/assets/AbilityFlag.h"
#include "engine/assets/LevelWriter.h"

namespace mvr::compat {
namespace {
#include "engine/assets/OriginalTypes.inc"

using nlohmann::json;

constexpr int kSlopeFirst = 0x300, kSlopeLast = 0x305;   // game/physics/TileCollision.h (tests assert they match)
constexpr int kCustomFirst = 900, kCustomLast = 907;
constexpr int kGroundTile = 121;                          // "Ground": the style's own ground art (autotiled)

// Level keys that occur in real original levels (Demo 2.1 maps, community maps, v5.22 maps) [C: observed in 112 files].
const std::set<std::string>& originalLevelKeys() {
    static const std::set<std::string> k = {
        "AbilityFlag", "AutoScroll", "AutoScrollXSpeed", "AutoScrollYSpeed", "BackgroundColor", "BackgroundTheme", "CanGoBack",
        "CanGoDown", "Creator", "CustomEnemyTemplate", "CustomThemeName", "Design", "Enemy", "EntranceType", "Environment",
        "EventObject", "GameTheme", "GameThemeUUID", "Gravity", "Helmet", "HideHUD", "InitialHP", "InitialLifeCount",
        "InitialShape", "Item", "LiquidLayer", "LiquidLayerHeight", "MapObject", "MaxHP", "MaxPage", "MaxVerticalPage", "NextStageName",
        "PlayableCharacters", "RandomSeed", "RestartBGMMethod", "Revision", "SkyStageName", "SubStage", "Tags", "Texture",
        "Theme", "ThemeSet", "TileData", "Time", "Title", "UniqueId", "Vehicle", "Version"};
    return k;
}

// Styles made by Revival (build_sm64_style.py ...) that the original does not ship; their art never loads in it yet
// (docs/original_compat.md lists what each needs). Stickman passes the check and is only a note.
const std::set<std::string>& revivalStyles() {
    static const std::set<std::string> s = {"SM64", "SML1", "SML2Color", "Wonder"};
    return s;
}

bool startsWithMvr(const std::string& k) { return k.rfind("MVR", 0) == 0 || k.rfind("Mvr", 0) == 0; }

void add(std::vector<std::string>& v, const std::string& s) {
    if (std::find(v.begin(), v.end(), s) == v.end()) v.push_back(s);
}

const char* kObjectLists[] = {"Enemy", "Item", "MapObject", "EventObject", "Vehicle", "Helmet"};

// Mean surface height of a slope tile in pixels from the tile top (0 = top, 16 = bottom): game/physics/TileCollision.h kH.
int slopeMean(int id) {
    static const int kMean[6] = {8, 8, 12, 4, 4, 12};   // {16,0} {0,16} {16,8} {8,0} {0,8} {8,16}
    return kMean[id - kSlopeFirst];
}

bool tilesMatchGrid(const Level& lv) {
    return lv.tiles.size() == static_cast<size_t>(std::max(lv.widthTiles, 0)) * static_cast<size_t>(std::max(lv.heightTiles, 0));
}
std::string tileSizeError(const Level& lv) {
    return "invalid level: " + std::to_string(lv.tiles.size()) + " tiles for a " + std::to_string(lv.widthTiles) + "x" +
           std::to_string(lv.heightTiles) + " grid";
}
}  // namespace

// Tile ids: the original's id space is 8-bit (2019 maps) plus 256 (Marimba block) in the 16-bit sfmb_map; every id we found in
// 402 real levels and the palette is below 512. Revival's own ids are 768-773 (slopes) and 900-907 (custom blocks).
bool isOriginalTile(int id) { return id >= 0 && id < 512; }
bool isOriginalObjectType(int type) {
    static const std::set<int> s(std::begin(kOriginalTypes), std::end(kOriginalTypes));
    return s.count(type) != 0;
}

std::vector<std::string> revivalOnlyFeatures(const Level& lv) {
    std::vector<std::string> out;
    const json& raw = lv.raw;

    // Ability cards the original's editor does not have (bits above 0x2000).
    if (auto f = ability::read(raw)) {
        for (int i = 0; i < ability::kCount; ++i) {
            const int bit = ability::kAll[i].bit;
            if (bit > ability::SuperJump && (*f & bit)) add(out, std::string(ability::kAll[i].label) + " card");
        }
    } else if (lv.abilityFlag > ability::SuperJump) {
        for (int i = 0; i < ability::kCount; ++i) {
            const int bit = ability::kAll[i].bit;
            if (bit > ability::SuperJump && (lv.abilityFlag & bit)) add(out, std::string(ability::kAll[i].label) + " card");
        }
    }

    // Tiles. A level whose tile list does not match its size is damaged: reported, never indexed.
    if (!tilesMatchGrid(lv)) add(out, tileSizeError(lv));
    bool slopes = false, custom = false, newTile = false;
    for (uint16_t t : lv.tiles) {
        if (t == 0) continue;
        if (t >= kSlopeFirst && t <= kSlopeLast) slopes = true;
        else if (t >= kCustomFirst && t <= kCustomLast) custom = true;
        else if (!isOriginalTile(t)) newTile = true;
    }
    if (slopes) add(out, "slopes");
    if (custom) add(out, "custom blocks");
    if (newTile) add(out, "new tiles");

    // Objects, fields.
    std::set<int> badTypes;
    bool layers = false, mvrObjectData = false;
    for (const char* group : kObjectLists) {
        auto it = raw.find(group);
        if (it == raw.end() || !it->is_array()) continue;
        for (const json& o : *it) {
            if (!o.is_object()) continue;
            const int type = o.value("Type", 0);
            if (!isOriginalObjectType(type)) badTypes.insert(type);
            for (auto f = o.begin(); f != o.end(); ++f) {
                if (f.key() == "Layer") layers = true;
                else if (startsWithMvr(f.key())) mvrObjectData = true;
            }
        }
    }
    if (!badTypes.empty()) {
        std::string s = "new objects (type";
        bool first = true;
        for (int t : badTypes) { s += (first ? " " : ", ") + std::to_string(t); first = false; }
        add(out, s + ")");
    }
    if (layers) add(out, "object layers");

    // Level-level fields.
    bool mvrData = mvrObjectData;
    std::vector<std::string> unknown;
    if (raw.is_object()) {
        for (auto f = raw.begin(); f != raw.end(); ++f) {
            if (originalLevelKeys().count(f.key())) continue;
            if (startsWithMvr(f.key()) || f.key() == "CostumePool" || f.key() == "CostumePoolOnce") mvrData = true;
            else unknown.push_back(f.key());
        }
    }
    if (mvrData) add(out, "Revival data (MVR fields, costume pools)");
    if (!unknown.empty()) {
        std::string s = "unknown level fields (";
        for (size_t i = 0; i < unknown.size(); ++i) s += (i ? ", " : "") + unknown[i];
        add(out, s + ")");
    }

    // Style.
    const std::string style = raw.is_object() ? raw.value("GameTheme", std::string()) : std::string();
    if (revivalStyles().count(style)) add(out, style + " style");
    return out;
}

std::string compatLabel(const std::vector<std::string>& features) {
    if (features.empty()) return "Works in the original";
    std::string s = "Revival only: ";
    for (size_t i = 0; i < features.size(); ++i) s += (i ? ", " : "") + features[i];
    return s;
}

// Design.Bot: the editor's level-bot settings (Revival-only metadata, not gameplay).
static bool hasBotSettings(const Level& lv) {
    if (!lv.raw.is_object()) return false;
    const auto d = lv.raw.find("Design");
    return d != lv.raw.end() && d->is_object() && d->contains("Bot");
}

// The settings are dropped from a copy headed for the original; an emptied Design block goes with them.
static void stripBotSettings(Level& lv) {
    if (!hasBotSettings(lv)) return;
    lv.raw["Design"].erase("Bot");
    if (lv.raw["Design"].empty()) lv.raw.erase("Design");
}

std::vector<std::string> compatNotes(const Level& lv) {
    std::vector<std::string> notes;
    const std::string style = lv.raw.is_object() ? lv.raw.value("GameTheme", std::string()) : std::string();
    if (style == "Stickman") notes.push_back("Stickman style: the original needs the Stickman folder in Resources/GameThemes");
    if (hasBotSettings(lv)) notes.push_back("Level bot settings are Revival metadata: they are left out of the original-format file");
    return notes;
}

OriginalCopy makeOriginalCopy(const Level& lv) {
    OriginalCopy c;
    c.level = lv;   // a copy: the source level is never touched
    stripBotSettings(c.level);
    if (!tilesMatchGrid(lv)) {
        c.remaining = {tileSizeError(lv)};   // an error instead of reading out of bounds
        return c;
    }
    auto& t = c.level.tiles;
    const int w = lv.widthTiles, h = lv.heightTiles;
    int total = 0;
    // Bottom-up so a "low half" can look at the tile below it after that one was converted.
    for (int y = h - 1; y >= 0; --y) {
        for (int x = 0; x < w; ++x) {
            uint16_t& cell = t[static_cast<size_t>(y) * w + x];
            if (cell < kSlopeFirst || cell > kSlopeLast) continue;
            const int mean = slopeMean(cell);
            const bool belowSolid = y + 1 < h && t[static_cast<size_t>(y + 1) * w + x] != 0;
            // A block where the surface is in the upper half of the cell, nothing where it is in the lower half and the
            // ground below already reaches that height (same rise, 16 px per step).
            const bool solid = mean <= 8 || !belowSolid;
            cell = solid ? kGroundTile : 0;
            ++total;
        }
    }
    if (total) c.converted.push_back("slopes -> stairs (" + std::to_string(total) + " tiles)");
    c.remaining = revivalOnlyFeatures(c.level);
    return c;
}

bool saveForOriginal(const Level& lv, const std::string& path, std::vector<std::string>* reasons) {
    auto f = revivalOnlyFeatures(lv);
    if (reasons) *reasons = f;
    if (!f.empty()) return false;
    Level out = lv;  // the bot settings stay in the Revival level; the original-format file never carries them
    stripBotSettings(out);
    saveLevel(out, path);
    return true;
}

}  // namespace mvr::compat
