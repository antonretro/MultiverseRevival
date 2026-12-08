// Enemies inside blocks (ours, Mario Maker style): a Goomba / Koopa dropped on a ? / Brick / Hidden block is stored in the
// add-on level list "MVREnemyBlock" ([{"Index","Type"}]); the original's own "Item" list is never touched, so the original
// game loads such a level and just ignores the extra key. In play the enemy rises out of the block's top when it is hit.
//   1. save / load round trip of the field, and a level without it loads and saves exactly as before
//   2. play: hit a brick / ? block from below -> the block is used, the enemy rises (not yet a threat), then walks active
// Run: build/mvr_enemy_block_tests <game data folder> [more folders]
#include <SDL.h>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <string>
#include <vector>
#include "engine/assets/Level.h"
#include "engine/assets/LevelWriter.h"
#include "game/states/LevelViewer.h"

using namespace mvr;
using nlohmann::json;

static int failures = 0;
#define CHECK(c, msg)                                   \
    do {                                                \
        if (!(c)) { ++failures; std::printf("FAIL: %s\n", msg); } \
    } while (0)

int main(int argc, char** argv) {
    std::vector<std::string> dirs;
    std::string proofPath;  // --make-proof <file>: also writes the small level the proof shots use (a Goomba in a brick, a Koopa in a ? block)
    for (int i = 1; i < argc; ++i) {
        if (std::string(argv[i]) == "--make-proof" && i + 1 < argc) proofPath = argv[++i];
        else dirs.push_back(argv[i]);
    }
    if (dirs.empty()) { std::printf("usage: mvr_enemy_block_tests <data folder>...\n"); return 2; }
    SDL_Init(SDL_INIT_VIDEO);
    SDL_Window* win = SDL_CreateWindow("enemy blocks", 0, 0, 416, 240, SDL_WINDOW_HIDDEN);
    SDL_Renderer* r = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE | SDL_RENDERER_TARGETTEXTURE);
    LevelViewer v(r, dirs);
    const std::string path = (std::filesystem::temp_directory_path() / "mvr_enemy_block_test.sfmb_map").string();

    // ---- 1. data: round trip ----
    v.newLevel("Enemy blocks");
    const int w = v.level().widthTiles;
    v.editTile(12, 8, 1);   // brick
    v.editTile(14, 8, 2);   // ? block
    v.editTile(16, 8, 3);   // hidden block
    v.editTile(18, 8, 1);   // brick with a normal item (control)
    v.setItemAt(12, 8, 3001);
    v.setItemAt(14, 8, 3002);
    v.setItemAt(16, 8, 3017);
    v.setItemAt(18, 8, 2002);
    CHECK(v.levelData().contains("MVREnemyBlock") && v.levelData()["MVREnemyBlock"].size() == 3, "three enemies stored in MVREnemyBlock");
    bool enemyInItems = false;
    for (const auto& o : v.levelData()["Item"]) enemyInItems |= o.value("Type", 0) >= 3000;
    CHECK(!enemyInItems, "no enemy type ever goes into the original's Item list");
    CHECK(v.enemyContentAt(12, 8) == 3001 && v.enemyContentAt(14, 8) == 3002 && v.enemyContentAt(16, 8) == 3017, "enemyContentAt reads them back");
    CHECK(v.itemAt(18, 8) == 2002 && v.enemyContentAt(18, 8) == 0, "an item block keeps its item, no enemy");
    // a Piranha (lives in pipes) and a non-container tile are refused as contents
    v.editTile(20, 8, 1);
    v.setItemAt(20, 8, 3003);
    CHECK(v.enemyContentAt(20, 8) == 0, "a Piranha Plant is not accepted inside a block");
    v.editTile(22, 8, 4);
    v.setItemAt(22, 8, 3001);
    CHECK(v.enemyContentAt(22, 8) == 0, "a non-container tile does not hold an enemy");
    v.setItemAt(20, 8, 0);
    v.setItemAt(22, 8, 0);
    const json before = v.levelData()["MVREnemyBlock"];
    const json itemsBefore = v.levelData()["Item"];
    v.saveLevelAs(path, false);
    const Level back = loadLevel(path);
    CHECK(back.raw.contains("MVREnemyBlock") && back.raw["MVREnemyBlock"] == before, "save -> load: MVREnemyBlock identical");
    json itemsBack = back.raw.value("Item", json::array());
    const json wantItems = itemsBefore;
    CHECK(itemsBack == wantItems, "save -> load: the original's Item list identical");
    CHECK(back.tileAt(12, 8) == 1 && back.tileAt(14, 8) == 2 && back.tileAt(16, 8) == 3, "the blocks themselves are untouched");
    // a viewer reading it back gives the same contents
    {
        LevelViewer v2(r, dirs);
        v2.newLevel("Reload");
        v2.levelData() = back.raw;
        v2.applySettings();
        CHECK(v2.enemyContentAt(12, 8) == 3001 && v2.enemyContentAt(14, 8) == 3002 && v2.enemyContentAt(16, 8) == 3017, "a viewer reading the saved level sees the enemy contents");
    }
    // A level without the field: nothing added on save, the Item list as it was
    v.newLevel("Plain");
    v.editTile(12, 8, 1);
    v.setItemAt(12, 8, 2002);
    const json plainItems = v.levelData()["Item"];
    CHECK(!v.levelData().contains("MVREnemyBlock"), "a level with no enemy block has no MVREnemyBlock key");
    v.saveLevelAs(path, false);
    const Level plain = loadLevel(path);
    CHECK(!plain.raw.contains("MVREnemyBlock"), "save -> load without the field: no key appears");
    CHECK(plain.raw.value("Item", json::array()) == plainItems, "...and its Item list is exactly as before");
    std::filesystem::remove(path);

    if (!proofPath.empty()) {
        v.newLevel("Enemy blocks proof");
        v.editTile(8, 10, 1);
        v.editTile(11, 10, 2);
        v.setItemAt(8, 10, 3001);   // Goomba in a brick
        v.setItemAt(11, 10, 3004);  // Red Koopa in a ? block
        v.levelData()["MapObject"][0]["X"] = 8;  // Mario starts right under the brick: one jump hits it
        v.saveLevelAs(proofPath, false);
        std::printf("proof level written: %s\n", proofPath.c_str());
    }

    // ---- 2. play ----
    for (uint16_t tile : {uint16_t(1), uint16_t(2), uint16_t(3)}) {
        v.newLevel("Enemy block play");
        const int bx = 12, by = 8;
        v.startPlaytest(40.0f, static_cast<float>((v.level().heightTiles - 3) * 16));  // Mario far away
        // Set the contents the way the editor does (before play would reload the level): go through the viewer's own data.
        v.editTile(bx, by, tile);
        v.setItemAt(bx, by, 3001);
        const size_t enemiesBefore = v.enemies().size();
        CHECK(v.emergingEnemyCount() == 0, "nothing is emerging before the hit");
        v.testHitBlock(bx, by);
        CHECK(v.level().tileAt(bx, by) == 5, "the block acts as a used block afterwards");
        CHECK(v.emergingEnemyCount() == 1 && v.enemies().size() == enemiesBefore, "the enemy starts rising (not yet a live enemy)");
        int popped = -1;
        for (int t = 1; t <= 40; ++t) {
            v.tick();
            if (popped < 0 && v.enemies().size() == enemiesBefore + 1) popped = t;
        }
        CHECK(popped >= 16 && popped <= 20, "the enemy joins the level after ~16-20 ticks");
        CHECK(v.emergingEnemyCount() == 0 && v.enemies().size() == enemiesBefore + 1, "exactly one enemy came out");
        if (v.enemies().size() == enemiesBefore + 1) {
            const Enemy& e = v.enemies().back();
            CHECK(e.type() == 3001 && e.active(), "it is a Goomba and active");
            CHECK(e.y() <= by * 16 + 1.0f && e.y() >= by * 16 - 2.0f, "it stands on top of the block");
            CHECK(std::abs(e.x() - (bx * 16 + 8.0f)) < 24.0f, "it is above / next to the block");
        }
        // second hit: the block is spent, nothing more comes out
        v.testHitBlock(bx, by);
        for (int t = 0; t < 30; ++t) v.tick();
        CHECK(v.enemies().size() == enemiesBefore + 1, "a used block gives nothing more");
    }
    // an item block still works the old way
    {
        v.newLevel("Item block");
        v.startPlaytest(40.0f, static_cast<float>((v.level().heightTiles - 3) * 16));
        v.editTile(12, 8, 2);
        v.setItemAt(12, 8, 2002);
        const size_t items = v.items().size();
        v.testHitBlock(12, 8);
        CHECK(v.items().size() == items + 1 && v.emergingEnemyCount() == 0, "a block with an item still gives the item");
    }
    std::printf(failures ? "\n%d FAILED\n" : "\nall passed\n", failures);
    std::fflush(stdout);
    std::_Exit(failures ? 1 : 0);
}
