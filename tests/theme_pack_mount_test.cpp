// Theme packs, Beta 7 step 3 (game/packs/PackMount.h): installed .mvrpack files mount over the base data in dependency
// order (core first, then what requires it, so the later pack's copy of a file wins), unusable packs stay out, unpacked
// folder packs put their Data/<folder> in front of the same data folder, and an earlier ThemePacks folder wins a duplicate id.
// build/mvr_theme_pack_mount_tests
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include <utility>
#include <vector>

#include "engine/platform/Vfs.h"
#include "engine/assets/StyleCatalog.h"
#include "game/packs/Beta6Data.h"
#include "game/packs/PackMount.h"

namespace fs = std::filesystem;
using namespace mvr::packs;

static int failures = 0;
#define CHECK(c, what) do { if (!(c)) { std::printf("FAIL: %s\n", what); ++failures; } } while (0)

static void writeFile(const fs::path& p, const std::string& text) {
    fs::create_directories(p.parent_path());
    std::ofstream f(p, std::ios::binary | std::ios::trunc);
    f.write(text.data(), static_cast<std::streamsize>(text.size()));
}

static void put(std::string& s, uint64_t v, int n) {
    for (int i = 0; i < n; ++i) s.push_back(static_cast<char>((v >> (8 * i)) & 0xFF));
}

// MVRPACK1, stored entries (tools/make_pack.py layout).
static void writePak(const fs::path& p, const std::vector<std::pair<std::string, std::string>>& files) {
    std::string out, index;
    put(index, files.size(), 4);
    for (const auto& [path, content] : files) {
        // "@link:<path>" = a link entry (method 2): the bytes are the target path in an earlier pack.
        const bool link = content.rfind("@link:", 0) == 0;
        const std::string data = link ? content.substr(6) : content;
        const uint64_t off = out.size();
        out += data;
        put(index, path.size(), 2);
        index += path;
        put(index, off, 8);
        put(index, data.size(), 8);
        put(index, link ? 0 : data.size(), 8);
        index.push_back(static_cast<char>(link ? 2 : 0));
    }
    const uint64_t indexOff = out.size();
    out += index;
    put(out, 0, 8);
    put(out, indexOff, 8);
    put(out, index.size(), 8);
    out += "MVRPACK1";
    writeFile(p, out);
}

static std::string manifest(const std::string& id, const std::string& extra = "") {
    return "{\"format\":1,\"id\":\"" + id + "\"" + extra + "}";
}

int main(int argc, char** argv) {
    const fs::path base = fs::temp_directory_path() / "mvr_theme_pack_mount_test";
    std::error_code ec;
    fs::remove_all(base, ec);
    const fs::path packsDir = base / "ThemePacks";
    const fs::path userPacks = base / "user" / "ThemePacks";

    // "Aaa" requires "Zcore" (a core pack) and sorts first by id: it must still mount after it, so its a.txt wins.
    writePak(packsDir / "Aaa.mvrpack", {{"ThemePacks/Aaa/pack.json", manifest("Aaa", ",\"requires\":[\"Zcore\"]")},
                                        {"Data/Shared/a.txt", "from Aaa"},
                                        {"Data/StyleA/Resources/GameThemes/StyleA/ThemeSettings.json", "{}"},
                                        {"Data/StyleA/Resources/GameThemes/StyleA/Sound/Coin.wav", "@link:Data/Shared/core.txt"},
                                        {"Data/StyleA/Resources/GameThemes/StyleA/Sound/Gone.wav", "@link:Data/Shared/nothing.txt"}});
    writePak(packsDir / "Zcore.pak", {{"ThemePacks/Zcore/pack.json", manifest("Zcore", ",\"kind\":\"core\"")},
                                      {"Data/Shared/a.txt", "from Zcore"},
                                      {"Data/Shared/core.txt", "core only"}});
    // Not usable: needs a newer game, and needs a pack that is not installed.
    writePak(packsDir / "Future.mvrpack", {{"ThemePacks/Future/pack.json", manifest("Future", ",\"gameVersion\":\"9.0\"")},
                                           {"Data/Shared/future.txt", "x"}});
    writePak(packsDir / "Orphan.mvrpack", {{"ThemePacks/Orphan/pack.json", manifest("Orphan", ",\"requires\":[\"Nope\"]")},
                                           {"Data/Shared/orphan.txt", "x"}});
    // An unpacked folder pack with its own copy of Data/v7.8, and a legacy Data/Styles pack.
    writeFile(packsDir / "Loose" / "pack.json", manifest("Loose"));
    writeFile(packsDir / "Loose" / "Data" / "v7.8" / "Resources" / "x.txt", "loose");
    writeFile(packsDir / "OldFan" / "ThemeSettings.json", "{}");
    // The same id in the second (user) folder: the first folder wins.
    writePak(userPacks / "Zcore.mvrpack", {{"ThemePacks/Zcore/pack.json", manifest("Zcore", ",\"kind\":\"core\",\"version\":\"9\"")},
                                           {"Data/Shared/a.txt", "from user Zcore"}});

    // Order alone.
    {
        std::vector<Installed> v(3);
        v[0].manifest.id = "B";
        v[0].manifest.needs = {"C"};
        v[1].manifest.id = "C";
        v[2].manifest.id = "A";
        v[2].manifest.kind = Kind::Core;
        const auto order = mountOrder(v);
        CHECK(order.size() == 3 && order[0]->manifest.id == "A" && order[1]->manifest.id == "C" && order[2]->manifest.id == "B",
              "mountOrder: core first, requirement before its user");
    }

    ScanOptions opt;
    opt.gameVersion = "1.0 Beta 7";
    const auto src = base / "templates";
    writePak(src / "Ink.mvrpack", {{"ThemePacks/Ink/pack.json", manifest("Ink")},
                                    {"Data/Styles/Ink/ThemeSettings.json", "{}"}});
    const auto templates = scan(src, opt);
    std::string error;
    CHECK(templates.size() == 1 && copyStyle(templates.front(), nullptr, packsDir, error) == "My Ink",
          "create a loose copy before launch");
    const MountResult r = mountInstalled({packsDir, userPacks, base / "missing"}, base, opt);
    for (const Installed& p : r.packs)
        std::printf("  %-16s %-8s %s %s\n", p.path.filename().string().c_str(), kindName(p.manifest.kind), statusName(p.status),
                    p.problem.c_str());
    std::string ids;
    for (const std::string& id : r.mountedIds) ids += id + " ";
    std::printf("  mounted: %s\n", ids.c_str());

    CHECK(r.mountedIds.size() == 5, "OldFan, My Ink, Zcore, Aaa, Loose joined");
    CHECK(ids.find("Zcore") < ids.find("Aaa"), "core mounted before the pack that requires it");
    std::string text;
    CHECK(mvr::vfs::readText(base / "Data" / "Shared" / "a.txt", text) && text == "from Aaa", "later pack's file wins");
    CHECK(mvr::vfs::readText(base / "Data" / "Shared" / "core.txt", text) && text == "core only", "core file readable");
    CHECK(mvr::vfs::isDir(base / "Data" / "StyleA" / "Resources" / "GameThemes"), "pack folders listed through vfs");
    const fs::path snd = base / "Data" / "StyleA" / "Resources" / "GameThemes" / "StyleA" / "Sound";
    CHECK(mvr::vfs::readText(snd / "Coin.wav", text) && text == "core only", "link entry reads the core file's bytes");
    CHECK(mvr::vfs::isDir(snd) && mvr::vfs::fileSize(snd / "Coin.wav") == 9, "link: folder exists, real size");
    CHECK(mvr::vfs::list(snd).size() == 1, "link listed in its folder; the dangling link is not");
    CHECK(!mvr::vfs::exists(snd / "Gone.wav") && mvr::vfs::missingLinks() == 1, "dangling link left out and counted");
    CHECK(!mvr::vfs::exists(base / "Data" / "Shared" / "future.txt"), "newer-game pack not mounted");
    CHECK(!mvr::vfs::exists(base / "Data" / "Shared" / "orphan.txt"), "pack with a missing requirement not mounted");
    CHECK(mvr::vfs::addonCount() == 1, "two packs mounted (the first counts as the main one)");

    bool userDup = false;
    for (const Installed& p : r.packs)
        if (p.path.parent_path() == userPacks && p.status == Status::Duplicate) userDup = true;
    CHECK(userDup, "same id in the user folder is a duplicate");
    CHECK(r.legacyDirs.size() == 1 && r.legacyDirs[0] == packsDir, "legacy folder handed to the style catalog");
    CHECK(r.folderPacks.size() == 1 && r.folderPacks[0].filename() == "Loose", "folder pack noted");
    CHECK(lastMount().mountedIds == r.mountedIds, "lastMount");

    const std::vector<std::string> dirs = {(base / "Data" / "Demo 2.1").string(), (base / "Data" / "v7.8").string()};
    const std::vector<std::string> with = withFolderPacks(dirs, base.string(), r.folderPacks);
    mvr::StyleCatalog catalog;
    catalog.setDataDirs(with);
    CHECK(mvr::StyleCatalog::packFor("My Ink") != nullptr, "custom copy is visible to the style picker after launch");
    CHECK(with.size() == 3 && fs::path(with[1]) == packsDir / "Loose" / "Data" / "v7.8" && with[2] == dirs[1],
          "folder pack's Data/v7.8 goes in front of Data/v7.8");
    CHECK(withFolderPacks(dirs, base.string(), {}) == dirs, "no folder packs: unchanged");

    // Upgrading from Beta 6 (game/packs/Beta6Data.h): an old exe with Data/ beside the game, or in a sibling
    // "Multiverse Revival*" folder, is found; the running exe, add-ons, packs without Data/ and other folders are not.
    {
        const fs::path root = base / "b6";
        const fs::path game = root / "Multiverse Revival Beta 7";
        writePak(game / "MultiverseRevival.exe", {{"Ours/x.txt", "new"}});  // the running game: skipped
        writePak(game / "MultiverseRevival.Wonder.pak", {{"Data/Wonder/w.txt", "w"}});  // an add-on: never
        writePak(game / "MultiverseRevival-Beta6.exe", {{"Ours/o.txt", "old ours"}, {"Data/SMB3/s.txt", "old smb3"},
                                                        {"Data/Shared/a.txt", "old a"}, {"Data/LooseDir/l.txt", "old loose"}});
        writePak(game / "MultiverseRevival.running-20261216.exe", {{"Data/X/x.txt", "x"}});  // ship.ps1's moved-aside copy
        writeFile(base / "Data" / "LooseDir" / "l.txt", "loose on disk");  // a Data/<X> folder the game has loose
        writePak(game / "MultiverseRevivalNoData.exe", {{"Ours/o.txt", "only ours"}});
        writeFile(game / "MultiverseRevivalPlain.exe", "not a pack");
        writePak(root / "Multiverse Revival Beta 6" / "MultiverseRevival.exe", {{"Data/SMW/w.txt", "old smw"}});
        writePak(root / "Other Game" / "MultiverseRevival.exe", {{"Data/X/x.txt", "x"}});
        CHECK(hasOldData(game / "MultiverseRevival-Beta6.exe") && !hasOldData(game / "MultiverseRevivalNoData.exe") &&
                  !hasOldData(game / "MultiverseRevivalPlain.exe"), "hasOldData reads the index");
        const std::vector<fs::path> found = findBeta6Data(game, {(game / "MultiverseRevival.exe").string()});
        CHECK(found.size() == 2, "two Beta 6 data files found");
        CHECK(found.size() == 2 && found[0].filename() == "MultiverseRevival-Beta6.exe" &&
                  found[1].parent_path().filename() == "Multiverse Revival Beta 6", "the game folder's own first, then the sibling");
        // onlyPrefix: its Data/ joins, its Ours/ never does.
        CHECK(mvr::vfs::mount(game / "MultiverseRevival-Beta6.exe", base, "Data/"), "Beta 6 exe mounts with Data/ only");
        std::string t;
        CHECK(mvr::vfs::readText(base / "Data" / "SMB3" / "s.txt", t) && t == "old smb3", "its Data/ file reads");
        CHECK(!mvr::vfs::exists(base / "Ours" / "o.txt"), "its Ours/ stays out");
        CHECK(mvr::vfs::readText(base / "Data" / "Shared" / "a.txt", t) && t == "from Aaa", "fill-only: an earlier pack's file wins");
        CHECK(mvr::vfs::readText(base / "Data" / "LooseDir" / "l.txt", t) && t == "loose on disk", "fill-only: a loose Data folder wins");
    }

    const auto incoming = base / "imports";
    const auto custom = base / "original" / "Paint";
    writeFile(custom / "ThemeSettings.json", R"({"DefaultTheme":"Ground","ThemeVersion":2})");
    writeFile(custom / "Sprite" / "Tile.png", "art");
    writeFile(custom / "Sprite" / "extra.exe", "skip");
    CHECK(importStyle(custom / "ThemeSettings.json", incoming, error) == "Paint", "legacy JSON style imports");
    CHECK(importStyle(custom / "ThemeSettings.json", incoming, error) == "Paint 2", "import never overwrites");
    CHECK(fs::exists(incoming / "Paint/Sprite/Tile.png") && !fs::exists(incoming / "Paint/Sprite/extra.exe") &&
          fs::exists(custom / "Sprite/Tile.png"), "copy only style data and leave source intact");
    writeFile(custom / "ThemeSettings.json", "corrupt");
    CHECK(importStyle(custom / "ThemeSettings.json", incoming, error).empty() && !fs::exists(incoming / "Paint 3"),
          "reject invalid settings before exposing a style");
    const auto mixed = base / "original" / "MixedCase";
    writeFile(mixed / "THEMESETTINGS.JSON", R"({"Theme":"MixedCase"})");
    writeFile(mixed / "ThemeSettings.sfmb_theme", "ignored");
    CHECK(importStyle(mixed / "THEMESETTINGS.JSON", incoming, error) == "MixedCase" &&
          fs::exists(incoming / "MixedCase/ThemeSettings.json") &&
          !fs::exists(incoming / "MixedCase/ThemeSettings.sfmb_theme"),
          "import canonicalizes only the chosen settings file for case-sensitive devices");
    mvr::StyleCatalog::addPackDir(incoming.string());
    for (int i = 1; i < argc; ++i) {
        const fs::path original = argv[i];
        const auto id = importStyle(original, incoming, error);
        std::printf("Import %s -> %s %s\n", argv[i], id.c_str(), error.c_str());
        CHECK(!id.empty(), "real original settings accepted");
        if (id.empty()) continue;
        catalog.rescan();
        const auto themes = catalog.themes(id);
        const auto sprites = catalog.spriteDirs(id);
        std::printf("%s: %zu themes, %zu sprite directories\n", id.c_str(), themes.size(), sprites.size());
        CHECK(mvr::StyleCatalog::packFor(id) && !themes.empty() && !sprites.empty(), "editor catalog finds imported style");
        mvr::ThemeSettings before;
        before.load(original.parent_path().string());
        CHECK(before.raw() == catalog.settings(id).raw(), "original settings survived import");
    }
    if (failures == 0) std::printf("theme pack mount tests passed\n");
    return failures == 0 ? 0 : 1;
}
