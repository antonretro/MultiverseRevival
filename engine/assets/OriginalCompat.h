#pragma once
#include <string>
#include <vector>
#include "engine/assets/Level.h"

// Two-way compatibility with the ORIGINAL Mario Multiverse (neoarc's Demo 2.1). See docs/original_compat.md.
//
// A Revival level "Works in the original" when it uses nothing the original does not know; it then saves in the
// original .sfmb_map format as is. Otherwise it is "Revival only", and revivalOnlyFeatures() says why. Nothing is ever
// swapped or dropped silently: makeOriginalCopy() is an opt-in, converts what can be converted (slopes -> stairs) into a
// COPY and lists what is left over.
namespace mvr::compat {

// Reasons a level is Revival only, each a short player-facing label, in a stable order, no duplicates:
//   "Double jump card" / "Long jump card" / "Triple jump card" / "Slope slide card"  (AbilityFlag bits the original lacks)
//   "slopes"                      (tiles 0x300-0x305; the original has none)
//   "custom blocks"               (tiles 900-907)
//   "new tiles"                   (any other tile id the original does not know)
//   "new objects (type N, ...)"   (Enemy/Item/MapObject/EventObject/Vehicle/Helmet types the original does not know)
//   "object layers"               (the per-object "Layer" field)
//   "wings on items"              ("Winged" on an Item entry, Beta 6 #121; 2.1 ignores it, so the item plays wingless)
//   "Revival data (MVRxxx)"       (MVR/Mvr-prefixed level or object fields, CostumePool...)
//   "unknown level fields (A, B)" (top-level keys no original level has)
//   "<Style> style"               (a Revival-made style the original does not ship: SM64, SML1, SML2Color, Wonder)
// Empty = works in the original.
std::vector<std::string> revivalOnlyFeatures(const Level& lv);

// "Works in the original" or "Revival only: Double jump card, slopes".
std::string compatLabel(const std::vector<std::string>& features);

// Notes that do not block ("Stickman style: the original needs the Stickman folder installed").
std::vector<std::string> compatNotes(const Level& lv);

struct OriginalCopy {
    Level level;                          // the converted copy; the source level is never touched
    std::vector<std::string> converted;   // e.g. "slopes -> stairs (12 tiles)"
    std::vector<std::string> remaining;   // what could not be converted (revivalOnlyFeatures of the copy)
    bool worksInOriginal() const { return remaining.empty(); }
};

// Opt-in conversion: slopes become a staircase of solid ground blocks (tile 121, the style's own ground) following the
// same rise. Ability cards, new objects and the rest cannot be converted and stay in `remaining`.
OriginalCopy makeOriginalCopy(const Level& lv);

// Saves lv as an original-format .sfmb_map ONLY when it works in the original. Otherwise nothing is written, false is
// returned and `reasons` (if given) gets revivalOnlyFeatures(). Throws std::runtime_error when the write fails.
bool saveForOriginal(const Level& lv, const std::string& path, std::vector<std::string>* reasons = nullptr);

// "Export for classic (2.1)" (#122): a copy the original opens, Revival-only data STRIPPED (not refused like
// saveForOriginal). Slopes become stairs (makeOriginalCopy); ability cards above Super Jump are cleared; custom blocks and
// new tiles become empty; objects of types the original lacks are removed; "Layer", MVR* fields, costume pools, unknown
// level keys and "Winged" on items are dropped; a Revival style falls back to SMB. Sub-stages get the same. `removed`
// lists each in a short player-facing line ("wings on items (3)"), `converted` what was converted instead.
struct ClassicExport {
    Level level;
    std::vector<std::string> converted;
    std::vector<std::string> removed;
    std::vector<std::string> remaining;  // revivalOnlyFeatures() of the result; only a damaged tile grid stays here
};
ClassicExport makeClassicExport(const Level& lv);

// makeClassicExport + write as the original's .sfmb_map (bJson, whatever `path` is named). Throws std::runtime_error when
// the write fails.
ClassicExport exportClassic(const Level& lv, const std::string& path);

// The short note after an export: "Removed for 2.1: wings on items (3), slopes -> stairs (12 tiles)" or
// "Nothing removed: it plays the same in 2.1".
std::string classicNote(const ClassicExport& e, const std::string& target = "2.1");

// "Export for older versions (.map)" (GH-79): makeClassicExport, then written the way the releases before Demo 2.1 (v5.22 /
// v7.8, 2019) save a level: plain JSON, "Neoarc's Mario Map v1.6", TileData = base64(zlib(one byte per tile)). [C: 222 of
// their own levels.] Object types and tile ids those builds lack are removed, a style they do not ship becomes SMB, and
// settings only 2.1 has are dropped; `removed` lists all of it. Throws std::runtime_error when the level's tile grid is
// damaged or the write fails.
struct OldMapExport {
    nlohmann::json document;
    ClassicExport report;  // .level is the stripped level before the .map step; the note comes from .removed / .converted
};
OldMapExport makeOldMapExport(const Level& lv);
OldMapExport exportOldMap(const Level& lv, const std::string& path);

// Type / tile knowledge (OriginalTypes.inc, generated by tools/gen_original_types.py).
bool isOriginalTile(int id);
bool isOriginalObjectType(int type);

}  // namespace mvr::compat
