// Makes the first-time tutorial level (ours, 1.0 Beta 4) with the editor's own level code (LevelViewer's editing calls:
// newLevel, resizeLevel, editTile, setItemAt, switchStage, levelData + objectsChanged, saveLevelJson), so the result is a
// normal level the editor opens and changes like any other. Our own layout, SMB style, 8 pages:
//   walk -> run -> jump (a 2-high wall, then a 2-wide pit) -> stomp (Goomba) -> ? blocks (coin, Mushroom) -> power-up ->
//   checkpoint -> pipe (down into an underground room with coin blocks, out of a second pipe) -> flagpole + castle.
// The tip boxes (Ours/Tutorial/tutorial.json) are placed by tile column to match the sections below.
// Run: build/mvr_make_tutorial <out .map> <game data folder> [more folders]
#include <SDL.h>
#include <SDL_image.h>
#include <cstdio>
#include <string>
#include <vector>
#include "engine/assets/GroundAutoTile.h"
#include "game/states/LevelViewer.h"

using namespace mvr;
using nlohmann::json;

namespace {
constexpr int T = 16;
constexpr int kGroundTop = 13;  // top ground row of a one-screen level (rows 13..15)
constexpr uint16_t kBrick = 1, kItemBlock = 2, kHardBrick = 6;

void hole(LevelViewer& v, int x0, int x1) {
    for (int x = x0; x <= x1; ++x)
        for (int y = kGroundTop; y < 16; ++y) v.editTile(x, y, 0);
}
json& list(LevelViewer& v, const char* name) {
    json& j = v.levelData()[name];
    if (!j.is_array()) j = json::array();
    return j;
}
}  // namespace

int main(int argc, char** argv) {
    if (argc < 3) {
        std::printf("usage: mvr_make_tutorial <out .map> <game data folder> [more folders]\n");
        return 2;
    }
    const std::string out = argv[1];
    std::vector<std::string> dirs(argv + 2, argv + argc);
    SDL_Init(SDL_INIT_VIDEO);
    IMG_Init(IMG_INIT_PNG);
    SDL_Window* win = SDL_CreateWindow("tutorial", 0, 0, 416, 240, SDL_WINDOW_HIDDEN);
    SDL_Renderer* r = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE | SDL_RENDERER_TARGETTEXTURE);
    LevelViewer v(r, dirs);

    v.newLevel("Tutorial");
    v.resizeLevel(8, 1);  // 128 tiles wide
    json& d = v.levelData();
    d["Title"] = "Tutorial";
    d["Creator"] = "Multiverse Revival";
    d["GameTheme"] = "SMB";
    d["Theme"] = "Overworld";
    d["Time"] = 400;
    d["NextStageName"] = "";
    v.applySettings();

    // Jump: a 2-high wall of hard blocks (x 36-37), then a 2-wide pit (x 46-47).
    for (int x = 36; x <= 37; ++x)
        for (int y = kGroundTop - 2; y < kGroundTop; ++y) v.editTile(x, y, kHardBrick);
    hole(v, 46, 47);

    // Stomp: one Goomba walking towards Mario on the flat (feet on the ground, pixels).
    list(v, "Enemy").push_back({{"Type", 3001}, {"X", 64 * T + 8}, {"Y", kGroundTop * T}});

    // ? blocks: coin, brick, brick, Mushroom (row 9, four tiles above the ground: hit from below).
    v.editTile(72, 9, kItemBlock);
    v.editTile(73, 9, kBrick);
    v.editTile(74, 9, kBrick);
    v.editTile(75, 9, kItemBlock);
    v.objectsChanged();
    v.setItemAt(72, 9, 2001);  // Coin
    v.setItemAt(75, 9, 2002);  // Mushroom

    // Checkpoint, then the pipe section: the first pipe goes down into Sub1, the second brings Mario back up.
    json& mo = list(v, "MapObject");
    mo.push_back({{"Type", 1008}, {"X", 88}, {"Y", kGroundTop - 1}});
    mo.push_back({{"Type", 1001}, {"X", 98}, {"Y", kGroundTop - 2}, {"PipeType", 4}, {"StageName", "Sub1"}, {"ExitIndex", 0},
                  {"Direction", 0}, {"Length", 0}});
    mo.push_back({{"Type", 1001}, {"X", 108}, {"Y", kGroundTop - 2}, {"UseAsExitIndex", 1}, {"Direction", 0}, {"Length", 0}});

    // Goal: flagpole + small castle (positions as Classic 1-1 stores them: pole x centred on its tile, base on y 192).
    v.editTile(117, kGroundTop - 1, kHardBrick);  // the pole stands on a hard block, as in 1-1
    json& ev = list(v, "EventObject");
    ev.push_back({{"Type", 6001}, {"X", 117 * T + 8}, {"Y", (kGroundTop - 1) * T}});
    ev.push_back({{"Type", 6002}, {"X", 123 * T + 8}, {"Y", kGroundTop * T}, {"IsBigCastle", false}});
    v.objectsChanged();

    // Sub1: an underground room, one screen wide, with coin blocks and the pipe back up.
    v.switchStage(1);
    v.resizeLevel(1, 1);
    v.levelData()["Theme"] = "Underground";
    v.applySettings();
    for (int x = 0; x < 16; ++x) v.editTile(x, 0, kBrick);  // ceiling
    for (int y = 1; y < kGroundTop; ++y) v.editTile(0, y, kBrick);  // left wall
    for (int x = 4; x <= 9; ++x) v.editTile(x, 9, kItemBlock);
    v.objectsChanged();
    for (int x = 4; x <= 9; ++x) v.setItemAt(x, 9, 2001);
    {
        json& smo = list(v, "MapObject");
        smo.push_back({{"Type", 1006}, {"X", 2}, {"Y", 2}, {"ExitIndex", 0}});  // where Mario drops in
        smo.push_back({{"Type", 1001}, {"X", 12}, {"Y", kGroundTop - 2}, {"PipeType", 4}, {"StageName", "Main"}, {"ExitIndex", 1},
                       {"Direction", 0}, {"Length", 0}});
    }
    v.objectsChanged();
    v.switchStage(0);

    try {
        v.saveLevelJson(out);
    } catch (const std::exception& e) {
        std::printf("FAIL save: %s\n", e.what());
        return 1;
    }
    std::printf("wrote %s\n", out.c_str());
    SDL_DestroyRenderer(r);
    SDL_DestroyWindow(win);
    return 0;
}
