// LEVELS hub checks: level lists and groups, search / filter / sort, rename / duplicate / delete, "Edit a copy", the
// meta cache, the offline stage service and the hub's own flow (no window).
// Run: build/mvr_levels_tests [game data folder ...]   (exit code 0 = all passed)
// With real data folders it also times the scan + metadata of every level (the 600+ level case).
#define SDL_MAIN_HANDLED
#include <SDL.h>
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <memory>
#include <filesystem>
#include <fstream>
#include <miniz.h>
#include "engine/assets/Level.h"
#include "engine/assets/LevelWriter.h"
#include "engine/assets/StyleCatalog.h"
#include "game/levels/LevelLibrary.h"
#include "game/levels/LevelThumbnails.h"
#include "engine/platform/FileDialog.h"
#include "game/levels/OnlineStageService.h"
#include "game/levels/PackImport.h"
#include "game/levels/PlayModes.h"
#include "game/levels/StageRecords.h"
#include "game/levels/StageService.h"
#include "game/states/LevelsHub.h"

using namespace mvr;
namespace fs = std::filesystem;

static int failures = 0;
#define CHECK(cond, msg)                                                                         \
    do {                                                                                         \
        if (!(cond)) { std::printf("FAIL: %s (%s:%d)\n", msg, __FILE__, __LINE__); ++failures; } \
        else std::printf("ok:   %s\n", msg);                                                     \
    } while (0)

static UiInput press(bool UiInput::*key) {
    UiInput in;
    in.*key = true;
    return in;
}

static std::string readAll(const fs::path& p) {
    std::string s;
    if (FILE* f = std::fopen(p.string().c_str(), "rb")) {
        char buf[4096];
        size_t n;
        while ((n = std::fread(buf, 1, sizeof buf, f)) > 0) s.append(buf, n);
        std::fclose(f);
    }
    return s;
}

int main(int argc, char** argv) {
    const fs::path root = fs::temp_directory_path() / ("mvr_levels_test_" + std::to_string(SDL_GetTicks64() ^ static_cast<uint64_t>(std::time(nullptr))));
    fs::remove_all(root);
    const fs::path mock = root / "MyLevels" / ".online_mock";
    const fs::path my = root / "MyLevels";
    const fs::path data = root / "Fake Data";

    // --- offline stage service ---
    CHECK(MockStageService::seed(mock.string()), "Mock service seeds its folder");
    CHECK(fs::exists(mock / "index.json") && fs::exists(mock / "Coin Heaven.sfmb_map"), "Seeded index.json and level files");
    MockStageService svc(mock.string());
    std::vector<StageMeta> stages;
    std::string err;
    CHECK(svc.fetchList(stages, err) && stages.size() == 8, "fetchList returns the 8 sample stages");
    CHECK(stages[0].id.size() == 20, "Stage IDs are 20 characters like the original's uids");
    {
        const auto byLikes = queryStages(stages, "", "", "", {StageSortKey::Likes, true});
        CHECK(stages[byLikes[0]].title == "Coin Heaven", "Likes- puts the most liked first");
        const auto newest = queryStages(stages, "", "", "", {});
        CHECK(stages[newest[0]].title == "Tiny Trial", "Default sort is Uploaded time- (newest first)");
        CHECK(stageSortLabel({}) == "Uploaded time-", "Sort label uses the original wording");
        StageSort s;
        for (int i = 0; i < 10; ++i) s = stepStageSort(s, 1);
        CHECK(s.key == StageSortKey::UploadedTime && s.descending, "Ten sort options, wrapping");
        CHECK(queryStages(stages, "", "speedy", "", {}).size() == 2, "Creator search is case-insensitive");
        CHECK(queryStages(stages, "", "", "SMB3", {}).size() == 2, "Style filter");
        CHECK(queryStages(stages, "speedrun", "", "", {}).size() == 2, "Title search also matches tags");
        const auto clear = queryStages(stages, "", "", "", {StageSortKey::ClearRate, false});
        CHECK(clearRate(stages[clear.front()]) <= clearRate(stages[clear.back()]), "Clear rate+ sorts ascending");
    }
    const StageMeta coin = *std::find_if(stages.begin(), stages.end(), [](const StageMeta& s) { return s.title == "Coin Heaven"; });
    std::string got;
    CHECK(svc.download(coin, (my / "Downloaded").string(), got, err), "Download works");
    CHECK(got == downloadedPath((my / "Downloaded").string(), coin) && fs::exists(got), "Downloaded to MyLevels/Downloaded/<Title> [<ID>]");
    int likes = 0;
    double rating = 0;
    CHECK(svc.like(coin, likes, err) && likes == coin.likes + 1, "Like adds one");
    CHECK(svc.rate(coin, 1, rating, err) && rating < coin.rating, "Rate changes the average");
    CHECK(!svc.rate(coin, 6, rating, err), "Rating outside 1..5 is refused");
    svc.fetchList(stages, err);
    const StageMeta& coin2 = *std::find_if(stages.begin(), stages.end(), [](const StageMeta& s) { return s.title == "Coin Heaven"; });
    CHECK(coin2.likes == coin.likes + 1 && coin2.downloads == coin.downloads + 1, "Like and download counts are saved");

    // --- a fake game data folder: two packs + a single stage, from the mock's levels ---
    fs::create_directories(data / "Resources" / "Map" / "PackA");
    fs::create_directories(data / "Resources" / "Map" / "PackB");
    fs::copy_file(mock / "Goomba Gardens.sfmb_map", data / "Resources" / "Map" / "PackA" / "1-1 Gardens.sfmb_map");
    fs::copy_file(mock / "Koopa Keep.sfmb_map", data / "Resources" / "Map" / "PackA" / "1-2 Keep.sfmb_map");
    fs::copy_file(mock / "Brick Bridge Dash.sfmb_map", data / "Resources" / "Map" / "PackB" / "Bridge.sfmb_map");
    fs::copy_file(mock / "Snowy Steps.sfmb_map", data / "Resources" / "Map" / "Lonely.sfmb_map");
    std::vector<LevelInfo> game = scanGameLevels({data.string()});
    CHECK(game.size() == 4, "Game levels: every file under Resources/Map");
    CHECK(distinctGroups(game).size() == 3, "Grouped by pack (2 packs + single stages)");
    CHECK(game[0].group == "Fake Data / PackA", "Group label = data folder / pack");
    CHECK(std::any_of(game.begin(), game.end(), [](const LevelInfo& l) { return l.group == "Fake Data / Single stages"; }),
          "Files straight in Map/ are single stages");
    for (LevelInfo& lv : game) loadMeta(lv);
    CHECK(game[0].creator == "RevivalTeam" && game[0].style == "SMB" && game[0].pagesW == 8, "loadMeta reads creator, style, size");
    {
        const auto dir = root / "Dropped";
        const auto file = (root / "Archive.sfmb_map").string();
        Level old = loadLevel(game[0].path);
        old.raw["GameTheme"] = "SMA4Atlantis";
        old.raw["SubStage"] = nlohmann::json::array({{{"GameTheme","SMA4Atlantis"},{"Theme","AirShipInside"}},{{"GameTheme","SMB"}}});
        saveLevel(old, file);
        const auto target = root / "ImportData" / "Resources" / "GameThemes" / "SMA4";
        fs::create_directories(target);
        std::ofstream(target / "ThemeSettings.json") << R"({"Name":"SMA4","Theme":[{"Name":"AirShip"}]})";
        fs::create_directories(root / "ImportData" / "Resources" / "GameThemes" / "SMB");
        LevelsHub hub(dir.string(), {(root / "ImportData").string()}, std::make_unique<MockStageService>(mock.string()));
        hub.openMine("");
        hub.filter().title = "old search";
        hub.importFiles({file, file});
        CHECK(hub.shownCount() == 2 && !hub.popupOpen(), "Batch drop numbers collisions and clears stale search");
        hub.importFiles({file});
        CHECK(hub.popupOpen() && hub.focusedLevel(), "Single drop goes straight to actions");
        const auto before = hub.focusedLevel()->path;
        hub.setPackHooks([](const auto&, const auto&) -> std::optional<LevelsHub::PackOffer> { return std::nullopt; }, nullptr);
        hub.update(press(&UiInput::confirm));
        CHECK(hub.popupOpen(), "Missing style asks first");
        CHECK(!saveStyleCopy(before, dir.string(), "Unknown").ok, "Unsupported styles cannot be guessed");
        CHECK(loadLevel(before).gameTheme == "SMA4Atlantis", "Original remains untouched before consent");
        hub.update(press(&UiInput::confirm));
        CHECK(hub.shownCount() == 4 && hub.popupOpen() && hub.focusedLevel() && hub.focusedLevel()->path != before,
              "Confirm saves an adapted copy and opens its actions");
        auto copy = saveStyleCopy(before, dir.string(), "SMA4Atlantis");
        CHECK(copy.ok && copy.path != before, "A substitute always gets a separate path");
        if (copy.ok) {
            const auto converted = loadLevel(copy.path);
            CHECK(converted.gameTheme == "SMA4" && converted.raw.at("SubStage")[0].at("Theme") == "InsideAirship" &&
                  converted.raw.at("SubStage")[1].at("GameTheme") == "SMB", "Only matching areas change");
            CHECK(loadLevel(before).gameTheme == "SMA4Atlantis", "Substitution leaves imported file untouched");
        }
    }
    CHECK(matchesFileFilter("A.mmr", mmrFileFilter()) && !matchesFileFilter("A.txt", mmrFileFilter()) &&
          matchesFileFilter("A.sfmb_map", classicFileFilter()) && !matchesFileFilter("A.mmr", classicFileFilter()) &&
          matchesFileFilter("A.map", oldMapFileFilter()) && !matchesFileFilter("A.sfmb_map", oldMapFileFilter()), "Export dialogs list their own kind of file");
    // #78: stage packs as .zip, and the file picker's own check of the file names (Android's picker shows every file).
    {
        const auto bytes = [](const fs::path& p) { return readAll(p); };
        const std::string a = bytes(mock / "Goomba Gardens.sfmb_map"), b = bytes(mock / "Koopa Keep.sfmb_map");
        const auto zip = [&](const char* file, const std::vector<std::pair<std::string, std::string>>& entries) {
            const std::string path = (root / file).string();
            mz_zip_archive z{};
            bool ok = mz_zip_writer_init_file(&z, path.c_str(), 0) != MZ_FALSE;
            for (const auto& [n, d] : entries) ok = ok && mz_zip_writer_add_mem(&z, n.c_str(), d.data(), d.size(), MZ_BEST_SPEED);
            ok = ok && mz_zip_writer_finalize_archive(&z);
            mz_zip_writer_end(&z);
            CHECK(ok, "Test zip written");
            return path;
        };
        const fs::path dir = root / "ZipLevels";
        const std::string pack = R"({"Name":"Sky Tour","Creator":"Ann","InitialStage":"1-1","Stages":["1-1","1-2"]})";
        const std::string good = zip("tour.zip", {{"Tour/StagePack.json", pack}, {"Tour/1-2.map", b}, {"Tour/1-1.sfmb_map", a},
                                                  {"Tour/readme.txt", "hi"}, {"__MACOSX/Tour/1-1.sfmb_map", "x"}, {"Tour/bad.map", "not a level"}});
        auto r = packimport::importZip(good, dir.string());
        CHECK(r.ok() && r.packs == std::vector<std::string>{"Sky Tour"} && r.packLevels == 2 && r.skipped == 1, "Zip: a pack with its two good levels");
        const auto info = loadStagePack((dir / "Sky Tour").string(), "", LevelSource::Mine);
        CHECK(info.hasPackFile && info.creator == "Ann" && info.stages.size() == 2 && info.order.size() == 2, "Zip: name, creator and order kept");
        CHECK(!fs::exists(dir / "Sky Tour" / "readme.txt") && !fs::exists(dir / "Sky Tour" / "bad.map") && !fs::exists(dir / ".pack_import"),
              "Zip: only levels and the pack file, nothing left behind");
        const auto scanned = scanStagePacks({}, dir.string());
        CHECK(scanned.size() == 1 && scanned[0].name == "Sky Tour", "Zip: the pack is in the Stage Packs list");
        r = packimport::importZip(good, dir.string());
        CHECK(r.ok() && fs::exists(dir / "Sky Tour (2)") && readAll(dir / "Sky Tour" / "1-1.sfmb_map") == a, "Zip: again makes a second pack, the first stays");
        r = packimport::importZip(zip("evil.zip", {{"../../evil/1-1.map", a}, {"../../evil/1-2.map", b}, {"C:\\x\\1-3.map", a}}), (root / "Guard" / "In").string());
        size_t outside = 0;
        for (const auto& e : fs::directory_iterator(root / "Guard")) outside += e.path().filename() != "In";
        CHECK(r.ok() && outside == 0 && !fs::exists(root / "evil"), "Zip: a path with .. stays inside MyLevels");
        r = packimport::importZip(zip("one.zip", {{"Solo.map", a}}), dir.string());
        CHECK(r.ok() && r.packs.empty() && r.levels.size() == 1 && fs::exists(dir / "Solo.mmr"), "Zip: one level alone is a level, not a pack");
        r = packimport::importZip(zip("odd.zip", {{"Odd/StagePack.json", R"({"Name":7})"}, {"Odd/1-1.map", a}}), dir.string());
        CHECK(r.ok() && fs::exists(dir / "Odd" / "1-1.map"), "Zip: a broken pack file still gives a pack");
        r = packimport::importZip(zip("case.zip", {{"Case/Cave.map", a}, {"Case/cave.map", b}, {"Case/Sky.map", b}}), dir.string());
        size_t caseFiles = 0;
        for (const auto& e : fs::directory_iterator(dir / "Case")) { (void)e; ++caseFiles; }
        CHECK(r.ok() && r.packLevels + r.skipped == 3 && static_cast<int>(caseFiles) == r.packLevels &&
              readAll(dir / "Case" / "Cave.map") == a, "Zip: names that differ only in capitals never lose the first level");
        // Names that are not English: 25 Japanese characters (75 bytes, cut at 64) and bytes from an old code page.
        std::string kana;
        for (int i = 0; i < 25; ++i) kana += "\xE3\x81\x82";
        CHECK(sanitizeLevelName(kana) == kana.substr(0, 63), "A long name is cut between characters");
        CHECK(validUtf8("a\x82" "b") == "a_b" && validUtf8("\xED\xA0\x80") == "___" && validUtf8("\xC0\xAF") == "__" && validUtf8("\xE3\x81") == "__" &&
              validUtf8(kana) == kana && validUtf8("\xF0\x9F\x8D\x84") == "\xF0\x9F\x8D\x84", "Bytes that are not UTF-8 become _");
        r = packimport::importZip(zip("kana.zip", {{"Kana/StagePack.json", "{\"Name\":\"" + kana + "\"}"}, {"Kana/" + kana + ".map", a}, {"Kana/1-2.map", b}}), dir.string());
        CHECK(r.ok() && r.packLevels == 2 && r.skipped == 0 && r.error.empty(), "Zip: long Japanese level and pack names import");
        r = packimport::importZip(zip("cp850.zip", {{"Caf\x82/Ch\x83teau.map", a}, {"Caf\x82/1-2.map", b}, {"Caf\x82/pic\x82.png", "x"}}), dir.string());
        CHECK(r.ok() && r.packLevels == 2 && r.skipped == 0 && fs::exists(dir / "Caf_" / "Ch_teau.map"), "Zip: old code page names import");
        {
            StageRecords rec;
            const std::string file = (root / "odd_records.json").string();
            CHECK(rec.load(file), "Records: a new file");
            rec.add("caf\x82.map", 1000, 5);
            CHECK(rec.save() && StageRecords().load(file), "Records: a name that is not UTF-8 still saves");
        }
        CHECK(!packimport::importZip(zip("none.zip", {{"a.txt", "x"}}), dir.string()).ok(), "Zip: no levels is an error");
        std::ofstream(root / "fake.zip") << "nope";
        CHECK(!packimport::importZip((root / "fake.zip").string(), dir.string()).ok(), "Zip: not a zip is an error");
        LevelsHub hub(dir.string(), {}, std::make_unique<MockStageService>(mock.string()));
        hub.openMine("");
        hub.importFiles({good});
        CHECK(hub.packImports() == 1 && !hub.popupOpen(), "Hub: a zip imports as a pack");
        hub.importFiles({(root / "x.txt").string()});
        CHECK(hub.packImports() == 1 && !hub.popupOpen(), "Hub: another kind of file is refused");
        const std::string filter("Levels\0*.mmr;*.map\0All\0*.*\0", 27);
        CHECK(matchesFileFilter("/a/b/X.MAP", filter) && matchesFileFilter("x.mmr", filter) && !matchesFileFilter("x.png", filter), "Picker filter: first pair, any case");
        CHECK(matchesFileFilter("x.png", "Anything"), "Picker filter: no patterns lets everything through");
    }
    // N-35: sub-areas' own styles (5-3 [300]: SMB1E main, SMBLL areas) are read once each, the main one left out, and cached.
    {
        Level sub = loadLevel(game[0].path);
        sub.raw["SubStage"] = nlohmann::json::array({{{"GameTheme", "SMBLL"}}, {{"GameTheme", "SMB"}}, {{"GameTheme", "SMBLL"}}, {{"GameTheme", ""}}});
        const std::string sp = (root / "subareas.sfmb_map").string();
        saveLevel(sub, sp);
        LevelInfo li;
        li.path = sp;
        CHECK(loadMeta(li) && li.subStyles == std::vector<std::string>{"SMBLL"}, "loadMeta: sub-area styles = {SMBLL}");
        LevelMetaCache cache;
        cache.load((root / "meta.json").string());
        cache.store(li);
        CHECK(cache.save(), "meta cache saves");
        LevelMetaCache again;
        again.load((root / "meta.json").string());
        LevelInfo back;
        back.path = li.path;
        back.bytes = li.bytes;
        back.mtime = li.mtime;
        CHECK(again.fill(back) && back.subStyles == li.subStyles, "meta cache keeps the sub-area styles");
        std::ofstream((root / "old_meta.json").string()) << "{" << nlohmann::json(li.path).dump() << ": {\"bytes\": " << li.bytes
                                                         << ", \"mtime\": " << li.mtime << ", \"style\": \"SMB\"}}";
        LevelMetaCache old;
        old.load((root / "old_meta.json").string());
        CHECK(old.size() == 1, "the old-format cache file parses");
        LevelInfo stale;
        stale.path = li.path;
        stale.bytes = li.bytes;
        stale.mtime = li.mtime;
        CHECK(!old.fill(stale), "a cache entry from before N-35 (no sub-area list) is read again from the file");
    }
    {
        LevelFilter f;
        f.style = "SMB3";
        CHECK(filterLevels(game, f).size() == 2, "Filter by style");
        f = {};
        f.creator = "frosty";
        CHECK(filterLevels(game, f).size() == 1, "Filter by creator");
        f = {};
        f.title = "KEEP";
        CHECK(filterLevels(game, f).size() == 1, "Search by name, any case");
        f = {};
        f.group = "Fake Data / PackA";
        CHECK(filterLevels(game, f).size() == 2, "Filter by pack");
        std::vector<size_t> idx = filterLevels(game, {});
        sortLevels(game, idx, {false, true});
        CHECK(game[idx[0]].name == "Lonely", "Name- sorts Z..A");
        // Beta 6 #28: theme and theme type filters, sort by game style / theme.
        CHECK(themeTypeOf("UndergroundDesert") == "Underground" && themeTypeOf("SunkenShip") == "Underwater" &&
                  themeTypeOf("CastleNight") == "Castle" && themeTypeOf("GhostHouseNight") == "Ghost house" &&
                  themeTypeOf("AirShip") == "Airship" && themeTypeOf("SnowNightNSMBU") == "Snow" && themeTypeOf("Overworld2") == "Overworld" &&
                  themeTypeOf("").empty(),
              "Theme types: words in the theme name, first match wins");
        CHECK(themeTypeOf("Waterfall") == "Overworld" && themeTypeOf("StartWorld") == "Overworld" && themeTypeOf("Thousand") == "Overworld" &&
                  themeTypeOf("Palace") == "Castle" && themeTypeOf("OutSideGhostHouse") == "Ghost house" && themeTypeOf("GhoseHouse") == "Ghost house" &&
                  themeTypeOf("IceCave") == "Underground" && themeTypeOf("Star World") == "Sky" && themeTypeOf("BlueBeach") == "Underwater",
              "Theme types match whole words only (Waterfall / Start / Thousand are not water / star / sand)");
        std::vector<LevelInfo> t(3);
        t[0].name = "a"; t[0].style = "SMW"; t[0].theme = "Castle";
        t[1].name = "b"; t[1].style = "SMB3"; t[1].theme = "Underground";
        t[2].name = "c"; t[2].style = "SMB3"; t[2].theme = "CastleNight";
        f = {};
        f.theme = "Castle";
        CHECK(filterLevels(t, f).size() == 1, "Filter by theme (exact)");
        f = {};
        f.themeType = "Castle";
        CHECK(filterLevels(t, f).size() == 2, "Filter by theme type (Castle + CastleNight)");
        f.style = "SMB3";
        CHECK(filterLevels(t, f).size() == 1, "Game style and theme type together");
        {
            std::vector<LevelInfo> u = t;
            u.emplace_back();
            u.back().name = "d";  // theme not read yet
            LevelFilter g;
            g.themeType = "Underground";
            CHECK(filterLevels(u, g).size() == 2, "Theme type keeps a level whose theme is not known yet");
        }
        CHECK((distinctThemes(t, "SMB3") == std::vector<std::string>{"CastleNight", "Underground"}), "Theme row lists the chosen style's themes");
        std::vector<size_t> ti = filterLevels(t, {});
        LevelSort byStyle;
        byStyle.by = 1;
        sortLevels(t, ti, byStyle);
        CHECK(t[ti[0]].style == "SMB3" && t[ti[2]].style == "SMW", "Game style+ groups by style");
        LevelSort s{};
        for (int i = 0; i < 4; ++i) s = stepLevelSort(s, 1);
        CHECK(levelSortLabel(s) == "Game style+" && levelSortLabel(stepLevelSort(stepLevelSort(s, 1), 1)) == "Theme+" &&
                  levelSortLabel(stepLevelSort(s, -4)) == "Name+",
              "Sort steps Name, Saved time, Game style, Theme (each + / -)");
    }

    // --- my levels: edit a copy, rename, duplicate, delete ---
    const std::string src = game[0].path;
    const std::string srcBytes = readAll(src);
    const auto srcTime = fs::last_write_time(src);
    FileResult c1 = copyToMyLevels(src, my.string());
    CHECK(c1.ok && fs::path(c1.path).parent_path() == my && fs::path(c1.path).extension() == ".mmr", "Edit a copy writes into MyLevels (an .mmr, #122)");
    CHECK(readAll(src) == srcBytes && fs::last_write_time(src) == srcTime, "Edit a copy never touches the original");
    FileResult c2 = copyToMyLevels(src, my.string());
    CHECK(c2.ok && fs::path(c2.path).filename() == "1-1 Gardens (2).mmr", "A second copy gets a free name");
    {
        LevelInfo a = levelInfoFor(c1.path, LevelSource::Mine, "");
        LevelInfo b = levelInfoFor(src, LevelSource::Game, "");
        loadMeta(a);
        loadMeta(b);
        CHECK(a.creator == b.creator && a.pagesW == b.pagesW && a.style == b.style, "The copy loads the same level");
    }
    std::vector<LevelInfo> mine = scanMyLevels(my.string());
    CHECK(mine.size() == 3, "My levels: 2 own + 1 downloaded");
    CHECK(mine.back().source == LevelSource::Downloaded && mine.back().group == "Downloaded", "Downloaded levels listed after own ones");
    CHECK(std::none_of(mine.begin(), mine.end(), [](const LevelInfo& l) { return l.name == "index"; }), "Dot folders are skipped");

    FileResult rn = renameLevel(c1.path, "My: Best*Level?");
    CHECK(rn.ok && fs::path(rn.path).filename() == "My BestLevel.mmr" && !fs::exists(c1.path), "Rename drops forbidden characters");
    CHECK(!renameLevel(rn.path, "1-1 Gardens (2)").ok, "Rename onto an existing level is refused");
    CHECK(!renameLevel(rn.path, "  ").ok, "Empty name is refused");
    FileResult dup = duplicateLevel(rn.path);
    CHECK(dup.ok && fs::path(dup.path).filename() == "My BestLevel (copy).mmr", "Duplicate makes '<name> (copy)'");
    CHECK(readAll(dup.path) == readAll(rn.path), "Duplicate is byte-identical");
    FileResult del = deleteLevel(dup.path, (my / ".trash").string());
    CHECK(del.ok && !fs::exists(dup.path) && fs::exists(del.path), "Delete moves the file to MyLevels/.trash");
    CHECK(scanMyLevels(my.string()).size() == 3, "Deleted level is gone from the list");
    CHECK(sanitizeLevelName(" ..a<b>c.. ") == "abc", "sanitizeLevelName trims dots and spaces");
    CHECK(formatBytes(2048) == "2.0 KB" && formatDate(0) == "-" && formatDate(86400) == "1970-01-02", "Formatting");

    // --- meta cache ---
    {
        LevelMetaCache cache;
        cache.load((my / ".thumbs" / "meta.json").string());
        cache.store(game[1]);
        CHECK(cache.save(), "Meta cache saves");
        LevelMetaCache again;
        again.load((my / ".thumbs" / "meta.json").string());
        LevelInfo fresh = levelInfoFor(game[1].path, LevelSource::Game, "");
        CHECK(again.fill(fresh) && fresh.creator == game[1].creator && fresh.style == game[1].style, "Meta cache round trip");
        fresh.bytes += 1;
        fresh.metaLoaded = false;
        CHECK(!again.fill(fresh), "A changed file is not taken from the cache");
    }

    // --- thumbnails (no renderer) ---
    {
        const uint32_t px[4] = {0xFF000000, 0xFF0000FF, 0xFF0000FF, 0xFF000000};
        uint32_t out = 0;
        LevelThumbnails::downscale(px, 2, 2, &out, 1, 1);
        CHECK(out == 0xFF00007F, "Thumbnail downscale averages");
        LevelInfo a = game[0], b = game[0];
        b.mtime += 1;
        CHECK(LevelThumbnails::key(a) != LevelThumbnails::key(b) && LevelThumbnails::key(a).size() == 16, "Thumbnail key changes with the file");
    }

    // A level can need a style and optional costumes, including costumes used only in subareas.
    {
        using J = nlohmann::json;
        const auto dir = root / "Mixed packs";
        fs::create_directories(dir);
        auto raw = loadLevel((mock / "Coin Heaven.sfmb_map").string()).raw;
        raw["GameTheme"] = "MissingStyleA";
        raw["Item"] = J::array({J{{"Type", 2801}}});
        raw["SubStage"] = J::array({J{{"Name", "Sub1"}, {"GameTheme", "MissingStyleB"},
                                            {"Item", J::array({J{{"Type", 2802}}, J{{"Type", 2801}}})}}});
        const auto bytes = encodeBJson(raw);
        std::ofstream(dir / "Mixed.sfmb_map", std::ios::binary).write(reinterpret_cast<const char*>(bytes.data()), bytes.size());
        LevelsHub hub(dir.string(), {data.string()}, std::make_unique<MockStageService>(mock.string()));
        hub.open();
        hub.loadMetaNow();
        hub.setFocusRow(1);
        std::vector<std::string> request;
        hub.setPackHooks([&](const auto& styles, const auto& costumes) -> std::optional<LevelsHub::PackOffer> {
            CHECK(styles == (std::vector<std::string>{"MissingStyleA","MissingStyleB"}), "Combined prompt reads both styles");
            CHECK(costumes == (std::vector<int>{0,1}), "Combined prompt reads distinct costumes across areas");
            LevelsHub::PackOffer o;
            o.packId = "A";
            o.ids = {"A","B"};
            o.names = {"Style A","Style B"};
            o.optionalIds = {"Costume000","Costume001"};
            o.costumeNames = {"First", "Second"};
            return o;
        }, [&](const auto& ids) { request = ids; return true; });
        hub.filter().title = "does not match the pasted stage";
        hub.applyFilter();
        hub.useCode(encodeLevelCode(bytes));
        CHECK(hub.runAction("Save & Play") == LevelsHub::Action::None && hub.popupOpen() &&
              hub.focusedLevel() && hub.focusedLevel()->path == hub.chosenPath(),
              "GH-24: Save & Play checks both areas of the newly saved code despite a stale search");
        hub.runAction("Back");
        auto play = [&] {
            hub.update(press(&UiInput::confirm));
            hub.runAction("Play");
            CHECK(hub.popupOpen(), "Combined prompt waits for consent");
        };
        play();
        hub.runAction("Back");
        CHECK(request.empty(), "Back downloads nothing");
        play();
        hub.runAction("Download and play");
        CHECK(request == (std::vector<std::string>{"A","B","Costume000","Costume001"}), "One confirmation includes both costumes");
        hub.packDone(false, false);
        play();
        hub.runAction("Required only");
        CHECK(request == (std::vector<std::string>{"A","B"}), "Required only excludes both costumes");
        hub.packDone(false, false);
        request.clear();
        hub.setPackHooks([](const auto&, const auto&) -> std::optional<LevelsHub::PackOffer> {
            LevelsHub::PackOffer unavailable;
            unavailable.title = "Construct SMB1";
            return unavailable;
        }, [&](const auto& ids) { request = ids; return true; });
        play();
        hub.runAction("Download and play");
        CHECK(request.empty() && !hub.waitingForPack(), "Unlisted subarea blocks partial downloads and stale offers");
    }

    // --- the hub ---
    {
        LevelsHub hub(my.string(), {data.string()}, std::make_unique<MockStageService>(mock.string()));
        hub.setVerifiedTable({});  // no verdict file: nothing filtered (verified lists: mvr_verified_levels_tests)
        // #110 (c4b43301): stages whose game style is not installed are hidden by default. This fake data folder installs no
        // styles, so the downloaded and game levels (SMB / SMB3) would drop out once their meta is read: list them all here
        // (the default hiding is checked below, on GAME LEVELS).
        hub.setShowMissingThemes(true);
        hub.open();
        CHECK(hub.tab() == LevelsHub::Tab::Mine && hub.shownCount() == 3, "Hub opens on MY LEVELS with the files");
        {  // N-13 (TV box test): a remote reaches MY / GAME / ONLINE with Up from the first line, then Left / Right
            hub.update(press(&UiInput::up));
            CHECK(hub.inTabsZone(), "N-13: Up on the first line focuses the tabs");
            hub.update(press(&UiInput::right));
            CHECK(hub.tab() == LevelsHub::Tab::Game && hub.inTabsZone(), "N-13: Right on the tabs opens GAME LEVELS, focus stays on the tabs");
            hub.update(press(&UiInput::left));
            CHECK(hub.tab() == LevelsHub::Tab::Mine && hub.inTabsZone(), "N-13: Left goes back to MY LEVELS");
            hub.update(press(&UiInput::down));
            CHECK(!hub.inTabsZone() && hub.focusRow() == 0, "N-13: Down returns to the list");
        }
        {  // N-20 (TV box test: "Surprise me goes back"): Down from the last line reaches the bottom row's first button
            // (Surprise me), Left from it never walks to the top-left Back, and Up from the tabs reaches Search.
            hub.layoutForTests(416, 240);
            for (int k = 0; k < 10 && hub.barFocusForTests() < 0; ++k) hub.update(press(&UiInput::down));
            CHECK(hub.barFocusForTests() == LevelsHub::kBarRandomForTests, "N-20: Down from the last line focuses Surprise me");
            hub.update(press(&UiInput::left));
            CHECK(hub.barFocusForTests() == LevelsHub::kBarRandomForTests, "N-20: Left from Surprise me stays (no jump to Back)");
            hub.update(press(&UiInput::right));
            CHECK(hub.barFocusForTests() != LevelsHub::kBarBackForTests && hub.barFocusForTests() != LevelsHub::kBarSearchForTests,
                  "N-20: Right stays on the bottom row");
            hub.update(press(&UiInput::up));
            CHECK(hub.barFocusForTests() < 0 && !hub.inTabsZone(), "N-20: Up from the bottom row returns to the list");
            for (int k = 0; k < 10 && !hub.inTabsZone(); ++k) hub.update(press(&UiInput::up));
            hub.update(press(&UiInput::up));
            CHECK(hub.barFocusForTests() == LevelsHub::kBarSearchForTests, "N-20: Up from the tabs reaches Search");
            hub.update(press(&UiInput::down));
            CHECK(hub.inTabsZone(), "N-20: Down from the header returns to the tabs");
            hub.update(press(&UiInput::down));
            for (int k = 0; k < 10 && hub.focusRow() > 0; ++k) hub.update(press(&UiInput::up));
        }
        CHECK(hub.focusRow() == 0 && hub.update(press(&UiInput::confirm)) == LevelsHub::Action::NewLevel, "Row 0 is New level");
        CHECK(hub.newLevelName() == "New level 1", "New level name");
        hub.update(press(&UiInput::down));
        CHECK(hub.focusedLevel() != nullptr, "Down reaches a level");
        hub.update(press(&UiInput::confirm));
        CHECK(hub.popupOpen(), "Confirm opens the actions");
        CHECK(hub.update(press(&UiInput::confirm)) == LevelsHub::Action::Play && fs::exists(hub.chosenPath()), "Play gives the file");
        {  // A local import on the first run needs the same style prompt as Game Levels.
            hub.loadMetaNow();
            std::string requested, started;
            bool cached = false;
            hub.setPackHooks([&](const std::vector<std::string>& styles, const std::vector<int>&) -> std::optional<LevelsHub::PackOffer> {
                requested = styles.at(0);
                LevelsHub::PackOffer offer{cached ? "TestPack" : LevelsHub::kCheckCatalog, "Test style", "", false};
                if (cached) offer.ids = {"TestPack", "SubPack"};
                return offer;
            }, [&](const std::vector<std::string>& ids) {
                started = ids.empty() ? LevelsHub::kCheckCatalog : ids.at(0);
                if (cached) CHECK(ids == (std::vector<std::string>{"TestPack", "SubPack"}), "One confirmation downloads all offered styles");
                return true;
            });
            hub.update(press(&UiInput::confirm));
            hub.runAction("Play");
            CHECK(hub.popupOpen() && !requested.empty() && started.empty(), "Local play asks about the missing style before starting any transfer");
            hub.runAction("Check for pack");
            CHECK(started == LevelsHub::kCheckCatalog && hub.waitingForPack(), "First run checks the catalog only");
            cached = true;
            hub.packDone(true, false);
            CHECK(hub.popupOpen() && !hub.waitingForPack(), "The real download waits for confirmation after the catalog arrives");
            hub.runAction("Download and play");
            CHECK(started == "TestPack" && hub.waitingForPack(), "Local stage requests the selected style pack");
            hub.packDone(false, false);
            CHECK(!hub.waitingForPack() && !hub.popupOpen(), "A failed download leaves the player at the level list");
            hub.setPackHooks(nullptr, nullptr);
        }
        // Rename through the pop-up
        hub.update(press(&UiInput::confirm));
        hub.runAction("Rename");
        CHECK(hub.wantsText(), "Rename opens the name pop-up");
        for (int i = 0; i < 40; ++i) {  // clear the field with Del on the on-screen keyboard
            SDL_Event e{};
            e.type = SDL_KEYDOWN;
            e.key.keysym.sym = SDLK_BACKSPACE;
            hub.handleEvent(e);
        }
        hub.typeText("Renamed One");
        hub.submitText();
        // The newest card is the .mmr copy made above (#122): rename / duplicate / delete keep its .mmr.
        CHECK(!hub.popupOpen() && fs::exists(my / "Renamed One.mmr"), "Rename via the hub");
        CHECK(hub.focusedLevel() && hub.focusedLevel()->name == "Renamed One", "Focus follows the renamed level");
        hub.update(press(&UiInput::confirm));
        hub.runAction("Duplicate");
        CHECK(fs::exists(my / "Renamed One (copy).mmr") && hub.shownCount() == 4, "Duplicate via the hub");
        hub.update(press(&UiInput::confirm));
        hub.runAction("Delete");
        CHECK(hub.popupOpen(), "Delete asks first");
        hub.update(press(&UiInput::confirm));  // default answer: No
        CHECK(fs::exists(my / "Renamed One (copy).mmr"), "The default answer keeps the file");
        hub.update(press(&UiInput::confirm));
        hub.runAction("Delete");
        hub.runAction("Yes, delete it");
        CHECK(!fs::exists(my / "Renamed One (copy).mmr") && hub.shownCount() == 3, "Delete via the hub");
        // Search
        hub.filter().title = "renamed";
        hub.applyFilter();
        CHECK(hub.shownCount() == 1, "Search on MY LEVELS");
        hub.filter() = {};
        hub.applyFilter();

        // GAME LEVELS: edit a copy
        hub.setTab(LevelsHub::Tab::Game);
        CHECK(hub.totalCount() == 4 && hub.shownCount() == 4, "GAME LEVELS lists the data folder");
        hub.loadMetaNow();
        hub.filter().style = "SMB3";
        hub.applyFilter();
        CHECK(hub.shownCount() == 2, "Style filter on GAME LEVELS");
        hub.setShowMissingThemes(false);  // the old #110 default (now tests only): SMB3 is not installed in the fake data, so its stages hide
        CHECK(hub.shownCount() == 0, "#110: stages with a missing game style are hidden when the (tests-only) switch is off");
        hub.setShowMissingThemes(true);
        CHECK(hub.shownCount() == 2 && !hub.themesButtonShown(), "TV box test: missing-style stages are listed and the switch is gone");
        {  // TV box test: Play on a missing-style stage offers ONE "Download <Title> (size) and play" button
            std::string started;
            hub.setPackHooks([](const std::vector<std::string>& styles, const std::vector<int>&) -> std::optional<LevelsHub::PackOffer> {
                                 if (styles.at(0) != "SMB3") return std::nullopt;
                                 return LevelsHub::PackOffer{"SuperMarioBros3", "Super Mario Bros. 3", "12.0 MB", false, {"SuperMarioBros3"}};
                             },
                             [&](const std::vector<std::string>& ids) { started = ids.at(0); return true; });
            hub.setFocusRow(0);
            hub.update(press(&UiInput::confirm));
            hub.runAction("Play");
            const LevelsHub::PackOffer offer{"SuperMarioBros3", "Super Mario Bros. 3", "26.5 MB", false, {"SuperMarioBros3"}, {}, {}, {}, {}, {}, {"Super Mario Bros. 3", "Mario Core"}};
            const std::string dl = LevelsHub::downloadLabel(offer);
            CHECK(hub.popupOpen() && dl == "Download and play", "The extra-content question offers Download and play");
            CHECK(LevelsHub::offerLine(offer) == "Super Mario Bros. 3 + Mario Core \xC2\xB7 26.5 MB", "It names every pack and the real total");
            CHECK(std::string(LevelsHub::kNeedsContentTitle) == "This level needs extra content", "Title wording (Anthony's TV test)");
            hub.runAction(dl);
            CHECK(started == "SuperMarioBros3" && hub.waitingForPack() && !hub.popupOpen(), "The button starts that pack's download");
            hub.packDone(true, false);
            CHECK(!hub.waitingForPack() && hub.popupOpen(), "When it is done the stage plays (here the fake style is still missing, so it asks again)");
            hub.runAction("Back");
            // Review: a download that ends while another screen shows never starts the stage behind it.
            hub.update(press(&UiInput::confirm));
            hub.runAction("Play");
            hub.runAction(dl);
            hub.packDone(true, false, false);
            CHECK(!hub.waitingForPack() && !hub.popupOpen(), "Download done while LEVELS is not showing: nothing starts (a toast only)");
            hub.update(press(&UiInput::confirm));
            hub.runAction("Play");
            hub.runAction(dl);
            CHECK(hub.waitingForPack(), "Pack transfer started before leaving the hub");
            hub.resume();
            hub.packDone(true, false);
            CHECK(!hub.popupOpen() && hub.update({}) == LevelsHub::Action::None,
                  "Returning to the same row does not rearm a cancelled pack launch");
            hub.setPackHooks(nullptr, nullptr);
        }
        hub.filter() = {};
        hub.applyFilter();
        hub.setFocusRow(0);
        hub.update(press(&UiInput::confirm));
        const std::string orig = hub.focusedLevel()->path;
        CHECK(hub.runAction("Edit a copy") == LevelsHub::Action::Edit, "Edit a copy returns Edit");
        CHECK(hub.chosenPath() == orig, "Edit a copy hands the game level to AppContext::openInEditor (it writes the copy; mvr_open_in_editor_tests)");
        CHECK(fs::exists(orig), "The game level stays");

        // ONLINE (with the #110 default: missing-style stages hidden, as before this toggle existed in the test)
        // SMB "installed" in the fake data before the list loads: since the TV box test SMB counts as missing like any style
        // (e647680d), so without it every SMB stage would be hidden here and the list would be empty.
        std::error_code styleEc;
        fs::create_directories(data / "Resources" / "GameThemes" / "SMB", styleEc);
        CHECK(!styleEc, "Fake install creates the SMB folder");
        hub.packsChanged();  // AppFrame invalidates the style catalog after mounting a new pack.
        hub.setShowMissingThemes(false);
        hub.setTab(LevelsHub::Tab::Online);
        CHECK(hub.totalCount() == 0, "ONLINE shows \"Loading stage list\" for a frame before fetching");
        hub.update({});
        hub.update({});
        CHECK(hub.totalCount() == 8, "ONLINE lists the service's stages");
        hub.filter().creator = "PipeFan";
        hub.applyFilter();
        CHECK(hub.shownCount() == 2, "Search by creator online");
        hub.filter() = {};
        hub.applyFilter();
        // A stage whose game style is installed in the test's data folder: one that is not is locked ("You need '<style>'
        // game theme", objects batch 1) and is never downloaded.
        int playable = 0;  // (SMB was "installed" in the fake data above, before the list loaded)
        for (int row = 0; row < static_cast<int>(hub.shownCount()); ++row) {
            hub.setFocusRow(row);
            const std::string style = hub.focusedStage() ? hub.focusedStage()->style : std::string();
            if (style.empty() || !StyleCatalog::styleFolders({data.string()}, style).empty()) { playable = row; break; }
        }
        hub.setFocusRow(playable);
        CHECK(hub.focusedStage() != nullptr, "ONLINE: a stage is focused (an empty list fails here instead of crashing)");
        if (!hub.focusedStage()) { std::printf("%d failure(s)\n", failures); return 1; }
        const std::string title = hub.focusedStage()->title;
        hub.update(press(&UiInput::confirm));
        CHECK(hub.popupOpen(), "Confirm opens the stage detail");
        const LevelsHub::Action a = hub.runAction("Download & Play stage");
        CHECK(a == LevelsHub::Action::Play && fs::exists(hub.chosenPath()) &&
                  fs::path(hub.chosenPath()).parent_path() == my / "Downloaded",
              "Download & Play stage downloads into MyLevels/Downloaded");
        const auto when = fs::last_write_time(hub.chosenPath());
        hub.update(press(&UiInput::confirm));
        CHECK(hub.runAction("Play stage") == LevelsHub::Action::Play && fs::last_write_time(hub.chosenPath()) == when,
              "Played again from disk, not downloaded again");
        hub.update(press(&UiInput::confirm));
        // The creator page: by author id when the server gives one (names change), else by name in the Creator filter.
        const std::string byWho = hub.focusedStage()->creator;
        hub.runAction("Search stages made by '" + byWho + "'");
        bool allTheirs = hub.shownCount() >= 1;
        for (int row = 0; row < static_cast<int>(hub.shownCount()) && allTheirs; ++row) {
            hub.setFocusRow(row);
            allTheirs = hub.focusedStage() && hub.focusedStage()->creator == byWho;
        }
        CHECK(allTheirs, "Search stages made by the creator");
        hub.setFocusRow(0);
        hub.setTab(LevelsHub::Tab::Mine);
        hub.resume();
        CHECK(std::any_of(hub.myLevels().begin(), hub.myLevels().end(),
                          [&](const LevelInfo& l) { return l.source == LevelSource::Downloaded && l.name.rfind(title, 0) == 0; }),
              "The download shows in MY LEVELS");
        // Bar: down past the last row reaches the icon bar; Back leaves
        for (int i = 0; i < 20; ++i) hub.update(press(&UiInput::down));
        CHECK(hub.update(press(&UiInput::cancel)) == LevelsHub::Action::Back, "Back leaves the hub");
    }

    // --- b6-exithang: a download that finishes after the player left the hub does not start that stage on the way back ---
    // (Anthony: "I died and tried exiting a level ... it went to another level".) A network service: the download runs on
    // the hub's worker thread and is held until the test lets it go.
    {
        struct SlowRemote : MockStageService {
            using MockStageService::MockStageService;
            std::shared_ptr<std::atomic<bool>> go = std::make_shared<std::atomic<bool>>(false);
            bool isRemote() const override { return true; }
            bool withExtras = false;
            bool download(const StageMeta& stage, const std::string& destDir, std::string& outPath, std::string& error) override {
                for (int i = 0; i < 1000 && !go->load(); ++i) SDL_Delay(5);
                if (!MockStageService::download(stage, destDir, outPath, error)) return false;
                if (withExtras) {
                    using J = nlohmann::json;
                    auto raw = loadLevel(outPath).raw;
                    raw["GameTheme"] = "SMB";
                    raw["SubStage"] = J::array({J{{"Name","Sub1"}, {"GameTheme","Construct SMB1"}, {"Theme","Boneyard"},
                                                  {"Item",J::array({J{{"Type",2802}}})}}});
                    const auto bytes = encodeBJson(raw);
                    std::ofstream(outPath, std::ios::binary).write(reinterpret_cast<const char*>(bytes.data()), bytes.size());
                }
                return true;
            }
        };
        const fs::path my2 = root / "MyLevelsRemote";
        fs::create_directories(my2);
        auto svc2 = std::make_shared<SlowRemote>(mock.string());
        const auto go = svc2->go;
        LevelsHub hub(my2.string(), {data.string()}, svc2);
        hub.setVerifiedTable({});
        hub.open();
        hub.setTab(LevelsHub::Tab::Online);
        for (int i = 0; i < 400 && hub.totalCount() == 0; ++i) { hub.update({}); SDL_Delay(5); }
        CHECK(hub.totalCount() == 8, "Remote mock: ONLINE lists the stages (fetched on the worker thread)");
        std::vector<int> rows;  // stages whose style is installed in the test data (SMB)
        for (int row = 0; row < static_cast<int>(hub.shownCount()); ++row) {
            hub.setFocusRow(row);
            const std::string style = hub.focusedStage() ? hub.focusedStage()->style : std::string();
            if (style.empty() || !StyleCatalog::styleFolders({data.string()}, style).empty()) rows.push_back(row);
        }
        CHECK(rows.size() >= 2, "Two playable stages for the download checks");
        if (rows.size() >= 2) {
            // 1) Download & Play, then the player plays something else and comes back: saved, not started.
            hub.setFocusRow(rows[0]);
            hub.update(press(&UiInput::confirm));
            CHECK(hub.runAction("Download & Play stage") == LevelsHub::Action::None && hub.onlineBusy(),
                  "Download & Play on a network service starts a download (no stage yet)");
            hub.resume();  // the player left for another stage and came back (AppContext::leavePlay)
            go->store(true);
            bool started = false;
            for (int i = 0; i < 400 && hub.onlineBusy(); ++i) {
                started = started || hub.update({}) == LevelsHub::Action::Play;
                SDL_Delay(5);
            }
            started = started || hub.update({}) == LevelsHub::Action::Play;
            CHECK(!hub.onlineBusy() && !started, "A download done after leaving the hub does not start that stage by itself");
            CHECK(std::any_of(hub.myLevels().begin(), hub.myLevels().end(),
                              [](const LevelInfo& l) { return l.source == LevelSource::Downloaded; }),
                  "... it is saved in MY LEVELS (Downloaded)");
            // 2) Download & Play while the player waits in the hub: plays when done (unchanged).
            go->store(false);
            hub.setFocusRow(rows[1]);
            hub.update(press(&UiInput::confirm));
            CHECK(hub.runAction("Download & Play stage") == LevelsHub::Action::None, "Second Download & Play starts");
            go->store(true);
            LevelsHub::Action got = LevelsHub::Action::None;
            for (int i = 0; i < 400 && got != LevelsHub::Action::Play; ++i) { got = hub.update({}); SDL_Delay(5); }
            CHECK(got == LevelsHub::Action::Play && fs::exists(hub.chosenPath()), "Waiting in the hub: the download plays when done");
            // A player can dismiss the detail panel or browse elsewhere while the transfer is pending.
            // Complete it only after the change so these checks cannot pass by winning a timing race.
            for (int scenario = 0; scenario < 3; ++scenario) {
                const auto folder = root / ("Background" + std::to_string(scenario));
                fs::create_directories(folder);
                LevelsHub browsing(folder.string(), {data.string()}, svc2);
                browsing.setVerifiedTable({});
                browsing.open();
                browsing.setTab(LevelsHub::Tab::Online);
                for (int i = 0; i < 400 && !browsing.totalCount(); ++i) { browsing.update({}); SDL_Delay(5); }
                browsing.setFocusRow(rows[0]);
                go->store(false);
                browsing.update(press(&UiInput::confirm));
                browsing.runAction("Download & Play stage");
                CHECK(browsing.onlineBusy(), "Background download is in flight");
                if (scenario == 0) browsing.update(press(&UiInput::cancel));
                if (scenario == 1) browsing.setFocusRow(rows[1]);
                if (scenario == 2) browsing.setTab(LevelsHub::Tab::Mine);
                go->store(true);
                auto result = LevelsHub::Action::None;
                for (int i = 0; i < 400 && browsing.onlineBusy(); ++i) {
                    result = browsing.update({});
                    SDL_Delay(5);
                }
                CHECK(!browsing.onlineBusy() && result == LevelsHub::Action::None && !browsing.myLevels().empty(),
                      scenario == 0 ? "Back during download saves without playing" :
                      scenario == 1 ? "A different stage never inherits the finished download" :
                                      "Changing tabs cancels automatic playback");
            }
            // The online listing lacks the subarea's metadata. Inspect the actual downloaded file before starting play.
            svc2->withExtras = true;
            const auto folder = root / "OnlineExtras";
            fs::create_directories(folder);
            LevelsHub online(folder.string(), {data.string()}, svc2);
            online.setVerifiedTable({});
            online.open();
            online.setTab(LevelsHub::Tab::Online);
            for (int i = 0; i < 400 && !online.totalCount(); ++i) { online.update({}); SDL_Delay(5); }
            online.setFocusRow(rows[0]);
            int offers = 0;
            std::vector<std::string> requested;
            online.setPackHooks([&](const auto& styles, const auto& costumes) -> std::optional<LevelsHub::PackOffer> {
                ++offers;
                CHECK(std::find(styles.begin(), styles.end(), "Construct SMB1") != styles.end() &&
                      std::find(costumes.begin(), costumes.end(), 1) != costumes.end(),
                      "Online prompt reads Boneyard's style and costume after the file arrives");
                LevelsHub::PackOffer o;
                o.packId = "ConstructTest";
                o.ids = {"ConstructTest"};
                o.optionalIds = {"Costume001"};
                o.names = {"Construct SMB1"};
                o.costumeNames = {"Peach"};
                return o;
            }, [&](const auto& ids) { requested = ids; return true; });
            online.update(press(&UiInput::confirm));
            online.runAction("Download & Play stage");
            CHECK(online.onlineBusy() && offers == 0, "Uncached online level downloads before requesting its packs");
            for (int i = 0; i < 400 && online.onlineBusy(); ++i) { online.update({}); SDL_Delay(5); }
            CHECK(offers == 1 && online.popupOpen() && requested.empty(), "Online level waits for one extra-content confirmation");
            online.runAction("Download and play");
            CHECK(requested == (std::vector<std::string>{"ConstructTest","Costume001"}), "Online confirmation includes area costume");
            online.setFocusRow(rows[1]);
            online.packDone(true, false);
            CHECK(!online.popupOpen() && online.update({}) == LevelsHub::Action::None, "Late pack completion leaves new online selection alone");
        }
    }

    // --- Locked stage (F22): a stage whose style is not installed shows the original's lock text instead of playing ---
    {
        const fs::path lockData = root / "Lock Data";
        fs::create_directories(lockData / "Resources" / "GameThemes" / "SMB3");
        const std::vector<std::string> lockDirs{lockData.string()};
        CHECK(LevelsHub::stageLockReason(lockDirs, "SMB3").empty() && LevelsHub::stageLockReason(lockDirs, "").empty(),
              "Locked stage: an installed style (and no style) plays");
        CHECK(LevelsHub::stageLockReason(lockDirs, "YoshiIsland") == "You need 'YoshiIsland' game theme to play this stage",
              "Locked stage: a missing style shows \"You need 'YoshiIsland' game theme to play this stage\"");
    }

    // --- real data: speed with 600+ levels ---
    std::vector<std::string> dirs(argv + 1, argv + argc);
    if (!dirs.empty()) {
        const auto t0 = std::chrono::steady_clock::now();
        std::vector<LevelInfo> all = scanGameLevels(dirs);
        const auto t1 = std::chrono::steady_clock::now();
        size_t broken = 0;
        for (LevelInfo& lv : all) broken += loadMeta(lv) ? 0 : 1;
        const auto t2 = std::chrono::steady_clock::now();
        LevelFilter f;
        f.title = "castle";
        const size_t hits = filterLevels(all, f).size();
        const auto t3 = std::chrono::steady_clock::now();
        auto ms = [](auto a, auto b) { return std::chrono::duration<double, std::milli>(b - a).count(); };
        std::printf("info: %zu levels in %zu packs: scan %.0f ms, metadata %.0f ms (%zu unreadable), search %.2f ms (%zu hits)\n",
                    all.size(), distinctGroups(all).size(), ms(t0, t1), ms(t1, t2), broken, ms(t2, t3), hits);
        CHECK(ms(t0, t1) < 2000, "Scanning every data folder takes under 2 s");
        CHECK(ms(t2, t3) < 5, "Searching every level takes under 5 ms");
    }

    // --- ONLINE with a server that never answers (Beta 5: the hub froze): every request runs off the UI thread ---
    {
        LevelsHub hub(my.string(), {data.string()}, std::make_shared<OnlineStageService>("http://10.255.255.1:9", ""));
        hub.setVerifiedTable({});
        hub.open();
        for (int round = 0; round < 3; ++round)  // MY -> GAME -> ONLINE: the old tab's rows once indexed the empty online list
            for (LevelsHub::Tab t : {LevelsHub::Tab::Mine, LevelsHub::Tab::Game, LevelsHub::Tab::Online}) hub.setTab(t);
        CHECK(hub.tab() == LevelsHub::Tab::Online, "Switching tabs with an empty ONLINE list does not crash");
        double worst = 0;
        for (int i = 0; i < 300; ++i) {
            const auto t0 = std::chrono::steady_clock::now();
            hub.update(i % 60 == 30 ? press(&UiInput::confirm) : UiInput{});
            worst = std::max(worst, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count());
            SDL_Delay(16);
        }
        std::printf("info: unreachable server, 300 frames: slowest tick %.1f ms\n", worst);
        CHECK(worst < 50, "ONLINE tab with an unreachable server: no tick over 50 ms");
        // The request gives up on its own (WinHttp timeouts) and the tab says so; confirm retries.
        for (int i = 0; i < 1500 && hub.onlineError().empty(); ++i) { hub.update(UiInput{}); SDL_Delay(10); }
        CHECK(!hub.onlineError().empty(), "The tab shows why it could not load");
        CHECK(hub.retryOnline() && hub.onlineError().empty() && hub.onlineBusy(), "Retry asks the server again");
        for (int i = 0; i < 30; ++i) hub.update(UiInput{});  // leave a request running: the hub must close without waiting
    }

    fs::remove_all(root);
    std::printf(failures ? "\n%d check(s) FAILED\n" : "\nall checks passed\n", failures);
    return failures ? 1 : 0;
}
