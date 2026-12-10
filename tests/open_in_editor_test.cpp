// Open in Editor (1.0, ours): a level that is not the player's own opens as a new MyLevels copy "<name> (copy)" carrying the
// hidden MvrCopiedFrom mark; the source file is never written; the design fingerprint ignores name / author / theme / music /
// placement order but sees a moved block (docs/server_protocol.md section 6). No window, temp folders only.
// Run: build/mvr_open_in_editor_tests   (exit code 0 = all passed)
#define SDL_MAIN_HANDLED
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>
#include <nlohmann/json.hpp>
#include "engine/assets/Level.h"
#include "engine/assets/LevelWriter.h"
#include "game/levels/DesignFingerprint.h"
#include "game/levels/LevelLibrary.h"
#include "game/states/MyLevelsScreen.h"
#include "game/levels/ImportOld.h"

using namespace mvr;
namespace fs = std::filesystem;
using nlohmann::json;

static int failures = 0;
#define CHECK(cond, msg)                                                                         \
    do {                                                                                         \
        if (!(cond)) { std::printf("FAIL: %s (%s:%d)\n", msg, __FILE__, __LINE__); ++failures; } \
        else std::printf("ok:   %s\n", msg);                                                     \
    } while (0)

static std::string bytes(const fs::path& p) {
    std::ifstream f(p, std::ios::binary);
    return {std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>()};
}

// A one-page stage: a floor, one ? block, two enemies, a coin.
static json sample(int blockX = 5) {
    std::vector<uint16_t> tiles(16 * 16, 0);
    for (int x = 0; x < 16; ++x) tiles[static_cast<size_t>(15 * 16 + x)] = 1;
    tiles[static_cast<size_t>(10 * 16 + blockX)] = 7;
    json j;
    j["Version"] = "Neoarc's Mario Map v2.4";
    j["Title"] = "World 1-1";
    j["Creator"] = "neoarc";
    j["GameTheme"] = "SMB";
    j["Theme"] = "Overworld";
    j["BGM"] = "Overworld";
    j["MaxPage"] = 1;
    j["MaxVerticalPage"] = 1;
    j["TileData"] = encodeTileData16(tiles);
    j["Enemy"] = json::array({{{"Type", 3001}, {"X", 160.0}, {"Y", 224.0}}, {{"Type", 3002}, {"X", 200.0}, {"Y", 224.0}}});
    j["Item"] = json::array({{{"Type", 1}, {"X", 96.0}, {"Y", 128.0}}});
    return j;
}

int main(int, char**) {
    const fs::path root = fs::temp_directory_path() / "mvr_open_in_editor_test";
    std::error_code ec;
    fs::remove_all(root, ec);
    const fs::path official = root / "Data" / "Demo 2.1" / "Levels";
    const fs::path my = root / "MyLevels";
    fs::create_directories(official);
    fs::create_directories(my);

    // --- fingerprint ---
    {
        const json a = sample();
        const std::string fa = design::fingerprint(a);
        CHECK(fa.size() == 16, "fingerprint is 16 hex digits");
        json renamed = a;
        renamed["Title"] = "My great level";
        renamed["Creator"] = "Anthony";
        renamed["Comment"] = "hi";
        CHECK(design::fingerprint(renamed) == fa, "renaming / another author keeps the fingerprint");
        json themed = a;
        themed["GameTheme"] = "SMW";
        themed["Theme"] = "Underground";
        themed["BGM"] = "Castle";
        CHECK(design::fingerprint(themed) == fa, "another style / theme / music keeps the fingerprint");
        json reordered = a;
        std::swap(reordered["Enemy"][0], reordered["Enemy"][1]);
        CHECK(design::fingerprint(reordered) == fa, "placement order does not count");
        CHECK(design::fingerprint(sample(6)) != fa, "moving one block changes the fingerprint");
        json moved = a;
        moved["Enemy"][0]["X"] = 176.0;
        CHECK(design::fingerprint(moved) != fa, "moving one enemy changes the fingerprint");
        json marked = a;
        design::markCopy(marked, "official:x", a);
        CHECK(design::fingerprint(marked) == fa, "the MvrCopiedFrom mark itself is not part of the design");
    }

    // --- an official level opens as a marked MyLevels copy; the source file is unchanged ---
    const fs::path src = official / "1-1.sfmb_map";
    saveLevel(levelFromJson(sample(), src.string()), src.string());
    const std::string before = bytes(src);
    const json srcJson = loadLevel(src.string()).raw;
    CHECK(!isInFolder(src.string(), my.string()), "an official level is not in MyLevels");

    const FileResult c1 = copyForEditing(src.string(), my.string(), "official:Demo 2.1/Levels/1-1.sfmb_map");
    CHECK(c1.ok && fs::path(c1.path).filename() == "1-1 (copy).mmr", "the copy is named \"<name> (copy)\" (an .mmr, #122)");
    CHECK(isInFolder(c1.path, my.string()), "the copy is in MyLevels (it opens itself next time)");
    CHECK(bytes(src) == before, "the official file is unchanged");
    const FileResult c2 = copyForEditing(src.string(), my.string(), "official:Demo 2.1/Levels/1-1.sfmb_map");
    CHECK(c2.ok && fs::path(c2.path).filename() == "1-1 (copy 2).mmr", "a second copy is \"(copy 2)\"");

    {
        const Level copy = loadLevel(c1.path);
        CHECK(design::isCopy(copy.raw), "the copy carries MvrCopiedFrom");
        const json& m = copy.raw[design::kCopiedFromKey];
        CHECK(m.value("source", std::string()) == "official:Demo 2.1/Levels/1-1.sfmb_map", "source = the official path");
        CHECK(m.value("title", std::string()) == "World 1-1" && m.value("creator", std::string()) == "neoarc",
              "title and creator of the source are stored");
        CHECK(m.value("fingerprint", std::string()) == design::fingerprint(srcJson), "the source's fingerprint is stored");
        CHECK(design::fingerprint(copy.raw) == design::fingerprint(srcJson), "the unchanged copy has the same design");

        // Save + load (as the editor does): the mark survives, also after a rename and a theme change.
        Level edited = copy;
        edited.raw["Title"] = "Renamed";
        edited.raw["GameTheme"] = "SMW";
        const fs::path again = my / "Renamed.sfmb_map";
        saveLevel(edited, again.string());
        const Level back = loadLevel(again.string());
        CHECK(design::isCopy(back.raw) && back.raw[design::kCopiedFromKey] == m, "MvrCopiedFrom survives save + load unchanged");
        CHECK(design::fingerprint(back.raw) == design::fingerprint(srcJson), "renamed + re-themed copy keeps the fingerprint");

        // A copy of the copy still points at the official level.
        const FileResult c3 = copyForEditing(again.string(), my.string(), "official:somewhere-else");
        const Level cc = loadLevel(c3.path);
        CHECK(c3.ok && cc.raw[design::kCopiedFromKey].value("source", std::string()) == "official:Demo 2.1/Levels/1-1.sfmb_map",
              "a copy of a copy keeps the first source");
    }

    // --- a downloaded level: online source id and a title fallback ---
    {
        fs::create_directories(my / "Downloaded");
        json noTitle = sample();
        noTitle.erase("Title");
        const fs::path dl = my / "Downloaded" / "Cool Level [abc123].sfmb_map";
        saveLevel(levelFromJson(noTitle, dl.string()), dl.string());
        CHECK(!isInFolder(dl.string(), my.string()), "MyLevels/Downloaded is not the player's own folder");
        const FileResult d = copyForEditing(dl.string(), my.string(), "online:abc123");
        const Level dc = loadLevel(d.path);
        CHECK(d.ok && dc.raw[design::kCopiedFromKey].value("source", std::string()) == "online:abc123", "online source id kept");
        CHECK(!dc.raw[design::kCopiedFromKey].value("title", std::string()).empty(), "a level with no Title is credited by its file name");
    }

    // --- MY LEVELS screen (no window): New card first, own levels only, Edit / Play / Duplicate / Delete (asks, default No) ---
    {
        MyLevelsScreen s;
        s.open(my.string());
        const size_t n = s.levelCount();
        CHECK(n >= 4, "MY LEVELS lists the player's levels (copies included, Downloaded not)");
        UiInput confirm, right, down, cancel;
        confirm.confirm = true;
        right.right = true;
        down.down = true;
        cancel.cancel = true;
        CHECK(s.update(confirm) == MyLevelsScreen::Action::NewLevel, "the first card is + New level");
        CHECK(s.newLevelName() == "New level 1", "a free New level name");
        s.update(right);
        CHECK(s.update(confirm) == MyLevelsScreen::Action::None, "Confirm on a level opens its buttons");
        CHECK(s.update(confirm) == MyLevelsScreen::Action::Edit && isInFolder(s.chosenPath(), my.string()), "Edit is the default button");
        s.open(my.string(), s.chosenPath());
        s.update(confirm);
        s.update(right);
        CHECK(s.update(confirm) == MyLevelsScreen::Action::Play, "Play is next to Edit");
        s.open(my.string(), s.chosenPath());
        s.update(confirm);
        s.update(down);  // Edit -> Duplicate
        s.update(confirm);
        CHECK(s.levelCount() == n + 1, "Duplicate adds a level");
        s.update(right);
        s.update(right);    // Duplicate -> Rename -> Delete
        s.update(confirm);  // asks
        s.update(confirm);  // the default answer is No
        CHECK(s.levelCount() == n + 1, "Delete asks first and No keeps the level");
        s.update(confirm);  // Delete again (the focus stays on it)
        s.update(right);    // -> Yes
        s.update(confirm);
        CHECK(s.levelCount() == n, "Yes deletes it (to MyLevels/.trash)");
        CHECK(s.update(cancel) == MyLevelsScreen::Action::Back, "Back leaves MY LEVELS");
    }

    // --- Import from an older version (B3d): own levels + downloads copied, shipped / packs / backups / repeats skipped,
    //     the old install untouched ---
    {
        const fs::path old = root / "Old Demo 2.1";
        const fs::path oldMap = old / "Resources" / "Map";
        fs::create_directories(oldMap / "Download");
        fs::create_directories(oldMap / "Classic");
        fs::create_directories(oldMap / ".AutoSave");
        fs::create_directories(old / "UserData");
        const fs::path ours = root / "Data" / "Demo 2.1";  // our data folder: it ships "1-1.sfmb_map"
        fs::create_directories(ours / "Resources" / "Map");
        saveLevel(levelFromJson(sample(), ""), (ours / "Resources" / "Map" / "1-1.sfmb_map").string());
        saveLevel(levelFromJson(sample(3), ""), (oldMap / "My castle.sfmb_map").string());
        saveLevel(levelFromJson(sample(4), ""), (oldMap / "1-1.sfmb_map").string());  // shipped name: skipped
        saveLevel(levelFromJson(sample(7), ""), (oldMap / "Download" / "Cool Level [xyz789].sfmb_map").string());
        saveLevel(levelFromJson(sample(8), ""), (oldMap / "Classic" / "Pack 1.sfmb_map").string());   // a pack: skipped
        saveLevel(levelFromJson(sample(9), ""), (oldMap / ".AutoSave" / "auto.sfmb_map").string());   // backup: skipped
        { std::ofstream(old / "UserData" / "Config.json") << "{\"DiscordToken\":\"secret\"}"; }       // never imported
        auto snapshot = [&] {
            std::string s;
            for (const auto& e : fs::recursive_directory_iterator(old))
                if (e.is_regular_file()) s += e.path().string() + "=" + bytes(e.path()) + "\n";
            return s;
        };
        const std::string before = snapshot();
        const fs::path myImp = root / "MyLevelsImport";
        CHECK(importold::findRoot((old / "Mario.exe").string()) == old.string() && importold::findRoot((oldMap / "Download").string()) == old.string(),
              "the old install is found from its Mario.exe or a folder inside it");
        const importold::Result r1 = importold::importLevels(old.string(), myImp.string(), {ours.string()});
        CHECK(r1.levels == 1 && r1.downloaded == 1 && r1.builtIn == 1 && fs::exists(myImp / "My castle.sfmb_map") &&
                  fs::exists(myImp / "Downloaded" / "Cool Level [xyz789].sfmb_map") && !fs::exists(myImp / "1-1.sfmb_map") &&
                  !fs::exists(myImp / "Pack 1.sfmb_map") && !fs::exists(myImp / "auto.sfmb_map") && !fs::exists(myImp / "Config.json"),
              "import copies own levels and downloads; skips shipped levels, packs, backups and UserData");
        const importold::Result r2 = importold::importLevels(old.string(), myImp.string(), {ours.string()});
        CHECK(r2.levels == 0 && r2.downloaded == 0 && r2.already == 2, "importing again copies nothing (already here)");
        CHECK(snapshot() == before, "the old install is never changed");
    }

    fs::remove_all(root, ec);
    if (failures) std::printf("%d FAILED\n", failures);
    else std::printf("all passed\n");
    return failures ? 1 : 0;
}
