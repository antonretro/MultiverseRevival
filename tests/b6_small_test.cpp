// Beta 6 small fixes: the POW (Demo 2.1) and the Custom Enemy palette tiles. build/mvr_b6_small_tests [game data folder ...]
#include <SDL.h>
#include <SDL_image.h>

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <functional>
#include <string>
#include <vector>

#include "engine/platform/Screen.h"
#include "engine/assets/Codec.h"
#include "engine/assets/Level.h"
#include "engine/assets/LevelFormat.h"
#include "engine/assets/LevelWriter.h"
#include "engine/assets/OriginalCompat.h"
#include "game/physics/TileCollision.h"
#include "engine/render/TextureCache.h"
#include "engine/ui/UiKit.h"
#include "game/editor/Editor.h"
#include "game/objects/Enemy.h"
#include "game/objects/PowBlock.h"
#include "game/states/LevelViewer.h"
#include "engine/ui/Kit.h"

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
    for (int i = 0; i < 8; ++i) v.tick();
    CHECK(v.enemies()[0].state() != Enemy::State::Walk, "POW knocks out an enemy standing on screen");
    CHECK(v.enemies()[1].state() == Enemy::State::Walk, "POW leaves an airborne enemy alone");
    CHECK(v.score() == score + 100, "the quake's first kill scores 100");
    if (const char* out = std::getenv("MVR_B6_SHOT")) {  // proof picture: just after the slam
        SDL_Texture* target = SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, 416, 240);
        SDL_SetRenderTarget(r, target);
        screenLayout().update(416, 240);
        v.render(1.0);
        SDL_Surface* shot = SDL_CreateRGBSurfaceWithFormat(0, 416, 240, 32, SDL_PIXELFORMAT_ARGB8888);
        SDL_RenderReadPixels(r, nullptr, SDL_PIXELFORMAT_ARGB8888, shot->pixels, shot->pitch);
        IMG_SavePNG(shot, (std::string(out) + "_pow.png").c_str());
        SDL_FreeSurface(shot);
        SDL_SetRenderTarget(r, nullptr);
        SDL_DestroyTexture(target);
    }
    const float coinY = v.items()[0].y();
    for (int i = 0; i < 20; ++i) v.tick();
    CHECK(v.items()[0].y() > coinY + 16.0f && v.items()[0].state() == Item::State::Active, "a coin on screen falls and stays");
}

static void customTileTest(SDL_Renderer* r, const std::vector<std::string>& dirs) {
    const std::string spriteDir = (fs::path(dirs.front()) / "Resources" / "Sprite").string();
    TextureCache tex(r);
    tex.setSearchPaths({spriteDir});
    UiSkin skin = UiSkin::load(tex, spriteDir);
    const fs::path dir = fs::temp_directory_path() / "mvr_b6_small";
    fs::create_directories(dir);
    LevelViewer v(r, dirs);
    Editor ed(r, v, skin, dir.string());
    ed.setBackgroundPreviews(false);
    v.newLevel("custom", false);
    ed.armTypeForTests(3068);
    CHECK(ed.enemyTemplateOpenForTests(), "choosing Custom Enemy opens the template editor");
    CHECK(!v.levelData().contains("Enemy") || v.levelData()["Enemy"].empty(), "...and places nothing");
    v.levelData()["CustomEnemyTemplate"] = nlohmann::json::array({{{"ID", "Spiker"}}});
    CHECK(ed.armCustom("Spiker"), "the level's template has its own palette tile");
    bool grouped = false;
    for (const auto& tab : paletteTabs())
        for (const auto& p : tab.panels)
            grouped = grouped || (std::string(p.name) == "Custom" && p.buttons.size() == 1 && std::string(p.buttons[0].variants[0].name) == "Spiker");
    CHECK(grouped, "...named, under a Custom group");
    CHECK(ed.placeForTests(100, 200), "the custom tile places");
    const std::string file = (dir / "custom.sfmb_map").string();
    v.saveLevelAs(file);
    const Level saved = loadLevel(file);
    const bool kept = saved.raw.contains("Enemy") && saved.raw["Enemy"].size() == 1 && saved.raw["Enemy"][0].value("Type", 0) == 3068 &&
                      saved.raw["Enemy"][0].value("TemplateID", std::string()) == "Spiker" && saved.raw["CustomEnemyTemplate"][0].value("ID", std::string()) == "Spiker";
    CHECK(kept, "after save and load it is still type 3068 with its template");
    // My library: saved with its picture and maker, placed in another level, which then carries it itself.
    v.levelData()["Creator"] = "AzureOtter";
    v.levelData()["Texture"] = nlohmann::json::array({{{"ID", "Art1"}, {"Width", 16}, {"Height", 16}, {"DataType", 0}, {"Data", "eJxjYKAc7LM58Z/afGyYGP249CKbga6fWL3o7iBHLzYz0OVEREQw1GMTo5V+Uv0w1PVTGn/USD/EmoFPLyEzsKkFAKbWvZw="}}});
    v.levelData()["CustomEnemyTemplate"][0]["PixelArtID"] = "Art1";
    CHECK(ed.saveToLibrary("Spiker"), "saved to My library");
    v.newLevel("other", false);
    CHECK(ed.armCustom("lib:Spiker"), "it has a My library tile in another level");
    CHECK(ed.placeForTests(100, 200) && ed.placeForTests(140, 200), "and places");
    const nlohmann::json& lv = v.levelData();
    CHECK(lv["CustomEnemyTemplate"].size() == 1 && lv["CustomEnemyTemplate"][0].value("Maker", std::string()) == "AzureOtter" &&
              lv["Texture"].size() == 1 && lv["Enemy"].size() == 2 && lv["Enemy"][1].value("TemplateID", std::string()) == "Spiker",
          "the level gets one copy of the template and its art, with the maker's name");
    nlohmann::json mix = {{"ID", "Mine"}, {"PixelArtID", "Mine1"}};
    enemytpl::copySection(mix, {{"ID", "Other"}, {"PixelArtID", "Theirs"}}, "Appearance");
    CHECK(mix.value("ID", std::string()) == "Mine" && mix.value("PixelArtID", std::string()) == "Theirs", "copying a section keeps the ID");
    if (const char* out = std::getenv("MVR_B6_SHOT")) {  // proof picture: the palette's Custom and My library groups
        SDL_Texture* target = SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, 1280, 720);
        SDL_SetRenderTarget(r, target);
        screenLayout().update(1280, 720);
        SDL_Event esc{};
        esc.type = SDL_KEYDOWN;
        esc.key.keysym.sym = SDLK_ESCAPE;
        ed.handleEvent(esc);  // close the template editor the first check opened
        ed.handleEvent(esc);
        v.levelData()["CustomEnemyTemplate"][0]["PixelArtID"] = "Art1";
        v.objectsChanged();
        for (const int scroll : {0, 100000}) {
            ed.showCustomPaletteForTests(scroll);
            for (int i = 0; i < 3; ++i) ed.tick();
            SDL_RenderClear(r);
            SDL_RenderSetScale(r, static_cast<float>(screenLayout().worldPx), static_cast<float>(screenLayout().worldPx));
            ed.renderWorld(1.0);
            SDL_RenderSetScale(r, screenLayout().uiScale, screenLayout().uiScale);
            ed.renderUi();
            SDL_RenderSetScale(r, 1, 1);
            SDL_Surface* shot = SDL_CreateRGBSurfaceWithFormat(0, 1280, 720, 32, SDL_PIXELFORMAT_ARGB8888);
            SDL_RenderReadPixels(r, nullptr, SDL_PIXELFORMAT_ARGB8888, shot->pixels, shot->pitch);
            IMG_SavePNG(shot, (std::string(out) + (scroll ? "_end.png" : "_top.png")).c_str());
            SDL_FreeSurface(shot);
        }
        SDL_SetRenderTarget(r, nullptr);
        SDL_DestroyTexture(target);
    }
    std::error_code ec;
    fs::remove_all(dir, ec);
}

// "Edit custom enemy" on a placed one (levels often write the settings on each object, with no TemplateID). MVR_STARDUST =
// a level file to open instead of the built-in stage; with MVR_B6_SHOT also writes the editor opened on its first one.
static void editPlacedTest(SDL_Renderer* r, const std::vector<std::string>& dirs) {
    const std::string spriteDir = (fs::path(dirs.front()) / "Resources" / "Sprite").string();
    TextureCache tex(r);
    tex.setSearchPaths({spriteDir});
    UiSkin skin = UiSkin::load(tex, spriteDir);
    const fs::path dir = fs::temp_directory_path() / "mvr_b6_edit";
    fs::create_directories(dir);
    LevelViewer v(r, dirs);
    Editor ed(r, v, skin, dir.string());
    ed.setBackgroundPreviews(false);
    const char* file = std::getenv("MVR_STARDUST");
    if (file) {
        CHECK(v.openLevel(v.addLevelFile(file)), "the level opens");
    } else {
        v.newLevel("edit", false);
        const nlohmann::json fly = {{"Type", 3068}, {"JumpStyle", 7}, {"JumpSpeed", 5.0}, {"WalkSpeed", 1.0}, {"Y", 208.0}};
        for (const double x : {160.0, 260.0}) {
            nlohmann::json o = fly;
            o["X"] = x;
            put(v, "Enemy", o);
        }
        v.levelData()["CustomEnemyTemplate"] = {{{"ID", "Fighter fly"}, {"JumpStyle", 7}, {"JumpSpeed", 5.0}, {"WalkSpeed", 1.0}}};
    }
    nlohmann::json& list = v.levelData()["Enemy"];
    std::vector<int> custom;
    for (size_t i = 0; i < list.size(); ++i)
        if (list[i].value("Type", 0) == 3068) custom.push_back(static_cast<int>(i));
    CHECK(!custom.empty(), "the stage has custom enemies");
    if (custom.empty()) return;
    const nlohmann::json first = list[static_cast<size_t>(custom[0])];
    ed.openContextForTests("Enemy", custom[0]);
    int x = 0, y = 0;
    CHECK(ed.findButton("ctx:edittpl", x, y), "the right-click menu has Edit custom enemy");
    SDL_Event click{};
    click.type = SDL_MOUSEBUTTONDOWN;
    click.button.button = SDL_BUTTON_LEFT;
    click.button.x = x;
    click.button.y = y;
    ed.handleEvent(click);
    CHECK(ed.enemyTemplateOpenForTests(), "...which opens the template editor");
    const nlohmann::json& open = ed.enemyTemplateWorkingForTests();
    bool all = true;
    const nlohmann::json own = enemytpl::fieldsOf(first);
    for (const auto& [k, val] : own.items()) all = all && open.value(k, nlohmann::json()) == val;
    CHECK(all, "with that enemy's settings and picture");
    std::printf("opened: %s\n", open.dump().substr(0, 300).c_str());
    if (const char* out = std::getenv("MVR_B6_SHOT")) {
        SDL_Texture* target = SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, 1280, 720);
        SDL_SetRenderTarget(r, target);
        screenLayout().update(1280, 720);
        for (int i = 0; i < 30; ++i) ed.tick();
        SDL_RenderClear(r);
        SDL_RenderSetScale(r, screenLayout().uiScale, screenLayout().uiScale);
        ed.renderUi();
        SDL_RenderSetScale(r, 1, 1);
        SDL_Surface* shot = SDL_CreateRGBSurfaceWithFormat(0, 1280, 720, 32, SDL_PIXELFORMAT_ARGB8888);
        SDL_RenderReadPixels(r, nullptr, SDL_PIXELFORMAT_ARGB8888, shot->pixels, shot->pitch);
        IMG_SavePNG(shot, (std::string(out) + "_edit.png").c_str());
        SDL_FreeSurface(shot);
        auto snap = [&](const char* name) {
            for (int i = 0; i < 5; ++i) ed.tick();
            SDL_RenderClear(r);
            SDL_RenderSetScale(r, screenLayout().uiScale, screenLayout().uiScale);
            ed.renderUi();
            SDL_RenderSetScale(r, 1, 1);
            SDL_Surface* s = SDL_CreateRGBSurfaceWithFormat(0, 1280, 720, 32, SDL_PIXELFORMAT_ARGB8888);
            SDL_RenderReadPixels(r, nullptr, SDL_PIXELFORMAT_ARGB8888, s->pixels, s->pitch);
            IMG_SavePNG(s, (std::string(out) + name).c_str());
            SDL_FreeSurface(s);
        };
        SDL_Event draw = click;  // the "Draw picture" button (menu-area units)
        draw.button.x = 300 + screenLayout().menuX;
        draw.button.y = 178 + screenLayout().menuY;
        ed.handleEvent(draw);
        snap("_pixel.png");
        ed.commandForTests("manage");
        snap("_manage.png");
        SDL_SetRenderTarget(r, nullptr);
        SDL_DestroyTexture(target);
    }
    // Saving a change reaches every placed copy and keeps the stage's own way of writing it.
    nlohmann::json before = enemytpl::fieldsOf(first), after = before;
    after["WalkSpeed"] = 2.5;
    nlohmann::json level = v.levelData();
    const int n = enemytpl::updatePlacedCopies(level, "Fighter fly", before, before, after, std::string());
    CHECK(n >= 1 && level["Enemy"][static_cast<size_t>(custom[0])]["WalkSpeed"] == 2.5, "a change reaches the placed copies");
    std::error_code ec;
    fs::remove_all(dir, ec);
}

// One clock for a level and its sub-areas: a door does not start it again; "Time" -1 = no limit.
void levelClockTest(SDL_Renderer* r, const std::vector<std::string>& dirs) {
    using J = nlohmann::json;
    CHECK(stageTimeLimit(J{{"Time", 250}}) == 250 && stageTimeLimit(J::object()) == 400 && stageTimeLimit(J{{"Time", -1}}) == -1 &&
              stageTimeLimit(J{{"Time", 2000}}) == -1 && stageTimeLimit(J{{"Time", 3}}) == 10,
          "Time: as written, 400 without one, -1 and 2000 = no limit, 10 at least");
    for (const int limit : {500, -1}) {
        LevelViewer made(r, dirs);
        made.newLevel("clock", false);
        const std::string file = (fs::temp_directory_path() / "mvr_level_clock.sfmb_map").string();
        made.saveLevelAs(file);
        J doc = loadLevel(file).raw, sub = doc;
        doc["Time"] = limit;
        sub.erase("Time");
        sub["Name"] = "Sub1";
        const auto door = [](const char* to) { return J::array({J{{"Type", 6023}, {"X", 200.0}, {"Y", 208.0}, {"PairIndex", 1}, {"StageName", to}}}); };
        doc["EventObject"] = door("Sub1");
        sub["EventObject"] = door("Main");
        doc["SubStage"] = J::array({sub});
        const std::vector<uint8_t> packed = encodeLevelFile(doc, file);
        std::ofstream(file, std::ios::binary).write(reinterpret_cast<const char*>(packed.data()), static_cast<std::streamsize>(packed.size()));
        LevelViewer v(r, dirs);
        v.openLevel(v.addLevelFile(file));
        v.startPlaytest(200, 208);
        int ticks = 0;
        const auto wait = [&](int n) { for (int i = 0; i < n; ++i, ++ticks) v.tick(); };
        const auto through = [&](int to) {
            PlayerInput up;
            up.up = true;
            v.setTestInput(up);
            for (int i = 0; i < 200 && v.stage() != to; ++i) wait(1);
            v.setTestInput({});
        };
        CHECK(v.timeLeft() == limit, "the clock starts at the level's time");
        wait(1200);
        const int before = v.timeLeft();
        CHECK(limit < 0 ? before == -1 : before < 460 && before >= 449, "it counts one every 24 ticks, or not at all");
        through(1);
        CHECK(v.stage() == 1 && v.timeLeft() <= before && v.timeLeft() >= before - 9, "through a door the clock runs on");
        wait(480);
        const int inside = v.timeLeft();
        CHECK(limit < 0 ? inside == -1 : inside <= before - 19, "and it goes on in there");
        through(0);
        CHECK(v.stage() == 0 && v.timeLeft() <= inside && v.timeLeft() >= inside - 9, "and on the way back");
        CHECK(v.takeEvent() == LevelViewer::Event::None, "nobody ran out of time");
        std::error_code ec;
        fs::remove(file, ec);
    }
}

// Loop Handlers of v7.8 / 2019 levels ("ImmunityFlagCount"), the old theme numbers, and the way back to an old .map.
nlohmann::json blankStage() {
    return {{"MaxPage", 4}, {"MaxVerticalPage", 1}, {"GameTheme", "SMB"}, {"Theme", 0}, {"Version", "Neoarc's Mario Map v1.4"},
            {"TileData", encodeTileData16(std::vector<uint16_t>(static_cast<size_t>(4 * Level::kPageTiles) * Level::kPageTiles, 0))}};
}
void oldKeysTest(SDL_Renderer* r, const std::vector<std::string>& dirs) {
    nlohmann::json j = blankStage();
    j["EventObject"] = nlohmann::json::array({{{"Type", 6014}, {"X", 800.0}, {"Y", 208.0}, {"NextPage", 1}, {"ImmunityFlagCount", 3}},
                                              {{"Type", 6014}, {"X", 900.0}, {"Y", 208.0}, {"NextPage", 1}, {"ImmunityFlagCount", 0}},
                                              {{"Type", 6014}, {"X", 990.0}, {"Y", 208.0}, {"NextPage", 1}, {"ImmunityFlagCount", 3}, {"RequiredCorrectWayCount", 0}}});
    nlohmann::json sub = blankStage();
    sub["Name"] = "Sub1";
    sub["EventObject"] = nlohmann::json::array({{{"Type", 6014}, {"X", 100.0}, {"Y", 208.0}, {"NextPage", 1}, {"ImmunityFlagCount", 2}}});
    j["SubStage"] = nlohmann::json::array({sub});
    const Level lv = levelFromJson(j, "old");
    const auto& ev = lv.raw["EventObject"];
    CHECK(ev[0].value("RequiredCorrectWayCount", -9) == 3 && !ev[0].contains("ImmunityFlagCount"), "old gate: 3 markers are read");
    CHECK(ev[1].value("RequiredCorrectWayCount", -9) == 0, "old gate: 0 stays 0");
    CHECK(ev[2].value("RequiredCorrectWayCount", -9) == 0, "old gate: the newer name wins, even with 0");
    CHECK(lv.raw["SubStage"][0]["EventObject"][0].value("RequiredCorrectWayCount", -9) == 2, "old gate: in a sub area too");
    const std::string file = (fs::temp_directory_path() / "mvr_old_gate.map").string();
    compat::exportOldMap(lv, file);
    const std::vector<uint8_t> bytes = codec::readFile(file);
    const std::string text(bytes.begin(), bytes.end());
    CHECK(text.find("ImmunityFlagCount") != std::string::npos && text.find("RequiredCorrectWayCount") == std::string::npos,
          "the file for older versions has the old name");
    CHECK(loadLevel(file).raw["EventObject"][0].value("RequiredCorrectWayCount", -9) == 3, "and comes back with 3");
    std::error_code ec;
    fs::remove(file, ec);

    // In play: three flags, one of them touched twice, then the gate.
    for (const int flags : {0, 2, 3}) {
        LevelViewer v(r, dirs);
        v.newLevel("gate", false);
        nlohmann::json list = nlohmann::json::array({{{"Type", 6014}, {"X", 800.0}, {"Y", 208.0}, {"NextPage", 1}, {"RequiredCorrectWayCount", 3}}});
        for (int i = 0; i < flags; ++i) list.push_back({{"Type", 6015}, {"X", 600.0 + 48.0 * i}, {"Y", 208.0}});
        v.levelData()["EventObject"] = list;
        v.applySettings();
        v.startPlaytest(560, 208);
        PlayerInput in;
        bool wentBack = false;
        for (int i = 0; i < 400 && v.batch3().loops == 0 && v.playerX() < 860.0f; ++i) {
            if (v.playerX() > 700.0f) wentBack = true;  // over the last flag, back over it, and on
            in.right = !(wentBack && i > 95 && i < 125);
            in.left = !in.right;
            v.setTestInput(in);
            v.tick();
        }
        CHECK((v.batch3().loops == 0) == (flags == 3), ("gate wanting 3: " + std::to_string(flags) + " flags").c_str());
    }

    const auto theme = [](int number, int set, const char* custom) {
        nlohmann::json t = blankStage();
        t["Theme"] = number;
        if (set >= 0) t["ThemeSet"] = set;
        t["CustomThemeName"] = custom;
        return levelFromJson(t, "theme").theme;
    };
    CHECK(theme(0, 0, "Night") == "Night", "ThemeSet 0: the custom theme");
    CHECK(theme(0, 1, "Night") == "Overworld" && theme(2, 3, "ForestCastle") == "Castle", "a preset ignores a custom name left behind");
    CHECK(theme(8, 5, "Dark") == "GhostHouse" && theme(3, -1, "") == "Underwater", "presets and the oldest numbers");
}

// A sideways pipe can look right (LeftToRight false).
void sidePipeTest(SDL_Renderer* r, const std::vector<std::string>& dirs) {
    {
        LevelViewer v(r, dirs);
        v.newLevel("pipe", false);
        put(v, "MapObject", {{"Type", 1009}, {"X", 12}, {"Y", 11}, {"Length", 4}, {"LeftToRight", false}});
        put(v, "MapObject", {{"Type", 1009}, {"X", 18}, {"Y", 11}, {"Length", 4}, {"LeftToRight", true}});
        const auto solid = [&](int x) { return v.beatCollision(x, 11) == TileCollision::Solid && v.beatCollision(x, 12) == TileCollision::Solid; };
        CHECK(solid(12) && solid(9) && !solid(8) && !solid(13), "LeftToRight false: the mouth at X, the body to its left");
        CHECK(solid(18) && solid(21) && !solid(22) && !solid(17), "LeftToRight true: the body to its right, as before");
    }
}

using nlohmann::json;
static json pipe(int x, int y, int len, int dir = 1) { return {{"Type", 1001}, {"X", x}, {"Y", y}, {"Length", len}, {"Direction", dir}, {"Color", 0}, {"PipeType", 0}}; }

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

int main(int argc, char** argv) {
    std::vector<std::string> dirs(argv + 1, argv + argc);
    if (dirs.empty())
        if (const char* home = std::getenv("USERPROFILE")) dirs.push_back(std::string(home) + "/Downloads/Multiverse Revival/Data/Demo 2.1");
    SDL_Init(SDL_INIT_VIDEO);
    SDL_Window* win = SDL_CreateWindow("b6 small test", 0, 0, 416, 240, SDL_WINDOW_HIDDEN);
    SDL_Renderer* r = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE | SDL_RENDERER_TARGETTEXTURE);
    powTest(r, dirs);
    levelClockTest(r, dirs);
    oldKeysTest(r, dirs);
    sidePipeTest(r, dirs);
    exitsTest(r, dirs);
    customTileTest(r, dirs);
    editPlacedTest(r, dirs);
    kit::shutdown();  // its textures go before the renderer
    SDL_DestroyRenderer(r);
    SDL_DestroyWindow(win);
    SDL_Quit();
    std::printf(failures ? "\n%d FAILED\n" : "\nall passed\n", failures);
    return failures ? 1 : 0;
}
