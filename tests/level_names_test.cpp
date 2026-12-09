// Level display names (game/levels/LevelLibrary.h displayName).
// Run: build/mvr_level_names_tests <game data folder> [more folders]   (each needs Resources/Map)
// 1. The rules on fixed cases: the level's own title first, then a clean file name, then "World 8-13" / "Level 0534" for numbers.
// 2. Every real level under the given data folders: no card is ever called by a bare number; reports how many use their own title,
//    their file name, or a label made from the number (the last group is the "still falls back" count).
#define SDL_MAIN_HANDLED  // plain main(): no SDL entry point needed
#include <cstdio>
#include <map>
#include <string>
#include <vector>
#include "game/levels/LevelLibrary.h"

using namespace mvr;

static int failures = 0;
static void check(bool ok, const std::string& what) {
    if (!ok) {
        ++failures;
        std::printf("FAIL %s\n", what.c_str());
    }
}

int main(int argc, char** argv) {
    // 1. rules
    check(displayNameFor("534515", "Dry Dry Desert") == "Dry Dry Desert", "own title wins over a numeric file name");
    check(displayNameFor("Mushroom Forest", "") == "Mushroom Forest", "a word file name is kept");
    check(displayNameFor("Mushroom Forest", "A Better Title") == "A Better Title", "title beats the file name");
    check(displayNameFor("8-13", "") == "World 8-13", "world-stage number");
    check(displayNameFor("1-1", "1-1") == "World 1-1", "a numeric title does not count as a name");
    check(displayNameFor("534515", "") == "Level 534515", "long number");
    check(displayNameFor("534", "") == "Level 0534", "short number padded");
    check(displayNameFor("2019_10_05", "  ") == "Level 2019_10_05", "date-like name, blank title");
    check(displayNameFor("", "") == "Untitled level", "nothing at all");
    check(displayNameFor("  Spaces  ", "  ") == "Spaces", "trimmed");
    check(displayNameFor("1-2-3", "") == "Level 1-2-3", "not a world-stage number");
    check(looksNumeric("1-1") && looksNumeric("534515") && looksNumeric("2019 10.05") && !looksNumeric("World 1-1") && !looksNumeric("") && !looksNumeric("-"),
          "looksNumeric");
    for (const char* stem : {"1-1", "6-10", "534515", "0", "7", "12-3"}) check(!looksNumeric(displayNameFor(stem, "")), std::string("never numeric: ") + stem);
    // Downloaded levels: "<Title> [<online id>]" (Beta 6, Anthony: the pause card read "Bowser's Secret Base [1482863886150537288]").
    check(stripOnlineId("Bowser's Secret Base [1482863886150537288]") == "Bowser's Secret Base", "stripOnlineId: the id goes");
    check(stripOnlineId("  Mushroom Forest  ") == "Mushroom Forest", "stripOnlineId: no id, only trimmed");
    check(stripOnlineId("World [1-1]") == "World [1-1]" && stripOnlineId("Mario [beta]") == "Mario [beta]" && stripOnlineId("Odd []") == "Odd []",
          "stripOnlineId: only a trailing bracket of digits counts");
    check(stripOnlineId("[123]") == "[123]", "stripOnlineId: a name that is only the bracket keeps it");
    check(displayNameFor("Bowser's Secret Base [1482863886150537288]", "") == "Bowser's Secret Base",
          "file name of a downloaded level without a saved title: no id");
    check(displayNameFor("Bowser's Secret Base [1482863886150537288]", "Bowser's Base") == "Bowser's Base", "its own saved title wins");
    check(displayNameFor("x [99]", "Sunset Duty [1566285987120812193]") == "Sunset Duty", "a title carrying an id loses it too");

    // 2. real data
    if (argc < 2) { std::printf("level names: no data folders given, real-level part skipped\n"); return failures ? 1 : 0; }
    const std::vector<std::string> dirs(argv + 1, argv + argc);
    std::vector<LevelInfo> all = scanGameLevels(dirs);
    std::map<std::string, int> kinds;  // group -> count per kind: title / file / label
    int own = 0, file = 0, label = 0, broken = 0;
    std::vector<std::string> examples;
    for (LevelInfo& lv : all) {
        if (!loadMeta(lv)) { ++broken; continue; }
        const std::string shown = displayName(lv);
        check(!shown.empty() && !looksNumeric(shown), "named: " + lv.path + " -> '" + shown + "'");
        if (!lv.title.empty() && !looksNumeric(lv.title)) ++own;
        else if (!looksNumeric(lv.name)) ++file;
        else {
            ++label;
            if (examples.size() < 6) examples.push_back(lv.name + " -> " + shown);
        }
    }
    const int ok = own + file + label;
    std::printf("%zu levels: %d own title, %d file name, %d made from a number (%d broken/unreadable)\n", all.size(), own, file, label, broken);
    for (const std::string& e : examples) std::printf("  e.g. %s\n", e.c_str());
    check(!all.empty(), "found some levels");
    check(ok == 0 || (own + file) * 100 / ok >= 50, "most levels have a real name (not just a number)");
    std::printf(failures ? "level names: %d FAILED\n" : "level names passed\n", failures);
    return failures ? 1 : 0;
}
