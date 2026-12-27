#pragma once
#include <filesystem>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>
#include "engine/assets/Theme.h"

namespace mvr {

// Every game style across the data folders, one entry per style, newest data first.
//  - Data folders are searched in the order given (data_folders.txt: Demo 2.1, v7.8, 2019): the first folder that has
//    a style's ThemeSettings wins, and sprite folders are listed newest first. Ours (user rule "newest wins").
//  - The 2019 "v3" copies (SMB2v3, SMB3v3, SMASv3, SML2v3, SMWv3, MegaSMMv3) are hidden; levels naming them use the
//    base style (inferred: no exe references those folders, 7.8 dropped them).
//  - The "E" add-on styles (SMB1E, SMB2E, SMB3E, SMASE, SMWE) are merged into their base: the Demo's old-map
//    migration (FUN_0057b710) rewrites their levels to the base style and renames each theme slot (confirmed). Ours on
//    top: an add-on theme with its own tile art stays, as an extra theme of the base ("<Theme> (E)" when the base
//    already has that name) drawn from the add-on folder first; art-less slots take the Demo rename.
//  - Old theme names: the same function's per-style rename tables (e.g. YoshiIsland Mystic -> Intro). Here a rename
//    applies only when the old name is not one of the style's themes and the new one is (the exe gates them by map
//    version; this guard is ours, so newer data never loses a theme).
class StyleCatalog {
public:
    // A community style pack (docs/style_packs.md): Data/Styles/<PackId>/ is one GameTheme folder (ThemeSettings,
    // Sprite, Sound, BGM, ...) plus pack.json. `style` is the name the game uses for it (levels name it in GameTheme):
    // pack.json "style", else the folder name; on a clash with an official style (or another pack) it becomes the pack's
    // "name" (e.g. "SML2 (Up-To-Date)") so nothing is overwritten. Ours.
    struct PackInfo {
        std::string id;      // folder name under Data/Styles
        std::string style;   // the style id the game shows and levels store
        std::string name, author, version, source, description, preview;
        std::string folder;  // full path of the pack folder
        // pack.json "mergedInto": the official style this pack is folded into (ours, row 89). Hidden from the picker like any
        // twin, and the official style always wins (draws, sounds, gameplay); a level saved with the pack's name loads as it.
        std::string mergedInto;
        // pack.json "preferFiles" ("Sound/Coin.wav", ...): with mergedInto, these pack files win over (or fill in for) the official
        // style's same-named files, decided per file by tools/merge_style_packs.py (the more complete copy wins). vfs::redirect.
        std::vector<std::string> preferFiles;
        // pack.json "Characters" (["Mario"], ...): the only heroes that can play this pack's style (ours, Anthony: a pack whose
        // art only redraws Mario is Mario-only). Empty = the usual roster. Packs whose pack.json is not in git get theirs from
        // kPackCharacters in the .cpp (SMB1 Reimagined).
        std::vector<std::string> characters;
        bool renamed = false;  // `style` differs from the wanted name because of a clash
    };
    // Extra folders to scan for packs (a "Styles" line in data_folders.txt). Call before setDataDirs.
    static void addPackDir(const std::string& dir);
    // True when `dir` holds packs (no Resources folder, sub-folders with a ThemeSettings file).
    static bool looksLikePackDir(const std::string& dir);
    static const std::vector<PackInfo>& packs();            // every pack found by the last setDataDirs
    static const PackInfo* packFor(const std::string& style);  // nullptr for an official style
    // A style's GameTheme folders that exist, newest first: <root>/Resources/GameThemes/<style> per data folder, or the
    // pack's own folder for a pack style. The one place that knows both layouts.
    static std::vector<std::filesystem::path> styleFolders(const std::vector<std::string>& roots, const std::string& style);
    // Is this style's UI art HD (ours, hd-ui-art)? Its ThemeSettings "MvrHdUi" (true / false), else its folder ships a Hud@2x.png
    // next to Hud.png. HD styles draw their UI pictures from the @2x files with linear smoothing; pixel-art styles stay crisp
    // nearest-neighbour. Cached per style.
    static bool isHdStyle(const std::vector<std::string>& roots, const std::string& style);
    // Is this path inside a style's folder (GameThemes/<style> or a pack folder)?
    static bool insideStyleFolder(const std::string& path);

    // Style names people read (ours, row 109). The id ("SMB3", "NSMBU", a pack's style) never changes; what is shown is the
    // full name ("Super Mario Bros. 3") unless Options > Short style names is on, then the short code. A fan pack shows its
    // pack.json name. fullName: "" when there is no full name. Every screen that names a style goes through displayName.
    static void setShortNames(bool on);
    static bool shortNames();
    static std::string fullName(const std::string& id);
    static std::string displayName(const std::string& id);   // what to show as the style's name
    static std::string secondaryName(const std::string& id);  // the other one (a picker row's second line), "" when the same
    static bool fanMade(const std::string& id) { return packFor(id) != nullptr; }  // picker groups: Official / Fan made

    void setDataDirs(std::vector<std::string> dirs);  // newest first
    // N-33 (TV box): a pack mounted while the game runs (PackFetch): the same folders, read again: the pack scan runs once more
    // and every cache (themes, settings, pictures, merged add-ons) is dropped, so the editor's style / theme picker lists it.
    void rescan();
    const std::vector<std::string>& dataDirs() const { return dirs_; }

    struct Pair { std::string style, theme; };
    std::vector<std::string> styles() const;  // shown styles, sorted (no v3 copies, no add-ons)
    // What a level's (GameTheme, Theme) means in the merged list (editor values). "" style = SMB.
    Pair canonical(const std::string& style, const std::string& theme) const;
    // A style name no data folder or pack has (a level made with a pack that is not installed): canonical draws it as the
    // nearest built-in style. "" / "SMB" / v3 copies / add-ons / installed styles are not missing.
    bool missing(const std::string& style) const;
    // N-31: the style a level's missing-pack prompt asks about. `areaStyles` = the main stage's style first, then each sub-stage's
    // own GameTheme. The first one with no folder in `roots` that missing() calls missing (add-ons like SMB1E ride on SMB),
    // else the main one. Empty list -> "SMB".
    std::string promptStyle(const std::vector<std::string>& areaStyles, const std::vector<std::string>& roots) const;
    // Which style folder and theme name draw it (an add-on extra goes back to its add-on).
    Pair real(const std::string& style, const std::string& theme) const;
    std::vector<std::string> themes(const std::string& style) const;  // merged theme list of a shown style
    std::vector<std::string> choices(const std::string& style) const;  // what a menu offers: themes() without the "StageOnly" looks
    const ThemeSettings& settings(const std::string& style) const;    // newest folder's ThemeSettings ("" = none)
    // Whose ThemeSettings GAMEPLAY keys a level plays with (b6-styledupe review: a level plays exactly as before the merge).
    // saved = the GameTheme text in the level file; style / theme = what it is shown as (canonical). A pack-named level:
    // that pack; else the style that draws it (real), but the official style where a pack won its entry (art only).
    // The drawing folder's settings then take these keys (ThemeSettings::takeGameplay).
    std::string playStyle(const std::string& saved, const std::string& style, const std::string& theme) const;
    // Every pack folder that joins this official style's entry (winner or loser), for the picker's preview fingerprint.
    static std::vector<std::filesystem::path> twinPackFolders(const std::vector<std::string>& roots, const std::string& style);
    std::vector<std::string> spriteDirs(const std::string& style) const;  // existing <root>/.../<style>/Sprite, newest first
    // The Sprite folder of the one version the style's gameplay settings come from (settings(): the newest that is not a
    // v7.25 copy of SMB's). Sheets whose use a setting decides (I_ items: ItemSpriteVersion) come from there only.
    std::vector<std::string> settingsSpriteDirs(const std::string& style) const;
    std::string baseOf(const std::string& addOn) const;  // "SMW" for "SMWE", else ""
    // Twins (ours, Beta 6): a style shown inside another style's picker entry instead of beside it ("" = listed itself).
    // SML1GB -> SML1 (the same art in Game Boy green; its themes join as "<Theme> (Game Boy)"); a "<Style> DEMO2" community
    // pack (YH2014_FR's Demo 2.1 port of a style a data folder ships) -> that style (only themes the style lacks join it).
    // Also (b6-styledupe, judged by content: the pack's files are the official style's own art plus SMB's, not a new
    // look): "SML2 Up-To-Date" -> SML2, "SMM" -> MegaSMM (kPackCopies in the .cpp). A level naming a twin opens as its
    // entry (canonical), keeping its own GameTheme text.
    std::string twinOf(const std::string& style) const;
    // Which copy draws a picker entry (ours, b6-styledupe; Anthony: "no duplicates, use the best version of everything"):
    // the official style, unless one of its twin packs is a full superset of it (every Sprite file and every theme the
    // official folders have) and the official style has no copy in the main data folder (Demo 2.1 always wins). The
    // winner's themes come first; a theme only another copy has joins the entry, drawn from that copy.
    std::string winnerOf(const std::string& entry) const;
    // Why winnerOf picked what it did, one line (logged once per entry with twins; tests).
    std::string pickReason(const std::string& entry) const;
    // A twin pack's tile picture for this theme is its own: it exists and is not a byte copy of SMB's shared
    // Resources/Sprite picture of that name (most community packs ship SMB's art in every slot they did not redraw).
    bool hasOwnArt(const std::string& pack, const std::string& theme) const;
    // A style's own picture folders (ours, the Super Mario Maker rule): its GameThemes/<style>/Sprite in every data
    // folder, the E add-ons merged into it, its BaseTheme's, and for SMB and the original releases' SMB-based styles
    // (City, MegaSMM, SMBLL, SMO) the shared Resources/Sprite (SMB's art).
    std::vector<std::string> familyDirs(const std::string& style) const;
    // Has the style a picture whose name starts with `picture` (e.g. "E_Wiggler", "Enemy") in those folders?
    bool hasPicture(const std::string& style, const std::string& picture) const;
    // Theme fallbacks (ours; data/ours/theme_fallbacks.json): a style lists only the themes it has. A level whose theme
    // the style lacks is drawn with: for a standard theme name, the first theme in that file's list the style has; for
    // anything else (custom / style-only names), the style's DefaultTheme (its first, classic theme), then Overworld,
    // then its first theme - never another style's art. The level keeps its own theme name (real() maps it each time),
    // so a style that has the theme shows it again.
    void setThemeFallbacks(nlohmann::json j) { fallbacks_ = std::move(j); }
    std::string fallbackTheme(const std::string& style, const std::string& theme) const;
    static std::string v3Base(const std::string& style);  // "SMB2" for "SMB2v3", else ""
    // The Demo's rename for an old theme name in a style ("" = none).
    static std::string rename(const std::string& style, const std::string& theme);

    bool hasArt(const std::string& addOn, const std::string& theme) const;  // the add-on theme has its own tile picture (tests)
private:
    std::vector<std::string> own(const std::string& style) const;  // the style's own theme list
    const ThemeSettings& rawSettings(const std::string& style) const;  // what settings() returns (built and cached here)
    std::vector<std::pair<ThemeSettings, std::vector<std::string>>> versions(const std::string& style) const;
    bool smbClone(const ThemeSettings& s, const std::string& style) const;
    std::string find(const std::vector<std::string>& list, const std::string& name) const;  // case-insensitive
    struct Extra { std::string addOn, theme; };
    const std::map<std::string, Extra>& extras(const std::string& base) const;  // lower-case merged name -> source

    std::vector<std::string> dirs_;
    std::vector<std::string> given_;  // what setDataDirs was last given (pack folders included): rescan() uses it
    // Whether the game folders hold the SMB look (TV box test): Resources/GameThemes/SMB (Demo 2.1, Mario Core) or a root
    // Resources/Sprite (2019 data, where SMB is the root folder). The Beta 7 base game has neither. Read once per dirs_.
    bool smbInstalled() const;
    mutable std::vector<std::string> smbDirs_;
    mutable bool smbHere_ = false, smbKnown_ = false;
    nlohmann::json fallbacks_ = nlohmann::json::object();
    mutable std::map<std::string, std::vector<std::string>> pictures_;  // style -> lower-case .png stems in familyDirs
    struct ResolvedSettings {
        ThemeSettings settings;
        std::vector<std::string> spriteDirs;
    };
    mutable std::map<std::string, ResolvedSettings> settings_;
    // Unmerged definition names from the newest SMB version, used to detect clone packs.
    mutable std::optional<std::vector<std::string>> smbDefinitions_;
    mutable std::map<std::string, std::vector<std::string>> own_;
    mutable std::map<std::string, std::map<std::string, Extra>> extras_;
    mutable std::map<std::string, std::vector<std::string>> merged_;
    mutable std::map<std::string, std::pair<std::string, std::string>> winners_;  // lower-case entry -> (winner, reason)
    mutable std::map<std::string, std::string> twins_;  // lower-case pack style -> its entry ("" = none), see twinOf
};

}  // namespace mvr
