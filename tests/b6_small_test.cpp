// Beta 6 small fixes: the POW (Demo 2.1) and the Custom Enemy palette tiles. build/mvr_b6_small_tests [game data folder ...]
#include <SDL.h>

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <vector>

#include "game/objects/Enemy.h"
#include "game/objects/PowBlock.h"
#include "game/states/LevelViewer.h"

using namespace mvr;
namespace fs = std::filesystem;

static int failures = 0;
#define CHECK(cond, msg)                                                                         \
    do {                                                                                         \
        if (!(cond)) { std::printf("FAIL: %s (%s:%d)\n", msg, __FILE__, __LINE__); ++failures; } \
        else std::printf("ok:   %s\n", msg);                                                     \
    } while (0)

static void put(LevelViewer& v, const char* group, nlohmann::json o) {
    nlohmann::json& list = v.levelData()[group];
    if (!list.is_array()) list = nlohmann::json::array();
    list.push_back(std::move(o));
    v.objectsChanged();
}

static void powTest(SDL_Renderer* r, const std::vector<std::string>& dirs) {
    CHECK(PowBlock::comboScore(0) == 100 && PowBlock::comboScore(3) == 500 && PowBlock::comboScore(7) == 8000 &&
              PowBlock::comboScore(20) == 10000, "POW combo scores are Demo 2.1's");
    LevelViewer v(r, dirs);
    v.newLevel("pow", false);
    put(v, "EventObject", {{"Type", 6026}, {"X", 160.0}, {"Y", 208.0}});
    put(v, "Enemy", {{"Type", 3001}, {"X", 260.0}, {"Y", 208.0}});  // on the ground, on screen
    put(v, "Enemy", {{"Type", 3001}, {"X", 300.0}, {"Y", 64.0}});   // in the air
    v.startPlaytest(40, 208);
    for (int i = 0; i < 3; ++i) v.tick();
    v.testPlaceItem(Item::Kind::Coin, 12, 6, 2001);
    const int score = v.score();
    CHECK(v.enemies().size() == 2 && v.batch3().powBlocks.size() == 1, "POW stage set up");
    v.testPowSlam(0);
    for (int i = 0; i < 2; ++i) v.tick();
    CHECK(v.enemies()[0].state() != Enemy::State::Walk, "POW knocks out an enemy standing on screen");
    CHECK(v.enemies()[1].state() == Enemy::State::Walk, "POW leaves an airborne enemy alone");
    CHECK(v.score() == score + 100, "the quake's first kill scores 100");
    const float coinY = v.items()[0].y();
    for (int i = 0; i < 20; ++i) v.tick();
    CHECK(v.items()[0].y() > coinY + 16.0f && v.items()[0].state() == Item::State::Active, "a coin on screen falls and stays");
}

int main(int argc, char** argv) {
    std::vector<std::string> dirs(argv + 1, argv + argc);
    if (dirs.empty())
        if (const char* home = std::getenv("USERPROFILE")) dirs.push_back(std::string(home) + "/Downloads/Multiverse Revival/Data/Demo 2.1");
    SDL_Init(SDL_INIT_VIDEO);
    SDL_Window* win = SDL_CreateWindow("b6 small test", 0, 0, 416, 240, SDL_WINDOW_HIDDEN);
    SDL_Renderer* r = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE | SDL_RENDERER_TARGETTEXTURE);
    powTest(r, dirs);
    SDL_DestroyRenderer(r);
    SDL_DestroyWindow(win);
    SDL_Quit();
    std::printf(failures ? "\n%d FAILED\n" : "\nall passed\n", failures);
    return failures ? 1 : 0;
}
