#pragma once
// The batch tools of MarioMapEditor.exe's right-click menu (its string table: "Insert empty page at current position", "Create
// Balanced Lift", "Create PiranhaPlant on all pipes", "Change all Mushrooms to Mushroom/Flowers", "Clear current stage", "Clear
// ground blocks", "Auto building > Underground Bonus Stage", "Check valid") [C names]. What each one does exactly is ours: that
// program was never decompiled. These work on a stage's data only; Editor::stageTool (StageTools.cpp) puts them in the menu.
#include <string>
#include <vector>
#include <nlohmann/json.hpp>
#include "game/states/LevelViewer.h"

namespace mvr::stagetools {

// Opens an empty page (16 columns) at column `col`: everything from there on moves right. False: the stage is at its widest.
bool insertPage(LevelViewer::Snapshot& s, int col);

// A Piranha Plant on every upright pipe that has none and whose mouth is free. Returns how many.
int plantsOnPipes(LevelViewer::Snapshot& s);

// Every Mushroom (free or in a block) becomes "Fire Flower or Mushroom" (2100). Returns how many.
int mushroomsToFlowers(nlohmann::json& stage);

// Same palette group, current area only. A negative result means the pair is incompatible.
int replaceType(LevelViewer::Snapshot& s, int from, int to);

// Every ground tile goes. Returns how many.
int clearGround(LevelViewer::Snapshot& s);

// Tiles, items and objects go; the start point, the size and all settings stay. Returns how many things went.
int clearStage(LevelViewer::Snapshot& s);

// A one-screen bonus room: an arrival pipe in the ceiling (exit 0), coins on a brick ledge and a pipe back to stage `backTo`, exit
// `backExit`. theme "" = the main stage's.
nlohmann::json bonusRoom(const std::string& name, const std::string& theme, const std::string& backTo, int backExit);

// The lowest exit number no pipe or exit marker of the stage has yet.
int freeExitIndex(const nlohmann::json& stage);

struct Problem {
    int stage = 0;           // 0 main, 1..4
    std::string group;       // the object's list, "" when it is about the whole level
    int index = -1;
    std::string text;
};
// What keeps a level from working, by the game's own pairing rules (LevelViewerDoors.cpp, LevelViewer.cpp warps, Lift.h). `stages`
// are Main, Sub1..Sub4 (null = not there); ownName is the level's file name, which pipes may use for the main stage.
std::vector<Problem> check(const std::vector<const nlohmann::json*>& stages, const std::string& ownName);

}  // namespace mvr::stagetools
