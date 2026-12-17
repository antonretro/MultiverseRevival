#pragma once
#include <functional>
#include <string>

namespace mvr {

struct StagePackInfo;

// N-29 (Anthony, Dec 16: "It should be the world that it is part of"; replaces #118's always "1-1"): what the HUD shows after
// WORLD. Demo 2.1's HUD (FUN_005b1be0) prints the root stage's name (Stage + 0x428, the file name given to Stage::Load,
// FUN_005781b0); ours keeps that as the last resort and prefers the world the level belongs to.
namespace worldlabel {

// "6-2", "12-4": digits, one dash, digits.
bool isWorldNumber(const std::string& s);
// The first "<digits>-<digits>" word of a title ("6-2", "World 6-2", "[DEMO] 1-4 Skewer Sanctum" -> "1-4"); "" if none.
std::string fromTitle(const std::string& title);
// A stage's place in its pack, 1-based, by the pack's play order (firstStage, then nextStage with each level's
// NextStageName, read by `nextNameOf(path)`); 0 when the file is not reached.
int packPosition(const StagePackInfo& pack, const std::string& file, const std::function<std::string(const std::string&)>& nextNameOf);
// The label for a pack stage played on its own: its own number when the file is named like "1-3", else "1-<place>"
// (a pack is one world, as AppContext::runStageLabel numbers a run).
std::string packLabel(const std::string& fileStem, int position);
// The HUD's world, first that applies: (1) `placeLabel` (a run's stage, or a pack stage's place: packLabel);
// (2) a file named like "1-1".."8-4" (built-in stages); (3) the title's world number; (4) the file name (Demo 2.1).
std::string hudWorld(const std::string& placeLabel, const std::string& fileStem, const std::string& title);

// Demo 2.1's layout of the name under WORLD (FUN_005b1be0): up to 3 characters " %s" (one space in front), 4 "&%s"
// (DAT_00c1bb8c; drawn as half a space [I]), 5 or more "%s\n%s": the first 5 characters, then the rest on a second line.
struct Lines {
    std::string top, bottom;
    int indentHalves = 0;  // leading space in half character cells: 2 (" "), 1 ("&"), 0
};
Lines layout21(const std::string& name);

}  // namespace worldlabel
}  // namespace mvr
