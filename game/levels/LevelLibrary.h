#pragma once
#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

namespace mvr {

// The level lists behind the LEVELS hub (game/states/LevelsHub.h): the player's own levels in MyLevels next to the
// exe, every level in the game data folders grouped by pack, and downloaded levels in MyLevels/Downloaded.
// Nothing here draws or needs SDL, so tests can drive it directly.
//
// Original: the 2019 / v7.8 builds list stages per pack folder under Resources/Map ("Stage World": a pack is a folder,
// "Single Stage" a file on its own; docs/official_wiki_notes.md). The hub's grouping follows that (status: inferred);
// the MyLevels / Downloaded folders and the .trash folder are ours.

enum class LevelSource { Mine, Game, Downloaded };

struct LevelInfo {
    std::string path;     // the level file
    std::string name;     // what the card shows: the file name without extension (rename changes it)
    std::string group;    // pack label: "Demo 2.1 / Classic", "My levels", "Downloaded"
    LevelSource source = LevelSource::Game;
    int64_t bytes = 0;    // file size
    int64_t mtime = 0;    // last write, seconds since 1970 (UTC)
    // From the file itself (loadMeta); empty until then.
    bool metaLoaded = false, broken = false;
    std::string title, creator, style, theme;
    std::vector<std::string> subStyles;  // N-35: sub-areas' own GameTheme when it differs from `style` (5-3 [300]: SMBLL)
    int pagesW = 0, pagesH = 0;
    std::vector<std::string> tags;  // the original's level tags, known names only (LevelTags.h)
    std::string comment;            // the maker's comment, one of the fixed ones
};

// Search + filters shared by all three tabs. Empty fields match everything.
// Like v7.8's search popup ("Stage Title: ", "Stage Creator: ", confirmed strings) plus the filter popup's theme
// (game style) choice and our pack choice.
struct LevelFilter {
    std::string title;    // case-insensitive part of the file name or the level's own title
    std::string creator;  // case-insensitive part of the creator
    std::string style;    // exact game style ("SMB3"), "" = all
    std::string group;    // exact pack label, "" = all
    std::string theme;    // exact level theme ("Underground", "SnowNight"), "" = all (Beta 6 #28)
    std::string themeType;  // a themeTypeOf() bucket ("Castle"), "" = all (Beta 6 #28)
    bool empty() const { return title.empty() && creator.empty() && style.empty() && group.empty() && theme.empty() && themeType.empty(); }
};

// The kind of place a theme is (Beta 6 #28, ours: Anthony's "filter by theme type"). Theme names are free text per style
// ("UndergroundDesert", "SnowNightNSMBU", "CastleUnderwater"), so they are sorted into the original's built-in theme
// kinds (Demo 2.1 FUN_005bd550: Overworld, Underground, Castle, Underwater, Ghosthouse, AirShip, Snow, Athletic [C])
// plus Desert / Forest / Volcano, by words in the name, first match wins in kThemeTypes order [I]. "" for an empty name.
inline constexpr const char* kThemeTypes[] = {"Underground", "Underwater", "Castle", "Ghost house", "Airship", "Snow",
                                              "Volcano", "Desert", "Forest", "Sky", "Overworld"};
std::string themeTypeOf(const std::string& theme);

// Local sort for MY LEVELS / GAME LEVELS, in the original's "+" / "-" form (ours: the original sorts only online
// stages). "Name+" A..Z, "Name-" Z..A, "Saved time-" newest first, "Saved time+" oldest first.
struct LevelSort {
    bool byTime = false;
    bool descending = false;
    // Beta 6 #28: 1 = by game style, 2 = by theme (then name); 0 = byTime / name as above. "Game style+", "Theme-".
    int by = 0;
};
std::string levelSortLabel(LevelSort s);
LevelSort stepLevelSort(LevelSort s, int dir);
// Sorts `indices` (into `levels`) in place; ties keep list order.
void sortLevels(const std::vector<LevelInfo>& levels, std::vector<size_t>& indices, LevelSort s);

bool matches(const LevelInfo& lv, const LevelFilter& f);
// Indices of the levels that pass `f`, in list order.
std::vector<size_t> filterLevels(const std::vector<LevelInfo>& levels, const LevelFilter& f);
// Sorted distinct non-empty styles / groups (for the filter chips).
std::vector<std::string> distinctStyles(const std::vector<LevelInfo>& levels);
std::vector<std::string> distinctGroups(const std::vector<LevelInfo>& levels);
// Sorted distinct non-empty themes of the levels whose style is `style` ("" = every style), for the Theme filter row.
std::vector<std::string> distinctThemes(const std::vector<LevelInfo>& levels, const std::string& style = {});
// Case-insensitive "needle in haystack" (ASCII folding).
bool containsNoCase(const std::string& haystack, const std::string& needle);

// MyLevels/*.mmr|.sfmb_map|.map (source Mine, newest first; a legacy file with an .mmr of the same name is skipped, #122) then MyLevels/Downloaded/* (source Downloaded, newest first).
// Folders starting with '.' (.thumbs, .trash, .online_mock) are skipped. A missing folder gives an empty list.
std::vector<LevelInfo> scanMyLevels(const std::string& myDir);
// Every level under <dataDir>/Resources/Map of each folder, grouped "<data folder name> / <pack>" (files straight in
// Map/ go to "<data folder name> / Single stages"), sorted by group then name.
std::vector<LevelInfo> scanGameLevels(const std::vector<std::string>& dataDirs);
// What a level is CALLED on screen (hub cards and search, the editor): never a bare number.
//   1. the level's own title (Level "Title"), when it is not just digits;
//   2. the file name without extension, when it is not just digits ("Mushroom Forest", "BulletWalkway");
//   3. a label made from the number: "1-1" / "8-13" -> "World 1-1" / "World 8-13", "534515" -> "Level 534515" (short numbers padded
//      to four digits: "Level 0534").
// `looksNumeric`: only digits and - . _ space. `lv.name` stays the file name (rename, upload keys and saves use it).
bool looksNumeric(const std::string& s);
// UTF-8 text the pixel font can draw: printable ASCII only. Accented letters become their plain letter (e -> e), curly quotes and
// dashes their ASCII form, tabs / line breaks a space; control codes, escape sequences and characters the font has no glyph for
// (Korean, emoji, ...) are dropped, spaces collapse. Empty when nothing drawable is left. displayNameFor applies it.
std::string cleanForFont(std::string_view text);
// A downloaded level's file name is "<Title> [<online id>]": the name without a trailing " [digits]" (trimmed). Anything else
// is returned trimmed and unchanged ("World [1-1]", "Mario [beta]"). displayNameFor applies it to the title and the file name.
std::string stripOnlineId(const std::string& name);
std::string displayNameFor(const std::string& fileStem, const std::string& title);
inline std::string displayName(const LevelInfo& lv) { return displayNameFor(lv.name, lv.title); }
// A LevelInfo for one file (name, size, time; no metadata yet).
LevelInfo levelInfoFor(const std::string& path, LevelSource source, const std::string& group);
// The creator named in "<levelPath>.credit.json" (a level downloaded from the Discord server, NeoarcStageService), or "". It wins over the
// level file's own Creator.
std::string creditedTitle(const std::string& levelPath);  // the "title" in the same credit file, or ""
std::string creditedCreator(const std::string& levelPath);
// Fills the file-based fields (title, creator, style, theme, size) by loading the level. False (and broken = true)
// when the file cannot be read.
bool loadMeta(LevelInfo& lv);

// Remembers loadMeta results between runs (MyLevels/.thumbs/meta.json), keyed by path + size + time, so 600+ levels
// filter by style / creator without re-reading every file.
class LevelMetaCache {
public:
    void load(const std::string& file);
    bool save() const;  // false on a write error; does nothing when unchanged
    bool fill(LevelInfo& lv) const;  // true (and metaLoaded) when a matching entry exists
    void store(const LevelInfo& lv);
    size_t size() const { return entries_.size(); }

private:
    struct Entry { int64_t bytes = 0, mtime = 0; std::string title, creator, style, theme; int pagesW = 0, pagesH = 0; bool broken = false;
                   std::vector<std::string> subStyles; bool hasSubs = false;  // hasSubs: written by a build that reads them (N-35)
                   std::vector<std::string> tags; std::string comment; bool hasTags = false; };
    std::string file_;
    std::unordered_map<std::string, Entry> entries_;
    bool dirty_ = false;
};

// File operations for the hub. They never touch files outside MyLevels except to read them.
struct FileResult {
    bool ok = false;
    std::string path;   // the new / renamed file
    std::string error;  // readable reason when !ok
};
// A safe file name: Windows-forbidden characters and control codes dropped, spaces trimmed, at most 64 bytes, always whole UTF-8 characters.
std::string sanitizeLevelName(const std::string& name);
// The same text with every byte that is not valid UTF-8 as "_" (old zip tools store names in other encodings).
std::string validUtf8(const std::string& s);
// "<dir>/<stem><ext>", or "<stem> (2)<ext>", "(3)"... when taken.
std::string uniqueLevelPath(const std::string& dir, const std::string& stem, const std::string& ext);
// Renames the file in its folder (keeps the extension). Fails when the new name is empty or taken.
FileResult renameLevel(const std::string& path, const std::string& newName);
// Copies the file next to itself as "<name> (copy)".
FileResult duplicateLevel(const std::string& path);
// Moves the file to <trashDir> (MyLevels/.trash), so a mistaken delete can still be undone by hand.
FileResult deleteLevel(const std::string& path, const std::string& trashDir);
// "Edit a copy": loads any level (.mmr, .map or .sfmb_map, from any folder) and writes it as a new .mmr into myDir,
// named after the source. The source file is only read.
FileResult copyToMyLevels(const std::string& src, const std::string& myDir);
// Open in Editor (1.0, ours): "<dir>/<stem> (copy)<ext>", then "(copy 2)", "(copy 3)"... when taken.
std::string copyLevelPath(const std::string& dir, const std::string& stem, const std::string& ext);
// Open in Editor for a level that is not the player's own (built-in, stage pack, adventure, downloaded): writes a copy
// into myDir as "<name> (copy)" carrying the hidden MvrCopiedFrom mark (game/levels/DesignFingerprint.h; sourceId
// "official:<path>" or "online:<uid>@<revision>"). The source file is only read, never written.
FileResult copyForEditing(const std::string& src, const std::string& myDir, const std::string& sourceId);
// True when `file` sits directly in `dir` (paths compared after normalising: "MyLevels/x" vs "MyLevels\\.\\x").
bool isInFolder(const std::string& file, const std::string& dir);

// Unix seconds -> "2026-10-20" (UTC).
std::string formatDate(int64_t unixSeconds);
// 1234 -> "1.2 KB"
std::string formatBytes(int64_t bytes);

}  // namespace mvr
