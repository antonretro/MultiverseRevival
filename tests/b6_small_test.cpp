// Beta 6 small fixes: the POW (Demo 2.1) and the Custom Enemy palette tiles. build/mvr_b6_small_tests [game data folder ...]
#include <SDL.h>
#include <SDL_image.h>

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <vector>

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
    if (const char* out = std::getenv("MVR_SHELF_SHOT")) {  // proof pictures: the real shelf's creatures in other styles
        for (const char* style : {"SMB3", "SMW"}) {
            LevelViewer v3(r, dirs);
            Editor ed3(r, v3, skin, dir.string());
            ed3.setBackgroundPreviews(false);
            v3.newLevel("shelf", false);
            v3.levelData()["GameTheme"] = style;
            v3.applySettings();
            int x = 40;
            for (const char* name : {"Dinosaur", "Bony Goomba", "Candle Guy", "Glass Pokey Head", "Electric Face", "Bee", "Hive Barrel", "Spike Ball", "Ice Flame"}) {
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

int main(int argc, char** argv) {
    std::vector<std::string> dirs(argv + 1, argv + argc);
    if (dirs.empty())
        if (const char* home = std::getenv("USERPROFILE")) dirs.push_back(std::string(home) + "/Downloads/Multiverse Revival/Data/Demo 2.1");
    SDL_Init(SDL_INIT_VIDEO);
    SDL_Window* win = SDL_CreateWindow("b6 small test", 0, 0, 416, 240, SDL_WINDOW_HIDDEN);
    SDL_Renderer* r = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE | SDL_RENDERER_TARGETTEXTURE);
    powTest(r, dirs);
    customTileTest(r, dirs);
    editPlacedTest(r, dirs);
    kit::shutdown();  // its textures go before the renderer
    SDL_DestroyRenderer(r);
    SDL_DestroyWindow(win);
    SDL_Quit();
    std::printf(failures ? "\n%d FAILED\n" : "\nall passed\n", failures);
    return failures ? 1 : 0;
}
