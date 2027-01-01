// Clear sequences never stall (docs/gameflow_parity.md, castle soft-lock plan).
// Run: build/mvr_goal_flow_tests <game data folder> [more folders]   (each needs Resources/Map)
// A shipped level that a scripted autoplay clears with the clear-check start (stop at goal) is played again in FREE PLAY (stop at
// goal off, like a level opened from Levels / Stage Select). The old code restarted the level at the end of the sequence or, with a
// goal box, reported a Cleared nobody handled. Now the sequence must end within N seconds with Event::Cleared, or by loading the
// level's next stage, and it must never end by restarting the same level.
#include <memory>
#include <SDL.h>
#include <SDL_image.h>
#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <string>
#include <vector>
#include "engine/assets/GroundAutoTile.h"
#include "engine/assets/Level.h"
#include "engine/assets/LevelWriter.h"
#include "engine/audio/Audio.h"
#include "game/states/LevelViewer.h"

using namespace mvr;

static int failures = 0;
static void check(bool ok, const std::string& what) {
    if (!ok) {
        ++failures;
        std::printf("FAIL %s\n", what.c_str());
    }
}

static PlayerInput script(int t) {
    PlayerInput in;
    in.right = true;
    in.run = true;
    in.jump = (t % 50) < 25;
    return in;
}

static void start(LevelViewer& v, size_t idx, bool stopAtGoal) {
    v.newGame();
    v.setStopAtGoal(stopAtGoal);
    v.openLevel(idx);
    v.setPlaying(true);
    v.releaseInput();
}

// Ticks the script on `idx` for at most `maxTicks`; returns the tick of the first Cleared (or -1) and fills `how`.
static int clearTick(LevelViewer& v, size_t idx, bool stopAtGoal, int maxTicks, bool& movedOn) {
    start(v, idx, stopAtGoal);
    movedOn = false;
    for (int t = 0; t < maxTicks; ++t) {
        v.setTestInput(script(t));
        v.tick();
        const LevelViewer::Event ev = v.takeEvent();
        if (ev == LevelViewer::Event::Cleared) return t;
        if (ev != LevelViewer::Event::None) return -1;
        if (v.currentLevel() != idx) { movedOn = true; return t; }  // the level's next stage was loaded
    }
    return -1;
}


// --- Synthetic levels: one goal type each, flat ground, Mario runs right ---------------------------------------------------------
// Positions are pixels (EventObject X / Y), the base of an object stands on the ground top.
static Level makeGoalLevel(const std::string& name, const nlohmann::json& events) {
    Level lv;
    lv.widthTiles = 4 * Level::kPageTiles;
    lv.heightTiles = Level::kPageTiles;
    lv.tiles.assign(static_cast<size_t>(lv.widthTiles) * lv.heightTiles, 0);
    const int g = lv.heightTiles - 3;
    for (int y = g; y < lv.heightTiles; ++y)
        for (int x = 0; x < lv.widthTiles; ++x) lv.tiles[static_cast<size_t>(y) * lv.widthTiles + x] = static_cast<uint16_t>(GroundAutoTile::kGround);
    lv.gameTheme = "SMB";
    lv.theme = "Overworld";
    lv.title = name;
    lv.raw = {{"Version", "Neoarc's Mario Map v2.4"}, {"Title", name}, {"Creator", "Multiverse Revival"}, {"GameTheme", "SMB"},
              {"Theme", "Overworld"}, {"MaxPage", 4}, {"MaxVerticalPage", 1}, {"Time", 120},
              {"MapObject", nlohmann::json::array({{{"Type", 1003}, {"X", 3}, {"Y", lv.heightTiles - 4}}})},
              {"EventObject", events}};
    return lv;
}

static nlohmann::json ev(int type, int xTile, int baseY, nlohmann::json extra = nlohmann::json::object()) {
    nlohmann::json o = {{"Type", type}, {"X", xTile * 16}, {"Y", baseY}};
    for (auto it = extra.begin(); it != extra.end(); ++it) o[it.key()] = it.value();
    return o;
}

// Free play (stop at goal off): the run must end with Cleared, or by loading another stage, within N seconds.
static void syntheticGoalTests(LevelViewer& v) {
    const int ground = (Level::kPageTiles - 3) * 16;
    struct Case { std::string name; nlohmann::json events; };
    const std::vector<Case> cases = {
        {"flag pole + castle door, no NextStageName", nlohmann::json::array({ev(6001, 20, ground), ev(6002, 30, ground)})},
        {"flag pole + big castle door", nlohmann::json::array({ev(6001, 20, ground), ev(6002, 30, ground, {{"IsBigCastle", true}})})},
        {"flag pole, no castle door", nlohmann::json::array({ev(6001, 20, ground)})},
        {"flag pole + door, NextStageName of a stage that does not exist", nlohmann::json::array({ev(6001, 20, ground), ev(6002, 30, ground)})},
        {"goal box", nlohmann::json::array({ev(6028, 20, ground)})},
        {"axe with no bridge", nlohmann::json::array({ev(6006, 20, ground)})},
        {"princess", nlohmann::json::array({ev(6007, 20, ground)})},
    };
    std::filesystem::create_directories("temp");
    int i = 0;
    for (const Case& c : cases) {
        Level lv = makeGoalLevel(c.name, c.events);
        if (c.name.find("does not exist") != std::string::npos) lv.raw["NextStageName"] = "NoSuchStage";
        const std::string file = "temp/goal_flow_" + std::to_string(i++) + ".sfmb_map";
        saveLevel(lv, file);
        const size_t idx = v.addLevelFile(file);
        // Run right and let the level's own goal end it: the whole walk (about 10 s) + the sequence (watchdog 45 s) + slack.
        constexpr int kMax = 60 * 70;
        start(v, idx, false);
        bool done = false;
        for (int t = 0; t < kMax && !done; ++t) {
            PlayerInput in;
            in.right = true;
            in.run = true;
            v.setTestInput(in);
            v.tick();
            const LevelViewer::Event e = v.takeEvent();
            if (e == LevelViewer::Event::Cleared) done = true;
            else if (e != LevelViewer::Event::None) break;
        }
        check(done, "synthetic goal \"" + c.name + "\": the clear sequence ends (Cleared) within 70 s and does not stall");
    }
}

// A-80: Mario runs off a ledge level with 12 tiles, over the pole's top. "Player can jump over" off: the walls stop him over the
// pole, he drops onto its top and clears (never earlier, in the air). On: he flies past it.
static void poleWallTest(LevelViewer& v) {
    const int ground = (Level::kPageTiles - 3) * 16;
    const float poleX = 20 * 16.0f, poleTop = ground - 160.0f;
    {   // Lakitu's Cloud: Mario rides it into the wall above the pole
        Level lv = makeGoalLevel("pole wall", nlohmann::json::array({ev(6001, 20, ground, {{"PlayerCanJumpOver", false}})}));
        saveLevel(lv, "temp/goal_flow_wall_cloud.sfmb_map");
        start(v, v.addLevelFile("temp/goal_flow_wall_cloud.sfmb_map"), false);
        v.startPlaytest(poleX - 60.0f, poleTop - 30.0f);
        v.setPlaying(true);
        v.testAddCloud(poleX - 60.0f, poleTop - 20.0f);
        float far = 0;
        for (int t = 0; t < 120; ++t) {
            PlayerInput in;
            in.right = true;
            v.setTestInput(in);
            v.tick();
            far = std::max(far, v.playerX());
        }
        check(far > poleX - 16 && far < poleX, "flagpole, jump over off: a ridden cloud stops at the wall (reached " + std::to_string(far - poleX) + ")");
    }
    for (const bool canJumpOver : {false, true})
        for (const bool fromRight : {false, true}) {
            Level lv = makeGoalLevel("pole wall", nlohmann::json::array({ev(6001, 20, ground, {{"PlayerCanJumpOver", canJumpOver}})}));
            const std::string file = std::string("temp/goal_flow_wall_") + (canJumpOver ? "on" : "off") + ".sfmb_map";
            saveLevel(lv, file);
            start(v, v.addLevelFile(file), false);
            v.startPlaytest(poleX + (fromRight ? 40.0f : -40.0f), poleTop - 180.0f);  // high enough to cross from a standing start
            v.setPlaying(true);
            bool passed = false, clearedHigh = false, slid = false;
            for (int t = 0; t < 200 && !slid; ++t) {
                PlayerInput in;
                (fromRight ? in.left : in.right) = true;
                in.run = true;
                v.setTestInput(in);
                v.tick();
                slid = v.goalSequenceRunning();
                if (slid) clearedHigh = v.playerY() <= poleTop;
                else if (fromRight ? v.playerX() < poleX - 12 : v.playerX() > poleX + 12) passed = true;
            }
            const std::string side = fromRight ? " (from the right)" : " (from the left)";
            if (canJumpOver) check(passed, "flagpole, jump over on: Mario passes over the top" + side);
            else check(slid && !passed && !clearedHigh, "flagpole, jump over off: the wall stops Mario and he drops onto the pole" + side);
        }
}

// Goal movement and the tally freeze ordinary item timers. Sample every blink phase
// so the result cannot depend on the exact frame the player reaches the pole.
static void starGoalTest(LevelViewer& v) {
    const int ground = (Level::kPageTiles - 3) * 16;
    constexpr int doorTile = 20;
    const int doorX = doorTile * 16;
    for (bool blocked : {false, true}) {
        Level lv = makeGoalLevel("star finish", nlohmann::json::array({ev(6001, 15, ground), ev(6002, doorTile, ground)}));
        if (blocked) lv.raw["MVRClearCondition"] = nlohmann::json::array({{{"Type", "Coins"}, {"Target", 1}}});
        const std::string file = blocked ? "temp/goal_star_blocked.mmr" : "temp/goal_star.mmr";
        saveLevel(lv, file);
        const size_t idx = v.addLevelFile(file);
        for (int delay = 0; delay < (blocked ? 1 : 4); ++delay) {
            start(v, idx, true);
            v.addPreviewItem(Item::Kind::Star, static_cast<int>(v.playerX()) / 16, ground / 16, 0);
            for (int t = 0; t < 120 && !v.starTicks(); ++t) v.tick();
            check(v.starTicks() > 0, "star finish: collected the star");
            for (int t = 0; t < delay; ++t) v.tick();
            PlayerInput in;
            in.right = in.run = true;
            for (int t = 0; t < 180 && !v.goalSequenceRunning() && !v.clearNotMetTicks(); ++t) {
                v.setTestInput(in);
                v.tick();
            }
            if (blocked) {
                check(v.clearNotMetTicks() && !v.goalSequenceRunning() && v.starTicks() > 0,
                      "star finish: an unmet condition leaves the star running");
                continue;
            }
            check(v.goalSequenceRunning() && !v.starTicks(), "star finish: accepted flag ends star power immediately");
            bool visible = true;
            for (int t = 0; t < 240 && v.playerX() < doorX - 2; ++t) {
                v.render(1.0);
                visible &= v.lastPlayerPicture().valid;
                v.tick();
            }
            check(visible, "star finish: visible on pole and walk, phase " + std::to_string(delay));
            v.render(1.0);
            check(v.playerX() >= doorX - 2 && !v.lastPlayerPicture().valid, "star finish: hidden at the castle door");
        }
    }
}

// SMB3 Goal Box ending (Mario 7.8): the card flies, Mario runs off, the time counts down from tick 220, with the "COURSE CLEAR!" banner kept.
// MVR_SHOT_DIR=<dir> saves frames of it for a visual check.
static void goalBoxEndingTest(SDL_Renderer* r, LevelViewer& v) {
    Level lv = makeGoalLevel("card ending", nlohmann::json::array({ev(6028, 12, (Level::kPageTiles - 3) * 16)}));
    lv.gameTheme = "SMB3";
    lv.raw["GameTheme"] = "SMB3";
    std::filesystem::create_directories("temp");
    saveLevel(lv, "temp/goal_flow_card.sfmb_map");
    start(v, v.addLevelFile("temp/goal_flow_card.sfmb_map"), false);
    const char* dir = SDL_getenv("MVR_SHOT_DIR");
    SDL_Texture* target = SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, 416, 240);
    int hit = -1, cleared = -1;
    for (int t = 0; t < 60 * 30 && cleared < 0; ++t) {
        PlayerInput in;
        in.right = true;
        v.setTestInput(in);
        v.tick();
        if (v.takeEvent() == LevelViewer::Event::Cleared) cleared = t;
        if (hit < 0 && v.score() > 0) hit = t;
        const int age = hit < 0 ? -1 : t - hit;
        if (dir && (age == 4 || age == 30 || age == 100 || age == 170 || age == 250)) {
            SDL_SetRenderTarget(r, target);
            v.render(1.0);
            SDL_Surface* s = SDL_CreateRGBSurfaceWithFormat(0, 416, 240, 32, SDL_PIXELFORMAT_ARGB8888);
            SDL_RenderReadPixels(r, nullptr, SDL_PIXELFORMAT_ARGB8888, s->pixels, s->pitch);
            IMG_SavePNG(s, (std::filesystem::path(dir) / ("card_" + std::to_string(age) + ".png")).string().c_str());
            SDL_FreeSurface(s);
            SDL_SetRenderTarget(r, nullptr);
        }
    }
    SDL_DestroyTexture(target);
    check(hit >= 0 && cleared - hit >= 220, "goal box: the clear waits for the card and the jingle (tick 220), then ends (hit " +
                                                std::to_string(hit) + ", cleared " + std::to_string(cleared) + ")");
}

// Death: the original plays SE "Die" (the style's Sound/Die.wav) and no BGM; the old code started BGM "Death", which most data sets
// do not have. A hit on small Mario must end in Event::Died and must not start the "Death" track (editor test play uses the same viewer).
static void deathTest(LevelViewer& v) {
    std::filesystem::create_directories("temp");
    Level lv = makeGoalLevel("death", nlohmann::json::array());
    saveLevel(lv, "temp/goal_flow_death.sfmb_map");
    const size_t idx = v.addLevelFile("temp/goal_flow_death.sfmb_map");
    start(v, idx, false);
    v.testHit();
    bool died = false;
    for (int t = 0; t < 60 * 20 && !died; ++t) {
        v.setTestInput(PlayerInput{});
        v.tick();
        const LevelViewer::Event e = v.takeEvent();
        if (e == LevelViewer::Event::Died) died = true;
        check(Audio::get().bgm() != "Death", "no BGM \"Death\" track on death (the death sound is SE \"Die\")");
    }
    check(died, "a hit on small Mario ends in Event::Died");
}

int main(int argc, char** argv) {
    if (argc < 2) {
        std::printf("usage: mvr_goal_flow_tests <game data folder> [more folders]\n");
        return 2;
    }
    std::vector<std::string> dirs(argv + 1, argv + argc);
    SDL_Init(SDL_INIT_VIDEO);
    IMG_Init(IMG_INIT_PNG);
    SDL_Window* win = SDL_CreateWindow("goal flow test", 0, 0, 416, 240, SDL_WINDOW_HIDDEN);
    SDL_Renderer* r = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE | SDL_RENDERER_TARGETTEXTURE);
    // The viewer owns textures made on this renderer: destroy it BEFORE the renderer (the other order freed them twice and crashed at exit).
    auto viewer = std::make_unique<LevelViewer>(r, dirs);
    LevelViewer& v = *viewer;

    syntheticGoalTests(v);
    poleWallTest(v);
    starGoalTest(v);
    goalBoxEndingTest(r, v);
    deathTest(v);

    constexpr int kSequenceTicks = 60 * 50;  // N: the whole sequence (watchdog 45 s) plus slack
    int tried = 0, passed = 0;
    const size_t n = std::min<size_t>(v.levelCount(), 120);
    for (size_t i = 0; i < n && passed < 6; ++i) {
        bool moved = false;
        const int t = clearTick(v, i, true, 3000, moved);
        if (t < 0) continue;  // not cleared by the simple autoplay: not a candidate
        ++tried;
        bool movedFree = false;
        const int tf = clearTick(v, i, false, t + kSequenceTicks, movedFree);
        check(tf >= 0, "level " + std::to_string(i) + " (" + v.levelPath(i) + "): free play ended its clear sequence (Cleared or next stage) within " +
                           std::to_string(kSequenceTicks / 60) + " s after the goal");
        if (tf >= 0) ++passed;
    }
    std::printf("%d cleared levels tried, %d moved on in free play\n", tried, passed);
    check(tried > 0, "at least one shipped level is cleared by the scripted autoplay");

    viewer.reset();
    SDL_DestroyRenderer(r);
    SDL_DestroyWindow(win);
    std::printf(failures ? "goal flow tests: %d FAILED\n" : "goal flow tests passed\n", failures);
    return failures ? 1 : 0;
}
