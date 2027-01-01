// The editor's stage tools (Stage > Stage tools, game/editor/StageTools.cpp).
// build/mvr_editor_tools_tests <game data folder> ... [--levels <folder>] [--shots <prefix>]
// --levels: runs "Check level" over every level of a folder and prints what it finds (shipped levels should be nearly clean).
#include <SDL.h>
#include <SDL_image.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <map>
#include <string>
#include <vector>

#include "engine/assets/GroundAutoTile.h"
#include "engine/assets/Level.h"
#include "engine/assets/StyleCatalog.h"
#include "engine/assets/Theme.h"
#include "engine/platform/Screen.h"
#include "engine/render/TextureCache.h"
#include "engine/ui/Anim.h"
#include "engine/ui/Kit.h"
#include "engine/ui/UiKit.h"
#include "game/editor/Editor.h"
#include "game/editor/NewThings.h"
#include "game/editor/Palette.h"
#include "game/editor/PixelArtEditor.h"
#include "game/editor/StageTools.h"
#include "game/levels/LevelLibrary.h"
#include "game/levels/LevelTags.h"
#include "game/states/LevelViewer.h"
#include "game/states/StyleRules.h"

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

static void key(Editor& ed, SDL_Keycode k) {
    SDL_Event e{};
    e.type = SDL_KEYDOWN;
    e.key.keysym.sym = k;
    ed.handleEvent(e);
}

// Tags, the maker's comment, the start of new levels, and the Pictures window.
static void tagsAndPicturesTest(SDL_Renderer* r, const std::vector<std::string>& dirs) {
    using namespace leveltags;
    std::vector<std::string> t = split(" Long, Troll,,Long ");
    CHECK(t == (std::vector<std::string>{"Long", "Troll"}), "tags: a comma list, blanks and doubles dropped");
    CHECK(toggle(t, "Short") && t == (std::vector<std::string>{"Troll", "Short"}), "tags: Short switches Long off");
    CHECK(toggle(t, "Automatic") && t == (std::vector<std::string>{"Short", "Automatic"}), "tags: Automatic switches Troll off");
    CHECK(toggle(t, "Music") && toggle(t, "Remake") && !toggle(t, "Shell") && t.size() == 4, "tags: 4 at most");
    CHECK(toggle(t, kExclude) && t.size() == 5, "tags: Exclude from challenge does not count");
    CHECK(shown(json{{"Tags", "Long,free words,CTL"}}) == (std::vector<std::string>{"Long", "CTL"}), "tags: only known names are shown");
    CHECK(comment(json{{"MVRComment", "free words"}}).empty() && comment(json{{"MVRComment", "Good luck!"}}) == "Good luck!", "comment: only the fixed ones");

    const std::string spriteDir = (fs::path(dirs.front()) / "Resources" / "Sprite").string();
    TextureCache tex(r);
    tex.setSearchPaths({spriteDir});
    UiSkin skin = UiSkin::load(tex, spriteDir);
    const fs::path dir = fs::temp_directory_path() / "mvr_editor_tags";
    fs::remove_all(dir);
    fs::create_directories(dir);
    LevelViewer v(r, dirs);
    Editor ed(r, v, skin, dir.string());
    ed.setBackgroundPreviews(false);
    v.newLevel("tagged", false);
    screenLayout().update(1280, 720);
    CHECK(ed.settingForTests("MVRTag:Speedrun", 1) == "Yes" && ed.settingForTests("MVRTag:Short", 1) == "Yes" && ed.settingForTests("MVRTag:Long") == "No",
          "stage settings: tags switch on");
    CHECK(ed.settingForTests("MVRComment", 1) == "Good luck!", "stage settings: a comment");
    pixelart::Bitmap a(8, 8), b(16, 16);
    pixelart::fill(a, 0, 0, pixelart::rgba(220, 60, 40));
    pixelart::fill(b, 0, 0, pixelart::rgba(40, 120, 220));
    pixelart::stroke(b, 2, 2, 13, 13, pixelart::rgba(255, 255, 255));
    v.levelData()["Texture"] = json::array({pixelart::makeEntry("Art1", a), pixelart::makeEntry("Art2", b)});
    v.objectsChanged();
    CHECK(ed.saveAsForTests("tagged"), "saves");
    LevelInfo li;
    for (const auto& f : fs::directory_iterator(dir))
        if (f.path().stem() == "tagged") li.path = f.path().string();
    CHECK(loadMeta(li) && li.comment == "Good luck!" && li.tags == (std::vector<std::string>{"Speedrun", "Short", "PixelArtX"}),
          "the saved level's card: its tags (PixelArtX by itself) and comment");

    // Frames: picked by clicks, in order; the star keeps a picture for every level.
    json wall = {{"Type", 6063}, {"X", 200.0}, {"Y", 160.0}};
    put(v, "EventObject", wall);
    json& o = v.levelData()["EventObject"].back();
    ed.editPropertyForTests(o, "PixelArtID");
    CHECK(ed.picturesOpenForTests(), "the Frames row opens the Pictures window");
    key(ed, SDLK_RETURN);
    key(ed, SDLK_RIGHT);
    key(ed, SDLK_RETURN);
    key(ed, SDLK_RETURN);
    key(ed, SDLK_BACKSPACE);
    key(ed, SDLK_f);
    shoot(r, v, &ed, "pictures.png");
    key(ed, SDLK_s);
    CHECK(!ed.picturesOpenForTests() && v.levelData()["EventObject"].back().value("PixelArtID", "") == "Art1,Art2", "Done writes the frames in order");
    CHECK(ed.keptPicturesForTests() == 1, "the star keeps a picture");
    ed.shellCommandForTests("tool:start");
    v.newLevel("other", true);
    ed.openPicturesForTests();
    key(ed, SDLK_RETURN);  // My pictures is shown first: this level has none
    CHECK(v.levelData()["Texture"].is_array() && v.levelData()["Texture"].size() == 1 && v.levelData()["Texture"][0]["ID"] == "Art2",
          "a kept picture goes into another level");
    shoot(r, v, &ed, "pictures_mine.png");
    key(ed, SDLK_ESCAPE);

    // New levels start like this one, also after a restart.
    v.levelData()["Theme"] = "Underground";
    v.applySettings();
    ed.shellCommandForTests("tool:start");
    LevelViewer v2(r, dirs);
    Editor ed2(r, v2, skin, dir.string());
    ed2.setBackgroundPreviews(false);
    v2.newLevel("fresh", true);
    CHECK(v2.level().theme == "Underground", "new levels start like the chosen one");
    ed2.shellCommandForTests("tool:nostart");
    v2.newLevel("fresh2", true);
    CHECK(v2.level().theme == "Overworld", "and the normal way again");
    // The rows, for the picture.
    ed2.shellCommandForTests("settings");
    shoot(r, v2, &ed2, "settings.png");
}

// Theme settings: only a copy the player made can be changed; every change is in the file and in the open level at once.
static void themeSettingsTest(SDL_Renderer* r, const std::vector<std::string>& dirs) {
    const fs::path packs = fs::temp_directory_path() / "mvr_editor_packs", mine = packs / "My SMB";
    fs::remove_all(packs);
    fs::create_directories(packs);
    fs::copy(fs::path(dirs.front()) / "Resources" / "GameThemes" / "SMB", mine, fs::copy_options::recursive);
    { std::ofstream(mine / "pack.json") << R"({"id":"My SMB","name":"My SMB","style":"My SMB"})"; }
    StyleCatalog::addPackDir(packs.string());
    const std::string spriteDir = (fs::path(dirs.front()) / "Resources" / "Sprite").string();
    TextureCache tex(r);
    tex.setSearchPaths({spriteDir});
    UiSkin skin = UiSkin::load(tex, spriteDir);
    LevelViewer v(r, dirs);
    Editor ed(r, v, skin, (packs / "levels").string());
    ed.setBackgroundPreviews(false);
    v.newLevel("mine", false);
    screenLayout().update(1280, 720);
    ed.shellCommandForTests("themesettings");
    CHECK(!ed.themeSettingsOpenForTests(), "a built-in style's settings are not touched");
    v.levelData()["GameTheme"] = "My SMB";
    v.applySettings();
    ed.shellCommandForTests("themesettings");
    CHECK(ed.themeSettingsOpenForTests(), "the player's copy opens");
    const auto now = [&] { ThemeSettings s; s.load(mine.string()); return s; };
    ed.themeSettingForTests("Sky", "#204060");
    CHECK(now().resolve("Overworld").bgColor == 0x204060, "a theme's sky colour");
    CHECK(now().resolve("Castle").bgColor != 0x204060, "another theme keeps its own");
    ed.themeSettingForTests("Sky", "blue");
    CHECK(now().resolve("Overworld").bgColor == 0x204060, "a wrong colour changes nothing");
    ed.themeSettingForTests("PhysicsMode", 2);
    CHECK(now().rawValue<std::string>("PhysicsMode", "") == "SMW", "how Mario moves");
    ed.themeSettingForTests("Who", 1);
    ed.themeSettingForTests("Power:Frog", false);
    const std::string powers = "," + now().rawValue<std::string>("SupportedPowerUps", "") + ",";
    CHECK(powers.find(",Luigi:Frog,") == std::string::npos && powers.find(",Frog,") != std::string::npos && powers.find("NyleLuigi:Raccoon") != std::string::npos,
          "one character's power-up off, the rest of the list kept");
    ed.themeSettingForTests("Page", 2);
    ed.themeSettingForTests("Action", 1);
    const ResolvedTheme a = now().resolve("Overworld"), b = now().resolve("Overworld 2");
    CHECK(b.known && b.tileSuffix == a.tileSuffix && b.bgColor == a.bgColor && b.layers == a.layers && b.bgm == "Overworld", "Copy it: the same look and song");
    CHECK(b.suffixes("Enemy").size() >= 2 && b.suffixes("Enemy")[1] == "Overworld", "the copy borrows the first theme's sheets");
    shoot(r, v, &ed, "theme_settings.png");
    ed.themeSettingForTests("MvrTheme", "Castle");
    ed.themeSettingForTests("Action", 2);
    CHECK(now().resolve("Castle").known, "an original theme can not be taken out");
    ed.themeSettingForTests("MvrTheme", "Overworld 2");
    ed.themeSettingForTests("Action", 2);
    CHECK(!now().resolve("Overworld 2").known, "a copied one can");
    CHECK(fs::exists(mine / "ThemeSettings.sfmb_theme.original"), "the file as it was is kept");
    // Objects: leave one out and put it back; the rest of the list stays.
    const std::string listBefore = now().rawValue<std::string>("UnsupportedTypes", "");
    ed.themeSettingForTests("Page", 3);
    ed.themeSettingForTests("Kind", 0);
    ed.themeSettingForTests("Object", paletteEntry(3001)->name);
    shoot(r, v, &ed, "theme_settings_objects.png");
    ed.themeSettingForTests("Has", false);
    const auto leftOut = [&] { return "," + now().rawValue<std::string>("UnsupportedTypes", "") + ","; };
    CHECK(leftOut().find(",3001,") != std::string::npos, "an object can be left out of a style");
    CHECK(StyleRules::from(now().raw()).unsupportedTypes.count(3001) == 1, "and the game's own rules read it");
    ed.themeSettingForTests("Has", true);
    CHECK(leftOut().find(",3001,") == std::string::npos && now().rawValue<std::string>("UnsupportedTypes", "") == listBefore, "and put back");
    ed.themeSettingForTests("Page", 2);
    // Music on hard levels.
    v.setMusicOptions(false, true);
    CHECK(v.bgmMethodForTests() == 0, "music restarts on a normal level");
    v.levelData()["Tags"] = "Extreme hell";
    CHECK(v.bgmMethodForTests() == 2, "and plays on in a hard one");
}

// The settings the original's 7.8 files have too: put the things down, change them on the panel, save, open again, play.
static void oldSettingsTest(SDL_Renderer* r, const std::vector<std::string>& dirs) {
    const fs::path dir = fs::temp_directory_path() / "mvr_editor_oldkeys";
    fs::remove_all(dir);
    fs::create_directories(dir);
    const std::string spriteDir = (fs::path(dirs.front()) / "Resources" / "Sprite").string();
    TextureCache tex(r);
    tex.setSearchPaths({spriteDir});
    UiSkin skin = UiSkin::load(tex, spriteDir);
    LevelViewer v(r, dirs);
    Editor ed(r, v, skin, dir.string());
    ed.setBackgroundPreviews(false);
    v.newLevel("oldkeys", false);
    struct Row { int type; const char *group, *key; bool before; };
    const Row rows[] = {{8001, "Vehicle", "Hatched", false}, {8003, "Vehicle", "IsFireClownCar", false}, {1009, "MapObject", "LeftToRight", true}};
    int x = 160;
    for (const Row& w : rows) {
        ed.armTypeForTests(w.type);
        CHECK(ed.placeForTests(x, 184), w.key);
        x += 96;
    }
    const auto find = [](json& level, const Row& w) -> json* {
        for (json& o : level[w.group])
            if (o.value("Type", 0) == w.type) return &o;
        return nullptr;
    };
    for (const Row& w : rows) {
        json* o = find(v.levelData(), w);
        CHECK(o != nullptr, "placed");
        if (!o) return;
        const std::string was = ed.propertyForTests(*o, w.key);
        const std::string now = ed.propertyForTests(*o, w.key, 1);
        CHECK(!was.empty() && was != now, "the panel shows it and a step changes it");
        CHECK(o->value(w.key, w.before) == !w.before, "and the level has the new value");
    }
    CHECK(ed.saveAsForTests("oldkeys"), "saved");
    fs::path file;
    for (const auto& e : fs::recursive_directory_iterator(dir))
        if (e.path().filename().string().rfind("oldkeys.", 0) == 0) file = e.path();
    CHECK(!file.empty(), "the file is there");
    LevelViewer again(r, dirs);
    CHECK(again.openLevel(again.addLevelFile(file.string())), "and opens again");
    for (const Row& w : rows) {
        const json* o = find(again.levelData(), w);
        CHECK(o && o->value(w.key, w.before) == !w.before, w.key);
    }
    again.startPlaytest();
    for (int i = 0; i < 5; ++i) again.tick();
    CHECK(again.batch3().yoshis.size() == 1 && !again.batch3().yoshis[0].hatching(), "in play this Yoshi is out of his egg already");
    CHECK(again.batch3().clownCars.size() == 1 && again.batch3().clownCars[0].fire(), "and the car is a fire car");
}

// The NEW tag: what an update added, until it is pointed at.
static void newTagTest(SDL_Renderer* r, const std::vector<std::string>& dirs) {
    const fs::path dir = fs::temp_directory_path() / "mvr_editor_new", file = dir / ".new_things.json";
    fs::remove_all(dir);
    fs::create_directories(dir);
    {
        NewThings fresh, updating, later;
        fresh.load(dir / "fresh.json", false);
        fresh.meet("s", {"SMB", "SMB2Restored"});
        CHECK(!fresh.anyNew("s:"), "a new player sees no tags");
        updating.load(dir / "old.json", true);
        updating.meet("s", {"SMB", "SMB2Restored"});
        CHECK(updating.isNew("s:SMB2Restored") && !updating.isNew("s:SMB"), "from a version without tags: what 2.0 added is new");
        updating.seen("s:SMB2Restored");
        later.load(dir / "old.json", true);
        later.meet("s", {"SMB", "SMB2Restored"});
        CHECK(!later.anyNew("s:"), "seen once, the tag stays away");
        later.meet("s", {"SMB", "SMB2Restored", "Next"});
        CHECK(later.isNew("s:Next") && !later.isNew("s:SMB"), "a later update needs no list");
    }
    const std::string spriteDir = (fs::path(dirs.front()) / "Resources" / "Sprite").string();
    TextureCache tex(r);
    tex.setSearchPaths({spriteDir});
    UiSkin skin = UiSkin::load(tex, spriteDir);
    LevelViewer v(r, dirs);
    { Editor first(r, v, skin, dir.string()); CHECK(!first.newForTests("o:3001"), "nothing is new the first time"); }
    json j = json::parse(std::ifstream(file));
    json kept = json::array();
    for (const json& k : j["Known"]["o"])
        if (k != "3001" && k != "3085") kept.push_back(k);
    j["Known"]["o"] = kept;
    j["Known"]["s"] = {"SMB", "SMB3"};
    j["Known"]["a:SMB"] = {"Overworld", "Underground"};
    std::ofstream(file) << j.dump();
    Editor ed(r, v, skin, dir.string());
    ed.setBackgroundPreviews(false);
    v.newLevel("new", false);
    CHECK(ed.newForTests("o:3001") && ed.newForTests("o:3085") && !ed.newForTests("o:3002"), "two objects came with the update");
    ed.inventoryForTests("goomba");
    {   // the window opens over half a second
        SDL_Texture* t = SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, 1280, 720);
        SDL_SetRenderTarget(r, t);
        for (int i = 0; i < 30; ++i) { anim::tick(0.02f); ed.renderUi(); }
        SDL_SetRenderTarget(r, nullptr);
        SDL_DestroyTexture(t);
    }
    shoot(r, v, &ed, "new_inventory.png");
    CHECK(ed.newForTests("o:3001"), "drawing it does not take the tag away");
    SDL_Texture* target = SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, 1280, 720);
    SDL_SetRenderTarget(r, target);
    CHECK(ed.pointAtForTests(3001), "the Goomba's tile is there");
    ed.renderUi();
    SDL_SetRenderTarget(r, nullptr);
    SDL_DestroyTexture(target);
    CHECK(!ed.newForTests("o:3001") && ed.newForTests("o:3085"), "pointing at a tile takes its tag away, and only its own");
    ed.inventoryForTests("");
    ed.toggleInventory();
    ed.themePickerForTests();
    shoot(r, v, &ed, "new_styles.png");
}

int main(int argc, char** argv) {
    {
        UiMenu menu;
        menu.add("first");
        menu.add("second");
        menu.setFocus(1);
        menu.items.clear();
        menu.add("new");
        CHECK(menu.focus() == 0, "Reopening a shorter menu cannot keep an invalid focus");
        LevelViewer::Snapshot s;
        s.tiles = {1, 121, 1, 770, 771};
        s.raw = {{"Item", {{{"Index", 1}, {"Type", 2001}, {"Legacy", 44}}}}, {"OldEditor", 91}};
        CHECK(stagetools::replaceType(s, 1, 6) == 2 && s.tiles[1] == 121, "Replace only matching tiles");
        CHECK(stagetools::replaceType(s, 770, 6) < 0 && s.tiles[3] == 770, "Protect paired slopes");
        CHECK(stagetools::replaceType(s, 2001, 3991) < 0, "Do not move items into enemy storage");
        CHECK(stagetools::replaceType(s, 2001, 2991) == 1 && s.raw["Item"][0]["Legacy"] == 44 &&
              s.raw["OldEditor"] == 91 && s.raw["Item"][0]["Index"] == 1, "Replace item and keep old map metadata");
    }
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
    if (levels.empty()) { toolsTest(r, dirs); exitsTest(r, dirs); tagsAndPicturesTest(r, dirs); themeSettingsTest(r, dirs); oldSettingsTest(r, dirs); newTagTest(r, dirs); }
    else shippedLevels(levels);
    kit::shutdown();
    SDL_DestroyRenderer(r);
    SDL_DestroyWindow(win);
    SDL_Quit();
    std::printf(failures ? "\n%d FAILED\n" : "\nall passed\n", failures);
    return failures ? 1 : 0;
}
