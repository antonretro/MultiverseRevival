// Atomic saves (engine/platform/Vfs.h writeFileAtomic; GameConfig::save and LevelViewer::saveLevelAs use it):
// content round-trips, an existing file is replaced, no "<file>.tmp" is left behind, a failed write keeps the old file.
// build/mvr_atomic_save_tests
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include "engine/assets/Level.h"
#include "engine/assets/LevelWriter.h"
#include "engine/platform/Vfs.h"
#include "game/levels/LevelLibrary.h"
#include "game/levels/StageRecords.h"
#include "game/states/GameConfig.h"

namespace fs = std::filesystem;
static int failures = 0;
#define CHECK(c, what) do { if (!(c)) { std::printf("FAIL: %s\n", what); ++failures; } } while (0)

static std::string slurp(const fs::path& p) {
    std::ifstream f(p, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
}

int main() {
    const fs::path dir = fs::temp_directory_path() / "mvr_atomic_save_test";
    std::error_code ec;
    fs::remove_all(dir, ec);
    fs::create_directories(dir);
    const fs::path file = dir / "level.sfmb_map";
    fs::path tmp = file;
    tmp += ".tmp";

    CHECK(mvr::vfs::writeFileAtomic(file, std::string("first")), "new file written");
    CHECK(slurp(file) == "first", "new file content");
    CHECK(!fs::exists(tmp), "no .tmp after a new file");
    CHECK(mvr::vfs::writeFileAtomic(file, std::string("second, longer")), "existing file replaced");
    CHECK(slurp(file) == "second, longer", "replaced content");
    CHECK(mvr::vfs::writeFileAtomic(file, std::string()), "empty write");
    CHECK(slurp(file).empty() && !fs::exists(tmp), "empty content, no .tmp");

    // A failed write (folder missing) returns false and leaves nothing.
    const fs::path bad = dir / "missing" / "x.json";
    CHECK(!mvr::vfs::writeFileAtomic(bad, std::string("x")), "write into a missing folder fails");
    CHECK(!fs::exists(dir / "missing"), "nothing created for a failed write");

    // GameConfig::save round-trips through the atomic path.
    const fs::path cfg = dir / "config.json";
    mvr::GameConfig a;
    a.volumeBGM = 37;
    CHECK(a.save(cfg.string()), "config saved");
    fs::path ctmp = cfg;
    ctmp += ".tmp";
    CHECK(!fs::exists(ctmp), "no config.json.tmp");
    mvr::GameConfig b;
    b.load(cfg.string());
    CHECK(b.volumeBGM == 37, "config round-trips");

    // Save safety: the previous good copy is kept as .bak; a damaged main file loads from it.
    const fs::path safe = dir / "records.json";
    const auto isJson = [](std::string_view s) { return !s.empty() && s.front() == '{' && s.back() == '}'; };
    CHECK(mvr::vfs::writeFileSafe(safe, std::string("{\"v\":1}"), isJson), "safe write, first");
    CHECK(!fs::exists(mvr::vfs::backupPathOf(safe)), "no .bak before there is an older copy");
    CHECK(mvr::vfs::writeFileSafe(safe, std::string("{\"v\":2}"), isJson), "safe write, second");
    CHECK(slurp(mvr::vfs::backupPathOf(safe)) == "{\"v\":1}", "the older copy is the .bak");
    { std::ofstream(safe, std::ios::binary | std::ios::trunc) << "{\"v\":2"; }  // damaged (cut off)
    std::string text;
    bool fromBak = false;
    CHECK(mvr::vfs::readFileSafe(safe, text, isJson, &fromBak) && fromBak && text == "{\"v\":1}", "a damaged file reads the .bak");
    CHECK(mvr::vfs::writeFileSafe(safe, std::string("{\"v\":3}"), isJson), "safe write over a damaged file");
    CHECK(slurp(mvr::vfs::backupPathOf(safe)) == "{\"v\":1}", "a damaged file never replaces a good .bak");
    CHECK(mvr::vfs::readFileSafe(safe, text, isJson, &fromBak) && !fromBak && text == "{\"v\":3}", "a good file reads itself");

    // config.json (settings + profile): corrupt it, the last good copy loads.
    mvr::GameConfig c2;
    c2.volumeBGM = 50;
    CHECK(c2.save(cfg.string()), "config saved again (37 becomes the .bak)");
    { std::ofstream(cfg, std::ios::binary | std::ios::trunc) << "{ \"VolumeBGM\": 5"; }  // power loss mid-file
    mvr::GameConfig c3;
    CHECK(c3.load(cfg.string()) && c3.volumeBGM == 37, "a damaged config.json loads config.json.bak");

    // Stage records: the same.
    {
        mvr::StageRecords r;
        r.load((dir / "stage_records.json").string());
        r.add("1-1.sfmb_map", 30000, 100);
        CHECK(r.save(), "records saved");
        r.add("1-1.sfmb_map", 20000, 200);
        CHECK(r.save(), "records saved again");
        { std::ofstream(dir / "stage_records.json", std::ios::binary | std::ios::trunc) << "garbage"; }
        mvr::StageRecords back;
        CHECK(back.load((dir / "stage_records.json").string()) && back.get("1-1.sfmb_map").timeMs == 30000,
              "damaged stage records load the .bak");
    }

    // A level: saved twice, the file damaged, loadLevel opens the copy before the last save.
    {
        mvr::Level lv;
        lv.widthTiles = 16;
        lv.heightTiles = 16;
        lv.tiles.assign(16 * 16, 0);
        lv.title = "first";
        lv.raw = {{"Title", "first"}};
        const std::string lp = (dir / "mine.sfmb_map").string();
        mvr::saveLevel(lv, lp);
        lv.title = "second";
        lv.raw["Title"] = "second";
        mvr::saveLevel(lv, lp);
        { std::ofstream(lp, std::ios::binary | std::ios::trunc) << "not a level"; }
        mvr::vfs::takeRecovered();
        std::string title;
        try { title = mvr::loadLevel(lp).raw.value("Title", std::string()); } catch (...) {}
        CHECK(title == "first", "a damaged level opens its .bak");
        CHECK(mvr::vfs::takeRecovered().size() == 1, "...and is noted for the 'Recovered' toast");
        // A deleted level (file gone, .bak left) never comes back.
        fs::remove(lp, ec);
        bool loaded = true;
        try { mvr::loadLevel(lp); } catch (...) { loaded = false; }
        CHECK(!loaded, "a missing level does not open its .bak");
        // A new level with that name drops the old .bak (it is not its own).
        lv.raw["Title"] = "new";
        mvr::saveLevel(lv, lp);
        CHECK(!fs::exists(lp + ".bak"), "a new file drops a leftover .bak of the same name");
        // Auto-save: refreshBackup false keeps the .bak as it is.
        mvr::saveLevel(lv, lp);  // .bak = "new"
        const std::string bakBefore = slurp(lp + ".bak");
        CHECK(mvr::vfs::writeFileSafe(lp, std::string("xyz"), {}, {}, false) && slurp(lp + ".bak") == bakBefore,
              "a write without the backup refresh leaves the .bak alone");
    }
    {  // renameLevel / deleteLevel take the .bak with the level; duplicateLevel makes none
        const fs::path my = dir / "MyLevels";
        fs::create_directories(my);
        const std::string a = (my / "A.sfmb_map").string();
        { std::ofstream(a) << "x"; std::ofstream(a + ".bak") << "old"; }
        const mvr::FileResult rn = mvr::renameLevel(a, "B");
        CHECK(rn.ok && !fs::exists(a + ".bak") && fs::exists(rn.path + ".bak"), "rename takes the .bak along");
        const mvr::FileResult del = mvr::deleteLevel(rn.path, (dir / "Trash").string());
        CHECK(del.ok && !fs::exists(rn.path + ".bak") && fs::exists(del.path + ".bak"), "delete moves the .bak to the trash too");
    }

    fs::remove_all(dir, ec);
    if (failures) { std::printf("%d atomic save check(s) failed\n", failures); return 1; }
    std::printf("all atomic save checks passed\n");
    return 0;
}
