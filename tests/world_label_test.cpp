// N-29: the HUD's WORLD field (Anthony, Dec 16: "It should be the world that it is part of"; replaces #118's "1-1").
// Run: build/mvr_world_label_tests   (exit code 0 = all passed)
#include <cstdio>
#include <map>
#include <string>
#include "game/levels/PlayModes.h"
#include "game/levels/WorldLabel.h"

using namespace mvr;
using namespace mvr::worldlabel;

static int failures = 0;
static void check(bool ok, const std::string& msg) {
    std::printf(ok ? "ok:   %s\n" : "FAIL: %s\n", msg.c_str());
    if (!ok) ++failures;
}

int main() {
    // Pieces.
    check(isWorldNumber("6-2") && isWorldNumber("12-4") && !isWorldNumber("6-") && !isWorldNumber("-2") && !isWorldNumber("6-2a") &&
              !isWorldNumber("Level 1") && !isWorldNumber("1-2-3"),
          "world numbers: digits-dash-digits only");
    check(fromTitle("6-2") == "6-2" && fromTitle("World 6-2") == "6-2" && fromTitle("[DEMO] 1-4 Skewer Sanctum") == "1-4" &&
              fromTitle("Pebble Path").empty() && fromTitle("v2-1a").empty() && fromTitle("Area51-2x").empty(),
          "title world: the first standalone <digits>-<digits> word, got '" + fromTitle("World 6-2") + "'");

    // (1) In a pack / collection / run: its place.
    StagePackInfo pack;
    pack.dir = "P";
    pack.hasPackFile = true;
    pack.initialStage = "Start";
    pack.stages = {"P/Castle.sfmb_map", "P/Middle.sfmb_map", "P/Start.sfmb_map"};
    const std::map<std::string, std::string> next{{"P/Start.sfmb_map", "Middle"}, {"P/Middle.sfmb_map", "Castle"}};
    auto nextOf = [&](const std::string& f) { auto it = next.find(f); return it == next.end() ? std::string() : it->second; };
    check(packPosition(pack, "P/Start.sfmb_map", nextOf) == 1 && packPosition(pack, "P/Middle.sfmb_map", nextOf) == 2 &&
              packPosition(pack, "P/Castle.sfmb_map", nextOf) == 3,
          "pack place follows InitialStage + NextStageName (not file-name order)");
    check(packPosition(pack, "P/./Middle.sfmb_map", nextOf) == 2 && packPosition(pack, "Q/../P/Castle.sfmb_map", nextOf) == 3,
          "same file by lexical compare only (no OS call: the 3DS .pak VFS has no real files)");
    check(packLabel("Castle", 3) == "1-3", "the 3rd stage of a pack (one world) is 1-3, as in a run");
    check(packLabel("2-3", 7) == "2-3", "a pack stage named like 2-3 keeps its own number");
    check(hudWorld("1-3", "Castle", "Bowser's Castle") == "1-3", "(1) the place label wins");
    // (2) Built-in stages.
    check(hudWorld("", "6-2", "6-2") == "6-2" && hudWorld("", "8-4", "Anything") == "8-4", "(2) a built-in stage: its own number");
    // (3) A single level in no pack.
    check(hudWorld("", "6-2 [304]", "6-2") == "6-2", "(3) downloaded 6-2 [304]: the title's world number");
    check(hudWorld("", "[DEMO] 1-4 Skewer Sanctum", "[DEMO] 1-4 Skewer Sanctum") == "1-4", "(3) a title with a world number in it");
    check(hudWorld("", "MyTestLevel", "Pebble Path") == "MyTestLevel", "(3) no world number anywhere: the file name, as Demo 2.1");
    check(hudWorld("", "Untitled", "") == "Untitled", "editor test play of a new level: its name");

    // Demo 2.1's layout under WORLD (FUN_005b1be0).
    {
        const Lines a = layout21("6-2"), b = layout21("1-10"), c = layout21("MyTestLevel"), d = layout21("Level");
        check(a.top == "6-2" && a.bottom.empty() && a.indentHalves == 2, "up to 3 characters: \" %s\"");
        check(b.top == "1-10" && b.bottom.empty() && b.indentHalves == 1, "4 characters: \"&%s\" (half a space)");
        check(c.top == "MyTes" && c.bottom == "tLevel" && c.indentHalves == 0, "5+: the first 5, then the rest on a second line");
        check(d.top == "Level" && d.bottom.empty(), "exactly 5: one line, no second");
    }
    std::printf(failures ? "%d FAILED\n" : "all passed\n", failures);
    return failures ? 1 : 0;
}
