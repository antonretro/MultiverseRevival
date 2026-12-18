#pragma once
// Theme packs (Beta 7, docs/BETA7_MODULAR_PLAN.md): every Mario style is its own add-on pack, downloaded in game or dropped
// into the ThemePacks folder by hand (like a Minecraft resource pack). This file is step 1 of that: the pack manifest
// (pack.json) and a scan of the ThemePacks folder that lists what is installed and whether each pack can be used.
// Mounting, the download screen and packs.json come in later steps; nothing here touches the mounted game data.
//
// A pack is one of:
//   <ThemePacks>/<anything>.mvrpack the pack file type (".pak" too): one MVRPACK1 file (tools/make_pack.py). Paths relative to the game
//                                   folder, like MultiverseRevival.Wonder.pak; its manifest is "ThemePacks/<id>/pack.json".
//   <ThemePacks>/<folder>/pack.json an unpacked pack: the same files, with the folder as their root.
//   <ThemePacks>/<folder>/ThemeSettings.sfmb_theme (or .json), no format in pack.json: an old Data/Styles community pack
//                                   (docs/style_packs.md), listed as Kind::Legacy so a dropped-in fan pack still shows up.
// Packs carry data only, never code: a pack's "features" switch on things the engine already has. A feature this build does
// not know means the pack needs a newer game (Status::NeedsNewerGame), never "run it anyway".
#include <atomic>
#include <cstdint>
#include <filesystem>
#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace mvr::packs {

constexpr int kManifestFormat = 1;  // the newest pack.json "format" this build reads

// Levels: a stage pack download (no style). Costume: one custom costume (Ours/Resources/Sprite/Costumes/CostumeNNNN.*),
// its own small download (Anthony, Dec 14: Costumes tab on the site and the Theme Packs screen). Icons: one set of profile
// icons (Ours/Resources/Sprite/ProfileIcons/<set>/*.png), joining the avatar picker (Icons tab).
enum class Kind { Style, Core, Music, Language, Legacy, Levels, Costume, Icons };
enum class Status {
    Ok,                  // can be used
    NeedsNewerGame,      // format, gameVersion or a feature is newer than this build
    MissingRequirement,  // a pack named in "requires" is not installed (or not usable)
    Duplicate,           // another installed pack has the same id and wins (the higher version, then the first by name)
    Broken,              // unreadable: bad JSON, bad id, not a real .pak, no manifest ...
};
const char* kindName(Kind k);      // "style", "core", "music", "language", "legacy", "levels", "costume"
const char* statusName(Status s);  // "ok", "needs-newer-game", "missing-requirement", "duplicate", "broken"

struct Credit {
    std::string name, role;  // role may be empty
};

struct Manifest {
    int format = 0;           // 0 = no "format" key (a legacy pack.json)
    std::string id;           // [A-Za-z0-9 ._+-], 1..48 chars, not "." / ".."; unique among installed packs
    Kind kind = Kind::Style;
    std::string name;         // shown name; defaults to id
    std::string version;      // the pack's own version ("1.0", "2026-12-14" ...)
    std::string gameVersion;  // the oldest game that can use it ("1.0 Beta 7"); empty = any
    std::vector<std::string> styles;    // style ids it adds (GameTheme names levels store), e.g. ["SMB3"]
    std::vector<std::string> needs;     // "requires": pack ids it needs, e.g. ["MarioCore"]
    std::vector<std::string> features;  // engine features it switches on (knownFeatures())
    std::vector<Credit> credits;        // "credits": ["name", ...] or [{"name": "", "role": ""}, ...]
    std::string author;                 // legacy pack.json "author" (also added to credits)
    std::string description;
    // "notice": a legal line shown on the title, the credits and the pack's info while the pack is installed (Mario Core: the
    // Nintendo trademark notice; Anthony, TV box test). A string, or {"en": "...", "es": "...", ...} by UI language.
    std::map<std::string, std::string> notice;  // language -> text ("en" = a plain string)
    std::string icon;                   // picture inside the pack, relative to its manifest folder; "" = generated icon
    int64_t size = 0;                   // bytes, as the manifest says (informational; the scan measures the real size)
};

// Parses a pack.json. False with `error` set when it is not usable at all (bad JSON, no / bad id, a path that leaves the
// pack). A newer "format" still parses (the scan marks it NeedsNewerGame). Unknown keys are ignored.
bool parseManifest(std::string_view json, Manifest& out, std::string& error);
// The pack's notice in UI language `lang` (else English, else any), "" when it has none.
// Review: a Mario Core built before the notice field (id MarioCore, no "notice"; not other core packs) gets kNintendoNotice
// (translated through the UI language files), so the line never goes missing with an old pack.
std::string noticeFor(const Manifest& m, const std::string& lang);
inline constexpr const char* kNintendoNotice =
    "Mario and related characters are trademarks of Nintendo. This is a free fan project, not affiliated with or endorsed by Nintendo.";
bool validId(std::string_view id);

// Engine features a pack may ask for in this build. A pack asking for anything else needs a newer game.
const std::vector<std::string>& knownFeatures();

struct Installed {
    Manifest manifest;
    std::filesystem::path path;  // the .pak file or the pack folder
    bool isPak = false;
    std::string manifestPath;    // pak: the index path of pack.json ("ThemePacks/SMB3/pack.json"); folder: "pack.json"
    int64_t bytes = 0;           // the .pak's size, or every file in the folder
    Status status = Status::Ok;
    std::string problem;         // why it is not Ok, one short line for the Theme Packs screen
    std::vector<std::string> missingFeatures;  // NeedsNewerGame because of these features
    std::vector<std::string> missingPacks;     // MissingRequirement because of these pack ids
    bool usable() const { return status == Status::Ok; }
};

struct ScanOptions {
    std::string gameVersion;              // this build (MVR_VERSION); empty = skip the gameVersion check
    std::vector<std::string> features;    // empty = knownFeatures()
    bool measureFolders = true;           // add up folder packs' file sizes (off on SD-card consoles: one stat per file)
};

// Lists every pack in `dir` (not recursive past one folder level), sorted by file name, each with its status. A missing
// folder is an empty list. Anything that is not a pack (a stray .txt, an empty folder) is left out.
std::vector<Installed> scan(const std::filesystem::path& dir, const ScanOptions& opt = {});

// Reads one file of an installed pack, by its path relative to the manifest's folder (e.g. the icon "icon.png").
// False when it is missing, unreadable or the path tries to leave the pack. Caps at `maxBytes`.
bool readPackFile(const Installed& pack, std::string_view rel, std::vector<uint8_t>& out, size_t maxBytes = 8u << 20);

// A file name the scan reads as a pack file: "*.mvrpack" or "*.pak", any case ("SMW.mvrpack.part" is not one).
bool isPackFileName(std::string_view name);

// The entries of a .pak file (its index paths, as stored), without mounting it. False when it is not a valid MVRPACK1 file.
bool pakEntries(const std::filesystem::path& pak, std::vector<std::string>& out);

// Creates a new loose style under dir. Returns its folder name or an empty string on failure.
std::string copyStyle(const Installed& source, const Installed* core, const std::filesystem::path& dir,
                      std::string& error);
// Import a legacy GameThemes folder by selecting its settings file. Never modifies the source.
std::string importStyle(const std::filesystem::path& settings, const std::filesystem::path& dir, std::string& error);

// Installs a .mvrpack file from anywhere (double-click / "Open with" / a file given on the command line).
//   1. Copies it first, to "<dir>/.from-file-<n>.file.part" in the first ThemePacks folder that takes it (the game folder
//      can be read-only: then the user folder). Every check reads that copy, never the source (no check-then-copy race).
//   2. Checks the copy: at most `maxBytes` (the biggest real pack is ~260 MB); footer + index inside the file
//      (readIndex); every entry path relative and inside (no "..", no leading / or \, no ':' = drive letters / streams,
//      no '\'); only the folders official packs use (ThemePacks/<id>/, Data/, Music/, Ours/Resources/Sprite/,
//      Ours/WorldMap/Art/); exactly one ThemePacks/<id>/pack.json with id == that folder, validId (no device names) and
//      not starting with '.'; not needing a newer game. Any failure removes the copy.
//   3. A usable pack with that id already installed (any file name, any ThemePacks folder) is replaced IN PLACE, so it
//      never stays beside the new one and wins. A folder / legacy pack with that id is never touched (error). One that
//      did NOT come from a file (downloaded or official) is replaced only with `replaceOk`; without it: needsConfirm,
//      nothing kept (the caller asks the player first). When that pack is open (`inUse`) the copy waits as "<file>.new".
//   4. "<pack file>.local" beside it marks "installed from file" (a download of that pack clears it). The source file is
//      never moved or deleted.
// Blocking (a copy of up to `maxBytes`): run it off the UI thread while the game is running.
constexpr uint64_t kMaxPackFileBytes = 1ull << 30;
struct FileInstall {
    bool ok = false;
    bool waiting = false;          // written as .new: restart to use it
    bool alreadyThere = false;     // the file given IS the installed pack; nothing copied
    bool needsConfirm = false;     // a downloaded / official pack has this id: ask, then call again with replaceOk
    std::string id, name, error;   // error: one short line for a toast when !ok
    std::string version;           // the pack's own version (a live mount records it)
    std::vector<std::string> needs;  // its "requires" (a style needs MarioCore): the caller offers what is missing
    std::filesystem::path dest;
};
// `cancel` (the game quitting): checked between 1 MiB chunks of the copy and before the move into place; a cancelled
// install removes its copy and changes nothing.
FileInstall installPackFile(const std::filesystem::path& file, const std::vector<std::filesystem::path>& dirs,
                            const std::vector<std::string>& inUse, const ScanOptions& opt = {}, bool replaceOk = false,
                            uint64_t maxBytes = kMaxPackFileBytes, const std::atomic<bool>* cancel = nullptr);

// A file the game installs as a theme pack when given on its command line (or handed over by a second start): any
// ".mvrpack" (a bad one gets a "Could not install" toast), and a ".pak" only when it is a theme pack inside (never the
// game's own MultiverseRevival.pak / Wonder.pak data files).
bool isPackFileArg(const std::filesystem::path& p);
// Command-line arguments without pack files; a flag in `valueFlags` keeps the value after it. "Restart now" uses it: a
// game opened by double-clicking a .mvrpack must not reopen that file (it would be handed to the closing game, and the
// restart would never come back).
std::vector<std::string> withoutPackFiles(const std::vector<std::string>& args, const std::vector<std::string>& valueFlags);

// Copies an install cut off by a hard kill (".from-file-*.file.part", never seen by the scan): removed at the next start
// by the first game (never while another game may be installing).
void removeStaleFileParts(const std::vector<std::filesystem::path>& dirs);

// True when `file` is a theme pack file (MVRPACK1 with a ThemePacks/<id>/pack.json inside), not e.g. the game's own
// MultiverseRevival.pak data file. The command line only takes a .pak as a pack when this is true.
bool looksLikeThemePack(const std::filesystem::path& file);

// "<pack file>.local" beside an installed pack file: it was installed from a file (installPackFile). A mark whose pack
// is gone is removed and reads false.
bool installedFromFile(const std::filesystem::path& packFile);
void clearInstalledFromFile(const std::filesystem::path& packFile);  // a download of that pack replaced it

// A path as UTF-8 text (toasts, logs): path::string() is the ANSI code page on Windows and loses other letters.
std::string pathText(const std::filesystem::path& p);

}  // namespace mvr::packs
