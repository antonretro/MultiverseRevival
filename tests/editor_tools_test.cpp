// The editor's stage tools (Stage > Stage tools, game/editor/StageTools.cpp).
// build/mvr_editor_tools_tests <game data folder> ... [--levels <folder>] [--shots <prefix>]
// --levels: runs "Check level" over every level of a folder and prints what it finds (shipped levels should be nearly clean).
#include <SDL.h>
#include <SDL_image.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <map>
#include <string>
#include <vector>

#include "engine/assets/GroundAutoTile.h"
#include "engine/assets/Level.h"
#include "engine/platform/Screen.h"
#include "engine/render/TextureCache.h"
#include "engine/ui/Kit.h"
#include "engine/ui/UiKit.h"
#include "game/editor/Editor.h"
#include "game/editor/StageTools.h"
#include "game/states/LevelViewer.h"

using namespace mvr;
using nlohmann::json;
namespace fs = std::filesystem;

static int failures = 0;
#define CHECK(cond, msg)                                                                         \
    do {                                                                                         \
        if (!(cond)) { std::printf("FAIL: %s (%s:%d)\n", msg, __FILE__, __LINE__); ++failures; } \
        else std::printf("ok:   %s\n", msg);                                                     \
    } while (0)

static std::string shots;

static void put(LevelViewer& v, const char* group, json o) {
    json& list = v.levelData()[group];
    if (!list.is_array()) list = json::array();
    list.push_back(std::move(o));
    v.objectsChanged();
}

static void shoot(SDL_Renderer* r, LevelViewer& v, Editor* ed, const char* name) {
    if (shots.empty()) return;
    SDL_Texture* target = SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, 1280, 720);
    SDL_SetRenderTarget(r, target);
    screenLayout().update(1280, 720);
    if (ed) for (int i = 0; i < 20; ++i) ed->tick();
    SDL_RenderClear(r);
    if (ed) {
        SDL_RenderSetScale(r, static_cast<float>(screenLayout().worldPx), static_cast<float>(screenLayout().worldPx));
        ed->renderWorld(1.0);
        SDL_RenderSetScale(r, screenLayout().uiScale, screenLayout().uiScale);
        ed->renderUi();
        SDL_RenderSetScale(r, 1, 1);
    } else {
        SDL_RenderSetScale(r, 3, 3);
        v.render(1.0);
        SDL_RenderSetScale(r, 1, 1);
    }
    SDL_Surface* s = SDL_CreateRGBSurfaceWithFormat(0, 1280, 720, 32, SDL_PIXELFORMAT_ARGB8888);
    SDL_RenderReadPixels(r, nullptr, SDL_PIXELFORMAT_ARGB8888, s->pixels, s->pitch);
    IMG_SavePNG(s, (shots + name).c_str());
    SDL_FreeSurface(s);
    SDL_SetRenderTarget(r, nullptr);
    SDL_DestroyTexture(target);
}

static json pipe(int x, int y, int len, int dir = 1) { return {{"Type", 1001}, {"X", x}, {"Y", y}, {"Length", len}, {"Direction", dir}, {"Color", 0}, {"PipeType", 0}}; }

static void toolsTest(SDL_Renderer* r, const std::vector<std::string>& dirs) {
    const std::string spriteDir = (fs::path(dirs.front()) / "Resources" / "Sprite").string();
    TextureCache tex(r);
    tex.setSearchPaths({spriteDir});
    UiSkin skin = UiSkin::load(tex, spriteDir);
    const fs::path dir = fs::temp_directory_path() / "mvr_editor_tools";
    fs::create_directories(dir);
    LevelViewer v(r, dirs);
    Editor ed(r, v, skin, dir.string());
    ed.setBackgroundPreviews(false);
    v.newLevel("tools", false);
    screenLayout().update(1280, 720);
    const int w0 = v.level().widthTiles, floor = v.level().heightTiles - 3;
    const auto run = [&](const char* id) { ed.shellCommandForTests(id); };

    // Insert page: everything right of the middle moves by 16 tiles, the rest stays; one undo brings it all back.
    put(v, "MapObject", pipe(4, floor - 2, 2));
    put(v, "MapObject", pipe(100, floor - 2, 2));
    put(v, "Enemy", {{"Type", 3001}, {"X", 1700.0}, {"Y", floor * 16.0}});
    v.editTile(90, 5, 2);
    v.setItemAt(90, 5, 2002);
    v.editTile(5, 5, 2);
    v.setItemAt(5, 5, 2002);
    const json before = v.levelData();
    run("tool:page");
    CHECK(v.level().widthTiles == w0 + 16 && v.levelData().value("MaxPage", 0) == w0 / 16 + 1, "Insert page: the stage is one page wider");
    CHECK(v.level().tileAt(5, 5) == 2 && v.itemAt(5, 5) == 2002, "Insert page: a block on the left keeps its place and item");
    CHECK(v.level().tileAt(106, 5) == 2 && v.itemAt(106, 5) == 2002 && v.level().tileAt(90, 5) == 0, "Insert page: a block on the right moves with its item");
    CHECK(v.levelData()["Enemy"][0]["X"] == 1956.0 && v.levelData()["MapObject"][2]["X"] == 116, "Insert page: enemies and pipes on the right move");
    CHECK(v.levelData()["MapObject"][1]["X"] == 4, "Insert page: a pipe on the left stays");
    int gap = 0;
    for (int x = 0; x < v.level().widthTiles; ++x) gap += v.level().tileAt(x, floor) == 0;
    CHECK(gap == 16, "Insert page: the new page is empty");
    run("undo");
    CHECK(v.level().widthTiles == w0 && v.levelData()["Enemy"] == before["Enemy"] && v.levelData()["Item"] == before["Item"], "Undo takes the page out again");

    // Plants: one per free upright pipe, never twice, not on a covered pipe or one facing another way.
    put(v, "MapObject", pipe(110, floor - 2, 2));
    v.editTile(110, floor - 3, 6);  // covered
    put(v, "MapObject", pipe(120, floor - 2, 3, 2));
    run("tool:plants");
    int plants = 0;
    for (const json& e : v.levelData()["Enemy"])
        if (e["Type"] == 3003) { ++plants; CHECK(e["Y"] == (floor - 2) * 16.0 && (e["X"] == 80.0 || e["X"] == 1616.0), "a plant stands on the middle of its pipe"); }
    CHECK(plants == 2, "Plants on pipes: the two free upright pipes");
    const size_t enemies = v.levelData()["Enemy"].size();
    run("tool:plants");
    CHECK(v.levelData()["Enemy"].size() == enemies, "Plants on pipes a second time adds nothing");

    run("tool:flowers");
    CHECK(v.itemAt(5, 5) == 2100 && v.itemAt(90, 5) == 2100, "Mushrooms become Fire Flower or Mushroom");

    // Balanced lift: a pair the game itself links.
    run("tool:lift");
    const auto& lifts = v.levelData()["EventObject"];
    CHECK(lifts.size() == 2 && lifts[0]["BridgeType"] == 7 && lifts[1]["BridgeType"] == 8, "Balanced lift: a left and a right one");
    CHECK(lifts[1]["X"].get<double>() - lifts[0]["X"].get<double>() == 112.0, "Balanced lift: 7 tiles apart");
    shoot(r, v, &ed, "_lift.png");

    // Check: what is missing, by name; then clean.
    auto problems = [&] {
        std::vector<const json*> st;
        for (int s = 0; s < LevelViewer::kStageCount; ++s) st.push_back(v.stageView(s));
        return stagetools::check(st, "");
    };
    auto p = problems();
    CHECK(p.size() == 1 && p[0].text.find("no goal") != std::string::npos, "Check: only the missing goal");
    put(v, "EventObject", {{"Type", 6001}, {"X", 3000.0}, {"Y", floor * 16.0}});
    CHECK(problems().empty(), "Check: a goal makes it clean");
    json lost = pipe(130, floor - 2, 2);
    lost["PipeType"] = 4;
    lost["StageName"] = "Sub3";
    put(v, "MapObject", lost);
    put(v, "EventObject", {{"Type", 6023}, {"X", 2200.0}, {"Y", floor * 16.0}, {"PairIndex", 5}});
    v.levelData()["EventObject"].erase(1);  // the right half of the lift
    v.objectsChanged();
    p = problems();
    CHECK(p.size() == 3, "Check: a pipe to a missing stage, a lonely door and half a lift");
    run("tool:check");
    CHECK(ed.askOpen(), "Check level shows the first problem in the question box");
    shoot(r, v, &ed, "_check.png");
    SDL_Event key{};
    key.type = SDL_KEYDOWN;
    key.key.keysym.sym = SDLK_RETURN;  // "Show me"
    ed.handleEvent(key);
    CHECK(!ed.askOpen() && std::abs(v.cameraX() + screenLayout().worldW / 2.0 - 131 * 16) < 40, "Show me: the camera goes to the pipe");

    // Bonus room from the selected pipe, played: in through the pipe, and back out of the same pipe.
    int entry = -1;
    for (size_t i = 0; i < v.levelData()["MapObject"].size(); ++i)
        if (v.levelData()["MapObject"][i]["X"] == 4) entry = static_cast<int>(i);
    ed.selectObjectForTests("MapObject", entry);
    run("tool:bonus");
    CHECK(v.stage() == 1 && v.level().widthTiles == 16, "Bonus room: opens as sub-stage 1");
    CHECK(v.levelData()["Item"].size() == 16, "Bonus room: 16 coins");
    shoot(r, v, &ed, "_bonus.png");
    ed.commandForTests("stage0");
    const json& link = v.levelData()["MapObject"][static_cast<size_t>(entry)];
    CHECK(link["StageName"] == "Sub1" && link["PipeType"] == 4 && link["UseAsExitIndex"] == 0, "Bonus room: the selected pipe is linked");
    CHECK(problems().size() == 3, "Bonus room: its pipes have no problem");
    json noPlant = json::array();  // nothing in Mario's way
    for (const json& e : v.levelData()["Enemy"]) if (e["Type"] != 3003) noPlant.push_back(e);
    v.levelData()["Enemy"] = noPlant;
    v.objectsChanged();
    v.startPlaytest(80, static_cast<float>((floor - 2) * 16));
    PlayerInput in;
    in.down = true;
    v.setTestInput(in);
    int t = 0;
    for (; t < 300 && v.stage() == 0; ++t) v.tick();
    CHECK(v.stage() == 1, "Played: down the pipe into the bonus room");
    in = {};
    v.setTestInput(in);
    for (int i = 0; i < 150; ++i) v.tick();
    CHECK(v.stage() == 1 && v.playerX() > 32 && v.playerX() < 80, "Played: Mario drops out of the ceiling pipe");
    shoot(r, v, nullptr, "_play.png");
    in.right = true;
    v.setTestInput(in);
    for (t = 0; t < 900 && v.stage() == 1; ++t) {
        in.jump = t % 50 > 5 && t % 50 < 35;
        v.setTestInput(in);
        v.tick();
    }
    CHECK(v.stage() == 0, "Played: the pipe in the room leads back");
    in = {};
    v.setTestInput(in);
    for (int i = 0; i < 120; ++i) v.tick();
    CHECK(std::abs(v.playerX() - 80) < 20, "Played: Mario comes out of the pipe he went in");
    v.setPlaying(false);

    // Copy and delete sub-stages.
    v.newLevel("copies", false);
    v.editTile(20, 4, 6);
    v.levelData()["CustomEnemyTemplate"] = json::array({{{"ID", "x"}}});
    run("tool:copy");
    CHECK(v.stage() == 1 && v.level().tileAt(20, 4) == 6 && v.level().widthTiles == 256, "Copy: a sub-stage with the same tiles and size");
    CHECK(!v.levelData().contains("CustomEnemyTemplate") && !v.levelData().contains("Title"), "Copy: what belongs to the whole level stays in the main stage");
    run("tool:copy"); run("tool:copy"); run("tool:copy");
    CHECK(v.stage() == 4, "Copy: up to four");
    run("tool:copy");
    CHECK(v.stage() == 4, "Copy: a fifth is refused");
    ed.commandForTests("stage2");
    run("tool:delete");
    CHECK(ed.askOpen() && v.stageExists(2), "Delete: asks first");
    ed.handleEvent(key);  // Enter: Cancel has the focus
    CHECK(!ed.askOpen() && v.stageExists(2) && v.stage() == 2, "Delete: Enter alone cancels");
    run("tool:delete");
    key.key.keysym.sym = SDLK_LEFT;
    ed.handleEvent(key);
    key.key.keysym.sym = SDLK_RETURN;
    ed.handleEvent(key);
    CHECK(!v.stageExists(2) && v.stageExists(1) && v.stageExists(3) && v.stage() == 0, "Delete: only that one, back on the main stage");
    run("tool:delete");
    CHECK(!ed.askOpen() && v.stage() == 0, "Delete: never the main stage");

    // Clearing, each with one undo.
    run("tool:ground");
    CHECK(v.level().tileAt(10, floor) == 0 && v.level().tileAt(20, 4) == 6, "Remove ground: blocks stay");
    run("undo");
    CHECK(v.level().tileAt(10, floor) == GroundAutoTile::kGround, "Undo brings the ground back");
    put(v, "Enemy", {{"Type", 3001}, {"X", 200.0}, {"Y", 208.0}});
    run("tool:clear");
    CHECK(v.level().tileAt(20, 4) == 0 && v.levelData()["Enemy"].empty() && v.levelData()["MapObject"].size() == 1 &&
              v.levelData()["MapObject"][0]["Type"] == 1003, "Clear stage: only the start point is left");
    run("undo");
    CHECK(v.level().tileAt(20, 4) == 6 && v.levelData()["Enemy"].size() == 1, "Undo brings the stage back");

    int bx = 0, by = 0;
    for (const char* id : {"menu:3", "item:toolsmenu"}) {  // as a player: Stage, then "Stage tools..."
        const bool found = ed.findButton(id, bx, by);
        CHECK(found, id);
        if (!found) continue;
        SDL_Event click{};
        click.type = SDL_MOUSEBUTTONDOWN;
        click.button.button = SDL_BUTTON_LEFT;
        click.button.x = bx;
        click.button.y = by;
        ed.handleEvent(click);
        click.type = SDL_MOUSEBUTTONUP;
        ed.handleEvent(click);
    }
    CHECK(ed.openMenu() == Editor::kToolsMenu, "Stage > Stage tools opens the list");
    shoot(r, v, &ed, "_menu.png");
    std::error_code ec;
    fs::remove_all(dir, ec);
}

// The shipped levels' own exits, by the original's rules (game/objects/PipeExits.h): which pipe Mario comes out of.
static void exitsTest(SDL_Renderer* r, const std::vector<std::string>& dirs) {
    const fs::path maps = fs::path(dirs.front()) / "Resources" / "Map";
    if (!fs::exists(maps / "Classic" / "8-4.sfmb_map")) { std::printf("skip: no Classic levels in this folder\n"); return; }
    LevelViewer v(r, dirs);
    const auto open = [&](const fs::path& p) {
        const bool ok = v.openLevel(v.addLevelFile(p.string()));
        CHECK(ok, ("opens " + p.stem().string()).c_str());
        return ok;
    };
    const auto hold = [&](auto change, int ticks) {  // the same key held; stops when `change` is true
        for (int i = 0; i < ticks; ++i) { v.tick(); if (change()) return true; }
        return false;
    };
    const auto enterPipe = [&](int px, int py) {  // onto the pipe at (px, py), Down, and wait until he is out again
        v.startPlaytest(static_cast<float>(px * 16 + 16), static_cast<float>(py * 16));
        for (int i = 0; i < 5; ++i) v.tick();
        PlayerInput in;
        in.down = true;
        v.setTestInput(in);
        const float x0 = v.playerX();
        hold([&] { return std::abs(v.playerX() - x0) > 24; }, 200);
        v.setTestInput({});
        for (int i = 0; i < 90; ++i) v.tick();
    };
    const auto at = [&](int px) { return std::abs(v.playerX() - (px * 16 + 16)) < 8; };
    if (open(maps / "Classic" / "8-4.sfmb_map")) {
        const int want[][3] = {{51, 11, 19}, {81, 8, 115}, {132, 11, 19}, {152, 6, 195}, {212, 7, 19}, {266, 11, 19}};
        for (const auto& w : want) {
            enterPipe(w[0], w[1]);
            CHECK(at(w[2]), ("8-4: the pipe at " + std::to_string(w[0]) + " leads to the pipe at " + std::to_string(w[2])).c_str());
        }
    }
    if (open(maps / "Classic" / "1-1.sfmb_map")) {  // the bonus room skips ahead
        v.startPlaytest(57 * 16 + 16, 9 * 16);
        for (int i = 0; i < 5; ++i) v.tick();
        const std::string from = v.levelPath(v.currentLevel());
        PlayerInput in;
        in.down = true;
        v.setTestInput(in);
        CHECK(hold([&] { return v.levelPath(v.currentLevel()) != from; }, 200), "1-1: down the pipe into the bonus room");
        in = {};
        in.right = true;
        v.setTestInput(in);
        int t = 0;
        for (; t < 1200 && v.levelPath(v.currentLevel()) != from; ++t) {
            in.jump = v.playerX() < 10 * 16 && t % 60 > 10 && t % 60 < 40;  // over the bricks
            in.left = v.playerY() < 12.5f * 16 && v.playerX() > 11.8f * 16;  // on the pipe's roof: back, and down into its mouth
            in.right = !in.left;
            v.setTestInput(in);
            v.tick();
        }
        v.setTestInput({});
        for (int i = 0; i < 90; ++i) v.tick();
        std::printf("      at %s, tile %.1f, %.1f after %d ticks\n", fs::path(v.levelPath(v.currentLevel())).stem().string().c_str(), v.playerX() / 16, v.playerY() / 16, t);
        CHECK(v.levelPath(v.currentLevel()) == from && at(163), "1-1: out of the bonus room at the far pipe");
    }
    {   // A Cannon pipe, as at the end of Yonder's 3-3: up into the boundary at the top of the screen, which ends the stage.
        v.newLevel("cannon", false);
        const int floor = v.level().heightTiles - 3;
        json p = pipe(33, floor - 2, 2);
        p["PipeType"] = 6;
        put(v, "MapObject", p);
        put(v, "EventObject", {{"Type", 6056}, {"X", 544.0}, {"Y", 16.0}, {"Width", 8}, {"IsEndOfStage", true}});
        v.setStopAtGoal(true);
        v.startPlaytest(33 * 16 + 16, static_cast<float>((floor - 2) * 16));
        for (int i = 0; i < 5; ++i) v.tick();
        PlayerInput in;
        in.down = true;
        v.setTestInput(in);
        CHECK(hold([&] { return v.player().cannonFlying(); }, 120), "the Cannon pipe shoots Mario out");
        v.setTestInput({});
        CHECK(hold([&] { return v.goalSequenceRunning(); }, 60), "the shot reaches the top of the screen");
        put(v, "MapObject", {{"Type", 1009}, {"X", 60}, {"Y", floor - 2}, {"Length", 3}, {"Direction", 2}, {"PipeType", 6}});
        v.startPlaytest(59 * 16 - 8, static_cast<float>(floor * 16));
        in = {};
        in.right = true;
        v.setTestInput(in);
        CHECK(hold([&] { return v.player().cannonFlying(); }, 200), "a Cannon pipe on its side shoots too");
        const float x0 = v.playerX();
        v.setTestInput({});
        for (int i = 0; i < 5; ++i) v.tick();
        CHECK(v.playerX() < x0 - 12, "sideways, away from the pipe");
    }
    // A door and a boundary warp marked IsEndOfStage clear the stage.
    for (const bool door : {true, false}) {
        v.newLevel("end", false);
        const int floor = v.level().heightTiles - 3;
        if (door) put(v, "EventObject", {{"Type", 6023}, {"X", 200.0}, {"Y", floor * 16.0}, {"IsEndOfStage", true}});
        else put(v, "EventObject", {{"Type", 6056}, {"X", 200.0}, {"Y", (floor - 3) * 16.0}, {"Width", 8}, {"IsEndOfStage", true}});
        v.setStopAtGoal(true);
        v.startPlaytest(200, static_cast<float>(floor * 16));
        for (int i = 0; i < 5; ++i) v.tick();
        CHECK(!v.goalSequenceRunning(), "not finished yet");
        PlayerInput in;
        in.up = door;
        in.jump = !door;
        v.setTestInput(in);
        CHECK(hold([&] { return v.goalSequenceRunning(); }, 90), door ? "a door marked as the end clears the stage" : "a boundary warp marked as the end clears the stage");
        v.setTestInput({});
    }
}

static void shippedLevels(const std::string& folder) {
    int levels = 0, clean = 0;
    std::map<std::string, int> kinds;
    for (const auto& e : fs::recursive_directory_iterator(fs::path(folder))) {
        if (e.path().extension() != ".sfmb_map") continue;
        Level lv;
        try { lv = loadLevel(e.path().string()); } catch (const std::exception&) { continue; }
        ++levels;
        std::vector<const json*> st(LevelViewer::kStageCount, nullptr);
        st[0] = &lv.raw;
        if (const auto subs = lv.raw.find("SubStage"); subs != lv.raw.end() && subs->is_array())
            for (const json& one : *subs)
                for (int s = 1; s < LevelViewer::kStageCount; ++s)
                    if (one.is_object() && one.contains("Name") && one["Name"] == LevelViewer::stageName(s)) st[static_cast<size_t>(s)] = &one;
        const auto p = stagetools::check(st, e.path().stem().string());
        clean += p.empty();
        for (const auto& q : p) {
            std::printf("  %s [%s]: %s\n", e.path().stem().string().c_str(), LevelViewer::stageName(q.stage).c_str(), q.text.c_str());
            ++kinds[q.text.substr(0, 18)];
        }
    }
    std::printf("%d levels, %d without a problem\n", levels, clean);
    for (const auto& [k, n] : kinds) std::printf("%4d %s...\n", n, k.c_str());
}

int main(int argc, char** argv) {
    std::vector<std::string> dirs;
    std::string levels;
    for (int i = 1; i < argc; ++i) {
        const std::string a = argv[i];
        if (a == "--levels" && i + 1 < argc) levels = argv[++i];
        else if (a == "--shots" && i + 1 < argc) shots = argv[++i];
        else dirs.push_back(a);
    }
    if (dirs.empty())
        if (const char* home = std::getenv("USERPROFILE")) dirs.push_back(std::string(home) + "/Downloads/Multiverse Revival/Data/Demo 2.1");
    SDL_Init(SDL_INIT_VIDEO);
    IMG_Init(IMG_INIT_PNG);
    SDL_Window* win = SDL_CreateWindow("editor tools test", 0, 0, 416, 240, SDL_WINDOW_HIDDEN);
    SDL_Renderer* r = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE | SDL_RENDERER_TARGETTEXTURE);
    if (levels.empty()) { toolsTest(r, dirs); exitsTest(r, dirs); }
    else shippedLevels(levels);
    kit::shutdown();
    SDL_DestroyRenderer(r);
    SDL_DestroyWindow(win);
    SDL_Quit();
    std::printf(failures ? "\n%d FAILED\n" : "\nall passed\n", failures);
    return failures ? 1 : 0;
}
