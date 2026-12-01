// Add-on packs (Beta 5, engine/platform/Vfs.h): a main pak plus "MultiverseRevival.<Name>.pak" add-ons laid over it.
// Writes two small packs in the MVRPACK1 format (tools/make_pack.py), mounts them and reads from both: an add-on file
// replaces the main pak's, new add-on files and folders appear, folder listings merge without duplicates, a missing
// add-on is silent and a pack with another base is refused.
// Run: build/mvr_vfs_addon_tests (no data needed; uses a temp folder)
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include <utility>
#include <vector>
#include "engine/platform/Vfs.h"

namespace fs = std::filesystem;
using namespace mvr;

static int failures = 0;
#define CHECK(c, msg)                                             \
    do {                                                          \
        if (!(c)) { ++failures; std::printf("FAIL: %s\n", msg); } \
    } while (0)

// A pack with every file stored (method 0), little-endian like make_pack.py.
static void writePack(const fs::path& out, const std::vector<std::pair<std::string, std::string>>& files) {
    std::vector<uint8_t> blob, idx;
    auto put = [](std::vector<uint8_t>& v, uint64_t x, int n) {
        for (int i = 0; i < n; ++i) v.push_back(static_cast<uint8_t>(x >> (8 * i)));
    };
    put(idx, files.size(), 4);
    for (const auto& [rel, data] : files) {
        put(idx, rel.size(), 2);
        idx.insert(idx.end(), rel.begin(), rel.end());
        put(idx, blob.size(), 8);  // offset from the pack start
        put(idx, data.size(), 8);  // stored
        put(idx, data.size(), 8);  // raw
        put(idx, 0, 1);            // method: stored
        blob.insert(blob.end(), data.begin(), data.end());
    }
    std::vector<uint8_t> foot;
    put(foot, 0, 8);            // pack start (no exe in front)
    put(foot, blob.size(), 8);  // index offset
    put(foot, idx.size(), 8);   // index size
    for (char c : std::string("MVRPACK1")) foot.push_back(static_cast<uint8_t>(c));
    std::ofstream f(out, std::ios::binary);
    f.write(reinterpret_cast<const char*>(blob.data()), static_cast<std::streamsize>(blob.size()));
    f.write(reinterpret_cast<const char*>(idx.data()), static_cast<std::streamsize>(idx.size()));
    f.write(reinterpret_cast<const char*>(foot.data()), static_cast<std::streamsize>(foot.size()));
}

static std::string text(const fs::path& p) {
    std::string s;
    return vfs::readText(p, s) ? s : std::string("<missing>");
}

int main() {
    const fs::path dir = fs::temp_directory_path() / "mvr_vfs_addon_test";
    std::error_code ec;
    fs::remove_all(dir, ec);
    fs::create_directories(dir / "other");
    writePack(dir / "MultiverseRevival.pak", {{"data_folders.txt", "Data/Main\nData/Wonder\n"},
                                              {"Data/Main/a.txt", "main a"},
                                              {"Data/Main/sub/b.txt", "main b"},
                                              {"Data/Shared/over.txt", "from main"}});
    writePack(dir / "MultiverseRevival.Wonder.pak", {{"Data/Wonder/Resources/w.txt", "wonder art"},
                                                     {"Data/Shared/over.txt", "from the add-on"},
                                                     {"Data/Main/sub/c.txt", "add-on c"}});
    writePack(dir / "other" / "MultiverseRevival.Other.pak", {{"x.txt", "x"}});

    CHECK(vfs::mount(dir / "MultiverseRevival.pak", dir), "main pak mounts");
    CHECK(vfs::addonCount() == 0, "no add-on yet");
    CHECK(!vfs::exists(dir / "Data" / "Wonder"), "Wonder folder missing before the add-on");
    CHECK(vfs::mountAddons(dir, dir) == 1, "the Wonder add-on is found next to the main pak (the main pak is not re-mounted)");
    CHECK(vfs::addonCount() == 1, "one add-on mounted");

    CHECK(text(dir / "Data/Main/a.txt") == "main a", "main-only file reads from the main pak");
    CHECK(text(dir / "Data/Wonder/Resources/w.txt") == "wonder art", "add-on-only file reads from the add-on");
    CHECK(text(dir / "Data/Shared/over.txt") == "from the add-on", "add-on file replaces the main pak's");
    CHECK(vfs::fileSize(dir / "Data/Shared/over.txt") == 15, "replaced file has the add-on's size");
    CHECK(vfs::isDir(dir / "Data/Wonder") && vfs::isDir(dir / "Data/Wonder/Resources"), "add-on folders exist");
    CHECK(vfs::exists(dir / "data_folders.txt"), "main pak's data_folders.txt still there");

    int b = 0, c = 0, over = 0;
    for (const vfs::Entry& e : vfs::list(dir / "Data/Main/sub")) {
        b += e.full.filename() == "b.txt";
        c += e.full.filename() == "c.txt";
    }
    for (const vfs::Entry& e : vfs::list(dir / "Data/Shared")) over += e.full.filename() == "over.txt";
    CHECK(b == 1 && c == 1, "folder listing merges main + add-on files");
    CHECK(over == 1, "a replaced file is listed once");
    int wonder = 0;
    for (const vfs::Entry& e : vfs::list(dir / "Data")) wonder += e.full.filename() == "Wonder" && e.dir;
    CHECK(wonder == 1, "the add-on's top folder is listed once under Data");

    CHECK(vfs::mountAddons(dir / "missing", dir) == 0, "a missing add-on folder is silent");
    CHECK(!vfs::mount(dir / "other" / "MultiverseRevival.Other.pak", dir / "other"), "a pack with another base is refused");
    CHECK(vfs::addonCount() == 1, "still one add-on");

    std::printf(failures ? "\n%d FAILED\n" : "\nall vfs add-on checks passed\n", failures);
    return failures ? 1 : 0;
}
