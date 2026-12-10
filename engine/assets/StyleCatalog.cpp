#include "engine/assets/StyleCatalog.h"
#include "engine/platform/Vfs.h"
#include "engine/ui/Loading.h"
#include <SDL_log.h>
#include <algorithm>
#include <cctype>
#include <filesystem>
#include <set>

namespace mvr {

namespace fs = std::filesystem;

namespace {
std::string lower(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

// The E add-ons and their base (Demo FUN_0057b710 sets GameTheme to the base for these). Confirmed.
const std::pair<const char*, const char*> kAddOns[] = {
    {"SMB1E", "SMB"}, {"SMB2E", "SMB2"}, {"SMB3E", "SMB3"}, {"SMASE", "SMAS"}, {"SMWE", "SMW"}};
// 2019 v3 copies -> base style. Inferred (no exe references these folders).
const std::pair<const char*, const char*> kV3[] = {
    {"SMB2v3", "SMB2"}, {"SMB3v3", "SMB3"}, {"SMASv3", "SMAS"}, {"SML2v3", "SML2"}, {"SMWv3", "SMW"}, {"MegaSMMv3", "MegaSMM"}};

struct Rename { const char* style; const char* from; const char* to; };
// Demo FUN_0057b710 rename tables (old theme -> new theme per style), transcribed in order. Confirmed strings; the
// exe applies each table only below a map version (1.5 .. 2.2), which is replaced here by the "old name unknown, new
// name known" guard (StyleCatalog::canonical). MarioArcade has two more pairs whose strings are not literals (not
// traced); the second "MarioInKA" table in the exe is unreachable (the first MarioInKA branch returns) and is left out.
const Rename kRenames[] = {
    {"SMB1E", "AirShip", "WoodenAirShip"}, {"SMB1E", "Airship2", "WoodenAirshipInside"}, {"SMB1E", "Athletic", "VolcanoCave"},
    {"SMB1E", "Castle", "Volcano"}, {"SMB1E", "Ghosthouse", "Beach"}, {"SMB1E", "Snow", "SkyLand"},
    {"SMB1E", "Underwater", "SunkenShip"}, {"SMB1E", "Overworld", "Forest"}, {"SMB1E", "Underground", "Desert"},
    {"CandyArcade", "Ghosthouse", "Factory"},
    {"SMB2", "Gray", "Overworld"}, {"SMB2", "Fortress", "Castle"}, {"SMB2", "ClassicSnow", "OverworldNight"},
    {"SMB2", "AirshipWood", "WoodenAirship"}, {"SMB2", "Athletic", "Sky"},
    {"SMB2E", "Overworld", "Forest"}, {"SMB2E", "Underground", "Desert"}, {"SMB2E", "Castle", "Volcano"},
    {"SMB2E", "Underwater", "SunkenShip"}, {"SMB2E", "Athletic", "VolcanoCave"}, {"SMB2E", "GhostHouse", "Beach"},
    {"SMB3", "CastleNight", "BowsersCastle"}, {"SMB3", "3DWorld", "Giantland"}, {"SMB3", "PrincessCastle", "KingsCastle"},
    {"SMB3E", "Overworld", "Forest"}, {"SMB3E", "Underground", "Desert"}, {"SMB3E", "Castle", "Volcano"},
    {"SMB3E", "Underwater", "SunkenShip"}, {"SMB3E", "GhostHouse", "Beach"}, {"SMB3E", "AirShip", "Sky"},
    {"SMB3E", "Athletic", "OverworldDark"}, {"SMB3E", "Snow", "3DWorld"}, {"SMB3E", "BowserCastle", "Castle"},
    {"SMB3E", "InsideVolcano", "VolcanoCave"},
    {"SMW", "InsideAirship", "AirshipInside"}, {"SMW", "OutOfTheCastle", "CastleOutside"}, {"SMW", "EntranceCourtyard", "GhostYard"},
    {"SMW", "SnowMountain", "Mountain"}, {"SMW", "InsideVolcano", "VolcanoCave"}, {"SMW", "ChocolateBay", "Desert"},
    {"SMW", "ForestSMM2", "Forest"}, {"SMW", "Overworld2", "Overworld"}, {"SMW", "Sunset", "Autumn"},
    {"SMWE", "Athletic", "Bonus"}, {"SMWE", "Castle", "DesertCave"}, {"SMWE", "DarkForest", "ForestCave"},
    {"SMWE", "Underground", "PrincessCastle"}, {"SMWE", "Underwater", "SunkenShip"}, {"SMWE", "Volcano", "Volcano"},
    {"SMWE", "Night", "SnowNight"}, {"SMWE", "Overworld", "Desert"}, {"SMWE", "GhostHouse", "Forest"},
    {"SMWE", "Airship", "Space"}, {"SMWE", "ForestTop", "Forest"}, {"SMWE", "Snow", "Beach"},
    {"SMAS", "Athletic", "WaterFall"},
    {"SMASE", "Overworld", "Forest"}, {"SMASE", "Underground", "Desert"}, {"SMASE", "Castle", "Volcano"},
    {"SMASE", "Underwater", "SunkenShip"}, {"SMASE", "Ghosthouse", "Beach"}, {"SMASE", "AirShip", "Sky"},
    {"SMASE", "Athletic", "VolcanoCave"}, {"SMASE", "Snow", "IceCave"},
    {"SMBLL", "Bonus", "SkyLand"}, {"SMBS", "Athletic", "Sky"},
    {"MarioInKA", "VegetableValley2", "Underground"},
    {"SMO", "Underground", "Desert"}, {"SMO", "Castle", "Volcano"}, {"SMO", "GhostHouse", "Gray"}, {"SMO", "AirShip", "Sky"},
    {"SMO", "Athletic", "CityNight"}, {"SMO", "Snow", "Forest"}, {"SMO", "MetroKingdom", "City"},
    {"SMO", "Overworld1", "OverworldNightDesert"}, {"SMO", "SeasideKingdom", "Beach"}, {"SMO", "ConcertMetroKingdom", "CityNight"},
    {"SMO", "CapKingdom", "Gray"}, {"SMO", "LuncheonKingdom", "Volcano"}, {"SMO", "Test", "Forest"},
    {"SML2", "TreeZone4", "Beehive"}, {"SML2", "TreeZone", "Tree"}, {"SML2", "PumpkinZone", "GhostYard"},
    {"SML2", "MacroZone", "House"}, {"SML2", "MarioCastle", "Castle"}, {"SML2", "Graveyard", "GhostYard"},
    {"NSMBU", "AirShipNight", "AirShip"}, {"NSMBU", "AthleticNight", "Athletic"}, {"NSMBU", "Beach", "BlueBeach"},
    {"NSMBU", "CastleNight", "Castle"}, {"NSMBU", "DesertNight", "Desert"}, {"NSMBU", "ForestNight", "Forest"},
    {"NSMBU", "GhostHouseNight", "GhoseHouse"}, {"NSMBU", "NewSuperLuigiU", "Overworld"}, {"NSMBU", "OverworldNight", "Overworld"},
    {"NSMBU", "SMM2 Overworld", "Overworld"}, {"NSMBU", "SnowNightNSMBU", "SnowNight"}, {"NSMBU", "UndergroundNight", "Underground"},
    {"NSMBU", "UnderwaterNight", "Underwater"},
    {"NSMBWii", "UndergroundDesert", "DesertCave"}, {"NSMBWii", "Beach", "BlueBeach"}, {"NSMBWii", "Sky", "Athletic"},
    {"WarioLand", "OutsideGhostHouse", "GhostYard"}, {"WarioLand", "InsideAirship", "AirshipInside"},
    {"YoshiIsland", "Overworld", "Forest"}, {"YoshiIsland", "Mystic", "Intro"}, {"YoshiIsland", "MysticCave", "ForestCave"},
    {"YoshiIsland", "SakuraPlains", "Sakura"}, {"YoshiIsland", "Sewer2", "Sewer"},
    {"MarioArcade", "Night", "OverworldNight"}, {"MarioArcade", "CastleUnderwater", "SunkenShip"}, {"MarioArcade", "IceCastle", "Palace"},
    {"MarioArcade", "MagmaCastle", "Fortress"}, {"MarioArcade", "ForestCastle", "Temple"}, {"MarioArcade", "Dark", "Watch"},
    {"MarioArcade", "Athletic", "Sky"},
};
constexpr const char* kExtraTag = " (E)";
// Twins (ours, Beta 6; Anthony: "why are there multiple Super Mario Land 1 themes?" and "there's a bunch of demo themes
// ... remove those"): styles listed inside another style's picker entry, not beside it. Nothing on disk changes.
//  - SML1GB is SML1's own art in the Game Boy's green (tools/build_sml1_style.py writes both, same files): its themes join
//    SML1 as "<Theme> (Game Boy)", drawn from SML1GB as before; a level naming SML1GB opens as SML1 with those themes.
//  - "<Style> DEMO2" packs (YH2014_FR's Demo 2.1 community ports of the official styles; neoarc's Demo 2.1 itself ships only
//    SMB): the official folder has the fuller art everywhere (more sprites, the same or more tiles), so only a theme the
//    style lacks, also under its old name (kRenames), joins it, drawn from the pack. A level naming the pack still draws with it.
constexpr const char* kGbTag = " (Game Boy)";
constexpr const char* kDemoTwin = " demo2";
// Community packs that are copies of an official style (ours, b6-styledupe, judged by content on Anthony's install):
// pack folder -> the official style. Not by name: "Candy", "SMB1 Reimagined",
// "SMBPlus", "SMASSMB3", "SMB2AS", "Construct SMW", "Creepers_NSMBU", "SML2DX" and "Super Mario Land v1.2" redraw their
// tiles, players and enemies (tens to hundreds of pictures of their own) and stay separate styles.
//  - "SML2 Up-To-Date" (style "Super Mario Land 2"): 201 of its 229 pictures are byte copies of SMB's shared art, the
//    other 28 are the SML2 Overworld set; the official SML2 (v7.25 + v7.8) has all of its themes plus Beehive, Casino,
//    Gearworks, Tree, Toyland, ... and the SML2 enemies it lacks.
//  - "SMM": 186 of 198 pictures are SMB's shared art, the other 12 are MegaSMM's own files (Effect*, Bullet, Vehicle,
//    ThemeIcon, ...): the v7.25 / v7.8 MegaSMM with SMB's art copied in.
const std::pair<const char*, const char*> kPackCopies[] = {{"SML2 Up-To-Date", "SML2"}, {"SMM", "MegaSMM"}};
// Fill styles (ours, ANTHONY_BUGS #147): style -> the style that fills in for the Sprite files it lacks (StyleCatalog::fillChain).
// The SMW family (SMW DEMO2, SMWE, SMWE DEMO2, SMWv3) all draw as SMW, so this one row covers them.
const std::pair<const char*, const char*> kFillStyles[] = {{"SMW", "Construct SMW"}};
std::vector<StyleCatalog::PackInfo> gPacks;
std::vector<std::string> gExtraPackDirs;
std::map<std::string, std::vector<StyleCatalog::Borrowed>> gBorrowed;  // lower-case style -> files borrowed by the last scan
std::vector<fs::path> gFillRedirects;  // the vfs redirects the last scan made for them (dropped before the next scan)
// What the last pack scan was made from (b6-themespeed review): every LevelViewer calls setDataDirs, nearly always with the
// same folders; then gPacks is left as it is (same PackInfo addresses, no folder listing on each new viewer).
struct PackScan {
    bool done = false;
    std::vector<std::string> dirs, extra, roots;
    std::string base;
};
PackScan gPackScan;

bool hasThemeSettings(const fs::path& d) {
    return vfs::exists(d / "ThemeSettings.sfmb_theme") || vfs::exists(d / "ThemeSettings.json");
}

// The official style a pack is a copy of, by kPackCopies or the "<Style> DEMO2" folder name ("" = none). An E add-on's
// DEMO2 ("SMWE DEMO2") joins the add-on's base (SMW), where the add-on's themes are.
std::string packBase(const StyleCatalog::PackInfo& p) {
    const std::string id = lower(p.id), tag = kDemoTwin;
    std::string base = p.mergedInto;  // pack.json "mergedInto" (row 89), else the built-in lists
    for (const auto& [pack, official] : kPackCopies)
        if (base.empty() && id == lower(pack)) base = official;
    if (base.empty()) {
        if (id.size() <= tag.size() || id.compare(id.size() - tag.size(), tag.size(), tag) != 0) return {};
        base = p.id.substr(0, p.id.size() - tag.size());
    }
    for (const auto& [addOn, b] : kAddOns)
        if (lower(base) == lower(addOn)) return b;
    return base;
}

// The folder name of an official style with ThemeSettings in these game folders, first match ("" = not installed).
std::string officialFolderName(const std::vector<std::string>& roots, const std::string& style) {
    for (const auto& root : roots)
        for (const vfs::Entry& e : vfs::list(fs::path(root) / "Resources" / "GameThemes"))
            if (e.is_directory() && lower(e.path().filename().string()) == lower(style) && hasThemeSettings(e.path()))
                return e.path().filename().string();
    return {};
}

// Is this picture a byte copy of SMB's shared picture of the same name (Resources/Sprite in a game folder)? Most community
// packs ship SMB's art in every slot they did not redraw. Cached by path (every viewer has its own catalog).
// #107 (theme picker speed): SMB's shared folder of each root is listed once (name -> size); a picture SMB has no picture of
// that name and size for is not a copy, without asking the file system about each one (3 stats per root per picture made a
// style's first theme list 100-700 ms). `size` is the picture's size when the caller's listing has it (-1: look it up).
bool smbCopy(const std::vector<std::string>& roots, const fs::path& file, int64_t size = -1) {
    static std::map<std::string, bool> cache;
    static std::map<std::string, std::map<std::string, int64_t>> smbSizes;  // root -> lower-case name -> size
    const std::string key = file.string();
    if (auto it = cache.find(key); it != cache.end()) return it->second;
    loading::pump();  // b6-loadfix: the first level of a style checks hundreds of pictures here (seconds): the card keeps moving
    bool copy = false;
    std::vector<uint8_t> a;
    const std::string name = lower(file.filename().string());
    for (const auto& root : roots) {
        auto sizes = smbSizes.find(root);
        if (sizes == smbSizes.end()) {
            std::map<std::string, int64_t> m;
            for (const vfs::Entry& e : vfs::list(fs::path(root) / "Resources" / "Sprite"))
                if (!e.is_directory()) m.emplace(lower(e.path().filename().string()), e.file_size());
            sizes = smbSizes.emplace(root, std::move(m)).first;
        }
        const auto hit = sizes->second.find(name);
        if (hit == sizes->second.end()) continue;
        if (size < 0) size = vfs::fileSize(file);
        if (hit->second != size) continue;
        const fs::path smb = fs::path(root) / "Resources" / "Sprite" / file.filename();
        std::vector<uint8_t> b;
        if (a.empty() && !vfs::read(file, a)) break;
        if (vfs::read(smb, b) && a == b) { copy = true; break; }
    }
    return cache[key] = copy;
}

bool sameBytes(const fs::path& x, const fs::path& y) {
    if (vfs::fileSize(x) != vfs::fileSize(y)) return false;
    loading::pump();  // b6-loadfix (see smbCopy)
    std::vector<uint8_t> a, b;
    return vfs::read(x, a) && vfs::read(y, b) && a == b;
}

// The fill styles named directly for this style (kFillStyles first, then pack.json "fillsFor" in pack order).
std::vector<std::string> directFills(const std::string& style) {
    std::vector<std::string> out;
    for (const auto& [from, fill] : kFillStyles)
        if (lower(from) == lower(style)) out.push_back(fill);
    for (const StyleCatalog::PackInfo& p : gPacks)
        for (const std::string& f : p.fillsFor)
            if (lower(f) == lower(style)) out.push_back(p.style);
    return out;
}

void fillChainInto(const std::vector<std::string>& roots, const std::string& style, std::vector<std::string>& out,
                   std::set<std::string>& seen) {
    for (const std::string& fill : directFills(style)) {
        if (!seen.insert(lower(fill)).second) continue;
        if (StyleCatalog::styleFolders(roots, fill).empty()) continue;  // not installed
        out.push_back(fill);
        fillChainInto(roots, fill, out, seen);
    }
}

std::vector<std::string> fillChainFor(const std::vector<std::string>& roots, const std::string& style) {
    std::vector<std::string> out;
    std::set<std::string> seen{lower(style)};
    fillChainInto(roots, style, out, seen);
    return out;
}

// Borrow the Sprite files `style` lacks from its fill chain: each one is redirected (vfs::redirect) into the style's newest
// Sprite folder, so every lookup (texture tiers, E_ sheets, hasPicture) finds it as the style's own, after the style's
// real files and before its BaseTheme / SMB / shared default. Whole sheets only (see StyleCatalog::borrowedFiles).
void applyFills(const std::vector<std::string>& roots, const std::string& style) {
    const std::vector<std::string> chain = fillChainFor(roots, style);
    const std::vector<fs::path> folders = StyleCatalog::styleFolders(roots, style);
    if (chain.empty() || folders.empty()) return;
    const fs::path target = folders.front() / "Sprite";
    std::map<std::string, fs::path> own;  // lower-case file name -> the file the style draws (its newest copy)
    for (const fs::path& f : folders)
        for (const vfs::Entry& e : vfs::list(f / "Sprite"))
            if (!e.is_directory()) own.emplace(lower(e.path().filename().string()), e.path());
    std::vector<std::string> sheets;  // lower-case stems of the style's .sprite files, longest first
    for (const auto& [name, path] : own)
        if (name.size() > 7 && name.compare(name.size() - 7, 7, ".sprite") == 0) sheets.push_back(name.substr(0, name.size() - 7));
    std::sort(sheets.begin(), sheets.end(), [](const std::string& a, const std::string& b) { return a.size() > b.size(); });
    std::vector<StyleCatalog::Borrowed>& log = gBorrowed[lower(style)];
    for (const std::string& fill : chain)
        for (const fs::path& folder : StyleCatalog::styleFolders(roots, fill)) {
            const fs::path dir = folder / "Sprite";
            std::vector<vfs::Entry> entries = vfs::list(dir);
            std::sort(entries.begin(), entries.end(), [](const vfs::Entry& a, const vfs::Entry& b) { return a.path().filename() < b.path().filename(); });
            for (const vfs::Entry& e : entries) {
                if (e.is_directory()) continue;
                const std::string name = e.path().filename().string(), l = lower(name);
                if (own.count(l)) continue;  // the style has it: never replaced
                const std::string origStem = e.path().stem().string(), stem = lower(origStem), ext = lower(e.path().extension().string());
                auto sameSheet = [&](const std::string& sheet) {  // the fill's layout for this sheet is the style's own
                    const auto it = own.find(sheet + ".sprite");
                    return it != own.end() && vfs::exists(dir / (sheet + ".sprite")) && sameBytes(it->second, dir / (sheet + ".sprite"));
                };
                bool ok = true;
                if (ext == ".sprite") {
                    ok = !own.count(stem + ".png");  // the style's picture with another layout: no
                } else if (ext == ".png") {
                    if (own.count(stem + ".sprite")) ok = sameSheet(stem);
                    else if (!vfs::exists(dir / (origStem + ".sprite")))  // a themed picture of a sheet the style owns
                        for (const std::string& s : sheets)
                            if (stem.size() > s.size() && stem.compare(0, s.size(), s) == 0) { ok = sameSheet(s); break; }
                }
                // A byte copy of SMB's shared file is left to the default (packs ship SMB's art in slots they did not redraw); a
                // .sprite goes with its picture.
                if (ok) ok = !smbCopy(roots, e.path(), static_cast<int64_t>(e.file_size()));
                if (ok && ext == ".sprite" && vfs::exists(dir / (origStem + ".png"))) ok = !smbCopy(roots, dir / (origStem + ".png"));
                if (!ok) continue;
                vfs::redirect(target / name, e.path());
                gFillRedirects.push_back(target / name);
                own.emplace(l, e.path());
                log.push_back({"Sprite/" + name, fill});
            }
        }
    if (!log.empty()) SDL_Log("Fill styles: %s borrows %zu Sprite files from %s", style.c_str(), log.size(), chain.front().c_str());
}
}  // namespace

void StyleCatalog::addPackDir(const std::string& dir) {
    if (std::find(gExtraPackDirs.begin(), gExtraPackDirs.end(), dir) == gExtraPackDirs.end()) gExtraPackDirs.push_back(dir);
}

bool StyleCatalog::looksLikePackDir(const std::string& dir) {
    const fs::path d(dir);
    if (!vfs::isDir(d) || vfs::exists(d / "Resources")) return false;
    if (lower(d.filename().string()) == "styles") return true;
    for (const vfs::Entry& e : vfs::list(d))
        if (e.is_directory() && hasThemeSettings(e.path())) return true;
    return false;
}

const std::vector<StyleCatalog::PackInfo>& StyleCatalog::packs() { return gPacks; }

const StyleCatalog::PackInfo* StyleCatalog::packFor(const std::string& style) {
    for (const PackInfo& p : gPacks) if (lower(p.style) == lower(style)) return &p;
    return nullptr;
}

std::vector<std::string> StyleCatalog::fillChain(const std::string& style) { return fillChainFor(gPackScan.roots, style); }

const std::vector<StyleCatalog::Borrowed>& StyleCatalog::borrowedFiles(const std::string& style) {
    static const std::vector<Borrowed> kNone;
    const auto it = gBorrowed.find(lower(style));
    return it == gBorrowed.end() ? kNone : it->second;
}

namespace {
bool gShortNames = false;  // Options > Short style names (GameConfig "ShortStyleNames")
}
void StyleCatalog::setShortNames(bool on) { gShortNames = on; }
bool StyleCatalog::shortNames() { return gShortNames; }

std::string StyleCatalog::fullName(const std::string& id) {
    static const std::pair<const char*, const char*> kNames[] = {
        {"SMB", "Super Mario Bros."},          {"SMB2", "Super Mario Bros. 2"},        {"SMB3", "Super Mario Bros. 3"},
        {"SMBLL", "Super Mario Bros.: The Lost Levels"}, {"SMBS", "Super Mario Bros. Special"}, {"SMAS", "Super Mario All-Stars"},
        {"SMA4", "Super Mario Advance 4"},     {"SMW", "Super Mario World"},           {"SMW2", "Yoshi's Island"},
        {"YoshiIsland", "Yoshi's Island"},     {"NSMB", "New Super Mario Bros."},      {"NSMBWii", "New Super Mario Bros. Wii"},
        {"NSMBU", "New Super Mario Bros. U"},  {"SM64", "Super Mario 64"},             {"SMO", "Super Mario Odyssey"},
        {"SML1", "Super Mario Land"},          {"SML1GB", "Super Mario Land (Game Boy)"}, {"SML2", "Super Mario Land 2"},
        {"SML2DX", "Super Mario Land 2 DX"},   {"SMEW", "Super Mario Eternal World"},  {"SMWE", "Super Mario World Extended"},
        {"WL2", "Wario Land 2"},               {"WarioLand", "Wario Land"},            {"MegaSMM", "Mega Super Mario Maker"},
        {"MarioArcade", "Mario Bros. Arcade"}, {"MarioInKA", "Mario in Kaizo Land"},   {"CandyArcade", "Candy Arcade"},
        {"City", "City"},                      {"ASMB", "All-Stars SMB"},              {"Wonder", "Super Mario Bros. Wonder"},
        {"SML2Color", "Super Mario Land 2 Color"}, {"Stickman", "Stickman"}};
    for (const auto& [c, n] : kNames)
        if (lower(id) == lower(c)) return n;
    if (const PackInfo* p = packFor(id); p && !p->name.empty() && p->name != id) return p->name;
    return {};
}

std::string StyleCatalog::displayName(const std::string& id) {
    if (gShortNames) return id;
    const std::string f = fullName(id);
    return f.empty() ? id : f;
}

std::string StyleCatalog::secondaryName(const std::string& id) {
    const std::string f = fullName(id);
    if (f.empty() || f == id) return {};
    return gShortNames ? f : id;
}

std::vector<fs::path> StyleCatalog::styleFolders(const std::vector<std::string>& roots, const std::string& style) {
    std::vector<fs::path> out;
    if (const PackInfo* p = packFor(style)) {
        out.push_back(fs::path(p->folder));
        return out;
    }
    for (const auto& root : roots) {
        const fs::path d = fs::path(root) / "Resources" / "GameThemes" / style;
        if (vfs::exists(d)) out.push_back(d);
    }
    return out;
}

bool StyleCatalog::isHdStyle(const std::vector<std::string>& roots, const std::string& style) {
    static std::map<std::string, bool> cache;
    if (const auto it = cache.find(style); it != cache.end()) return it->second;
    bool hd = false, decided = false;
    for (const fs::path& dir : styleFolders(roots, style)) {
        if (!decided) {
            ThemeSettings ts;
            ts.load(dir.string());
            if (ts.raw().is_object())
                if (auto it = ts.raw().find("MvrHdUi"); it != ts.raw().end() && it->is_boolean()) { hd = it->get<bool>(); decided = true; }
        }
        if (!decided && vfs::exists(dir / "Sprite" / "Hud@2x.png")) { hd = true; decided = true; }
        if (decided) break;
    }
    cache[style] = hd;
    return hd;
}

bool StyleCatalog::insideStyleFolder(const std::string& path) {
    if (path.find("GameThemes") != std::string::npos) return true;
    for (const PackInfo& p : gPacks) if (path.rfind(p.folder, 0) == 0) return true;
    return false;
}

void StyleCatalog::setDataDirs(std::vector<std::string> dirs) {
    // The same folders as the last scan: no rescan (gPacks and its PackInfo addresses stay as they are); this catalog only
    // takes the scan's game folders (and drops its caches when they were different).
    if (gPackScan.done && gPackScan.dirs == dirs && gPackScan.extra == gExtraPackDirs && gPackScan.base == vfs::baseDir()) {
        if (dirs_ == gPackScan.roots) return;
        dirs_ = gPackScan.roots;
        settings_.clear();
        own_.clear();
        extras_.clear();
        merged_.clear();
        winners_.clear();
        twins_.clear();
        pictures_.clear();
        return;
    }
    gPackScan.done = false;
    gPackScan.dirs = dirs;
    gPackScan.extra = gExtraPackDirs;
    gPackScan.base = vfs::baseDir();
    // A "Styles" line in data_folders.txt (or any listed folder that holds packs) is a pack folder, not a game folder.
    std::vector<std::string> packDirs = gExtraPackDirs;
    std::vector<std::string> roots;
    for (const std::string& d : dirs) (looksLikePackDir(d) ? packDirs : roots).push_back(d);
    dirs_ = std::move(roots);
    // Auto-scan: <data folder>/../Styles (Data/Styles next to Data/<version>), and Styles / Data/Styles next to the exe.
    for (const std::string& r : dirs_) packDirs.push_back((fs::path(r).parent_path() / "Styles").string());
    packDirs.push_back((fs::path(vfs::baseDir()) / "Data" / "Styles").string());
    packDirs.push_back((fs::path(vfs::baseDir()) / "Styles").string());
    // Official style names (every folder in every data folder, v3 copies and E add-ons included): a pack may not take them.
    std::vector<std::string> taken;
    for (const std::string& r : dirs_)
        for (const vfs::Entry& e : vfs::list(fs::path(r) / "Resources" / "GameThemes"))
            if (e.is_directory()) taken.push_back(lower(e.path().filename().string()));
    taken.push_back("smb");
    gPacks.clear();
    std::vector<std::string> seenDirs;
    for (const std::string& pd : packDirs) {
        std::error_code ec;
        const std::string canon = lower(fs::weakly_canonical(fs::path(pd), ec).string());
        if (std::find(seenDirs.begin(), seenDirs.end(), canon) != seenDirs.end()) continue;
        seenDirs.push_back(canon);
        std::vector<vfs::Entry> entries = vfs::list(fs::path(pd));
        std::sort(entries.begin(), entries.end(), [](const vfs::Entry& a, const vfs::Entry& b) { return a.path().filename() < b.path().filename(); });
        for (const vfs::Entry& e : entries) {
            if (!e.is_directory() || !hasThemeSettings(e.path())) continue;
            PackInfo p;
            p.id = e.path().filename().string();
            p.folder = e.path().string();
            nlohmann::json j;
            std::string text;
            if (vfs::readText(e.path() / "pack.json", text)) j = nlohmann::json::parse(text, nullptr, false);
            if (!j.is_object()) j = nlohmann::json::object();
            auto str = [&](const char* k) { return j.contains(k) && j[k].is_string() ? j[k].get<std::string>() : std::string(); };
            p.name = str("name").empty() ? p.id : str("name");
            p.author = str("author"); p.version = str("version"); p.source = str("source");
            p.description = str("description"); p.preview = str("preview"); p.mergedInto = str("mergedInto");
            if (j.contains("preferFiles") && j["preferFiles"].is_array())
                for (const auto& f : j["preferFiles"]) if (f.is_string()) p.preferFiles.push_back(f.get<std::string>());
            if (j.contains("fillsFor") && j["fillsFor"].is_array())
                for (const auto& f : j["fillsFor"]) if (f.is_string()) p.fillsFor.push_back(f.get<std::string>());
            const std::string wanted = str("style").empty() ? p.id : str("style");
            auto clash = [&](const std::string& n) { return std::find(taken.begin(), taken.end(), lower(n)) != taken.end(); };
            p.style = wanted;
            if (clash(p.style)) p.style = p.name;
            if (clash(p.style)) p.style = wanted + " (" + p.id + ")";
            if (clash(p.style)) continue;  // same folder name twice: first wins
            p.renamed = p.style != wanted;
            taken.push_back(lower(p.style));
            gPacks.push_back(std::move(p));
        }
    }
    for (const fs::path& f : gFillRedirects) vfs::unredirect(f);  // the last scan's fill files (below): decided again
    gFillRedirects.clear();
    // A merged pack's "preferFiles" (its better copies, and files the official style lacks; tools/merge_style_packs.py) stand in
    // for the official style's files at the same place, in every data folder that has that style: one engine-wide redirect.
    for (const PackInfo& p : gPacks) {
        if (p.mergedInto.empty()) continue;
        for (const std::string& r : dirs_) {
            const fs::path official = fs::path(r) / "Resources" / "GameThemes" / p.mergedInto;
            if (!vfs::isDir(official)) continue;
            for (const std::string& f : p.preferFiles) vfs::redirect(official / fs::path(f), fs::path(p.folder) / fs::path(f));
        }
    }
    // Fill styles (#147): every style named by kFillStyles or a pack's "fillsFor" borrows the Sprite files it lacks.
    gBorrowed.clear();
    {
        std::vector<std::string> targets;
        auto add = [&](const std::string& s) {
            if (std::none_of(targets.begin(), targets.end(), [&](const std::string& t) { return lower(t) == lower(s); })) targets.push_back(s);
        };
        for (const auto& [from, fill] : kFillStyles) add(from);
        for (const PackInfo& p : gPacks) for (const std::string& f : p.fillsFor) add(f);
        for (const std::string& t : targets) applyFills(dirs_, t);
    }
    gPackScan.roots = dirs_;
    gPackScan.done = true;
    settings_.clear();
    own_.clear();
    extras_.clear();
    merged_.clear();
    winners_.clear();
    twins_.clear();
    pictures_.clear();
}

std::string StyleCatalog::v3Base(const std::string& style) {
    for (const auto& [from, to] : kV3) if (lower(style) == lower(from)) return to;
    return {};
}

std::vector<std::string> StyleCatalog::familyDirs(const std::string& style) const {
    std::vector<std::string> out;
    if (const std::string w = winnerOf(style); lower(w) != lower(style)) out = spriteDirs(w);  // a twin pack that won the entry
    for (const auto& d : spriteDirs(style)) out.push_back(d);
    for (const auto& [addOn, b] : kAddOns)
        if (lower(b) == lower(style)) for (const auto& d : spriteDirs(addOn)) out.push_back(d);
    const std::string base = rawSettings(style).raw().is_object() ? rawSettings(style).rawValue("BaseTheme", std::string()) : std::string();
    if (!base.empty() && lower(base) != lower(style)) for (const auto& d : spriteDirs(base)) out.push_back(d);
    // SMB's art (the shared folder) is its own, and the original releases' styles built on it (BaseTheme SMB, made to
    // use its enemies and items), and ASMB (the real 25th Anniversary SMB keeps SMB1's enemy and item sprites, only the
    // ? blocks changed). Other styles (SM64, SML2Color, ...) only own what their folders hold.
    static const char* const kSmbBuilt[] = {"smb", "city", "megasmm", "smbll", "smo", "asmb"};
    if (std::any_of(std::begin(kSmbBuilt), std::end(kSmbBuilt), [&](const char* n) { return lower(style) == n; }))
        for (const auto& root : dirs_) {
            const fs::path d = fs::path(root) / "Resources" / "Sprite";
            if (vfs::exists(d)) out.push_back(d.string());
        }
    return out;
}

bool StyleCatalog::hasPicture(const std::string& style, const std::string& picture) const {
    auto it = pictures_.find(style);
    if (it == pictures_.end()) {
        std::vector<std::string> stems;
        for (const auto& d : familyDirs(style))
            for (const vfs::Entry& e : vfs::list(d)) {
                if (e.is_directory()) continue;
                const std::string l = lower(e.path().filename().string());
                if (l.size() > 4 && l.compare(l.size() - 4, 4, ".png") == 0) stems.push_back(l.substr(0, l.size() - 4));
            }
        it = pictures_.emplace(style, std::move(stems)).first;
    }
    const std::string p = lower(picture);
    return std::any_of(it->second.begin(), it->second.end(), [&](const std::string& s) { return s.rfind(p, 0) == 0; });
}

std::string StyleCatalog::baseOf(const std::string& addOn) const {
    for (const auto& [from, to] : kAddOns) if (lower(addOn) == lower(from)) return to;
    return {};
}

std::string StyleCatalog::twinOf(const std::string& style) const {
    const std::string l = lower(style);
    std::string base;
    if (l == "sml1gb") base = "SML1";
    else if (const PackInfo* p = packFor(style)) base = packBase(*p);
    if (base.empty()) return {};
    // The official style's folder name, as styles() lists it (cached: canonical asks on every call).
    if (auto it = twins_.find(l); it != twins_.end()) return it->second;
    return twins_[l] = officialFolderName(dirs_, base);
}

std::vector<fs::path> StyleCatalog::twinPackFolders(const std::vector<std::string>& roots, const std::string& style) {
    std::vector<fs::path> out;
    for (const PackInfo& p : gPacks) {
        const std::string base = packBase(p);
        if (!base.empty() && lower(base) == lower(style) && !officialFolderName(roots, base).empty()) out.push_back(fs::path(p.folder));
    }
    return out;
}

std::string StyleCatalog::rename(const std::string& style, const std::string& theme) {
    for (const Rename& r : kRenames)
        if (lower(style) == lower(r.style) && lower(theme) == lower(r.from)) return r.to;
    return {};
}

std::vector<std::string> StyleCatalog::styles() const {
    std::vector<std::string> names;
    for (const auto& d : dirs_) {
        std::error_code ec;
        for (const auto& e : vfs::list(fs::path(d) / "Resources" / "GameThemes")) {
            if (!e.is_directory()) continue;
            const std::string n = e.path().filename().string();
            if (!v3Base(n).empty() || !baseOf(n).empty() || !twinOf(n).empty()) continue;
            if (std::none_of(names.begin(), names.end(), [&](const std::string& m) { return lower(m) == lower(n); })) names.push_back(n);
        }
    }
    for (const PackInfo& p : gPacks)
        if (twinOf(p.style).empty()) names.push_back(p.style);
    std::sort(names.begin(), names.end());
    return names;
}

// Every version of a style's settings, newest first, with each version's own Sprite folder.
std::vector<std::pair<ThemeSettings, std::vector<std::string>>> StyleCatalog::versions(const std::string& style) const {
    std::vector<std::pair<ThemeSettings, std::vector<std::string>>> out;
    for (const fs::path& dir : styleFolders(dirs_, style)) {
        if (!vfs::exists(dir / "ThemeSettings.sfmb_theme") && !vfs::exists(dir / "ThemeSettings.json")) continue;
        ThemeSettings s;
        s.load(dir.string());
        std::vector<std::string> sprites;
        if (vfs::exists(dir / "Sprite")) sprites.push_back((dir / "Sprite").string());
        out.emplace_back(std::move(s), std::move(sprites));
    }
    return out;
}

// A theme-pack copy of SMB's settings: the v7.25 pack (2023) ships every style with ThemeSettings that are Demo SMB's
// word for word ("FullName": "CLONE of SMB": the same 38 themes, SMB physics, SMB power-up lists), only the pictures
// and sounds are the style's own. Detected as: another version of the style exists and this one's theme list is SMB's
// exactly. Its gameplay settings are then not used, its themes are (ours).
bool StyleCatalog::smbClone(const ThemeSettings& s, const std::string& style) const {
    if (lower(style) == "smb" || s.legacy()) return false;
    const auto smb = versions("SMB");
    if (smb.empty()) return false;
    std::vector<std::string> a = s.definitionNames(), b = smb.front().first.definitionNames();
    if (a.size() != b.size() || a.empty()) return false;
    for (size_t i = 0; i < a.size(); ++i) if (lower(a[i]) != lower(b[i])) return false;
    return true;
}

// The settings a style plays with: the newest version that is not a theme-pack copy of SMB supplies the gameplay
// keys (physics, power-ups, sprite versions, colours); the theme list is every version's themes, newest real version
// first, then the themes the other versions add (ThemeSettings::mergeThemes). Ours: "newest wins, keep every theme".
// settings() is a style folder's own settings (art and gameplay); which style's GAMEPLAY keys a level uses is playStyle().
const ThemeSettings& StyleCatalog::settings(const std::string& style) const { return rawSettings(style); }

// b6-styledupe review (coordinator's rule: a level keeps playing exactly as it did before the merge): gameplay follows the
// level's SAVED GameTheme. A level saved with a pack's name ("SMB3 DEMO2", "SMM", "Super Mario Land 2") plays with that
// pack's own keys, whatever copy now draws it; any other level plays with what drew it before (real()), except that a pack
// which won an official entry only lends its art: the official style's keys stay.
std::string StyleCatalog::playStyle(const std::string& saved, const std::string& style, const std::string& theme) const {
    if (const PackInfo* p = packFor(saved.empty() ? "SMB" : saved)) {
        if (!p->mergedInto.empty())  // folded into an official style (pack.json mergedInto): it plays as that style
            if (const std::string e = twinOf(p->style); !e.empty()) return e;
        return p->style;
    }
    const Pair r = real(style, theme);
    if (lower(r.style) != "sml1gb")
        if (const std::string e = twinOf(r.style); !e.empty() && lower(winnerOf(e)) == lower(r.style)) return e;
    return r.style;
}

const ThemeSettings& StyleCatalog::rawSettings(const std::string& style) const {
    auto it = settings_.find(style);
    if (it != settings_.end()) return it->second;
    auto all = versions(style);
    ThemeSettings s;
    if (!all.empty()) {
        size_t primary = 0;
        if (all.size() > 1)
            for (size_t i = 0; i < all.size(); ++i)
                if (!smbClone(all[i].first, style)) { primary = i; break; }
        s = all[primary].first;
        std::vector<std::string> have = s.legacy() ? s.themeNames(all[primary].second) : s.definitionNames();
        auto known = [&](const std::string& n) {
            return std::any_of(have.begin(), have.end(), [&](const std::string& h) { return lower(h) == lower(n); });
        };
        for (size_t i = 0; i < all.size(); ++i) {
            if (i == primary) continue;
            const auto& [other, otherDirs] = all[i];
            const std::vector<std::string> names = other.legacy() ? other.themeNames(otherDirs) : other.definitionNames();
            if (std::all_of(names.begin(), names.end(), known)) continue;  // nothing new
            // From a copy of SMB's settings only the themes the pack has its own tile picture for (the rest would be
            // the style's Overworld tiles under another name).
            std::function<bool(const std::string&)> keep;
            if (smbClone(other, style))
                keep = [&other = other, &otherDirs = otherDirs](const std::string& theme) {
                    const std::string tile = "Tile" + other.resolve(theme).tileSuffix + ".png";
                    for (const auto& d : otherDirs)
                        if (vfs::exists(fs::path(d) / tile)) return true;
                    return false;
                };
            s.mergeThemes(other, otherDirs, all[primary].second, keep);
            have = s.definitionNames();
        }
    }
    return settings_.emplace(style, std::move(s)).first->second;
}

std::vector<std::string> StyleCatalog::spriteDirs(const std::string& style) const {
    std::vector<std::string> out;
    for (const fs::path& f : styleFolders(dirs_, style)) {
        const fs::path d = f / "Sprite";
        if (vfs::exists(d)) out.push_back(d.string());
    }
    return out;
}

std::vector<std::string> StyleCatalog::own(const std::string& style) const {
    auto it = own_.find(style);
    if (it != own_.end()) return it->second;
    // The legacy builder scans the style's own Sprite folder: the newest folder that has the style's settings (others
    // could add Tile pictures that version never had). Ours: newest folder only.
    std::vector<std::string> dirs;
    for (const fs::path& dir : styleFolders(dirs_, style)) {
        if (vfs::exists(dir / "ThemeSettings.sfmb_theme") || vfs::exists(dir / "ThemeSettings.json")) {
            if (vfs::exists(dir / "Sprite")) dirs.push_back((dir / "Sprite").string());
            break;
        }
    }
    return own_.emplace(style, rawSettings(style).themeNames(dirs)).first->second;
}

std::string StyleCatalog::find(const std::vector<std::string>& list, const std::string& name) const {
    for (const auto& n : list) if (lower(n) == lower(name)) return n;
    return {};
}

// An add-on theme "has art" when its tile picture is in the add-on's own Sprite folder (Tile<TileSprite or name>).
bool StyleCatalog::hasArt(const std::string& addOn, const std::string& theme) const {
    const std::string tile = "Tile" + rawSettings(addOn).resolve(theme).tileSuffix + ".png";
    for (const auto& d : spriteDirs(addOn))
        if (vfs::exists(fs::path(d) / tile)) return true;
    return false;
}

bool StyleCatalog::hasOwnArt(const std::string& pack, const std::string& theme) const {
    const std::string tile = "Tile" + rawSettings(pack).resolve(theme).tileSuffix + ".png";
    for (const auto& d : spriteDirs(pack))
        if (vfs::exists(fs::path(d) / tile)) return !smbCopy(dirs_, fs::path(d) / tile);  // not SMB's picture under its name
    return false;
}

// The winner rule (ours, b6-styledupe): 1. a copy in the main data folder (Demo 2.1) wins; 2. else a twin pack that is a
// superset of every official copy wins: every picture of the official style's own (SMB's shared art copied into a folder
// does not count) is in the pack byte for byte, every official theme is in it, and it has more pictures of its own; 3. else
// the official style, whose own copies already merge newest first (v7.25 / v7.8 / 2019, see settings()). Twins add only
// themes with art of their own (extras). A winner lends art only: playStyle keeps the official gameplay.
std::string StyleCatalog::winnerOf(const std::string& entry) const {
    const std::string key = lower(entry);
    if (auto it = winners_.find(key); it != winners_.end()) return it->second.first;
    std::string winner = entry, why;
    std::vector<std::string> twins;
    for (const PackInfo& p : gPacks)
        if (lower(twinOf(p.style)) == key) twins.push_back(p.style);
    const std::vector<fs::path> official = styleFolders(dirs_, entry);
    auto norm = [](const fs::path& p) {
        std::error_code ec;
        std::string s = lower(fs::weakly_canonical(p, ec).lexically_normal().generic_string());
        while (!s.empty() && s.back() == '/') s.pop_back();
        return s;
    };
    const bool inMain = !dirs_.empty() && !official.empty() &&
                        norm(official.front().parent_path().parent_path().parent_path()) == norm(fs::path(dirs_.front()));
    // A folder's own pictures: lower-case name -> path (newest copy first), SMB's shared art copied in left out.
    auto ownFiles = [&](const std::vector<fs::path>& sprites) {
        std::map<std::string, fs::path> out;
        for (const fs::path& d : sprites)
            for (const vfs::Entry& e : vfs::list(d)) {
                if (e.is_directory()) continue;
                const std::string n = lower(e.path().filename().string());
                if (!out.count(n) && !smbCopy(dirs_, e.path(), e.file_size())) out.emplace(n, e.path());
            }
        return out;
    };
    if (twins.empty()) {
        why = "only copy";
    } else if (inMain) {
        why = "the main data folder (Demo 2.1) has it";
    } else {
        std::vector<fs::path> officialSprites;
        for (const fs::path& f : official) officialSprites.push_back(f / "Sprite");
        const std::map<std::string, fs::path> files = ownFiles(officialSprites);  // the official style's own pictures
        for (const std::string& tw : twins) {
            if (const PackInfo* pk = packFor(tw); pk && !pk->mergedInto.empty()) {  // folded in by its pack.json: the official copy wins
                why = tw + " is merged into " + entry + " (pack.json mergedInto)";
                continue;
            }
            std::vector<fs::path> packSprites;
            for (const auto& d : spriteDirs(tw)) packSprites.push_back(fs::path(d));
            const std::map<std::string, fs::path> have = ownFiles(packSprites);
            size_t missing = 0;  // an official picture the pack lacks or has only as SMB's copy
            for (const auto& [n, path] : files) missing += !have.count(n);
            if (missing == 0)  // the names are all there: the pictures must be the same, or the official art would be lost
                for (const auto& [n, path] : files) missing += !sameBytes(path, have.at(n));
            const std::vector<std::string> mine = own(tw);
            size_t lost = 0;
            for (const std::string& t : own(entry)) {
                const std::string to = rename(entry, t);
                lost += find(mine, t).empty() && (to.empty() || find(mine, to).empty());
            }
            if (missing == 0 && lost == 0 && have.size() > files.size()) {
                winner = tw;
                why = "pack " + tw + " has every own picture and theme of the official copies, and more";
                break;
            }
            if (!why.empty()) why += "; ";
            why += tw + " lacks or changes " + std::to_string(missing) + " of " + std::to_string(files.size()) +
                   " official pictures and lacks " + std::to_string(lost) + " themes";
        }
        if (lower(winner) == key) why = "official copies win (" + why + ")";
    }
    winners_[key] = {winner, why};
    static std::set<std::string> logged;  // every viewer has its own catalog: log each pick once
    if (!twins.empty() && logged.insert(key + "|" + lower(winner)).second) {
        std::string losers;
        for (const std::string& tw : twins)
            if (tw != winner) losers += (losers.empty() ? "" : ", ") + tw;
        if (lower(winner) != key) losers += (losers.empty() ? "" : ", ") + entry;
        SDL_Log("Styles: %s -> drawn from %s; merged in: %s (%s)", entry.c_str(), winner.c_str(), losers.c_str(), why.c_str());
    }
    return winner;
}

std::string StyleCatalog::pickReason(const std::string& entry) const {
    winnerOf(entry);
    return winners_[lower(entry)].second;
}

// Merged list of a base style: its own themes, then each add-on theme that has its own art (named "<Theme> (E)"
// when the base already has that name). Add-on slots without art are not listed: they map to a base theme
// (canonical). Ours, on top of the Demo's collapse.
const std::map<std::string, StyleCatalog::Extra>& StyleCatalog::extras(const std::string& base) const {
    auto it = extras_.find(base);
    if (it != extras_.end()) return it->second;
    std::map<std::string, Extra> out;
    std::vector<std::string> merged = own(base);
    // The same theme under its old and new name (the Demo's renames) is one theme: the name already listed wins.
    auto listed = [&](const std::string& t) -> std::string {
        if (std::string hit = find(merged, t); !hit.empty()) return hit;
        if (std::string to = rename(base, t); !to.empty())
            if (std::string hit = find(merged, to); !hit.empty()) return hit;
        for (const std::string& m : merged)
            if (lower(rename(base, m)) == lower(t)) return m;
        return {};
    };
    // A twin pack that won the entry (winnerOf): the official list stays; each winner theme with a tile picture of its own
    // (not SMB's copied in) draws the official theme of that name, or joins the list when the official style lacks it.
    const std::string winner = winnerOf(base);
    if (lower(winner) != lower(base))
        for (const std::string& t : own(winner)) {
            if (!hasOwnArt(winner, t)) continue;
            std::string name = listed(t);
            if (name.empty()) {
                name = t;
                merged.push_back(t);
            }
            out.emplace(lower(name), Extra{winner, t});  // an old-name twin of a theme already taken does not replace it
        }
    for (const auto& [addOn, b] : kAddOns) {
        if (lower(b) != lower(base) || rawSettings(addOn).raw().is_null()) continue;
        for (const std::string& t : own(addOn)) {
            if (!hasArt(addOn, t)) continue;
            const std::string name = find(own(base), t).empty() ? t : t + kExtraTag;
            if (!find(merged, name).empty()) continue;  // two add-ons with the same extra: first wins
            merged.push_back(name);
            out[lower(name)] = {addOn, t};
        }
    }
    // Twins (see kGbTag): SML1GB's themes all join as "<Theme> (Game Boy)"; a twin pack that lost adds only the themes the
    // entry lacks, and only where its tile picture is its own (not SMB's art copied into the pack).
    std::vector<std::string> twins;
    if (lower(twinOf("SML1GB")) == lower(base) && rawSettings("SML1GB").raw().is_object()) twins.push_back("SML1GB");
    for (const PackInfo& p : gPacks)
        if (lower(twinOf(p.style)) == lower(base) && lower(p.style) != lower(winner)) twins.push_back(p.style);
    for (const std::string& tw : twins) {
        const bool gb = lower(tw) == "sml1gb";
        for (const std::string& t : own(tw)) {
            if (!gb) {
                if (!listed(t).empty()) continue;  // the entry has it (fuller art), maybe under its old or new name
                if (!hasOwnArt(tw, t)) continue;
            }
            const std::string name = gb ? t + kGbTag : t;
            if (!find(merged, name).empty()) continue;
            merged.push_back(name);
            out[lower(name)] = {tw, t};
        }
    }
    merged_[base] = merged;
    return extras_.emplace(base, std::move(out)).first->second;
}

std::vector<std::string> StyleCatalog::themes(const std::string& style) const {
    const std::string s = canonical(style, "").style;
    extras(s);
    return merged_[s];
}

bool StyleCatalog::missing(const std::string& style) const {
    std::string s = style.empty() ? "SMB" : style;
    if (std::string b = v3Base(s); !b.empty()) s = b;
    if (lower(s) == "sml2color" && !rawSettings(s).raw().is_object() && rawSettings("SML2DX").raw().is_object()) return false;
    // A pack named by its folder ("SML2 Up-To-Date") rather than its style is installed (b6-styledupe; canonical maps it).
    if (!packFor(s) && !rawSettings(s).raw().is_object())
        for (const PackInfo& p : gPacks)
            if (lower(p.id) == lower(s)) return false;
    return lower(s) != "smb" && baseOf(s).empty() && !rawSettings(s).raw().is_object();
}

StyleCatalog::Pair StyleCatalog::canonical(const std::string& style, const std::string& theme) const {
    std::string s = style.empty() ? "SMB" : style;
    if (std::string b = v3Base(s); !b.empty()) s = b;
    // SML2Color is retired (Anthony, 2026-11-30: the SML2DX pack replaces it). Where it is not installed, a level that names it
    // loads as SML2DX when that is installed (ours; the level keeps its own GameTheme text).
    if (lower(s) == "sml2color" && !rawSettings(s).raw().is_object() && rawSettings("SML2DX").raw().is_object()) s = "SML2DX";
    // A level that names a pack by its folder ("SML2 Up-To-Date") rather than its style ("Super Mario Land 2"): that pack.
    if (!packFor(s) && !rawSettings(s).raw().is_object())
        for (const PackInfo& p : gPacks)
            if (lower(p.id) == lower(s)) { s = p.style; break; }
    // A style no data folder has (a level made with a style pack that is not installed, e.g. neoarc's online packs "Construct
    // SMW", "Construct SMB1", "NSMBDS", "Super Mario Land 2", "SMB2 (GG's Take)"): drawn as the nearest installed built-in
    // style its name points to, else SMB (ours, Beta 6: Anthony "why are all levels just smb1"; the level keeps its own
    // GameTheme). The first keyword found in the lower-case name wins, so the more specific keys come first.
    if (missing(s)) {
        const std::string n = lower(s);
        static const std::pair<const char*, const char*> kNearest[] = {
            {"nsmbu", "NSMBU"}, {"nsmbwii", "NSMBWii"}, {"nsmbw", "NSMBWii"}, {"nsmbr", "NSMBR"}, {"nsmb", "NSMB"},
            {"smb3", "SMB3"}, {"smb 3", "SMB3"}, {"mario bros. 3", "SMB3"}, {"mario bros 3", "SMB3"},
            {"smb2", "SMB2"}, {"smb 2", "SMB2"}, {"mario bros. 2", "SMB2"}, {"mario bros 2", "SMB2"},
            {"super mario land 2", "SML2"}, {"sml2", "SML2"}, {"super mario land", "SML1"}, {"sml1", "SML1"},
            {"smw", "SMW"}, {"mario world", "SMW"}, {"yoshi", "YoshiIsland"}, {"sm64", "SM64"}, {"wonder", "Wonder"},
            {"smb1", "SMB"}, {"smb", "SMB"}};
        std::string to = "SMB";
        for (const auto& [key, style2] : kNearest)
            if (n.find(key) != std::string::npos && rawSettings(style2).raw().is_object()) {
                to = style2;
                break;
            }
        s = to;
    }
    // SML1GB is shown inside SML1 (kGbTag): its theme is SML1's "<Theme> (Game Boy)" (real() draws it from SML1GB again).
    if (lower(s) == "sml1gb")
        if (const std::string b = twinOf(s); !b.empty()) {
            if (theme.empty()) return {b, theme};
            for (const auto& [name, src] : extras(b))
                if (lower(src.addOn) == "sml1gb" && lower(src.theme) == lower(theme)) return {b, find(merged_[b], name)};
            return {b, theme + kGbTag};  // a name SML1GB lacks: real() falls back inside SML1
        }
    // A twin pack ("SMB3 DEMO2", "Super Mario Land 2", ...) opens as its picker entry (b6-styledupe): a theme only the pack has
    // stays the pack's (an extra of the entry); any other theme is the entry's of that name or its Demo rename, drawn by the
    // winner. The level keeps its own GameTheme text (LevelViewer::showMergedStyle saves the original back).
    if (lower(s) != "sml1gb")
        if (const std::string b = twinOf(s); !b.empty()) {
            if (theme.empty()) return {b, theme};
            for (const auto& [name, src] : extras(b))
                if (lower(src.addOn) == lower(s) && lower(src.theme) == lower(theme)) return {b, find(merged_[b], name)};
            if (std::string hit = find(merged_[b], theme); !hit.empty()) return {b, hit};
            if (std::string to = rename(b, theme); !to.empty())
                if (std::string hit = find(merged_[b], to); !hit.empty()) return {b, hit};
            for (const std::string& m : merged_[b])  // the entry lists it under its old name (one theme, extras' dedupe)
                if (lower(rename(b, m)) == lower(theme)) return {b, m};
            return {b, theme};
        }
    if (std::string b = baseOf(s); !b.empty()) {
        const std::string addOn = s;
        if (theme.empty()) return {b, theme};
        for (const auto& [name, src] : extras(b))  // the add-on's own art first
            if (src.addOn == addOn && lower(src.theme) == lower(theme)) return {b, find(merged_[b], name)};
        // A slot without art: the Demo's rename (FUN_0057b710), else the base theme of the same name.
        const std::string to = rename(addOn, theme);
        if (!to.empty()) if (std::string hit = find(merged_[b], to); !hit.empty()) return {b, hit};
        if (std::string hit = find(own(b), theme); !hit.empty()) return {b, hit};
        return {b, theme};
    }
    if (theme.empty()) return {s, theme};
    const std::vector<std::string>& list = own(s);
    if (std::string hit = find(list, theme); !hit.empty()) return {s, hit};
    if (std::string to = rename(s, theme); !to.empty())
        if (std::string hit = find(list, to); !hit.empty()) return {s, hit};
    extras(s);
    if (std::string hit = find(merged_[s], theme); !hit.empty()) return {s, hit};
    // Ours: a style that draws only its own themes maps the others to its closest one (the SM64 style's courses):
    // ThemeSettings "MvrThemeMap" = [[keyword, theme], ...], the first keyword found in the lower-case theme name
    // wins, else "MvrThemeDefault". Styles without these keys are unchanged.
    const nlohmann::json& raw = rawSettings(s).raw();
    if (auto mp = raw.find("MvrThemeMap"); mp != raw.end() && mp->is_array())
        for (const auto& kv : *mp)
            if (kv.is_array() && kv.size() == 2 && kv[0].is_string() && kv[1].is_string() &&
                lower(theme).find(lower(kv[0].get<std::string>())) != std::string::npos)
                if (std::string hit = find(list, kv[1].get<std::string>()); !hit.empty()) return {s, hit};
    if (raw.is_object())
        if (std::string hit = find(list, raw.value("MvrThemeDefault", std::string())); !hit.empty()) return {s, hit};
    return {s, theme};
}

std::string StyleCatalog::fallbackTheme(const std::string& style, const std::string& theme) const {
    const std::vector<std::string> list = themes(style);
    if (list.empty()) return {};
    std::vector<std::string> tries;
    auto addList = [&](const nlohmann::json& j, const std::string& key) {
        if (!j.is_object()) return;
        for (auto it = j.begin(); it != j.end(); ++it)
            if (lower(it.key()) == lower(key) && it->is_array())
                for (const auto& n : *it) if (n.is_string()) tries.push_back(n.get<std::string>());
    };
    const nlohmann::json& perStyle = fallbacks_.contains("styles") && fallbacks_["styles"].is_object() ? fallbacks_["styles"] : nlohmann::json();
    for (auto it = perStyle.begin(); perStyle.is_object() && it != perStyle.end(); ++it)
        if (lower(it.key()) == lower(style)) addList(*it, theme);
    addList(fallbacks_.value("themes", nlohmann::json::object()), theme);  // standard theme names only
    // Anything else (a custom or style-only theme): the style's first, classic theme.
    tries.push_back(rawSettings(style).defaultTheme());
    tries.push_back("Overworld");
    for (const std::string& t : tries)
        if (std::string hit = find(list, t); !hit.empty()) return hit;
    return list.front();
}

StyleCatalog::Pair StyleCatalog::real(const std::string& style, const std::string& theme) const {
    Pair c = canonical(style, theme);
    // A theme the style does not have: the closest one it has (the level keeps its own name).
    if (!c.theme.empty() && find(themes(c.style), c.theme).empty())
        if (std::string fb = fallbackTheme(c.style, c.theme); !fb.empty()) c = canonical(c.style, fb);
    const auto& ex = extras(c.style);
    if (auto it = ex.find(lower(c.theme)); it != ex.end()) return {it->second.addOn, it->second.theme};
    return c;
}

}  // namespace mvr
