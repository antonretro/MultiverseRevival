// Yoshi in the real play loop (LevelViewer, hidden window), checked against the original's behaviour (decomp + Demo 2.1):
// pits, Piranha Plants, shell stomps, run animation. Shots (--shots <dir>) are the renderer's own frames.
// Run: build/mvr_batch3_yoshi_tests [game data folder ...] [--shots <dir>]   (exit code 0 = all passed)
#include <SDL.h>
#include <SDL_image.h>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <vector>
#include "game/objects/Enemy.h"
#include "game/objects/Vehicles.h"
#include "game/states/LevelViewer.h"

using namespace mvr;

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

static SDL_Renderer* gR = nullptr;
static SDL_Texture* gT = nullptr;
static std::string gShots;
static void shot(LevelViewer& v, const std::string& name) {
    if (gShots.empty()) return;
    SDL_SetRenderTarget(gR, gT);
    v.render(1.0);
    SDL_Surface* s = SDL_CreateRGBSurfaceWithFormat(0, 416, 240, 32, SDL_PIXELFORMAT_ARGB8888);
    SDL_RenderReadPixels(gR, nullptr, SDL_PIXELFORMAT_ARGB8888, s->pixels, s->pitch);
    IMG_SavePNG(s, (std::filesystem::path(gShots) / (name + ".png")).string().c_str());
    SDL_FreeSurface(s);
    SDL_SetRenderTarget(gR, nullptr);
}

static void dig(LevelViewer& v, int tx0, int tx1) {
    for (int tx = tx0; tx <= tx1; ++tx)
        for (int ty = 13; ty < v.level().heightTiles; ++ty) v.editTile(tx, ty, 0);
}

static void inGame(const std::vector<std::string>& dirs) {
    SDL_Init(SDL_INIT_VIDEO);
    IMG_Init(IMG_INIT_PNG);
    SDL_Window* win = SDL_CreateWindow("yoshi play test", 0, 0, 416, 240, SDL_WINDOW_HIDDEN);
    gR = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE | SDL_RENDERER_TARGETTEXTURE);
    gT = SDL_CreateTexture(gR, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, 416, 240);
    LevelViewer v(gR, dirs);
    PlayerInput right;
    right.right = true;
    auto died = [&]() { return v.takeEvent() == LevelViewer::Event::Died; };

    // 1. A Yoshi that runs off after a hit must fall into a pit and be gone, not stand on the stage's bottom edge.
    {
        v.newLevel("yoshi pit run");
        dig(v, 18, 40);  // pit from x 288 to 656
        put(v, "Vehicle", {{"Type", 8001}, {"X", 200.0}, {"Y", 208.0}});
        put(v, "Enemy", {{"Type", 3001}, {"X", 230.0}, {"Y", 208.0}});
        v.startPlaytest(200, 150);
        for (int i = 0; i < 90 && v.batch3().yoshiRider < 0; ++i) v.tick();
        bool ran = false;
        for (int i = 0; i < 300 && !ran; ++i) { v.tick(); ran = v.batch3().yoshis[0].runaway(); }
        CHECK(ran, "pit: the hit sends Yoshi running");
        float maxY = 0;
        bool shotFall = false, shotStage = false;
        const float stageH = static_cast<float>(v.level().heightTiles * 16);
        for (int i = 0; i < 700; ++i) {
            v.tick();
            const YoshiVehicle& y = v.batch3().yoshis[0];
            if (!y.gone()) maxY = std::max(maxY, y.y());
            if (!shotFall && y.y() > 230.0f && !y.gone()) { shot(v, "pit_runaway_falling"); shotFall = true; }
            if (i == 500) shot(v, "pit_runaway_after");
            (void)shotStage;
        }
        std::printf("      runaway Yoshi: max y %.1f (stage bottom %.0f), gone %d\n", maxY, stageH, v.batch3().yoshis[0].gone() ? 1 : 0);
        CHECK(v.batch3().yoshis[0].gone(), "pit: a Yoshi that fell out of the stage is gone (no standing on the bottom edge)");
        CHECK(maxY > stageH, "pit: Yoshi falls through the stage's bottom, there is no floor under the pit");
    }

    // 2. Riding Yoshi over a pit: Mario falls with him and dies.
    {
        v.newLevel("yoshi pit ride");
        dig(v, 18, 40);
        put(v, "Vehicle", {{"Type", 8001}, {"X", 200.0}, {"Y", 208.0}});
        v.startPlaytest(200, 150);
        for (int i = 0; i < 90 && v.batch3().yoshiRider < 0; ++i) v.tick();
        CHECK(v.batch3().yoshiRider == 0, "ride pit: mounted");
        v.setTestInput(right);
        bool dead = false;
        bool shotted = false;
        int i = 0;
        for (; i < 600 && !dead; ++i) {
            v.tick();
            dead = died();
            if (!shotted && v.playerY() > 232.0f) { shot(v, "pit_ride_falling"); shotted = true; }
        }
        v.setTestInput({});
        std::printf("      ridden: died after %d ticks, player y %.1f\n", i, v.playerY());
        CHECK(dead, "ride pit: Mario on Yoshi walks into a pit and dies");
    }

    // 3. Piranha Plants are edible (Demo FUN_0046cd50: every Piranha but type 0xbcc, the Muncher).
    for (int type : {3003, 3026, 3020}) {
        v.newLevel("yoshi piranha");
        put(v, "Vehicle", {{"Type", 8001}, {"X", 200.0}, {"Y", 208.0}});
        put(v, "Enemy", {{"Type", type}, {"X", 238.0}, {"Y", 208.0}});
        v.startPlaytest(200, 150);
        for (int i = 0; i < 90 && v.batch3().yoshiRider < 0; ++i) v.tick();
        bool eaten = false;
        PlayerInput run;
        run.run = true;
        for (int attempt = 0; attempt < 12 && !eaten; ++attempt) {
            v.setTestInput(run);
            v.tick();
            v.setTestInput({});
            for (int i = 0; i < 40 && !eaten; ++i) {
                v.tick();
                if (attempt == 0 && i == 10) shot(v, "piranha_tongue_" + std::to_string(type));
                for (const Enemy& e : v.enemies()) if (e.type() == type && e.state() == Enemy::State::Gone) eaten = true;
            }
            for (int i = 0; i < 20; ++i) v.tick();
        }
        const std::string m = "piranha " + std::to_string(type) + ": " + (type == 3020 ? "the Muncher is NOT edible" : "Yoshi's tongue eats it");
        CHECK(type == 3020 ? !eaten : eaten, m.c_str());
    }
}

int main(int argc, char** argv) {
    std::vector<std::string> dirs;
    for (int i = 1; i < argc; ++i) {
        const std::string a = argv[i];
        if (a == "--shots" && i + 1 < argc) gShots = argv[++i];
        else dirs.push_back(a);
    }
    if (dirs.empty()) {
        if (const char* home = std::getenv("USERPROFILE")) dirs.push_back(std::string(home) + "/Downloads/SFMB-DEMO2.1");
        dirs.push_back("recovery/data/v5.22");
    }
    if (!gShots.empty()) std::filesystem::create_directories(gShots);
    inGame(dirs);
    std::printf(failures ? "\n%d FAILED\n" : "\nall passed\n", failures);
    return failures ? 1 : 0;
}
