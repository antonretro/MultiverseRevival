// Make your own stage pack (game/levels/PackMaker.h) and the pack file's "Stages" order in play (PlayModes nextStage).
// build/mvr_pack_maker_tests
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>

#include "game/levels/PackMaker.h"
#include "game/levels/PlayModes.h"

namespace fs = std::filesystem;
using namespace mvr;

static int failures = 0;
#define CHECK(c, what) do { if (!(c)) { std::printf("FAIL: %s\n", what); ++failures; } } while (0)

static std::string stem(const std::string& p) { return fs::path(p).stem().string(); }

int main() {
    const fs::path my = fs::temp_directory_path() / "mvr_pack_maker_test";
    std::error_code ec;
    fs::remove_all(my, ec);
    fs::create_directories(my);
    for (const char* n : {"Alpha.sfmb_map", "Beta.sfmb_map", "Gamma.sfmb_map"}) std::ofstream(my / n) << n;

    std::string dir, err;
    CHECK(!packmaker::create(my.string(), "", "Me", dir, err), "empty name refused");
    CHECK(packmaker::create(my.string(), "My Pack", "Me", dir, err), "create");
    CHECK(!packmaker::create(my.string(), "My Pack", "Me", dir, err), "same name refused");
    CHECK(packmaker::addLevel(dir, (my / "Beta.sfmb_map").string(), err), "add Beta");
    CHECK(packmaker::addLevel(dir, (my / "Alpha.sfmb_map").string(), err), "add Alpha");
    CHECK(packmaker::addLevel(dir, (my / "Alpha.sfmb_map").string(), err), "add Alpha again (a second copy)");
    packmaker::MyPack p = packmaker::load(dir);
    CHECK(p.name == "My Pack" && p.creator == "Me", "name + creator");
    CHECK(p.stages.size() == 3 && stem(p.stages[0]) == "Beta" && stem(p.stages[1]) == "Alpha" && stem(p.stages[2]) == "Alpha 2",
          "added in order, not by name");
    CHECK(p.sources.size() == 3 && p.sources[0] == "Beta.sfmb_map" && p.sources[2] == "Alpha.sfmb_map", "each copy knows its level");
    CHECK(packmaker::move(dir, 2, -1, err), "move up");
    p = packmaker::load(dir);
    CHECK(stem(p.stages[1]) == "Alpha 2" && stem(p.stages[2]) == "Alpha", "moved");
    CHECK(packmaker::remove(dir, 0, err), "remove");
    p = packmaker::load(dir);
    CHECK(p.stages.size() == 2 && stem(p.stages[0]) == "Alpha 2" && fs::exists(my / "Beta.sfmb_map"), "removed the copy only");

    // The game plays it in that order, from the first (PlayModes reads "Stages" and InitialStage).
    const StagePackInfo info = loadStagePack(dir, "My levels", LevelSource::Mine);
    CHECK(info.hasPackFile && stem(firstStage(info)) == "Alpha 2", "starts at the first stage");
    CHECK(stem(nextStage(info, firstStage(info), "")) == "Alpha", "next follows the list");
    CHECK(nextStage(info, info.stages.empty() ? "" : (fs::path(dir) / "Alpha.sfmb_map").string(), "Somewhere").empty(),
          "the last stage ends the pack (NextStageName ignored)");

    const auto all = packmaker::list(my.string());
    CHECK(all.size() == 1 && all[0].name == "My Pack", "listed");
    CHECK(packmaker::setUploadedId(dir, 42, err) && packmaker::load(dir).uploadedId == 42, "uploaded id kept");
    fs::remove_all(my, ec);
    if (failures == 0) std::printf("pack maker tests passed\n");
    return failures == 0 ? 0 : 1;
}
