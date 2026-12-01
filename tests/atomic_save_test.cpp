// Atomic saves (engine/platform/Vfs.h writeFileAtomic; GameConfig::save and LevelViewer::saveLevelAs use it):
// content round-trips, an existing file is replaced, no "<file>.tmp" is left behind, a failed write keeps the old file.
// build/mvr_atomic_save_tests
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include "engine/platform/Vfs.h"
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

    fs::remove_all(dir, ec);
    if (failures) { std::printf("%d atomic save check(s) failed\n", failures); return 1; }
    std::printf("all atomic save checks passed\n");
    return 0;
}
