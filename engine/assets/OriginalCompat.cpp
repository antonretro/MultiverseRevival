#include "engine/assets/OriginalCompat.h"
#include <algorithm>
#include <set>
#include <stdexcept>
#include "engine/assets/AbilityFlag.h"
#include "engine/assets/LevelWriter.h"
#include "engine/platform/Vfs.h"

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
    bool layers = false, mvrObjectData = false, itemWings = false;
    for (const char* group : kObjectLists) {
        auto it = raw.find(group);
        if (it == raw.end() || !it->is_array()) continue;
        const bool items = std::string(group) == "Item";
        for (const json& o : *it) {
            if (!o.is_object()) continue;
            const int type = o.value("Type", 0);
            if (!isOriginalObjectType(type)) badTypes.insert(type);
            for (auto f = o.begin(); f != o.end(); ++f) {
                if (f.key() == "Layer") layers = true;
                else if (startsWithMvr(f.key())) mvrObjectData = true;
                else if (items && f.key() == "Winged") itemWings = true;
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
    if (itemWings) add(out, "wings on items");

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

// ---------------------------------------------------------------- Export for classic (2.1), #122

namespace {

// Counted removals, merged across the main stage and its sub-stages: "wings on items" -> 3.
struct Tally {
    std::vector<std::pair<std::string, int>> rows;
    void bump(const std::string& what, int n = 1) {
        if (n <= 0) return;
        for (auto& [k, v] : rows)
            if (k == what) { v += n; return; }
        rows.emplace_back(what, n);
    }
};

// Strips one stage in place. `sub`: a SubStage entry (its own keys, "Name"..., are not level keys and stay).
void stripStage(Level& lv, bool sub, Tally& removed) {
    json& raw = lv.raw;
    if (!raw.is_object()) return;

    // Ability cards the original lacks.
    if (auto f = ability::read(raw)) {
        int flags = *f;
        for (int i = 0; i < ability::kCount; ++i) {
            const int bit = ability::kAll[i].bit;
            if (bit > ability::SuperJump && (flags & bit)) {
                removed.bump(std::string(ability::kAll[i].label) + " card");
                flags &= ~bit;
            }
        }
        raw["AbilityFlag"] = flags;
        if (lv.abilityFlag >= 0) lv.abilityFlag = flags;
    }

    // Tiles (slopes were already converted by makeOriginalCopy).
    if (tilesMatchGrid(lv)) {
        int custom = 0, other = 0;
        for (uint16_t& t : lv.tiles) {
            if (t == 0 || isOriginalTile(t)) continue;
            (t >= kCustomFirst && t <= kCustomLast ? custom : other)++;
            t = 0;
        }
        removed.bump("custom blocks", custom);
        removed.bump("new tiles", other);
    }

    // Objects and their fields.
    for (const char* group : kObjectLists) {
        auto it = raw.find(group);
        if (it == raw.end() || !it->is_array()) continue;
        const bool items = std::string(group) == "Item";
        json kept = json::array();
        for (json& o : *it) {
            if (!o.is_object()) { kept.push_back(std::move(o)); continue; }
            if (!isOriginalObjectType(o.value("Type", 0))) { removed.bump("new objects"); continue; }
            std::vector<std::string> drop;
            for (auto f = o.begin(); f != o.end(); ++f) {
                if (f.key() == "Layer") { drop.push_back(f.key()); removed.bump("object layers"); }
                else if (startsWithMvr(f.key())) { drop.push_back(f.key()); removed.bump("Revival object data"); }
                else if (items && f.key() == "Winged") { drop.push_back(f.key()); removed.bump("wings on items"); }
            }
            for (const auto& k : drop) o.erase(k);
            kept.push_back(std::move(o));
        }
        *it = kept.empty() ? json(nullptr) : std::move(kept);
    }

    // Level fields.
    std::vector<std::string> drop;
    for (auto f = raw.begin(); f != raw.end(); ++f) {
        const std::string& k = f.key();
        if (startsWithMvr(k) || k == "CostumePool" || k == "CostumePoolOnce") { drop.push_back(k); removed.bump("Revival data"); }
        // A SubStage entry also has its "Name" (the only extra key in the 90 sub-stages of the 2.1 / 2019 / 7.8 data). [C]
        else if (!originalLevelKeys().count(k) && !(sub && k == "Name")) { drop.push_back(k); removed.bump("level field " + k); }
    }
    for (const auto& k : drop) raw.erase(k);
    // The level bot settings (Design.Bot): makeOriginalCopy drops the main stage's; a sub-stage's go here (#122 review).
    if (sub && hasBotSettings(lv)) {
        stripBotSettings(lv);
        removed.bump("level bot settings");
    }

    // Style: a Revival-made one has no art in 2.1; SMB is the style every original install has. [ours]
    const std::string style = raw.value("GameTheme", std::string());
    if (revivalStyles().count(style)) {
        raw["GameTheme"] = "SMB";
        lv.gameTheme = "SMB";
        removed.bump(style + " style (now SMB)");
    }
    refreshObjects(lv);
}

}  // namespace

ClassicExport makeClassicExport(const Level& lv) {
    ClassicExport e;
    OriginalCopy main = makeOriginalCopy(lv);
    e.level = std::move(main.level);
    e.converted = std::move(main.converted);
    Tally removed;
    stripStage(e.level, false, removed);

    // Sub-stages: each entry is level JSON of its own; tiles are re-encoded only when something changed.
    auto subs = e.level.raw.find("SubStage");
    if (subs != e.level.raw.end() && subs->is_array()) {
        int subSlopes = 0;
        for (json& s : *subs) {
            if (!s.is_object()) continue;
            try {
                const Level before = levelFromJson(s, s.value("Name", std::string()));
                OriginalCopy c = makeOriginalCopy(before);
                if (tilesMatchGrid(before))
                    for (uint16_t t : before.tiles) subSlopes += (t >= kSlopeFirst && t <= kSlopeLast) ? 1 : 0;
                Level& sl = c.level;
                // Strip the entry's own JSON, not levelFromJson's normalised copy (a 2019 sub-stage's item Index values
                // are renumbered there): only fields and objects are dropped, TileData is re-encoded only when tiles change.
                sl.raw = s;
                Tally mine;
                stripStage(sl, true, mine);
                // A sub-stage with nothing to strip stays exactly as it was (levelFromJson normalises a few keys).
                if (mine.rows.empty() && sl.tiles == before.tiles) continue;
                for (const auto& [what, n] : mine.rows) removed.bump(what, n);
                json out = sl.raw;
                if (sl.tiles != before.tiles) out["TileData"] = encodeTileData16(sl.tiles);
                s = std::move(out);
            } catch (const std::exception&) {
                // An unreadable sub-stage is left as it was; the original reports it the same way it would before.
            }
        }
        if (subSlopes) e.converted.push_back("slopes -> stairs in sub-stages (" + std::to_string(subSlopes) + " tiles)");
    }

    for (const auto& [what, n] : removed.rows) e.removed.push_back(n > 1 ? what + " (" + std::to_string(n) + ")" : what);
    e.remaining = revivalOnlyFeatures(e.level);
    return e;
}

ClassicExport exportClassic(const Level& lv, const std::string& path) {
    ClassicExport e = makeClassicExport(lv);
    const std::vector<uint8_t> bytes = encodeBJson(levelToJson(e.level));  // always the original's bJson, whatever the name
    if (!vfs::writeFileSafe(path, bytes.data(), bytes.size(), [](std::string_view s) { return levelBytesReadable(s.data(), s.size()); }))
        throw std::runtime_error("cannot write " + path);
    return e;
}

std::string classicNote(const ClassicExport& e) {
    std::vector<std::string> all = e.removed;
    all.insert(all.end(), e.converted.begin(), e.converted.end());
    if (all.empty()) return "Nothing removed: it plays the same in 2.1";
    std::string s = "Removed for 2.1: ";
    for (size_t i = 0; i < all.size(); ++i) s += (i ? ", " : "") + all[i];
    return s;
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
