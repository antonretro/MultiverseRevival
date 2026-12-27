// Beta 6 small fixes: the POW (Demo 2.1) and the Custom Enemy palette tiles. build/mvr_b6_small_tests [game data folder ...]
#include <SDL.h>
#include <SDL_image.h>

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "engine/assets/LevelWriter.h"
#include "engine/platform/Screen.h"
#include "engine/assets/Level.h"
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

// 6058 Teleporter and 6055 Environment Switcher in a running stage.
static void stageAreaTest(SDL_Renderer* r, const std::vector<std::string>& dirs) {
    LevelViewer v(r, dirs);
    v.newLevel("areas", false);
    put(v, "EventObject", {{"Type", 6058}, {"X", 120.0}, {"Y", 208.0}, {"Index", 0}, {"TargetIndex", 1}});
    put(v, "EventObject", {{"Type", 6058}, {"X", 600.0}, {"Y", 208.0}, {"Index", 1}, {"TargetIndex", 0}});
    put(v, "EventObject", {{"Type", 6055}, {"X", 600.0}, {"Y", 240.0}, {"Width", 4}, {"Height", 15}, {"Environment", 1}});
    v.startPlaytest(60, 208);
    for (int i = 0; i < 10; ++i) v.tick();
    CHECK(v.environmentForTests() == 0 && std::fabs(v.player().x() - 60.0f) < 2.0f, "outside both areas nothing changes");
    PlayerInput right;
    right.right = true;
    v.setTestInput(right);
    int t = 0;
    while (t < 200 && v.player().x() < 400.0f) { v.tick(); ++t; }
    CHECK(v.player().x() > 590.0f, "walking into a teleporter moves Mario to the other one");
    v.tick();
    CHECK(v.environmentForTests() == 1, "...where the switcher makes it a dark cave");
    for (int i = 0; i < 90; ++i) v.tick();
    CHECK(v.environmentForTests() == 0 && v.player().x() > 632.0f, "walking on out of it brings the light back, and no trip back");
}

// A proof picture, only with MVR_B6_SHOT set.
static void picture(SDL_Renderer* r, LevelViewer& v, const char* name) {
    const char* out = std::getenv("MVR_B6_SHOT");
    if (!out) return;
    SDL_Texture* target = SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, 416, 240);
    SDL_SetRenderTarget(r, target);
    screenLayout().update(416, 240);
    v.render(1.0);
    SDL_Surface* shot = SDL_CreateRGBSurfaceWithFormat(0, 416, 240, 32, SDL_PIXELFORMAT_ARGB8888);
    SDL_RenderReadPixels(r, nullptr, SDL_PIXELFORMAT_ARGB8888, shot->pixels, shot->pitch);
    IMG_SavePNG(shot, (std::string(out) + "_" + name + ".png").c_str());
    SDL_FreeSurface(shot);
    SDL_SetRenderTarget(r, nullptr);
    SDL_DestroyTexture(target);
}

// The card game a character offers after talking (PictureMatch.h).
static void cardGameTest(SDL_Renderer* r, const std::vector<std::string>& dirs) {
    int won[6] = {}, lost = 0;
    for (uint32_t seed = 0; seed < 400; ++seed) {  // presses at any time: every row stands exactly on a picture, and the prize fits
        PictureMatch g;
        g.start(seed);
        PictureMatch::Event last = PictureMatch::Event::None;
        for (int t = 0; t < 900 && g.on(); ++t) {
            const PictureMatch::Event e = g.tick(t % (17 + static_cast<int>(seed % 23)) == 5);
            if (e == PictureMatch::Event::Won || e == PictureMatch::Event::Lost) {
                last = e;
                for (int row = 0; row < 3; ++row)
                    if (g.offset(row, g.picture(row)) != 0) { CHECK(false, "a row stands off its picture"); }
                const bool same = g.picture(0) == g.picture(1) && g.picture(1) == g.picture(2);
                if (same != (e == PictureMatch::Event::Won) || (same && g.lives() != PictureMatch::livesFor(g.picture(0)))) CHECK(false, "wrong prize");
                if (same) ++won[g.lives()]; else ++lost;
            }
        }
        if (g.on() || last == PictureMatch::Event::None) { CHECK(false, "a card game never ended"); break; }
    }
    CHECK(won[2] > 0 && won[3] > 0 && won[5] > 0 && lost > won[2] + won[3] + won[5], "the card game: every prize can be won, most blind tries lose");

    LevelViewer v(r, dirs);
    v.newLevel("cards", false);
    put(v, "EventObject", {{"Type", 6032}, {"X", 100.0}, {"Y", 208.0}, {"NpcType", 1}, {"Message", "Pick a card"}, {"MVRCardGame", true}});
    v.startPlaytest(60, 208);
    PlayerInput in;
    in.right = true;
    v.setTestInput(in);
    int t = 0;
    for (; t < 1200 && !v.cardGame().on(); ++t) {  // walk to him, then press through the talk
        in.right = v.player().x() < 96.0f;
        in.jump = v.batch3().npcs[0].isTalking() && t % 20 < 3;  // walking up to him starts the talk; A turns the page and closes
        v.setTestInput(in);
        v.tick();
    }
    CHECK(v.cardGame().on(), "a character starts the card game after talking");
    const float x = v.player().x();
    int guard = 0;
    bool shown = false, won5 = false;
    for (; guard < 1200 && v.cardGame().on(); ++guard) {
        in = {};
        in.right = true;
        // stops each row at the star
        const PictureMatch& g = v.cardGame();
        const int d = g.row() < 3 ? g.offset(g.row(), PictureMatch::Star) * (PictureMatch::kSpeed[static_cast<size_t>(g.row())] > 0 ? 1 : -1) : 0;
        in.jump = guard > 60 && g.row() < 3 && d > 12 && d < 60;
        v.setTestInput(in);
        v.tick();
        if (guard == 50) picture(r, v, "cards");
        if (v.cardGame().judged() && !shown) { shown = true; won5 = v.cardGame().lives() == 5; picture(r, v, "cards_won"); }
        if (guard == 40) CHECK(v.player().x() == x, "the stage waits while the cards run");
    }
    CHECK(!v.cardGame().on() && won5, "three stops on the star win five lives");
    in = {};
    v.setTestInput(in);
    for (int i = 0; i < 60; ++i) v.tick();
    CHECK(!v.cardGame().on(), "and he offers it only once");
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
    {   // "Creatures": the ones that come with the game (Resources/EnemyLibrary of a data folder), the same in every style.
        const fs::path data = dir / "shelf_data", shelf = data / "Resources" / "EnemyLibrary";
        fs::create_directories(shelf);
        std::ofstream(shelf / "index.json") << R"({"Enemies":["Lava Test"]})";
        std::ofstream(shelf / "Lava Test.json")
            << R"({"Maker":"Someone","Templates":[{"ID":"LavaOn","TransformID":"LavaOff"},{"ID":"LavaOff","TransformID":"LavaOn"}],"Texture":[]})";
        std::vector<std::string> more = dirs;
        more.push_back(data.string());
        LevelViewer v2(r, more);
        Editor ed2(r, v2, skin, dir.string());
        ed2.setBackgroundPreviews(false);
        for (const char* style : {"SMB", "SMB3", "SMW"}) {
            v2.newLevel("shelf", false);
            v2.levelData()["GameTheme"] = style;
            v2.applySettings();
            CHECK(ed2.armCustom("lib:&Lava Test"), "a creature of the shared shelf is there in every style");
            CHECK(ed2.placeForTests(100, 200), "...and places");
            CHECK(v2.levelData()["CustomEnemyTemplate"].size() == 2, "...with the one it turns into");
        }
    }
    {   // "StageOnly": the look of one rebuilt stage draws in that stage and is no choice for others (it once fell back to Overworld)
        const fs::path data = dir / "look_data", style = data / "Resources" / "GameThemes" / "LookTest";
        fs::create_directories(style);
        std::ofstream(style / "ThemeSettings.json") << R"({"ThemeVersion":2,"DefaultTheme":"Overworld","GameThemeDefinitions":{"ThemeDefinition":[{"Name":"Overworld"},{"Name":"OneStage","StageOnly":true},{"Name":"Cave"}]}})";
        LevelViewer v4(r, {data.string()});
        const auto pick = v4.catalog().choices("LookTest");
        CHECK(pick == (std::vector<std::string>{"Overworld", "Cave"}), "a stage's own look is no choice in the menus");
        CHECK(v4.catalog().canonical("LookTest", "OneStage").theme == "OneStage" && v4.catalog().real("LookTest", "OneStage").theme == "OneStage", "...but its stage still gets it");
        v4.newLevel("look", false);
        v4.levelData()["GameTheme"] = "LookTest";
        v4.levelData()["Theme"] = "OneStage";
        v4.applySettings();
        CHECK(v4.themeReport().theme == "OneStage", "...and draws it");
        CHECK(v4.themeNames().size() == 3 && v4.themeNames().back() == "OneStage", "...and lists it there");
        std::ofstream(style / "ThemeSettings.json") << R"({"GameThemeDefinitions":{"ThemeDefinition":[{"Name":"Soft","GradationLightInDarkStage":true},{"Name":"Hard"}]}})";
        ThemeSettings flags;
        flags.load(style.string());
        CHECK(flags.themeFlag("Soft", "GradationLightInDarkStage") && !flags.themeFlag("Hard", "GradationLightInDarkStage"), "a theme can ask for soft light by itself");
    }
    {   // MVR_Life: the Sumo Bro's fire goes out by itself
        CustomEnemy fire(100, 100, resolveCustomTemplate(nlohmann::json{{"ID", "Fire"}, {"Behavior", 0}, {"MVR_Life", 30}}), nullptr);
        const auto none = [](int, int) { return false; };
        for (int i = 0; i < 29; ++i) fire.tick(none, 400.0f, 0.0f, 0.0f, 0);
        const bool there = !fire.gone();
        fire.tick(none, 400.0f, 0.0f, 0.0f, 0);
        CHECK(there && fire.gone(), "MVR_Life: gone after that many ticks");
    }
    {   // MVR_Glow / MVR_Blast (Malicious Mangrove): a star that bursts opens the bud it touches and flips the ON/OFF blocks, once
        LevelViewer v5(r, dirs);
        v5.newLevel("blast", false);
        const auto tpl = [](const char* id, nlohmann::json more) {
            nlohmann::json t = {{"ID", id}, {"Behavior", 0}, {"HitBoxWidth", 28}, {"HitBoxHeight", 26}, {"OnHitObject", 0}, {"CanHurtPlayer", false}};
            t.update(more);
            return t;
        };
        v5.levelData()["CustomEnemyTemplate"] = nlohmann::json::array({
            tpl("Bud", {{"HP", 200}, {"TransformCondition", 1}, {"TransformConditionValue", 100.0}, {"TransformID", "Open"}, {"MVR_Glow", 40}}),
            tpl("Open", {{"HitBoxHeight", 4}, {"OnHitObject", 3}}),
            tpl("Star", {{"TransformCondition", 2}, {"TransformConditionValue", 20.0}, {"TransformID", "Burst"}, {"OnHitObject", 3}}),
            tpl("Burst", {{"MVR_Blast", true}, {"MVR_Life", 24}, {"OnHitObject", 3}})});
        v5.levelData()["Enemy"] = nlohmann::json::array({{{"Type", 3068}, {"TemplateID", "Bud"}, {"X", 200.0}, {"Y", 120.0}},
            {{"Type", 3068}, {"TemplateID", "Bud"}, {"X", 300.0}, {"Y", 120.0}}, {{"Type", 3068}, {"TemplateID", "Star"}, {"X", 204.0}, {"Y", 120.0}}});
        v5.applySettings();
        v5.startPlaytest(40, 208);
        const auto id = [&](size_t i) { return i < v5.batch3().customEnemies.size() ? v5.batch3().customEnemies[i].spec().templateId : std::string(); };
        CHECK(v5.batch3().customEnemies.size() == 3 && v5.batch3().customEnemies[0].spec().glow == 40, "MVR_Glow: read from the creature");
        for (int i = 0; i < 10; ++i) v5.tick();
        CHECK(v5.batch3().onOff.isOn && id(0) == "Bud", "MVR_Blast: nothing before the star bursts");
        for (int i = 0; i < 40; ++i) v5.tick();
        CHECK(!v5.batch3().onOff.isOn, "MVR_Blast: the burst flips ON/OFF, once");
        CHECK(id(0) == "Open" && id(1) == "Bud", "MVR_Blast: ...and opens the bud it touches, not the one far away");
    }
    {   // Shadow Puppets: a skewer presses the ON/OFF switch it slams into; key coins of every area can count together
        LevelViewer v6(r, dirs);
        v6.newLevel("skewer", false);
        v6.editTiles({{4, 8, 176}, {20, 0, 2}, {22, 0, 2}});
        v6.levelData()["Enemy"] = nlohmann::json::array({{{"Type", 3045}, {"X", 208.0}, {"Y", 152.0}, {"Direction", 1}, {"Length", 10}}});
        v6.levelData()["Item"] = nlohmann::json::array({{{"Type", 2024}, {"Index", 20}}, {{"Type", 2024}, {"Index", 22}}});
        const std::string file = (dir / "areas.sfmb_map").string();
        v6.saveLevelAs(file);  // the tiles go into the file's own form
        nlohmann::json whole = loadLevel(file).raw, sub = whole;
        sub["Name"] = "Sub1";
        sub["Enemy"] = nlohmann::json::array();
        sub["Item"] = nlohmann::json::array({{{"Type", 2024}, {"Index", 20}}});
        whole["SubStage"] = nlohmann::json::array({sub});
        const auto maxOf = [&](bool all) {
            nlohmann::json doc = whole;
            doc["MVRKeyCoinsAllAreas"] = all;
            const std::vector<uint8_t> packed = encodeLevelFile(doc, file);
            std::ofstream out(file, std::ios::binary);
            out.write(reinterpret_cast<const char*>(packed.data()), static_cast<std::streamsize>(packed.size()));
            out.close();
            LevelViewer v7(r, dirs);
            v7.openLevel(v7.addLevelFile(file));
            v7.startPlaytest(20, 40);
            return v7.keyCoinMax();
        };
        CHECK(maxOf(false) == 2, "key coins: each area by itself (2.1)");
        CHECK(maxOf(true) == 3, "key coins: all areas together when the level asks for it");
        LevelViewer v8(r, dirs);
        v8.openLevel(v8.addLevelFile(file));
        v8.startPlaytest(30, 100);  // out of its way
        int flips = 0;
        for (int i = 0; i < 400; ++i) { const bool was = v8.batch3().onOff.isOn; v8.tick(); flips += was != v8.batch3().onOff.isOn; }
        std::printf("skewer: %d flips in 400 ticks, key coins %d / %d\n", flips, maxOf(false), maxOf(true));
        CHECK(flips == 1 || flips == 2, "a skewer presses the ON/OFF switch, once a slam");
    }
    if (const char* out = std::getenv("MVR_SHELF_SHOT")) {  // proof pictures: the real shelf's creatures in other styles
        for (const char* style : {"SMB3", "SMW"}) {
            LevelViewer v3(r, dirs);
            Editor ed3(r, v3, skin, dir.string());
            ed3.setBackgroundPreviews(false);
            v3.newLevel("shelf", false);
            v3.levelData()["GameTheme"] = style;
            v3.applySettings();
            int x = 40;
            for (const char* name : {"Baby Rex", "Bouncy Flower", "Bony Goomba", "Candle Guy", "Glass Pokey Head", "Amp", "Stingby", "Hive Barrel", "Spike Ball"}) {
                CHECK(ed3.armCustom(std::string("lib:&") + name), name);
                CHECK(ed3.placeForTests(x, 120), name);
                x += 34;
            }
            v3.objectsChanged();
            SDL_Texture* target = SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, 1280, 720);
            SDL_SetRenderTarget(r, target);
            screenLayout().update(1280, 720);
            ed3.showCustomPaletteForTests(0);
            for (int i = 0; i < 90; ++i) ed3.tick();  // the placing puffs are gone by then
            SDL_RenderClear(r);
            SDL_RenderSetScale(r, static_cast<float>(screenLayout().worldPx), static_cast<float>(screenLayout().worldPx));
            ed3.renderWorld(1.0);
            SDL_RenderSetScale(r, screenLayout().uiScale, screenLayout().uiScale);
            ed3.renderUi();
            SDL_RenderSetScale(r, 1, 1);
            SDL_Surface* shot = SDL_CreateRGBSurfaceWithFormat(0, 1280, 720, 32, SDL_PIXELFORMAT_ARGB8888);
            SDL_RenderReadPixels(r, nullptr, SDL_PIXELFORMAT_ARGB8888, shot->pixels, shot->pitch);
            IMG_SavePNG(shot, (std::string(out) + "_" + style + ".png").c_str());
            SDL_FreeSurface(shot);
            SDL_SetRenderTarget(r, nullptr);
            SDL_DestroyTexture(target);
        }
    }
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

// Peppermint Peak's ornaments: OnStomp 1 hurts, OnHitSpinJump 4 lets a spin jump bounce off. A real spin jump (the Spin button), in the stage.
void ornamentTest(SDL_Renderer* r, const std::vector<std::string>& dirs) {
    for (const bool spin : {true, false}) {
        LevelViewer v(r, dirs);
        v.newLevel("ornament", false);
        v.levelData()["CustomEnemyTemplate"] = nlohmann::json::array({{{"ID", "Ornament"}, {"Behavior", 3}, {"FlyStyle", 7}, {"FlySpeed", 0.01}, {"FlyDistance", 1.0}, {"AbleToFlip", false},
                                                                      {"HP", 100000}, {"OnStomp", 1}, {"OnHitSpinJump", 4}, {"CanHurtPlayer", true}, {"HitBoxWidth", 24}, {"HitBoxHeight", 16}}});
        v.levelData()["AbilityFlag"] = 691;  // the stage's own flags: spin jump on
        v.levelData()["Enemy"] = nlohmann::json::array({{{"Type", 3068}, {"TemplateID", "Ornament"}, {"X", 112.0}, {"Y", 208.0}}});
        v.applySettings();
        v.startPlaytest(80, 208);
        v.setPowerState(true, 0);
        PlayerInput in;
        for (int i = 0; i < 3; ++i) { v.setTestInput(in); v.tick(); }
        bool bounced = false;
        for (int i = 0; i < 90 && !bounced && v.playerBig(); ++i) {
            in.spin = spin && i < 25;
            in.jump = !spin && i < 25;
            in.right = v.playerX() < 112;
            const float before = v.playerY();
            v.setTestInput(in);
            v.tick();
            if (std::getenv("MVR_B6_TRACE") && i % 4 == 0) std::printf("%d: %.1f %.1f big %d\n", i, v.playerX(), v.playerY(), v.playerBig());
            bounced = i > 30 && v.playerY() < before - 1.0f;
        }
        CHECK(spin ? bounced && v.playerBig() : !v.playerBig(), spin ? "a spin jump bounces off an ornament unhurt" : "a plain jump onto it hurts");
    }
}

// Cloud Flower (Demo 2.1, CloudFlower.h): three little clouds, a mid-air spin makes one a platform, one comes back after 420 ticks.
void cloudTest(SDL_Renderer* r, const std::vector<std::string>& dirs) {
    LevelViewer v(r, dirs);
    v.newLevel("cloud", false);
    v.applySettings();
    v.startPlaytest(80, 208);
    v.setPowerState(true, static_cast<int>(powerup::Form::Cloud));
    CHECK(v.cloudsLeft() == 3, "the Cloud Flower gives three clouds");
    PlayerInput in;
    const auto step = [&](int n) { for (int i = 0; i < n; ++i) { v.setTestInput(in); v.tick(); } };
    step(5);
    in.jump = true;
    step(20);
    in.jump = false;
    step(6);
    const float before = v.playerY();
    in.spin = true;
    step(1);
    CHECK(v.cloudsLeft() == 2 && v.cloudPlatforms().size() == 1, "a spin in the air turns one into a platform");
    if (v.cloudPlatforms().empty()) return;
    const float top = v.cloudPlatforms()[0].top();
    CHECK(std::fabs(top - before) < 3.0f, "...right under his feet");
    in.spin = false;
    step(60);
    CHECK(std::fabs(v.playerY() - top) < 0.6f && v.player().onGround(), "he stands on it");
    in.jump = true;
    step(12);
    CHECK(v.playerY() < top - 16, "...and jumps off it");
    in.jump = false;
    step(300);
    CHECK(v.cloudPlatforms().empty() && v.playerY() > top + 16, "it is gone after 4 seconds");
    step(80);
    CHECK(v.cloudsLeft() == 3, "a cloud comes back after 7 seconds");
    in.jump = true;
    step(20);
    in.jump = false;
    step(4);
    const float vy = v.player().vy();
    in.jump = true;
    step(1);
    CHECK(v.player().vy() >= vy - 0.01f, "no second jump in the air");
}

// Light Blocks (6041): the small one is picked up, kicked, put down and stood on; the big one never moves.
void lightBlockTest(SDL_Renderer* r, const std::vector<std::string>& dirs) {
    LevelViewer v(r, dirs);
    v.newLevel("light", false);
    v.levelData()["AbilityFlag"] = 691;  // with the CarryObject card
    v.levelData()["EventObject"] = nlohmann::json::array({{{"Type", 6041}, {"X", 120.0}, {"Y", 208.0}}, {{"Type", 6041}, {"X", 120.0}, {"Y", 192.0}},
                                                     {{"Type", 6041}, {"X", 320.0}, {"Y", 160.0}, {"SubType", 1}}});
    v.applySettings();
    v.startPlaytest(80, 208);
    v.setPowerState(true, 0);
    CHECK(v.batch3().lightBlocks.size() == 3, "three light blocks");
    if (v.batch3().lightBlocks.size() != 3) return;
    const auto lb = [&](size_t i) -> const LightBlock& { return v.batch3().lightBlocks[i]; };
    PlayerInput in;
    const auto step = [&](int n) { for (int i = 0; i < n; ++i) { v.setTestInput(in); v.tick(); } };
    step(5);
    in.right = true;
    step(60);
    CHECK(v.playerX() < 112.0f && std::fabs(lb(0).x() - 120.0f) < 0.1f, "a light block stops him, and is not pushed");
    in.run = true;
    step(3);
    CHECK(v.holding() && lb(1).isCarried() && !lb(0).isCarried(), "run at its side picks up the top one of the stack");
    in.right = false;
    step(5);
    in.run = false;  // let go: kicked over the one below
    step(1);
    CHECK(!v.holding() && !lb(1).isCarried() && lb(1).vx() > 2.0f, "letting go of run kicks it");
    step(90);
    CHECK(lb(1).x() > 150.0f && std::fabs(lb(1).y() - 208.0f) < 0.1f && lb(1).vx() == 0.0f, "it flies, bounces and comes to rest on the ground");
    in.run = in.right = true;
    step(4);
    CHECK(lb(0).isCarried(), "the next one can be picked up too");
    in.right = false;
    in.run = false;
    in.down = true;
    step(1);
    in.down = false;
    step(30);
    CHECK(!v.holding() && std::fabs(lb(0).y() - 208.0f) < 0.1f && lb(0).x() < 130.0f, "down puts it at his feet");
    for (int i = 0; i < 80 && !(i > 5 && v.player().onGround()); ++i) {
        const float d = lb(0).x() - (v.playerX() + v.player().vx() * 6.0f);
        in.jump = i < 14;
        in.right = d > 2.0f && v.playerY() < 192.0f;
        in.left = d < -2.0f;
        step(1);
    }
    in.right = in.left = false;
    step(20);
    CHECK(std::fabs(v.playerY() - 192.0f) < 0.1f && v.player().onGround(), "he stands on a light block");
    if (std::getenv("MVR_B6_TRACE")) std::printf("light: mario %.1f %.1f, blocks %.1f %.1f / %.1f %.1f\n", v.playerX(), v.playerY(), lb(0).x(), lb(0).y(), lb(1).x(), lb(1).y());
    CHECK(lb(2).big() && lb(2).y() == 160.0f && lb(2).right() - lb(2).left() == 32.0f, "Big & Static stays in the air, 32 px wide");
}

// Donut Blocks (tile 64) in play: the weight of Mario or of a light block drops them, he rides down, and they come back.
void donutTest(SDL_Renderer* r, const std::vector<std::string>& dirs) {
    LevelViewer v(r, dirs);
    v.newLevel("donut", false);
    v.editTiles({{5, 10, 64}, {12, 10, 64}});
    v.levelData()["EventObject"] = nlohmann::json::array({{{"Type", 6041}, {"X", 200.0}, {"Y", 160.0}}});
    v.applySettings();
    v.startPlaytest(88, 160);
    const auto tile = [&](int x) { return v.level().tileAt(x, 10); };
    int gone = 0, blockGone = 0, back = 0;
    float ridden = 0;
    for (int i = 1; i < 400; ++i) {
        v.setTestInput(PlayerInput{});
        v.tick();
        if (!gone && tile(5) == 0) gone = i;
        if (!blockGone && tile(12) == 0) blockGone = i;
        if (gone && !back && tile(5) == 64) back = i;
        if (gone && i < gone + 14 && v.player().onGround()) ridden = v.playerY() - 160.0f;
    }
    std::printf("donut: gone at %d, under the light block %d, back at %d, rode %.1f px\n", gone, blockGone, back, ridden);
    CHECK(gone >= 65 && gone <= 70, "a donut falls after 64 ticks under Mario");
    CHECK(ridden > 10.0f, "he rides down on it");
    CHECK(blockGone >= 65 && blockGone <= 70, "a light block's weight drops one too");
    CHECK(back > gone + 40 && back < gone + 130 && tile(12) == 64, "both come back");
    CHECK(v.batch3().lightBlocks[0].y() == 208.0f && std::fabs(v.playerY() - 208.0f) < 0.1f, "the ground stops what rode down");
}

// Pixel Art in a sub area uses the main area's pictures when the area has no list of its own (Shadow Puppets, Peppermint Peak).
void subAreaPictureTest(SDL_Renderer* r, const std::vector<std::string>& dirs) {
    LevelViewer v(r, dirs);
    v.newLevel("pictures", false);
    const std::string file = (fs::temp_directory_path() / "mvr_sub_pictures.sfmb_map").string();
    v.saveLevelAs(file);
    nlohmann::json doc = loadLevel(file).raw, sub = doc;
    sub["Name"] = "Sub1";
    doc["Texture"] = nlohmann::json::array({{{"ID", "Art1"}, {"Width", 16}, {"Height", 16}, {"DataType", 0}, {"Data", "eJxjYKAc7LM58Z/afGyYGP249CKbga6fWL3o7iBHLzYz0OVEREQw1GMTo5V+Uv0w1PVTGn/USD/EmoFPLyEzsKkFAKbWvZw="}}});
    doc["SubStage"] = nlohmann::json::array({sub});
    const std::vector<uint8_t> packed = encodeLevelFile(doc, file);
    std::ofstream(file, std::ios::binary).write(reinterpret_cast<const char*>(packed.data()), static_cast<std::streamsize>(packed.size()));
    LevelViewer w(r, dirs);
    w.openLevel(w.addLevelFile(file));
    CHECK(w.batch2().images.size() == 1, "the main area has its picture");
    CHECK(w.switchStage(1) && w.batch2().images.size() == 1, "a sub area without pictures of its own uses the main area's");
    std::error_code ec;
    fs::remove(file, ec);
}

int main(int argc, char** argv) {
    std::vector<std::string> dirs(argv + 1, argv + argc);
    if (dirs.empty())
        if (const char* home = std::getenv("USERPROFILE")) dirs.push_back(std::string(home) + "/Downloads/Multiverse Revival/Data/Demo 2.1");
    SDL_Init(SDL_INIT_VIDEO);
    SDL_Window* win = SDL_CreateWindow("b6 small test", 0, 0, 416, 240, SDL_WINDOW_HIDDEN);
    SDL_Renderer* r = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE | SDL_RENDERER_TARGETTEXTURE);
    powTest(r, dirs);
    stageAreaTest(r, dirs);
    cardGameTest(r, dirs);
    customTileTest(r, dirs);
    editPlacedTest(r, dirs);
    ornamentTest(r, dirs);
    cloudTest(r, dirs);
    lightBlockTest(r, dirs);
    donutTest(r, dirs);
    subAreaPictureTest(r, dirs);
    kit::shutdown();  // its textures go before the renderer
    SDL_DestroyRenderer(r);
    SDL_DestroyWindow(win);
    SDL_Quit();
    std::printf(failures ? "\n%d FAILED\n" : "\nall passed\n", failures);
    return failures ? 1 : 0;
}
