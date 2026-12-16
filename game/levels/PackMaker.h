#pragma once
// Make your own stage pack (Beta 7, Anthony Dec 14: "you can make your own stage packs"). Logic only, no SDL.
//
// Evidence. [C] = confirmed, [I] = inferred, ours = not in the original.
//   [I] The original editor saves a level into a stage pack folder ("ForStagePack", "Select Stage Pack", strings in v7.8 /
//       Demo 2.1 MarioMapEditor.exe; the editor is not decompiled) and chains stages with NextStageName / InitialStage.
//   [C] The pack file is "StagePack.json" (v5.22 / v7.8, plain JSON: Name, Creator, InitialStage), read by PlayModes.cpp.
//   ours: a pack made here lives in MyLevels/<name>/ with copies of the player's levels, its play order in our "Stages" key
//       (the original ignores it; InitialStage is always the first, so the original still starts it right), and moving,
//       removing and adding stages edit that list. A copy has the same content as its level, so the level's clear check
//       (keyed by the level code's CRC, OnlineLevelStore) also covers the pack's copy for the upload.
#include <string>
#include <vector>

namespace mvr::packmaker {

struct MyPack {
    std::string dir, name, creator;
    std::vector<std::string> stages;  // level files in play order
    std::vector<std::string> sources; // per stage: the MyLevels level file name it was copied from ("" = unknown), for Upload
    int serverId = 0;                 // installed from the levels server ("ServerPackId"): not the player's own pack
    int uploadedId = 0;               // "UploadedPackId": this pack's id on the levels server after Upload
};

// The packs in MyLevels (sub-folders with a StagePack.json or level files), by name. Packs installed from the server are
// listed too (serverId > 0) so the screen can show them, but they are not edited.
std::vector<MyPack> list(const std::string& myDir);
MyPack load(const std::string& dir);

// A new empty pack folder MyLevels/<name>/ with its StagePack.json. False (error set) for an empty or used name.
bool create(const std::string& myDir, const std::string& name, const std::string& creator, std::string& dir, std::string& error);
// Copies `levelFile` into the pack as its last stage (a free file name next to the others).
bool addLevel(const std::string& packDir, const std::string& levelFile, std::string& error);
// Moves stage `index` up (delta -1) or down (+1).
bool move(const std::string& packDir, int index, int delta, std::string& error);
// Takes stage `index` out of the pack and deletes the pack's copy (the level in MyLevels stays).
bool remove(const std::string& packDir, int index, std::string& error);
// Remembers the server id after an upload (later uploads say "already uploaded"; editing after approval is 1.x).
bool setUploadedId(const std::string& packDir, int id, std::string& error);

}  // namespace mvr::packmaker
