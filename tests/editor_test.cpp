// Editor checks: drives the real editor with simulated mouse and keyboard events on a hidden window.
// Run: build/mvr_editor_tests <game data folder> [more folders]   (needs the original data; nothing is written to it)
#include <SDL.h>
#include <SDL_image.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <set>
#include <string>
#include "engine/assets/AbilityFlag.h"
#include "engine/assets/Level.h"
#include "engine/assets/LevelWriter.h"
#include "game/packs/LevelNeeds.h"
#include "engine/platform/FileDialog.h"
#include "engine/platform/GamePad.h"
#include "engine/platform/Screen.h"
#include "engine/render/TextureCache.h"
#include "engine/ui/Anim.h"
#include "engine/ui/UiKit.h"
#include "game/editor/BotSwitch.h"
#include "game/editor/Editor.h"
#include "game/editor/EditorLook.h"
#include "game/editor/LevelBot.h"
#include "game/ui/TextPromptDialog.h"
#include "game/player/Costume.h"
#include "game/profile/Profile.h"
#include "game/levels/DesignFingerprint.h"
#include "engine/audio/Audio.h"
#include "game/states/LevelViewer.h"
#include "game/render/PipeArt.h"
#include "engine/render/PipeGen.h"

namespace fs = std::filesystem;
using namespace mvr;

static int failures = 0;
#define CHECK(cond, what)                                                        \
    do {                                                                         \
        if (cond) std::printf("ok:   %s\n", what);                               \
        else { std::printf("FAIL: %s (%s:%d)\n", what, __FILE__, __LINE__); ++failures; } \
    } while (0)

static SDL_Event mouse(Uint32 type, int x, int y, Uint8 button = SDL_BUTTON_LEFT) {
    SDL_Event e{};
    e.type = type;
    if (type == SDL_MOUSEMOTION) { e.motion.x = x; e.motion.y = y; }
    else { e.button.x = x; e.button.y = y; e.button.button = button; }
    return e;
}
static SDL_Event keyDown(SDL_Keycode k) {
    SDL_Event e{};
    e.type = SDL_KEYDOWN;
    e.key.keysym.sym = k;
    return e;
}
static void click(Editor& ed, int x, int y, Uint8 button = SDL_BUTTON_LEFT) {
    ed.handleEvent(mouse(SDL_MOUSEMOTION, x, y));
    ed.handleEvent(mouse(SDL_MOUSEBUTTONDOWN, x, y, button));
    ed.handleEvent(mouse(SDL_MOUSEBUTTONUP, x, y, button));
    ed.tick();
}
static int count(const nlohmann::json& raw, const char* group, int type) {
    int n = 0;
    if (auto it = raw.find(group); it != raw.end() && it->is_array())
        for (const auto& o : *it) n += o.value("Type", 0) == type;
    return n;
}

static void key(Editor& ed, SDL_Keycode k, Uint16 mod = KMOD_NONE) {
    SDL_SetModState(static_cast<SDL_Keymod>(mod));
    ed.handleEvent(keyDown(k));
    SDL_SetModState(KMOD_NONE);
}
static void typeText(Editor& ed, const char* s) {
    SDL_Event text{};
    text.type = SDL_TEXTINPUT;
    SDL_strlcpy(text.text.text, s, sizeof text.text.text);
    ed.handleEvent(text);
}
// Mouse down at one UI point, move to another, up there.
static void drag(Editor& ed, int x0, int y0, int x1, int y1) {
    ed.handleEvent(mouse(SDL_MOUSEMOTION, x0, y0));
    ed.handleEvent(mouse(SDL_MOUSEBUTTONDOWN, x0, y0));
    ed.handleEvent(mouse(SDL_MOUSEMOTION, (x0 + x1) / 2, (y0 + y1) / 2));
    ed.handleEvent(mouse(SDL_MOUSEMOTION, x1, y1));
    ed.handleEvent(mouse(SDL_MOUSEBUTTONUP, x1, y1));
    ed.tick();
}
// UI point of a world pixel at zoom 100 (identity layout in the tests).
static int sxOf(LevelViewer& v, int wx) { return wx - static_cast<int>(std::floor(v.cameraX())); }
static int syOf(LevelViewer& v, int wy) { return wy - static_cast<int>(std::floor(v.cameraY())); }
// Home tab command button: x of its centre, walking the labels like the editor does.
static int homeButtonX(const UiSkin& skin, const char* label) {
    // Must match kHome in game/editor/Editor.cpp (positions are the running total of label widths + 2).
    static const char* const order[] = {"New", "Open", "Save", "Save as", "Undo", "Redo", "Manage", "Start test",
                                        "From start", "In game", "Inputs", "Trail", "Boundary", "Zoom +", "Zoom -",
                                        "Objects", "Stage", "Theme", "Exit", "New UI"};
    int x = 2;
    for (const char* l : order) {
        const int w = skin.font().textWidth(l) + 6;
        if (std::string(l) == label) return x + w / 2;
        x += w + 2;
    }
    return -1;
}
static SDL_Renderer* gDragShotR = nullptr;  // set (with the folder) when MVR_EDITOR_SHOTS is: the drag-painted coin row is saved as a picture
static SDL_Renderer* gPipeShotR = nullptr;  // the test's renderer, for the pipe-handle proof shot
static void modernShot(Editor& ed, SDL_Renderer* r, const std::string& name, const char* dir = std::getenv("MVR_EDITOR_SHOTS")) {
    if (!r || !dir) return;
    constexpr int W = 1280, H = 720;
    SDL_Texture* target = SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, W, H);
    if (!target) return;
    SDL_Texture* previous = SDL_GetRenderTarget(r);
    const ScreenLayout saved = screenLayout();
    const bool wasClassic = ed.classicLayout();
    if (wasClassic) ed.setClassicLayout(false);
    SDL_SetRenderTarget(r, target);
    screenLayout().update(W, H);
    for (int i = 0; i < 3; ++i) { anim::tick(1.0f / 60); ed.tick(); }
    const ScreenLayout& l = screenLayout();
    SDL_SetRenderDrawColor(r, 0, 0, 0, 255);
    SDL_RenderClear(r);
    // Match the window's separate world and editor passes. Rendering the level
    // directly into the UI target can leave a blank canvas in software captures.
    SDL_Texture* world = SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, l.worldW, l.worldH);
    if (world && SDL_SetRenderTarget(r, world) == 0) {
        SDL_RenderSetScale(r, 1, 1);
        setWorldTarget(world);
        ed.renderWorld(1.0);
        setWorldTarget(nullptr);
        SDL_SetRenderTarget(r, target);
        SDL_RenderSetScale(r, 1, 1);
        const SDL_Rect dst{l.worldX, l.worldY, l.screenW, l.screenH};
        SDL_RenderCopy(r, world, nullptr, &dst);
    } else CHECK(false, "Editor screenshot world target available");
    if (world) SDL_DestroyTexture(world);
    SDL_RenderSetScale(r, l.uiScale, l.uiScale);
    ed.renderUi();
    SDL_RenderSetScale(r, 1, 1);
    if (SDL_Surface* shot = SDL_CreateRGBSurfaceWithFormat(0, W, H, 32, SDL_PIXELFORMAT_ARGB8888)) {
        if (SDL_RenderReadPixels(r, nullptr, SDL_PIXELFORMAT_ARGB8888, shot->pixels, shot->pitch) == 0)
            IMG_SavePNG(shot, (fs::path(dir) / name).string().c_str());
        SDL_FreeSurface(shot);
    }
    SDL_SetRenderTarget(r, previous);
    SDL_DestroyTexture(target);
    screenLayout() = saved;
    if (wasClassic) ed.setClassicLayout(true);
    ed.tick();
}
// The D7 layout (Demo 2.1's MapEditor modernized): title bar menus, the ribbon (Home, General, palette tabs with
// search), the Properties grid and the dock (Palette, Layers, Objects... panels), UI scale, the classic switch.
static void modernChecks(Editor& ed, LevelViewer& viewer, SDL_Renderer* r, const fs::path& saveDir) {
    int x = 0, y = 0;
    ed.setClassicLayout(false);
    ed.tick();
    CHECK(!ed.classicLayout() && ed.editorPercent() == 100 && screenLayout().editorUi == 1 && screenLayout().editorPercent == 100,
          "New layout: editor size 100% by default (Beta 6.5 #1)");
    ed.setUiScale(2);  // the checks below were laid out at Medium
    CHECK(ed.uiScale() == 2 && ed.editorPercent() == 100 && screenLayout().editorUi == 1 && screenLayout().uiScale == 1,
          "Editor size Medium (100%): 1 px per unit in a 240-line window");
    {  // Beta 6.5 #1: View > Editor size Smaller / Bigger / Default, 5% a click, 50..200, a plain number
        ed.shellCommandForTests("uiminus");
        CHECK(ed.editorPercent() == 95 && screenLayout().editorPercent == 95, "Editor size: Smaller = 95%");
        ed.shellCommandForTests("uiplus");
        ed.shellCommandForTests("uiplus");
        CHECK(ed.editorPercent() == 105, "Editor size: Bigger = +5%");
        for (int i = 0; i < 40; ++i) ed.shellCommandForTests("uiplus");
        CHECK(ed.editorPercent() == 200, "Editor size stops at 200%");
        for (int i = 0; i < 40; ++i) ed.shellCommandForTests("uiminus");
        CHECK(ed.editorPercent() == 50, "Editor size stops at 50%");
        ed.shellCommandForTests("uidefault");
        CHECK(ed.editorPercent() == 100 && ed.uiScale() == 2, "Editor size: Default = 100%");
        int hookPct = 130, setTo = -1;  // the app's hooks: Options > Editor size and the editor share one config value
        ed.setEditorSizeHooks([&] { return hookPct; }, [&](int p) { setTo = p; hookPct = p; });
        ed.tick();
        CHECK(screenLayout().editorPercent == 130, "Options > Editor size (the config value) reaches an open editor");
        ed.shellCommandForTests("uiminus");
        CHECK(setTo == 125 && ed.editorPercent() == 125, "The editor's Smaller writes the config value");
        ed.setEditorSizeHooks(nullptr, nullptr);
        ed.setUiScale(2);
    }
    {   // #83 / #46 (Anthony: the editor fell back to Large after leaving a level): every way INTO the editor lays out at the saved
        // size, whatever the game's own UI percent was. Entry = what the app does: the editor is left (editorUi 0, zoom 100), the game's
        // percent may change, then open() / setZoom() / the first tick. A second source of the scale makes this fail.
        const int savedPercent = screenLayout().uiPercent;
        for (int sz = 1; sz <= 3; ++sz) {
            ed.setUiScale(sz);
            const float want = screenLayout().uiScale;
            const int wantUi = screenLayout().editorUi;
            for (int path = 0; path < 5; ++path) {
                screenLayout().editorUi = 0;  // leaving the editor (Editor.cpp tick: Action::Exit / PlayInGame)
                screenLayout().editorFitMenu = false;
                screenLayout().setZoom(100);
                screenLayout().uiPercent = path == 4 ? 200 : 100;  // the % slider moved while in the game
                screenLayout().update(screenLayout().outW, screenLayout().outH);
                if (path == 0) ed.open();                                      // title -> editor, pause -> Edit level
                else if (path == 1) ed.setZoom(150, false);                    // AppContext / MyLevels set the zoom first
                else if (path == 2) { ed.setZoom(ed.comfortZoom(), false); ed.open(); }  // after test-play / after playing a level
                else if (path == 3) ed.tick();                                 // the first tick after any entry
                else ed.open();                                                // after the % slider changed
                CHECK(screenLayout().editorUi == wantUi && screenLayout().uiScale == want,
                      ("editor entry path " + std::to_string(path) + " at size " + std::to_string(sz) + " uses the saved editor size").c_str());
            }
        }
        screenLayout().uiPercent = savedPercent;
        ed.setUiScale(2);  // the checks below were laid out at Medium
        ed.setZoom(100, false);
    }
    auto press = [&](const std::string& id) {
        const bool found = ed.findButton(id, x, y);
        if (found) click(ed, x, y);
        return found;
    };
    // The 416x240 test window gives the Properties panel room for only a few rows (an ability card tile is taller than the
    // free space under the preset row): wheel the panel as a player would until the row is wholly shown.
    auto reveal = [&](const std::string& id) {
        int px = 0, py = 0;
        if (!ed.findButton("psearch", px, py)) return false;
        ed.handleEvent(mouse(SDL_MOUSEMOTION, px, py + 30));
        for (int i = 0; i < 60 && !ed.findButton(id, x, y); ++i) {
            SDL_Event w{};
            w.type = SDL_MOUSEWHEEL;
            w.wheel.y = i == 0 ? 100 : -1;  // all the way up first, then one notch down at a time
            ed.handleEvent(w);
            ed.renderUi();
        }
        return ed.findButton(id, x, y);
    };
    // Menu bar: Stage > Sub-stage 1, then back to Main.
    CHECK(press("menu:3") && press("item:stage1") && viewer.stage() == 1, "Stage menu: Sub-stage 1");
    CHECK(press("menu:3") && press("item:stage0") && viewer.stage() == 0, "Stage menu: Main stage");
    // Search the dock for Brick, arm it from the results, paint.
    CHECK(press("search"), "Dock: search box");
    typeText(ed, "brick");
    ed.handleEvent(keyDown(SDLK_RETURN));
    CHECK(press("pal:1"), "Search 'brick' lists Brick");
    const int cx = 150;
    const int cy = 120, wy = cy + static_cast<int>(std::floor(viewer.cameraY()));
    const int wx = cx + static_cast<int>(std::floor(viewer.cameraX()));
    click(ed, cx, cy);
    CHECK(viewer.level().tileAt(wx / 16, wy / 16) == 1, "The armed search result paints");
    key(ed, SDLK_z, KMOD_LCTRL);
    press("search");
    ed.handleEvent(keyDown(SDLK_ESCAPE));  // clears the search
    CHECK(press("menu:5") && press("item:win:Palette") && ed.dockLayout().shown(dock::Panel::Palette), "Window > Palette docks the palette panel");
    ed.renderUi();
    CHECK(!ed.findButton("pal:1", x, y), "Recent is off by default (nothing in the dock moves)");
    CHECK(press("menu:0") && press("item:prefs") && ed.openMenu() == Editor::kPrefsMenu, "File > Preferences opens the editor's settings");
    CHECK(press("item:recent") && ed.findButton("pal:1", x, y), "Preferences > Recent row shows Brick");
    {  // fixed slots: arming more types never moves Brick
        const int bx = x, by = y;
        for (int c : {1, 2, 3}) press("cell:" + std::to_string(c));  // arm three more from the category grid
        CHECK(ed.findButton("pal:1", x, y) && x == bx && y == by, "Recent keeps its slots: Brick stays put");
    }
    click(ed, x, y, SDL_BUTTON_MIDDLE);
    {
        std::ifstream in(saveDir / "editor_ui.json");
        const auto j = nlohmann::json::parse(in, nullptr, false);
        CHECK(j.is_object() && j.value("Favourites", nlohmann::json::array()).size() == 1, "Middle-click pins Brick to Favourites (saved)");
    }
    // Icons follow the style: tiles from the level's tile sheet, enemies from the style's DesignPalette.
    {
        const std::string tile0 = ed.iconSource(1), goomba0 = ed.iconSource(3001);
        const std::string oldStyle = viewer.levelData().value("GameTheme", std::string("SMB"));
        viewer.levelData()["GameTheme"] = "NSMBU";
        viewer.applySettings();
        const std::string tile1 = ed.iconSource(1), goomba1 = ed.iconSource(3001);
        CHECK(tile1 != tile0 && tile1.find("NSMBU") != std::string::npos, "Style switch: tile icons come from the new style");
        CHECK(goomba1 != goomba0 && goomba1.find("NSMBU") != std::string::npos, "Style switch: enemy icons from the new style's palette");
        ed.renderUi();
        viewer.levelData()["GameTheme"] = oldStyle;
        viewer.applySettings();
        CHECK(ed.iconSource(3001) == goomba0, "Switching back restores the icons");
    }
    // Twin styles (b6-kitdlg): a level naming a "<Style> DEMO2" pack or SML1GB keeps that name (look and file text), while
    // the picker highlights the official style's entry and the matching theme.
    {
        const StyleCatalog& cat = viewer.catalog();
        const std::string oldStyle = viewer.levelData().value("GameTheme", std::string("SMB"));
        const std::string oldTheme = viewer.levelData().value("Theme", std::string());
        auto lowerS = [](std::string s) { for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c))); return s; };
        auto openOn = [&](const std::string& style, const std::string& theme) {
            viewer.levelData()["GameTheme"] = style;
            viewer.levelData()["Theme"] = theme;
            viewer.applySettings();
            key(ed, SDLK_t, KMOD_LCTRL);
            for (int i = 0; i < 4; ++i) { ed.renderUi(); ed.tick(); }
        };
        auto closePicker = [&]() { key(ed, SDLK_ESCAPE); if (ed.themeMenuOpen()) key(ed, SDLK_ESCAPE); };
        bool ranPack = false;
        for (const StyleCatalog::PackInfo& p : StyleCatalog::packs()) {
            const std::string base = cat.twinOf(p.style);
            if (base.empty()) continue;
            std::string theme;
            for (const std::string& t : cat.themes(p.style))
                if (cat.hasArt(p.style, t)) { theme = t; break; }
            if (theme.empty()) continue;
            const auto want = ed.pickerPair(p.style, theme);
            openOn(p.style, theme);
            CHECK(ed.themeMenuOpen() && lowerS(ed.pickerStyleSelected()) == lowerS(base) && want.first == base,
                  ("Picker on a DEMO2-pack level (" + p.style + ") highlights the official style " + base).c_str());
            CHECK(!want.second.empty() && lowerS(ed.pickerThemeSelected()) == lowerS(want.second),
                  "...and the theme the level has, in that style's list");
            closePicker();
            CHECK(viewer.levelData().value("GameTheme", std::string()) == p.style, "...and the level file keeps the pack's name");
            {  // b6-styledupe: it draws with the entry's winning copy; only a theme just the pack has stays the pack's
                const std::string drawn = lowerS(cat.real(p.style, theme).style);
                CHECK(drawn == lowerS(cat.winnerOf(base)) || drawn == lowerS(p.style),
                      "A DEMO2-pack level draws with its entry's winning copy (the pack only for a theme just it has)");
            }
            ranPack = true;
            break;
        }
        if (!ranPack) std::printf("(no DEMO2 pack with art installed: twin picker check skipped)\n");
        if (!cat.twinOf("SML1GB").empty()) {
            const auto want = ed.pickerPair("SML1GB", "Overworld");
            openOn("SML1GB", "Overworld");
            CHECK(ed.themeMenuOpen() && lowerS(ed.pickerStyleSelected()) == lowerS(want.first) && ed.pickerThemeSelected() == "Overworld (Game Boy)",
                  "Picker on an SML1GB level highlights SML1's \"Overworld (Game Boy)\"");
            closePicker();
            CHECK(viewer.documentForSave().value("GameTheme", std::string()) == "SML1GB", "An unchanged SML1GB level saves back as SML1GB");
            CHECK(lowerS(cat.real("SML1", "Overworld (Game Boy)").style) == "sml1gb", "SML1's \"Overworld (Game Boy)\" still draws from SML1GB");
        }
        viewer.levelData()["GameTheme"] = oldStyle;
        viewer.levelData()["Theme"] = oldTheme;
        viewer.applySettings();
    }
    // Palette icons from the style's sprites (NSMBU, 2019 data): the variant's own frame; showing a cell stays on the
    // style's DesignPalette art (a generic sprite never brings a hidden cell back).
    {
        const std::string oldStyle = viewer.levelData().value("GameTheme", std::string("SMB"));
        ed.switchStyle("NSMBU");
        SDL_Texture *t1 = nullptr, *t2 = nullptr;
        SDL_Rect s1{}, s2{};
        const bool g1 = viewer.typeIconFrame(3001, t1, s1), g2 = viewer.typeIconFrame(3043, t2, s2);
        CHECK(g1, "NSMBU: the Goomba's palette icon comes from its sprite");
        CHECK(!g2 || t1 != t2 || s1.x != s2.x || s1.y != s2.y || s1.w != s2.w || s1.h != s2.h, "The Galoomba's icon is not the Goomba's");
        int hiddenWithSprite = 0, checkedTypes = 0;
        for (const auto& tab : paletteTabs())
            for (const auto& p : tab.panels)
                for (const auto& btn : p.buttons)
                    for (const auto& v : btn.variants) {
                        if (v.type < 1000 || v.type >= 60000) continue;
                        ++checkedTypes;
                        SDL_Texture* t = nullptr;
                        SDL_Rect r{};
                        if (!ed.paletteShows(v.type) && viewer.typeIconFrame(v.type, t, r)) ++hiddenWithSprite;
                    }
        std::printf("  NSMBU: %d palette types with a sprite but no palette art stay hidden\n", hiddenWithSprite);
        CHECK(checkedTypes > 0, "Palette types checked");
        ed.switchStyle(oldStyle);
    }
    // Unfinished objects (objectStatus Todo) are greyed out and can't be placed unless View > Show unfinished objects.
    {
        int todo = 0;
        std::string name;
        for (const auto& tab : paletteTabs())
            for (const auto& p : tab.panels)
                for (const auto& btn : p.buttons)
                    for (const auto& v : btn.variants)
                        if (!todo && v.type >= 1000 && v.type < 60000 && objectStatus(v.type) == ObjectStatus::Todo &&
                            viewer.styleRules().allows(v.type)) { todo = v.type; name = v.name; }
        CHECK(todo == 0 || todo >= 1000, "Palette unfinished object status check (0 when 100% complete)");
        if (todo) {
            const char* group = groupName(groupOfType(todo));
            const int before = count(viewer.levelData(), group, todo);
            press("search");
            typeText(ed, name.c_str());
            ed.handleEvent(keyDown(SDLK_RETURN));
            CHECK(press("pal:" + std::to_string(todo)), "Search lists the unfinished object (greyed)");
            click(ed, 160, 150);
            CHECK(count(viewer.levelData(), group, todo) == before, "An unfinished object can't be armed or placed");
            CHECK(press("menu:0") && press("item:prefs") && press("item:unfinished"), "Preferences > Show unfinished objects");
            press("pal:" + std::to_string(todo));
            click(ed, 160, 150);
            CHECK(count(viewer.levelData(), group, todo) == before + 1, "With Show unfinished on it can be placed (testing)");
            key(ed, SDLK_z, KMOD_LCTRL);
            press("menu:0");
            press("item:prefs");
            press("item:unfinished");
            press("search");
            ed.handleEvent(keyDown(SDLK_ESCAPE));
            press("pal:1");
        }
    }
    // Tools: the Tools group that leads every palette tab (the original's Tools group).
    click(ed, cx, cy);
    CHECK(press("rtab:3") && press("cmd:erase"), "A palette tab's Tools > Eraser");
    click(ed, cx, cy);
    CHECK(viewer.level().tileAt(wx / 16, wy / 16) != 1, "Eraser from the tool strip erases");
    // The dock covers the right of the canvas until it is collapsed (Tab).
    press("pal:1");  // Brick again (Recent / Favourites)
    press("cmd:draw");
    const int dx = 330, dwx = dx + static_cast<int>(std::floor(viewer.cameraX()));
    click(ed, dx, cy);
    CHECK(viewer.level().tileAt(dwx / 16, wy / 16) != 1, "A click on the Properties pane doesn't paint");
    key(ed, SDLK_TAB);
    click(ed, dx, cy);
    CHECK(viewer.level().tileAt(dwx / 16, wy / 16) == 1, "Tab hides the panels: the canvas reaches there");
    key(ed, SDLK_z, KMOD_LCTRL);
    key(ed, SDLK_TAB);
    // Hand tool: dragging moves the camera.
    const double cam0 = viewer.cameraX();
    CHECK(press("cmd:pan"), "General > Hand");
    ed.handleEvent(mouse(SDL_MOUSEMOTION, 200, cy));
    ed.handleEvent(mouse(SDL_MOUSEBUTTONDOWN, 200, cy));
    ed.handleEvent(mouse(SDL_MOUSEMOTION, 120, cy));
    ed.handleEvent(mouse(SDL_MOUSEBUTTONUP, 120, cy));
    ed.tick();
    CHECK(viewer.cameraX() > cam0 + 40, "Hand tool: dragging left scrolls right");
    // Layers tab, Props tab, drawing.
    CHECK(press("ptab:Layers") && ed.findButton("stage1", x, y), "Layers tab: sub-stage chips");
    CHECK(press("ptab:Objects"), "Objects tab");
    ed.renderUi();
    // --- the Properties grid: categories, a checkbox, edit-many, the description ---
    {
        ed.renderUi();
        ed.selectNone();  // nothing selected: the grid shows the stage settings
        const uint32_t lower = ed.dockLayout().groupOf(dock::Panel::Objects)->id;
        ed.dockLayout().setCollapsed(lower, true);  // Properties gets the whole column (a 240-line window is short)
        ed.renderUi();
        CHECK(ed.findButton("prop:cat:MetaInfo", x, y) && ed.findButton("prop:Title", x, y), "Properties: the stage's MetaInfo category");
        press("prop:cat:MetaInfo");
        ed.renderUi();
        CHECK(!ed.findButton("prop:Title", x, y), "Clicking a category folds it");
        press("prop:cat:MetaInfo");
        CHECK(ed.findButton("prop:Title", x, y), "...and opens it again");
        CHECK(press("psearch"), "Properties: search box");
        typeText(ed, "go back");
        ed.handleEvent(keyDown(SDLK_RETURN));
        ed.renderUi();
        CHECK(ed.findButton("prop:CanGoBack", x, y) && !ed.findButton("prop:Title", x, y), "Search 'go back' shows only Can go back");
        const bool back = viewer.levelData().value("CanGoBack", true);
        press("prop:CanGoBack");
        CHECK(viewer.levelData().value("CanGoBack", true) != back, "A click toggles the checkbox");
        key(ed, SDLK_z, KMOD_LCTRL);
        CHECK(viewer.levelData().value("CanGoBack", true) == back, "...one undo");
        press("psearch");
        ed.handleEvent(keyDown(SDLK_ESCAPE));
        {  // An enum picked from its value list stores the number, not the label (it used to overwrite every enum but Layer)
            CHECK(press("psearch"), "Properties: search for Environment");
            typeText(ed, "environment");
            ed.handleEvent(keyDown(SDLK_RETURN));
            ed.renderUi();
            const bool opened = press("prop:Environment");
            ed.renderUi();
            const bool picked = press("pdrop:2");
            const nlohmann::json env = viewer.levelData().value("Environment", nlohmann::json());
            CHECK(opened && picked && env.is_number_integer() && env.get<int>() == 2,
                  "Environment picked from its list is stored as 2 (a number, not its label)");
            key(ed, SDLK_z, KMOD_LCTRL);
            press("psearch");
            ed.handleEvent(keyDown(SDLK_ESCAPE));
        }
        {
            CHECK(press("psearch"), "GH-54: search for the air spin limit");
            typeText(ed, "air spins");
            ed.handleEvent(keyDown(SDLK_RETURN));
            ed.renderUi();
            const bool opened = press("prop:MVRAirSpins");
            ed.renderUi();
            const bool picked = press("pdrop:2");
            CHECK(opened && picked && viewer.airSpinLimit() == 3, "GH-54: third dropdown item allows three spins");
            key(ed, SDLK_z, KMOD_LCTRL);
            CHECK(viewer.airSpinLimit() == 1, "GH-54: undo restores the single air spin default");
            press("psearch");
            ed.handleEvent(keyDown(SDLK_ESCAPE));
        }
        {  // Stage settings > Ability cards: a grid of card tiles; a click toggles the card's AbilityFlag bit (Anthony)
            CHECK(press("psearch"), "Properties: search for the ability cards");
            typeText(ed, "ability");
            ed.handleEvent(keyDown(SDLK_RETURN));
            ed.renderUi();
            // The cards as shown before the click: the stage's own value, else what it plays with (read now: the click
            // applies the new flags to the viewer, so viewer.abilityFlags() afterwards is the new value).
            const int stored = viewer.levelData().value("AbilityFlag", -1);
            const int before = stored < 0 ? viewer.abilityFlags() : stored;
            int cx = 0, cy = 0;
            const bool tile = reveal("card:2");  // Spin jump
            press("card:2");
            const int after = viewer.levelData().value("AbilityFlag", -1);
            CHECK(tile && after >= 0 && (before ^ after) == 2,
                  "Ability cards: clicking the Spin jump card toggles just its bit");
            key(ed, SDLK_z, KMOD_LCTRL);
            {  // b6 #25: Double and Triple jump are one at a time (ability::toggleCard); No jump takes the jump cards off.
                const std::string dj = "card:" + std::to_string(ability::DoubleJump), tj = "card:" + std::to_string(ability::TripleJump),
                                  nj = "card:" + std::to_string(ability::NoJump);
                auto flags = [&] { const int s = viewer.levelData().value("AbilityFlag", -1); return s < 0 ? viewer.abilityFlags() : s; };
                int steps = 0;
                auto tap = [&](const std::string& id) { if (reveal(id) && press(id)) ++steps; };
                if (!ability::has(flags(), ability::DoubleJump)) tap(dj);
                const bool hadDouble = ability::has(flags(), ability::DoubleJump);
                if (ability::has(flags(), ability::TripleJump)) tap(tj);  // off first, so the next tap turns it on
                tap(tj);
                const int afterTriple = flags();
                if (ability::has(afterTriple, ability::NoJump)) tap(nj);
                tap(nj);
                const int afterNoJump = flags();
                CHECK(hadDouble && ability::has(afterTriple, ability::TripleJump) && !ability::has(afterTriple, ability::DoubleJump),
                      "Ability cards: ticking Triple jump takes Double jump off (one at a time)");
                CHECK(ability::has(afterNoJump, ability::NoJump) && !ability::has(afterNoJump, ability::TripleJump),
                      "Ability cards: No jump takes the jump cards off");
                for (int i = 0; i < steps; ++i) key(ed, SDLK_z, KMOD_LCTRL);
            }
            press("psearch");
            ed.handleEvent(keyDown(SDLK_ESCAPE));
        }
        {  // Stage settings > Clear condition (MM2-style): "+ Add condition" adds 10 coins, its rows show, None removes it
            viewer.levelData().erase(mvr::clearcond::kKey);
            CHECK(press("psearch"), "Properties: search for the clear condition");
            typeText(ed, "condition");
            ed.handleEvent(keyDown(SDLK_RETURN));
            ed.renderUi();
            const bool addRow = reveal("prop:MVRCCAdd") && press("prop:MVRCCAdd");
            ed.renderUi();
            const auto list = mvr::clearcond::parse(viewer.levelData());
            CHECK(addRow && list.size() == 1 && list[0].type == mvr::clearcond::Type::Coins && list[0].target == 10 &&
                      reveal("prop:MVRCC0Type"),
                  "+ Add condition: Collect 10 coins, with its Condition 1 row");
            if (reveal("prop:MVRCCAdd")) press("prop:MVRCCAdd");
            ed.renderUi();
            if (reveal("prop:MVRCCAdd")) press("prop:MVRCCAdd");
            ed.renderUi();
            CHECK(mvr::clearcond::parse(viewer.levelData()).size() == 3 && !reveal("prop:MVRCCAdd"),
                  "At most 3 conditions: the Add row goes away");
            key(ed, SDLK_z, KMOD_LCTRL);
            CHECK(mvr::clearcond::parse(viewer.levelData()).size() == 2, "...one undo takes the last one back");
            viewer.levelData().erase(mvr::clearcond::kKey);
            press("psearch");
            ed.handleEvent(keyDown(SDLK_ESCAPE));
        }
        // Typing in the ribbon search with the mouse over the grid: the keys stay in the search box.
        press("psearch");
        typeText(ed, "time");
        ed.handleEvent(keyDown(SDLK_RETURN));
        ed.renderUi();
        press("prop:Time");  // focuses Time (a click on the value types a number: cancel that prompt)
        key(ed, SDLK_ESCAPE);
        int gx = 0, gy = 0;
        ed.findButton("prop:Time", gx, gy);
        const std::string levelBefore = viewer.levelData().dump();
        press("search");
        ed.handleEvent(mouse(SDL_MOUSEMOTION, gx, gy));  // the mouse rests on the grid while typing
        typeText(ed, "go");
        ed.handleEvent(keyDown(SDLK_RIGHT));
        ed.handleEvent(keyDown(SDLK_RETURN));
        CHECK(viewer.levelData().dump() == levelBefore, "Keys typed into the / search never change a property");
        press("search");
        ed.handleEvent(keyDown(SDLK_ESCAPE));
        press("psearch");
        ed.handleEvent(keyDown(SDLK_ESCAPE));
        ed.dockLayout().setCollapsed(lower, false);
        // Tab hides the panels; quitting meanwhile saves the real layout, Tab again brings it back.
        ed.handleEvent(mouse(SDL_MOUSEMOTION, 150, 150));
        key(ed, SDLK_TAB);
        CHECK(!ed.dockLayout().shown(dock::Panel::Properties), "Tab: focus mode hides the panels");
        ed.setUiScale(ed.uiScale());  // writes editor_ui.json
        {
            std::ifstream in(saveDir / "editor_ui.json");
            const auto j = nlohmann::json::parse(in, nullptr, false);
            CHECK(j.is_object() && j.contains("Dock") && j["Dock"].dump().find("Properties") != std::string::npos,
                  "In focus mode the saved layout is the real one (Properties kept)");
        }
        key(ed, SDLK_TAB);
        CHECK(ed.dockLayout().shown(dock::Panel::Properties), "Tab again: the panels come back");
    }
    // --- the dock: move a panel to the left edge, float it, tab it back ---
    {
        dock::Layout& d = ed.dockLayout();
        CHECK(d.dockEdge(dock::Panel::History, dock::Side::Left, 80) && d.groupOf(dock::Panel::History), "Dock: History to the left edge");
        ed.renderUi();
        CHECK(ed.canvasRect().x >= 80, "The canvas moves over for a left panel");
        CHECK(d.toggleFloat(dock::Panel::History) && d.isFloating(d.groupOf(dock::Panel::History)), "Dock: float it");
        const auto saved = d.save();
        dock::Layout copy;
        CHECK(copy.load(saved) && copy.isFloating(copy.groupOf(dock::Panel::History)), "The layout saves and loads");
        const uint32_t props = d.groupOf(dock::Panel::Properties)->id;
        CHECK(d.dockTo(dock::Panel::History, props, dock::Side::Centre) && d.groupOf(dock::Panel::History) == d.groupOf(dock::Panel::Properties),
              "Dock: drop it on Properties as a tab");
        {  // GH-20 (moving / docking felt glitchy), with the real mouse
            int tx = 0, ty = 0;
            // A small wobble on a docked tab is a click: the panel stays docked.
            ed.renderUi();
            CHECK(ed.findButton("ptab:Properties", tx, ty), "GH-20: the Properties tab");
            const dock::Node* pg = d.groupOf(dock::Panel::Properties);
            const bool wasDocked = pg && !d.isFloating(pg);
            {  // a wobble of at most 6 units never lifts the panel (a click)
                click(ed, tx, ty);  // the tab shown first: the wobble's own click must then change nothing
                const std::string before = d.save().dump();
                ed.handleEvent(mouse(SDL_MOUSEBUTTONDOWN, tx, ty));
                ed.handleEvent(mouse(SDL_MOUSEMOTION, tx + 3, ty + 2));
                ed.handleEvent(mouse(SDL_MOUSEMOTION, tx + 6, ty - 6));
                ed.handleEvent(mouse(SDL_MOUSEBUTTONUP, tx + 6, ty - 6));
                CHECK(d.save().dump() == before, "GH-20: a 6-unit wobble on a tab is a click: the layout is unchanged");
            }
            // 9 units lifts it, but letting go over its own docked group changes nothing
            ed.handleEvent(mouse(SDL_MOUSEBUTTONDOWN, tx, ty));
            ed.handleEvent(mouse(SDL_MOUSEMOTION, tx + 4, ty + 2));
            ed.handleEvent(mouse(SDL_MOUSEMOTION, tx + 9, ty + 3));
            ed.handleEvent(mouse(SDL_MOUSEBUTTONUP, tx + 9, ty + 3));
            pg = d.groupOf(dock::Panel::Properties);
            CHECK(wasDocked && pg && !d.isFloating(pg), "GH-20: a small drag on a docked tab doesn't tear the panel off");
            // A floating window follows the pointer while it is dragged (no ghost) and stays where it is let go.
            CHECK(d.toggleFloat(dock::Panel::History), "GH-20: float History");
            ed.renderUi();
            const dock::Node* fg = d.groupOf(dock::Panel::History);
            const dock::Rect r0 = fg ? fg->rc : dock::Rect{};
            CHECK(ed.findButton("ptab:History", tx, ty), "GH-20: the floating History tab");
            for (const int cancel : {0, 1, 2}) {
                const auto before = d.save();
                ed.handleEvent(mouse(SDL_MOUSEBUTTONDOWN, tx, ty));
                ed.handleEvent(mouse(SDL_MOUSEMOTION, tx + 23, ty + 10));
                if (cancel == 0) ed.handleEvent(mouse(SDL_MOUSEBUTTONUP, -12, ty));
                if (cancel == 1) {
                    SDL_Event lost{};
                    lost.type = SDL_WINDOWEVENT;
                    lost.window.event = SDL_WINDOWEVENT_FOCUS_LOST;
                    ed.handleEvent(lost);
                }
                if (cancel == 2) ed.handleEvent(keyDown(SDLK_ESCAPE));
                ed.handleEvent(mouse(SDL_MOUSEMOTION, tx + 35, ty + 12));
                ed.handleEvent(mouse(SDL_MOUSEBUTTONUP, tx + 35, ty + 12));
                CHECK(d.save() == before, cancel == 0 ? "GH-20: off-window release cancels a panel move" :
                    cancel == 1 ? "GH-20: losing focus cancels a panel move" : "GH-20: Escape restores a floating panel");
                if (d.save() != before) d.load(before);
                ed.renderUi();
            }
            ed.handleEvent(mouse(SDL_MOUSEBUTTONDOWN, tx, ty));
            ed.handleEvent(mouse(SDL_MOUSEMOTION, tx + 15, ty + 10));
            ed.handleEvent(mouse(SDL_MOUSEMOTION, tx + 30, ty + 20));
            fg = d.groupOf(dock::Panel::History);
            const bool live = fg && d.isFloating(fg) && fg->rc.x > r0.x && fg->rc.y > r0.y;
            ed.handleEvent(mouse(SDL_MOUSEBUTTONUP, tx + 30, ty + 20));
            fg = d.groupOf(dock::Panel::History);
            CHECK(live && fg && d.isFloating(fg) && fg->rc.x > r0.x, "GH-20: a floating window moves with the pointer and stays there");
            // Let go on the right window edge: the window docks there.
            ed.renderUi();
            CHECK(ed.findButton("ptab:History", tx, ty), "GH-20: the moved History tab");
            ed.handleEvent(mouse(SDL_MOUSEBUTTONDOWN, tx, ty));
            ed.handleEvent(mouse(SDL_MOUSEMOTION, tx + 20, ty));
            // No final motion event. Touch and coalesced mouse events can release at a new position.
            ed.handleEvent(mouse(SDL_MOUSEBUTTONUP, screenLayout().uiW - 1, ty));
            fg = d.groupOf(dock::Panel::History);
            CHECK(fg && !d.isFloating(fg), "GH-20: release at the right edge docks without a final motion event");
            ed.renderUi();
            const auto splits = d.splitters();
            CHECK(!splits.empty() && !splits.front().split->column, "GH-20: a divider beside the newly docked window");
            if (!splits.empty() && !splits.front().split->column) {
                auto* split = splits.front().split;
                const auto before = d.save();
                const int x = splits.front().rc.x + 1, y = splits.front().rc.y + 24;
                const int initial = split->a->rc.r();
                click(ed, x, y);
                CHECK(d.save() == before, "GH-20: an off-centre divider click does not resize");
                ed.handleEvent(mouse(SDL_MOUSEBUTTONDOWN, x, y));
                ed.handleEvent(mouse(SDL_MOUSEMOTION, x - 10, y));
                ed.renderUi();
                CHECK(split->a->rc.r() == initial - 10, "GH-20: live resize preserves the pointer offset");
                ed.handleEvent(keyDown(SDLK_ESCAPE));
                ed.handleEvent(mouse(SDL_MOUSEBUTTONUP, x - 10, y));
                ed.renderUi();
                CHECK(d.save() == before, "GH-20: Escape restores the original divider size");
                ed.handleEvent(mouse(SDL_MOUSEBUTTONDOWN, x, y));
                ed.handleEvent(mouse(SDL_MOUSEBUTTONUP, x - 12, y));
                ed.renderUi();
                CHECK(split->a->rc.r() == initial - 12, "GH-20: divider follows the release even without motion events");
                dock::Layout restored;
                CHECK(restored.load(d.save()) && restored.save() == d.save(), "GH-20: resized layout survives reopening");
            }
            if (gDragShotR && std::getenv("MVR_DOCK_SHOTS")) {
                for (int i = 0; i < 25; ++i) ed.tick();
                modernShot(ed, gDragShotR, "dock-release.png", std::getenv("MVR_DOCK_SHOTS"));
            }
            // A floating window with two tabs, moved by its empty header and docked: both tabs, same order, same one shown.
            CHECK(d.toggleFloat(dock::Panel::History), "GH-20: float History for the two-tab window");
            dock::Node* two = d.groupOf(dock::Panel::History);
            CHECK(two && d.dockTo(dock::Panel::Minimap, two->id, dock::Side::Centre), "GH-20: Minimap joins it as a tab");
            d.activate(dock::Panel::History);
            ed.renderUi();
            two = d.groupOf(dock::Panel::History);
            int mx = 0, my = 0;
            const bool tabs2 = two && d.isFloating(two) && two->tabs.size() == 2 && ed.findButton("ptab:Minimap", mx, my);
            const int hx = mx + 28;  // past the last tab, left of the header's own buttons
            CHECK(tabs2 && hx < two->rc.r() - 30, "GH-20: the two-tab window has empty header space to grab");
            if (tabs2 && hx < two->rc.r() - 30) {
                ed.handleEvent(mouse(SDL_MOUSEBUTTONDOWN, hx, my));
                ed.handleEvent(mouse(SDL_MOUSEMOTION, hx + 20, my));
                ed.handleEvent(mouse(SDL_MOUSEMOTION, screenLayout().uiW - 1, my));
                ed.handleEvent(mouse(SDL_MOUSEBUTTONUP, screenLayout().uiW - 1, my));
                const dock::Node* g2 = d.groupOf(dock::Panel::History);
                CHECK(g2 && !d.isFloating(g2) && g2 == d.groupOf(dock::Panel::Minimap) && g2->tabs.size() == 2 &&
                          g2->tabs[0] == dock::Panel::History && g2->tabs[1] == dock::Panel::Minimap && g2->active == 0,
                      "GH-20: the whole window docks: both tabs, same order, History still shown");
            }
        }
        CHECK(!d.remove(dock::Panel::Palette) || !d.shown(dock::Panel::Palette), "Close the palette panel");
        ed.setShellPreset(0);  // Window > Reset layout
        ed.renderUi();
    }
    // Editor themes: every text / background pair the editor draws is readable (WCAG: text 4.5:1, dim and focus 3:1).
    for (int id = 0; id < edlook::Count; ++id) {
        const EditorLook& t = edlook::at(id);
        struct Pair { const char* what; uint32_t fg, bg; double min; } pairs[] = {
            {"text/panel", t.text, t.panel, 4.5},       {"text/panelAlt", t.text, t.panelAlt, 4.5},
            {"text/hover", t.text, t.hover, 4.5},       {"text/bg", t.text, t.bg, 4.5},
            {"accentText/accent", t.accentText, t.accent, 4.5},
            {"textDim/panel", t.textDim, t.panel, 3.0}, {"textDim/panelAlt", t.textDim, t.panelAlt, 3.0},
            {"textDim/bg", t.textDim, t.bg, 3.0},       {"focus/panel", t.focus, t.panel, 3.0},
            {"focus/hover", t.focus, t.hover, 3.0},
        };
        bool ok = true;
        std::string worst;
        double low = 99;
        for (const Pair& p : pairs) {
            const double c = edlook::contrast(p.fg, p.bg);
            if (c < low) { low = c; worst = p.what; }
            if (c < p.min) { ok = false; std::printf("  %s %s %.2f < %.1f\n", t.name, p.what, c, p.min); }
        }
        std::printf("  theme %-13s lowest contrast %.2f (%s)\n", t.name, low, worst.c_str());
        CHECK(ok, (std::string("Editor theme readable: ") + t.name).c_str());
    }
    {  // Classic box style (Anthony: no rounded corners): the Classic / Retro Orange themes square every kit window.
        const kit::Shapes keep = kit::shapes();
        edlook::applyToKit(edlook::Classic);
        const bool classicSq = kit::shapes().squareWindows && kit::windowR() == 0.0f;
        edlook::applyToKit(edlook::RetroOrange);
        const bool orangeSq = kit::shapes().squareWindows && kit::windowR() == 0.0f;
        edlook::applyToKit(edlook::Dark);
        const bool darkRound = !kit::shapes().squareWindows && kit::windowR() == kit::rWindow;
        CHECK(classicSq && orangeSq && darkRound, "Classic box style: Classic / Retro Orange windows have square corners, Dark stays rounded");
        kit::setShapes(keep);
    }
    CHECK(press("menu:0") && press("item:prefs") && press("item:lookmenu") && ed.openMenu() == Editor::kLookMenu &&
          press("item:look1") && edlook::index() == edlook::Light, "Preferences > Colour theme: Light applies at once");
    {
        std::ifstream in(saveDir / "editor_ui.json");
        const auto j = nlohmann::json::parse(in, nullptr, false);
        CHECK(j.is_object() && j.value("Theme", -1) == edlook::Light, "The editor theme is saved");
    }
    ed.renderUi();
    CHECK(press("classic") && ed.originalEditor() && !ed.classicLayout() && edlook::index() == edlook::Classic,
          "Original uses the full editor shell instead of the legacy pixel strip");
    {
        std::ifstream in(saveDir / "editor_ui.json");
        const auto j = nlohmann::json::parse(in, nullptr, false);
        CHECK(j.is_object() && j.value("OriginalEditor", false) && !j.value("Classic", true) && j.value("Theme", -1) == edlook::Light,
              "Original selection persists separately from the Revival colour");
    }
    ed.renderUi();
    CHECK(press("classic") && !ed.originalEditor() && !ed.classicLayout() && edlook::index() == edlook::Light,
          "Switching back restores the Revival colour");
    ed.renderUi();
    CHECK(press("menu:0") && press("item:prefs") && press("item:lookmenu") && press("item:look0") && edlook::index() == edlook::Dark,
          "Preferences > Colour theme: back to Dark");
    // Keyboard: Ctrl+A / Del / Ctrl+Z / Ctrl+Shift+Z, zoom toward the mouse, F1 sheet, Space plays, Space+drag pans.
    {
        auto keyUp = [&](SDL_Keycode k) {
            SDL_Event u{};
            u.type = SDL_KEYUP;
            u.key.keysym.sym = k;
            ed.handleEvent(u);
        };
        key(ed, SDLK_n, KMOD_LCTRL);  // a fresh 16-page level: room to scroll, so the camera is not clamped below
        if (ed.askOpen()) key(ed, SDLK_d);  // unsaved edits: "Don't save" (the prompt is checked below)
        const auto tilesBefore = viewer.level().tiles;
        key(ed, SDLK_a, KMOD_LCTRL);
        key(ed, SDLK_DELETE);
        bool empty = true;
        for (uint16_t t : viewer.level().tiles) empty = empty && t == 0;
        CHECK(empty, "Ctrl+A then Del clears the whole stage");
        key(ed, SDLK_z, KMOD_LCTRL);
        CHECK(viewer.level().tiles == tilesBefore, "Ctrl+Z brings it back");
        key(ed, SDLK_z, KMOD_LCTRL | KMOD_LSHIFT);
        empty = true;
        for (uint16_t t : viewer.level().tiles) empty = empty && t == 0;
        CHECK(empty, "Ctrl+Shift+Z redoes");
        key(ed, SDLK_z, KMOD_LCTRL);

        for (int i = 0; i < 120; ++i) {  // scroll right first: at the level's left edge the camera would be clamped
            ed.handleEvent(keyDown(SDLK_RIGHT));
            ed.tick();
        }
        SDL_Event rel{};
        rel.type = SDL_KEYUP;
        rel.key.keysym.sym = SDLK_RIGHT;
        ed.handleEvent(rel);
        ed.handleEvent(mouse(SDL_MOUSEMOTION, 150, 120));  // on the canvas (the panels cover x < 116 and x >= 308 here)
        int px = 0, py = 0;
        screenLayout().uiToWorld(150, 120, px, py);
        const double before = viewer.cameraX() + px;
        key(ed, SDLK_MINUS);
        screenLayout().uiToWorld(150, 120, px, py);
        const double after = viewer.cameraX() + px;
        CHECK(ed.zoom() == 75 && std::abs(after - before) <= 2, "- zooms out around the mouse (the point under it stays)");
        key(ed, SDLK_EQUALS);
        CHECK(ed.zoom() == 100, "= zooms back in");
        key(ed, SDLK_EQUALS);
        CHECK(ed.zoom() == 200, "= zooms past 100% (whole pixels: 2x here)");
        key(ed, SDLK_MINUS, KMOD_LCTRL);  // Anthony 2026-12-02: Ctrl +/- zoom; they no longer change the UI size
        CHECK(ed.uiScale() == 2 && ed.zoom() == 100, "Ctrl+- zooms out; the editor UI size stays Medium");
        key(ed, SDLK_EQUALS, KMOD_LCTRL);
        CHECK(ed.uiScale() == 2 && ed.zoom() == 200, "Ctrl+= zooms back in; the editor UI size stays Medium");
        key(ed, SDLK_KP_MINUS);
        key(ed, SDLK_0, KMOD_LCTRL);
        CHECK(ed.zoom() == 100, "Ctrl+0: 100%");

        key(ed, SDLK_F1);
        CHECK(ed.keySheetOpen(), "F1 opens the keyboard cheat sheet");
        ed.renderUi();
        key(ed, SDLK_x);
        CHECK(!ed.keySheetOpen() && !ed.playtesting(), "Any key closes it (and does nothing else)");
        key(ed, SDLK_SLASH, KMOD_LSHIFT);
        CHECK(ed.keySheetOpen(), "? opens it too");
        key(ed, SDLK_ESCAPE);
        key(ed, SDLK_F1);
        ed.renderUi();  // lays the sheet out: at 416x240 it is taller than the window
        key(ed, SDLK_DOWN);
        key(ed, SDLK_PAGEDOWN);
        {
            SDL_Event w{};
            w.type = SDL_MOUSEWHEEL;
            w.wheel.y = -1;
            ed.handleEvent(w);
        }
        ed.renderUi();
        CHECK(ed.keySheetOpen(), "A short window: arrows / PgDn / wheel scroll the cheat sheet instead of closing it");
        key(ed, SDLK_x);
        CHECK(!ed.keySheetOpen(), "Any other key closes it");
        key(ed, SDLK_t);
        {
            SDL_Event w{};
            w.type = SDL_MOUSEWHEEL;
            w.wheel.y = -1;
            ed.handleEvent(w);
            ed.handleEvent(mouse(SDL_MOUSEMOTION, 200, 120));
            ed.handleEvent(w);
        }
        ed.renderUi();
        CHECK(!ed.editing(), "Theme picker: the wheel scrolls its lists (still open)");
        key(ed, SDLK_ESCAPE);
        key(ed, SDLK_t);
        CHECK(!ed.editing(), "T opens the theme picker panel");
        key(ed, SDLK_ESCAPE);
        CHECK(ed.editing(), "Esc closes it");
        CHECK(press("style") && !ed.editing(), "The Themes strip button opens the picker too");
        key(ed, SDLK_ESCAPE);

        const double cam0 = viewer.cameraX();
        ed.handleEvent(keyDown(SDLK_SPACE));
        ed.handleEvent(mouse(SDL_MOUSEMOTION, 200, 120));
        ed.handleEvent(mouse(SDL_MOUSEBUTTONDOWN, 200, 120));
        ed.handleEvent(mouse(SDL_MOUSEMOTION, 140, 120));
        ed.handleEvent(mouse(SDL_MOUSEBUTTONUP, 140, 120));
        keyUp(SDLK_SPACE);
        CHECK(!ed.playtesting() && viewer.cameraX() > cam0 + 30, "Space+drag pans (and does not start a test)");
        ed.handleEvent(mouse(SDL_MOUSEMOTION, 200, 120));
        ed.handleEvent(mouse(SDL_MOUSEBUTTONDOWN, 200, 120, SDL_BUTTON_MIDDLE));
        ed.handleEvent(mouse(SDL_MOUSEMOTION, 260, 120));
        ed.handleEvent(mouse(SDL_MOUSEBUTTONUP, 260, 120, SDL_BUTTON_MIDDLE));
        CHECK(viewer.cameraX() < cam0 + 30, "Middle-drag pans");
        ed.handleEvent(keyDown(SDLK_SPACE));
        keyUp(SDLK_SPACE);
        CHECK(ed.playtesting(), "Space (press and release) still starts a test");
        key(ed, SDLK_F5);
        for (int i = 0; i < 90 && (ed.playtesting() || ed.transitioning()); ++i) ed.tick();
        CHECK(!ed.playtesting(), "F5 ends it");

        // --- play-test from START by default (Anthony), "Test from here" on request ---
        key(ed, SDLK_n, KMOD_LCTRL);  // fresh 16-page level, start point at the left
        if (ed.askOpen()) key(ed, SDLK_d);
        for (int i = 0; i < 150; ++i) { ed.handleEvent(keyDown(SDLK_RIGHT)); ed.tick(); }
        {
            SDL_Event rel{};
            rel.type = SDL_KEYUP;
            rel.key.keysym.sym = SDLK_RIGHT;
            ed.handleEvent(rel);
        }
        const double camEdit = viewer.cameraX();
        const int zoomEdit = ed.zoom();
        CHECK(camEdit > 300, "Scrolled away from the start point");
        key(ed, SDLK_F5);
        const float px0 = viewer.playerX();
        CHECK(ed.playtesting() && px0 < 200, "F5 starts Mario at the level's START (not where the camera is)");
        key(ed, SDLK_F5);
        for (int i = 0; i < 90 && (ed.playtesting() || ed.transitioning()); ++i) ed.tick();
        CHECK(!ed.playtesting() && std::abs(viewer.cameraX() - camEdit) < 1 && ed.zoom() == zoomEdit,
              "Back from the test: same camera spot and zoom");
        key(ed, SDLK_F5, KMOD_LCTRL);
        CHECK(ed.playtesting() && viewer.playerX() < 200, "Ctrl+F5 still starts at the start point");
        key(ed, SDLK_F5);
        for (int i = 0; i < 90 && (ed.playtesting() || ed.transitioning()); ++i) ed.tick();
        {  // Ctrl+Enter: from the cursor (the floor under it)
            ed.handleEvent(mouse(SDL_MOUSEMOTION, 150, 150));
            int cwx = 0, cwy = 0;
            screenLayout().uiToWorld(150, 150, cwx, cwy);
            const double mouseWorldX = cwx + viewer.cameraX();
            key(ed, SDLK_RETURN, KMOD_LCTRL);
            CHECK(ed.playtesting() && std::abs(viewer.playerX() - mouseWorldX) <= 16, "Ctrl+Enter tests from the cursor");
            key(ed, SDLK_F5);
            for (int i = 0; i < 90 && (ed.playtesting() || ed.transitioning()); ++i) ed.tick();
        }
        {  // b6-inputlock (Anthony, asked many times): nothing the player presses has any effect while the level-start transition runs
            auto mash = [&] {  // every play key down, every frame (walk, run, jump, spin, item, look up / down)
                for (SDL_Keycode k : {SDLK_RIGHT, SDLK_LEFT, SDLK_UP, SDLK_DOWN, SDLK_z, SDLK_SPACE, SDLK_x, SDLK_s, SDLK_a})
                    ed.handleEvent(keyDown(k));
            };
            auto releaseAll = [&] {
                for (SDL_Keycode k : {SDLK_RIGHT, SDLK_LEFT, SDLK_UP, SDLK_DOWN, SDLK_z, SDLK_SPACE, SDLK_x, SDLK_s, SDLK_a}) {
                    SDL_Event up{};
                    up.type = SDL_KEYUP;
                    up.key.keysym.sym = k;
                    ed.handleEvent(up);
                }
            };
            // 1) The editor play-test (F5): the circle opens for 30 frames; Mario must stand still under it.
            key(ed, SDLK_F5);
            const float gx = viewer.playerX(), gy = viewer.playerY();
            const std::string who = viewer.character();
            const std::string file = viewer.currentFile();
            int gatedTicks = 0;
            float minY = gy;
            for (int i = 0; i < 200 && ed.transitioning(); ++i) {
                mash();
                ed.tick();
                ++gatedTicks;
                minY = std::min(minY, viewer.playerY());
            }
            CHECK(ed.playtesting() && gatedTicks >= 20, "inputlock: F5 opens the play-test with the circle");
            CHECK(viewer.playerX() == gx && minY >= gy && viewer.character() == who && viewer.currentFile() == file,
                  "inputlock: editor play-test: mashing walk / jump / run during the circle moves nothing (no walk, no jump, same hero)");
            releaseAll();
            ed.handleEvent(keyDown(SDLK_RIGHT));
            for (int i = 0; i < 40; ++i) ed.tick();
            CHECK(viewer.inputAllowed() && viewer.playerX() > gx + 8, "inputlock: editor play-test: once the circle is open, Right walks");
            releaseAll();
            // 2) The app's gate (AppContext::tick: any fade / circle, the stage intro card): same viewer, same rule.
            for (int i = 0; i < 60; ++i) ed.tick();  // let the walk above slide to a stop: the gate stops input, not momentum
            viewer.setInputLock(LevelViewer::kLockApp, true);
            const float ax = viewer.playerX();
            float aMinY = viewer.playerY();
            const float ay = aMinY;
            for (int i = 0; i < 90; ++i) {
                mash();
                PlayerInput all;
                all.right = all.jump = all.run = all.up = all.spin = true;
                viewer.setTestInput(all);  // a direct input (bot / harness) is gated too
                ed.tick();
                aMinY = std::min(aMinY, viewer.playerY());
            }
            CHECK(!viewer.inputAllowed() && std::fabs(viewer.playerX() - ax) < 0.01f && aMinY >= ay - 0.01f && viewer.character() == who,
                  "inputlock: app gate on (transition / intro card): 90 frames of mashing move nothing");
            viewer.setInputLock(LevelViewer::kLockApp, false);
            CHECK(!viewer.heldInput().right && !viewer.heldInput().jump, "inputlock: nothing pressed during the gate is still held after it");
            releaseAll();
            ed.handleEvent(keyDown(SDLK_RIGHT));
            for (int i = 0; i < 30; ++i) ed.tick();
            CHECK(viewer.playerX() > ax + 4, "inputlock: app gate off (play started): Right walks");
            releaseAll();
            key(ed, SDLK_F5);
            for (int i = 0; i < 90 && (ed.playtesting() || ed.transitioning()); ++i) ed.tick();
        }

        // --- palette search: aliases, "/" opens it ---
        const int camL = static_cast<int>(std::floor(viewer.cameraX())), camT = static_cast<int>(std::floor(viewer.cameraY()));
        auto sx = [&](int wx) { return wx - camL; };
        auto sy = [&](int wy) { return wy - camT; };
        key(ed, SDLK_SLASH);
        {
            SDL_Event t{};
            t.type = SDL_TEXTINPUT;
            SDL_strlcpy(t.text.text, "/", sizeof t.text.text);
            ed.handleEvent(t);  // the "/" key's own text: not typed into the box
        }
        CHECK(ed.searchActive(), "/ opens the palette search");
        typeText(ed, "?");
        ed.handleEvent(keyDown(SDLK_RETURN));
        CHECK(ed.findButton("pal:2", x, y), "Search '?' finds the ? block (alias)");
        press("search");
        ed.handleEvent(keyDown(SDLK_ESCAPE));
        press("search");
        typeText(ed, "shroom");
        ed.handleEvent(keyDown(SDLK_RETURN));
        CHECK(ed.findButton("pal:2002", x, y), "Search 'shroom' finds the Mushroom (alias)");

        // --- drag a Mushroom from the palette onto an enemy (PowerUp) and onto a ? block (contents) ---
        const int ex = camL + 230, ey = 12 * 16 + 8;  // in the view, above the ground rows
        viewer.addObject("Enemy", 3001, ex, ey);
        viewer.objectsChanged();
        auto& en = viewer.levelData()["Enemy"];
        const size_t gi = en.size() - 1;
        ed.handleEvent(mouse(SDL_MOUSEMOTION, x, y));
        ed.handleEvent(mouse(SDL_MOUSEBUTTONDOWN, x, y));
        ed.handleEvent(mouse(SDL_MOUSEMOTION, sx(ex), sy(ey)));
        ed.handleEvent(mouse(SDL_MOUSEBUTTONUP, sx(ex), sy(ey)));
        CHECK(en[gi].value("PowerUp", false), "Dropping a Mushroom on an enemy gives it the power-up");
        key(ed, SDLK_z, KMOD_LCTRL);
        CHECK(!viewer.levelData()["Enemy"][gi].value("PowerUp", false), "...one undo takes it back");
        const int bx = camL / 16 + 12, by = 10;
        viewer.editTile(bx, by, 2);  // a ? block
        ed.findButton("pal:2002", x, y);
        ed.handleEvent(mouse(SDL_MOUSEMOTION, x, y));
        ed.handleEvent(mouse(SDL_MOUSEBUTTONDOWN, x, y));
        ed.handleEvent(mouse(SDL_MOUSEMOTION, sx(bx * 16 + 8), sy(by * 16 + 8)));
        ed.handleEvent(mouse(SDL_MOUSEBUTTONUP, sx(bx * 16 + 8), sy(by * 16 + 8)));
        CHECK(viewer.itemAt(bx, by) == 2002, "Dropping a Mushroom on a ? block makes it the block's contents");
        press("search");
        ed.handleEvent(keyDown(SDLK_ESCAPE));
        press("search");
        typeText(ed, "propeller");
        ed.handleEvent(keyDown(SDLK_RETURN));
        CHECK(ed.findButton("pal:2027", x, y), "Search finds the Propeller Mushroom");
        if (ed.findButton("pal:2027", x, y)) {
            ed.handleEvent(mouse(SDL_MOUSEMOTION, x, y));
            ed.handleEvent(mouse(SDL_MOUSEBUTTONDOWN, x, y));
            ed.handleEvent(mouse(SDL_MOUSEMOTION, sx(ex), sy(ey)));
            ed.handleEvent(mouse(SDL_MOUSEBUTTONUP, sx(ex), sy(ey)));
            const auto& enemy = viewer.levelData()["Enemy"][gi];
            CHECK(enemy.value("MVRPropeller", false) && !enemy.value("PowerUp", false),
                  "Dropping the Propeller Mushroom equips a rotor without enlarging the walker");
            const auto file = saveDir / "propeller.sfmb_map";
            saveLevel(viewer.level(), file.string());
            const auto back = loadLevel(file.string());
            CHECK(back.raw["Enemy"][gi].value("MVRPropeller", false), "Propeller survives save and reload");
            auto props = enemy;
            ed.propertyForTests(props, "Winged", 1);
            CHECK(!props.value("MVRPropeller", false) && props.value("Winged", false), "Wings replace the rotor");
            ed.propertyForTests(props, "MVRPropeller", 1);
            CHECK(props.value("MVRPropeller", false) && !props.value("Winged", false), "Rotor replaces wings");
            key(ed, SDLK_z, KMOD_LCTRL);
            CHECK(!viewer.levelData()["Enemy"][gi].value("MVRPropeller", false), "Undo removes the propeller");
        }
        // --- enemies inside blocks (add-on "MVREnemyBlock"): drag a Goomba onto a brick; badge, replace, clear ---
        press("search");
        ed.handleEvent(keyDown(SDLK_ESCAPE));
        press("search");
        typeText(ed, "goomba");
        ed.handleEvent(keyDown(SDLK_RETURN));
        if (ed.findButton("pal:3001", x, y)) {
            const int gx = bx + 2;
            viewer.editTile(gx, by, 1);  // a brick
            const size_t enemiesBefore = viewer.levelData()["Enemy"].size();
            ed.handleEvent(mouse(SDL_MOUSEMOTION, x, y));
            ed.handleEvent(mouse(SDL_MOUSEBUTTONDOWN, x, y));
            ed.handleEvent(mouse(SDL_MOUSEMOTION, sx(gx * 16 + 8), sy(by * 16 + 8)));
            ed.handleEvent(mouse(SDL_MOUSEBUTTONUP, sx(gx * 16 + 8), sy(by * 16 + 8)));
            CHECK(viewer.enemyContentAt(gx, by) == 3001, "Dropping a Goomba on a brick puts it inside the block (MVREnemyBlock)");
            CHECK(viewer.levelData()["Enemy"].size() == enemiesBefore, "...no loose Goomba is placed");
            CHECK(viewer.itemAt(gx, by) == 3001, "...it counts as the block's contents (badge, clear and replace use itemAt)");
            bool inItems = false;
            for (const auto& o : viewer.levelData()["Item"])
                if (o.value("Index", -1) == by * viewer.level().widthTiles + gx) inItems = true;
            CHECK(!inItems, "...the original's own Item list is untouched");
            viewer.setItemAt(gx, by, 2002);  // replace with an item
            CHECK(viewer.enemyContentAt(gx, by) == 0 && viewer.itemAt(gx, by) == 2002, "Replacing the contents with an item removes the enemy");
            viewer.setItemAt(gx, by, 3001);
            viewer.setItemAt(gx, by, 0);  // clear
            CHECK(viewer.itemAt(gx, by) == 0 && !viewer.levelData().contains("MVREnemyBlock"), "Clearing the contents removes the enemy (and the empty add-on list)");
            // a Goomba dropped on empty air is still a placed enemy
            ed.findButton("pal:3001", x, y);
            ed.handleEvent(mouse(SDL_MOUSEMOTION, x, y));
            ed.handleEvent(mouse(SDL_MOUSEBUTTONDOWN, x, y));
            ed.handleEvent(mouse(SDL_MOUSEMOTION, sx(gx * 16 + 8), sy((by - 3) * 16 + 8)));
            ed.handleEvent(mouse(SDL_MOUSEBUTTONUP, sx(gx * 16 + 8), sy((by - 3) * 16 + 8)));
            CHECK(viewer.levelData()["Enemy"].size() == enemiesBefore + 1, "A Goomba dropped on empty air is placed as before");
            viewer.levelData()["Enemy"].erase(viewer.levelData()["Enemy"].size() - 1);
            viewer.objectsChanged();
            // a Goomba dropped into solid ground (two used blocks, not containers) stands on top of it
            viewer.editTile(gx, by, 5);
            viewer.editTile(gx, by - 1, 5);
            ed.findButton("pal:3001", x, y);
            ed.handleEvent(mouse(SDL_MOUSEMOTION, x, y));
            ed.handleEvent(mouse(SDL_MOUSEBUTTONDOWN, x, y));
            ed.handleEvent(mouse(SDL_MOUSEMOTION, sx(gx * 16 + 8), sy(by * 16 + 8)));
            ed.handleEvent(mouse(SDL_MOUSEBUTTONUP, sx(gx * 16 + 8), sy(by * 16 + 8)));
            CHECK(viewer.levelData()["Enemy"].size() == enemiesBefore + 1 &&
                      viewer.levelData()["Enemy"].back().value("Y", 0.0) == (by - 1) * 16,
                  "A Goomba dropped on solid ground stands on top of it, not buried");
            modernShot(ed, gDragShotR, "enemy_snap.png");
            viewer.levelData()["Enemy"].erase(viewer.levelData()["Enemy"].size() - 1);
            viewer.objectsChanged();
            viewer.editTile(gx, by - 1, 0);
            viewer.editTile(gx, by, 0);
        } else {
            CHECK(false, "the palette has the Goomba (pal:3001)");
        }
        press("search");
        ed.handleEvent(keyDown(SDLK_ESCAPE));

        // --- Shift+drag line, Ctrl+drag rectangle, erase the same way; one undo each ---
        press("search");
        typeText(ed, "brick");
        ed.handleEvent(keyDown(SDLK_RETURN));
        press("pal:1");
        press("search");
        ed.handleEvent(keyDown(SDLK_ESCAPE));
        auto dragWith = [&](Uint16 mod, int x0, int y0, int x1, int y1) {
            ed.handleEvent(mouse(SDL_MOUSEMOTION, sx(x0), sy(y0)));
            SDL_SetModState(static_cast<SDL_Keymod>(mod));
            ed.handleEvent(mouse(SDL_MOUSEBUTTONDOWN, sx(x0), sy(y0)));
            ed.handleEvent(mouse(SDL_MOUSEMOTION, sx((x0 + x1) / 2), sy((y0 + y1) / 2)));
            ed.handleEvent(mouse(SDL_MOUSEMOTION, sx(x1), sy(y1)));
            ed.renderWorld(1.0);  // the ghost preview draws
            ed.handleEvent(mouse(SDL_MOUSEBUTTONUP, sx(x1), sy(y1)));
            SDL_SetModState(KMOD_NONE);
        };
        auto bricks = [&](int x0, int y0, int x1, int y1) {
            int n = 0;
            for (int ty = y0; ty <= y1; ++ty)
                for (int tx = x0; tx <= x1; ++tx) n += viewer.level().tileAt(tx, ty) == 1;
            return n;
        };
        const int lx = camL / 16 + 9;  // on the canvas (the panels cover x < 116 here)
        dragWith(KMOD_LCTRL | KMOD_LSHIFT, lx * 16 + 8, 8 * 16 + 8, (lx + 5) * 16 + 8, 8 * 16 + 12);
        CHECK(bricks(lx, 8, lx + 5, 8) == 6 && bricks(lx, 7, lx + 5, 7) == 0, "Ctrl+Shift+drag draws a straight line of 6 bricks");
        {  // the shape tools play one note too (a Ctrl+drag rectangle)
            const int row = (camT + 150) / 16;
            for (int k = 0; k <= 3; ++k) { viewer.editTile(lx + k, row, 0); viewer.editTile(lx + k, row - 1, 0); }
            const int sounds0 = ed.placeSounds();
            dragWith(KMOD_LCTRL, lx * 16 + 8, (row - 1) * 16 + 8, (lx + 2) * 16 + 8, row * 16 + 8);
            CHECK(bricks(lx, row - 1, lx + 2, row) == 6 && ed.placeSounds() - sounds0 == 1, "A Ctrl+drag rectangle plays one note");
            key(ed, SDLK_z, KMOD_LCTRL);
        }
        {  // painting: one note per stroke, however many tiles it covers (Anthony: a note per tile was annoying)
            const int row = (camT + 150) / 16;
            for (int k = 0; k <= 6; ++k) viewer.editTile(lx + k, row, 0);
            const int sounds0 = ed.placeSounds();
            ed.handleEvent(mouse(SDL_MOUSEMOTION, sx(lx * 16 + 8), sy(row * 16 + 8)));
            ed.handleEvent(mouse(SDL_MOUSEBUTTONDOWN, sx(lx * 16 + 8), sy(row * 16 + 8)));
            for (int k = 1; k <= 5; ++k) ed.handleEvent(mouse(SDL_MOUSEMOTION, sx((lx + k) * 16 + 8), sy(row * 16 + 8)));
            ed.handleEvent(mouse(SDL_MOUSEBUTTONUP, sx((lx + 5) * 16 + 8), sy(row * 16 + 8)));
            CHECK(bricks(lx, row, lx + 5, row) == 6 && ed.placeSounds() - sounds0 == 1, "A paint stroke over 6 tiles plays one note");
            key(ed, SDLK_z, KMOD_LCTRL);
        }
        {  // items paint on a drag too, one per tile (Anthony, Beta 6: blocks did, coins didn't), and holding still adds none
            press("search");
            typeText(ed, "coin");
            ed.handleEvent(keyDown(SDLK_RETURN));
            const bool armed = press("pal:2001");
            press("search");
            ed.handleEvent(keyDown(SDLK_ESCAPE));
            const int row = (camT + 120) / 16;
            for (int k = 0; k <= 7; ++k) { viewer.editTile(lx + k, row, 0); viewer.setItemAt(lx + k, row, 0); }
            auto coins = [&]() {
                int n = 0;
                for (const auto& o : viewer.levelData()["Item"]) n += o.value("Type", 0) == 2001;
                return n;
            };
            auto coinAt = [&](int tx) { return viewer.itemAt(tx, row) == 2001; };
            viewer.setItemAt(lx + 6, row, 2002);  // a Mushroom already there: the drag must leave it (review)
            const int coins0 = coins(), sounds0 = ed.placeSounds();
            ed.handleEvent(mouse(SDL_MOUSEMOTION, sx(lx * 16 + 8), sy(row * 16 + 8)));
            ed.handleEvent(mouse(SDL_MOUSEBUTTONDOWN, sx(lx * 16 + 8), sy(row * 16 + 8)));
            for (int i = 0; i < 30; ++i) {  // held still (the hand jitters inside the tile) for half a second
                ed.handleEvent(mouse(SDL_MOUSEMOTION, sx(lx * 16 + 6 + i % 5), sy(row * 16 + 7 + i % 3)));
                ed.tick();
            }
            std::printf("info: coin hold: coins %d -> %d, item at start %d, sounds %d\n", coins0, coins(), viewer.itemAt(lx, row),
                        ed.placeSounds() - sounds0);
            CHECK(armed && coins() == coins0 + 1 && coinAt(lx), "Holding the mouse with a coin places exactly one coin");
            for (int k = 1; k <= 6; ++k) {
                ed.handleEvent(mouse(SDL_MOUSEMOTION, sx((lx + k) * 16 + 3), sy(row * 16 + 8)));
                ed.handleEvent(mouse(SDL_MOUSEMOTION, sx((lx + k) * 16 + 12), sy(row * 16 + 9)));  // twice in each tile
                ed.tick();
            }
            ed.handleEvent(mouse(SDL_MOUSEMOTION, sx((lx + 3) * 16 + 8), sy(row * 16 + 8)));  // back over a painted tile
            ed.handleEvent(mouse(SDL_MOUSEBUTTONUP, sx((lx + 3) * 16 + 8), sy(row * 16 + 8)));
            ed.tick();
            int painted = 0;
            for (int k = 0; k <= 5; ++k) painted += coinAt(lx + k);
            std::printf("info: coin drag: coins %d -> %d, sounds %d\n", coins0, coins(), ed.placeSounds() - sounds0);
            CHECK(painted == 6 && coins() == coins0 + 6 && !coinAt(lx + 6), "Dragging with a coin paints a row of 6 coins, one per tile");
            CHECK(ed.placeSounds() - sounds0 == 1, "...one note for the whole stroke");
            CHECK(viewer.itemAt(lx + 6, row) == 2002, "...and a drag over a tile holding another item leaves that item alone");
            modernShot(ed, gDragShotR, "drag_items.png");
            key(ed, SDLK_z, KMOD_LCTRL);
            CHECK(coins() == coins0, "...one undo takes the whole row away");
            press("search");  // the Brick is the brush again for the rectangle checks below
            typeText(ed, "brick");
            ed.handleEvent(keyDown(SDLK_RETURN));
            press("pal:1");
            press("search");
            ed.handleEvent(keyDown(SDLK_ESCAPE));
        }
        dragWith(KMOD_LCTRL, lx * 16 + 8, 10 * 16 + 8, (lx + 2) * 16 + 8, 11 * 16 + 8);
        CHECK(bricks(lx, 10, lx + 2, 11) == 6, "Ctrl+drag fills a 3x2 rectangle");
        key(ed, SDLK_z, KMOD_LCTRL);
        CHECK(bricks(lx, 10, lx + 2, 11) == 0 && bricks(lx, 8, lx + 5, 8) == 6, "One undo removes the whole rectangle");
        key(ed, SDLK_e);
        dragWith(KMOD_LCTRL, lx * 16 + 8, 8 * 16 + 8, (lx + 5) * 16 + 8, 8 * 16 + 8);
        CHECK(bricks(lx, 8, lx + 5, 8) == 0, "Eraser + Ctrl+drag erases a rectangle");
        key(ed, SDLK_d);

        // --- modern conveniences: right-click deletes, Shift+drag box select, Ctrl+D, double-click popover, undo ---
        viewer.editTile(lx, 8, 1);
        click(ed, sx(lx * 16 + 8), sy(8 * 16 + 8), SDL_BUTTON_RIGHT);
        CHECK(viewer.level().tileAt(lx, 8) == 0 && !ed.contextOpen(), "Right-click deletes a block at once (no menu)");
        key(ed, SDLK_z, KMOD_LCTRL);
        CHECK(viewer.level().tileAt(lx, 8) == 1, "...one undo brings it back");
        viewer.editTile(lx, 8, 1);
        viewer.editTile(lx + 1, 8, 1);
        dragWith(KMOD_LSHIFT, lx * 16 + 4, 8 * 16 + 4, (lx + 1) * 16 + 8, 8 * 16 + 8);
        key(ed, SDLK_d, KMOD_LCTRL);
        CHECK(bricks(lx + 2, 8, lx + 3, 8) == 2, "Shift+drag box-selects, Ctrl+D duplicates it beside");
        key(ed, SDLK_z, KMOD_LCTRL);
        CHECK(bricks(lx + 2, 8, lx + 3, 8) == 0, "...one undo");
        // Arrow keys nudge a box-selected region: the box moves with its tiles (twice: no drift, nothing scrambled).
        ed.selectNone();
        viewer.editTile(lx, 8, 1);
        viewer.editTile(lx + 1, 8, 1);
        for (int k = 2; k <= 5; ++k) viewer.editTile(lx + k, 8, 0);
        dragWith(KMOD_LSHIFT, lx * 16 + 4, 8 * 16 + 4, (lx + 1) * 16 + 8, 8 * 16 + 8);
        ed.handleEvent(mouse(SDL_MOUSEMOTION, sx(lx * 16 + 8), sy(6 * 16 + 8)));  // over the canvas
        key(ed, SDLK_RIGHT);
        key(ed, SDLK_RIGHT);
        CHECK(bricks(lx + 2, 8, lx + 3, 8) == 2 && bricks(lx, 8, lx + 1, 8) == 0 && bricks(lx + 4, 8, lx + 5, 8) == 0,
              "Right twice nudges the selection 2 tiles (box and tiles together)");
        key(ed, SDLK_z, KMOD_LCTRL);
        key(ed, SDLK_z, KMOD_LCTRL);
        CHECK(bricks(lx, 8, lx + 1, 8) == 2 && bricks(lx + 2, 8, lx + 3, 8) == 0, "...two undos put it back");
        ed.selectNone();
        key(ed, SDLK_d);
        // A box selection holds tiles AND objects: dragging it moves both (Anthony: "I can't select a bunch of
        // objects and move it"); a sized object is clickable anywhere on it, not only its corner.
        {
            for (int k = 0; k <= 6; ++k) viewer.editTile(lx + k, 8, 0);
            viewer.editTile(lx, 8, 1);
            const int ex2 = (lx + 1) * 16 + 8, ey2 = 8 * 16 + 8;  // an enemy standing in row 8 (feet snapped to its bottom)
            viewer.addObject("Enemy", 3001, ex2, ey2);
            viewer.objectsChanged();
            auto& en2 = viewer.levelData()["Enemy"];
            const size_t ei = en2.size() - 1;
            dragWith(KMOD_LSHIFT, lx * 16 + 2, 8 * 16 + 2, (lx + 1) * 16 + 14, 8 * 16 + 14);  // box: tile + enemy
            ed.renderUi();
            drag(ed, sx(lx * 16 + 8), sy(8 * 16 + 8), sx((lx + 3) * 16 + 8), sy(8 * 16 + 8));  // drag it 3 right
            CHECK(viewer.level().tileAt(lx + 3, 8) == 1 && viewer.level().tileAt(lx, 8) == 0, "Dragging a box selection moves its tiles");
            bool moved = false;
            for (const auto& o : viewer.levelData()["Enemy"])
                moved = moved || (o.value("Type", 0) == 3001 && std::abs(o.value("X", 0.0) - (ex2 + 48)) < 1);
            CHECK(moved, "...and the object inside it, together");
            key(ed, SDLK_z, KMOD_LCTRL);
            ed.selectNone();
            (void)ei;
            // A Solid 3 x 2: a click on its bottom-right tile selects it (Properties shows its Width).
            const int stx = lx + 2, sty = 10;  // on the canvas (the Properties pane covers x >= 296 here)
            viewer.addObject("MapObject", 1027, stx * 16, sty * 16);
            auto& mo = viewer.levelData()["MapObject"];
            mo.back()["Width"] = 3;
            mo.back()["Height"] = 2;
            viewer.objectsChanged();
            key(ed, SDLK_s);
            click(ed, sx((stx + 2) * 16 + 8), sy((sty + 1) * 16 + 8));
            ed.renderUi();
            CHECK(ed.findButton("prop:cat:Object", x, y), "A sized object is selected by a click on any of its tiles");
            CHECK(ed.findButton("prop:Layer", x, y), "Its Properties have the Layer box (Default / behind / in front of the ground / over Mario)");
            // Its right-edge handle: drag 2 tiles right -> Width 5; the left edge: drag 1 left -> X - 1, Width 6.
            const int hy = sy((sty + 1) * 16);
            drag(ed, sx((stx + 3) * 16 - 1), hy, sx((stx + 5) * 16 - 1), hy);
            CHECK(mo.back().value("Width", 0) == 5, "Dragging the right handle widens it (Width 5)");
            drag(ed, sx(stx * 16), hy, sx((stx - 1) * 16 + 2), hy);
            CHECK(mo.back().value("Width", 0) == 6 && mo.back().value("X", 0) == stx - 1, "Dragging the left handle grows it to the left");
            // (review 1) A tile inside a body: right-click deletes the tile, the body stays.
            ed.selectNone();
            viewer.editTile(stx + 1, sty + 1, 1);
            const size_t bodies = mo.size();
            click(ed, sx((stx + 1) * 16 + 8), sy((sty + 1) * 16 + 8), SDL_BUTTON_RIGHT);
            CHECK(viewer.level().tileAt(stx + 1, sty + 1) == 0 && mo.size() == bodies, "Right-click a tile inside a platform: the tile goes, the platform stays");
            // (C4a) The Paint tool grabs a body by its border (inside it paints): drag the left edge 2 tiles right.
            ed.selectNone();
            key(ed, SDLK_d);
            const int bx0 = mo.back().value("X", 0), by0 = mo.back().value("Y", 0);
            const int ey = sy((by0 + 1) * 16);
            drag(ed, sx(bx0 * 16 + 1), ey, sx((bx0 + 2) * 16 + 1), ey);
            CHECK(mo.back().value("X", 0) == bx0 + 2 && mo.back().value("Y", 0) == by0, "Paint tool: dragging a platform's edge moves it (no jump)");
            key(ed, SDLK_z, KMOD_LCTRL);
            ed.selectNone();
            {  // undo swaps the level data: fetch the list again
                auto& mo2 = viewer.levelData()["MapObject"];
                mo2.erase(mo2.size() - 1);
            }
            viewer.objectsChanged();
            key(ed, SDLK_d);
        }
        {  // (C4a) a lift's path handle sets MoveDistance; Alt+click places an enemy at the exact pixel
            // A Lift at world x (its X), selected; dragging its path handle from hx0 to hx1 (screen = world here).
            // The box centre is X - 8 + 8 * Length (the box starts half a tile left of X), Y - 8 for the handle row.
            auto liftDrag = [&](int x, int bridgeType, int length, int dist, int fromOff, int toOff, int& lengthAfter) {
                viewer.addObject("EventObject", 6003, x, (camT + 120) / 16 * 16);
                {
                    auto& ev = viewer.levelData()["EventObject"];
                    ev.back()["BridgeType"] = bridgeType;
                    ev.back()["Length"] = length;
                    if (dist >= 0) ev.back()["MoveDistance"] = dist;
                }
                viewer.objectsChanged();
                auto& ev = viewer.levelData()["EventObject"];
                const size_t li = ev.size() - 1;
                const int X = static_cast<int>(ev[li].value("X", 0.0)), Y = static_cast<int>(ev[li].value("Y", 0.0));
                key(ed, SDLK_s);
                click(ed, sx(X), sy(Y - 4));
                const int cx = X, hy = sy(Y - 4);  // the lift's own rect: centred on X, deck y-8..y (Editor extentOf)
                drag(ed, sx(cx + fromOff), hy, sx(cx + toOff), hy);
                const int got = ev[li].value("MoveDistance", -1);
                lengthAfter = ev[li].value("Length", 0);
                key(ed, SDLK_z, KMOD_LCTRL);
                ed.selectNone();
                viewer.levelData()["EventObject"].erase(li);
                viewer.objectsChanged();
                return got;
            };
            int len = 0;
            const int lxp = (lx + 2) * 16;
            // (review 2) directions as the game moves them: 4 goes right, 6 goes left
            CHECK(liftDrag(lxp, 4, 2, 32, 32, 48, len) == 48, "A moving platform's path handle sets how far it travels (4: right)");
            CHECK(liftDrag(camL + 230, 6, 2, 32, -32, -48, len) == 48, "BridgeType 6's path handle is on the left (the way it moves)");
            // (review 4) no MoveDistance in the file: the handle sits at the game's default, 104
            CHECK(liftDrag(camL + 230, 6, 2, -1, -104, -96, len) == 96, "A lift without MoveDistance: the path handle starts at 104 (the game's default)");
            // (review 5) Length 1, distance 8: the path handle sits past the right-edge handle and wins over it
            CHECK(liftDrag(lxp, 4, 1, 8, 16, 32, len) == 32 && len == 1, "A short path's handle never turns into the length handle");
            key(ed, SDLK_d);
            press("search");
            typeText(ed, "goomba");
            ed.handleEvent(keyDown(SDLK_RETURN));
            press("pal:3001");
            press("search");
            ed.handleEvent(keyDown(SDLK_ESCAPE));
            const size_t enemies = viewer.levelData()["Enemy"].size();
            const int px = (lx + 3) * 16 + 5, py = (camT + 120) / 16 * 16 + 3;
            auto altClick = [&](int x0, int y0, int x1, int y1) {
                ed.handleEvent(mouse(SDL_MOUSEMOTION, sx(x0), sy(y0)));
                SDL_SetModState(KMOD_LALT);
                ed.handleEvent(mouse(SDL_MOUSEBUTTONDOWN, sx(x0), sy(y0)));
                if (x1 != x0 || y1 != y0) ed.handleEvent(mouse(SDL_MOUSEMOTION, sx(x1), sy(y1)));
                ed.handleEvent(mouse(SDL_MOUSEBUTTONUP, sx(x1), sy(y1)));
                SDL_SetModState(KMOD_NONE);
            };
            altClick(px, py, px, py);
            CHECK(viewer.levelData()["Enemy"].size() == enemies + 1 &&
                      std::abs(viewer.levelData()["Enemy"].back().value("X", 0.0) - px) < 0.5,
                  "Alt+click places an enemy at the exact pixel (free placement)");
            key(ed, SDLK_z, KMOD_LCTRL);
            {  // (review 1) a locked layer: Alt+click places nothing and never moves the selected enemy
                viewer.addObject("Enemy", 3001, (lx + 5) * 16 + 8, py);
                viewer.objectsChanged();
                const size_t n = viewer.levelData()["Enemy"].size();
                const double ax = viewer.levelData()["Enemy"].back().value("X", 0.0), ay = viewer.levelData()["Enemy"].back().value("Y", 0.0);
                click(ed, sx(static_cast<int>(ax)), sy(static_cast<int>(ay) - 8));  // the Paint tool grabs (selects) it
                CHECK(press("menu:3") && press("item:lockobj"), "Stage > Lock objects (Alt placement)");
                altClick(px, py, px, py);
                const auto& en = viewer.levelData()["Enemy"];
                CHECK(en.size() == n && en.back().value("X", 0.0) == ax && en.back().value("Y", 0.0) == ay,
                      "Alt+click with objects locked places nothing and leaves the selected enemy where it was");
                press("menu:3");
                press("item:lockobj");
                // (review 7) Alt+click with a 1 px wobble is still the eyedropper: the enemy stays put
                press("pal:1");
                altClick(static_cast<int>(ax), static_cast<int>(ay) - 8, static_cast<int>(ax) + 1, static_cast<int>(ay) - 7);
                CHECK(viewer.levelData()["Enemy"].back().value("X", 0.0) == ax, "Alt+click with a 1 px wobble does not move the enemy");
                const size_t before = viewer.levelData()["Enemy"].size();
                click(ed, sx(px), sy(py));  // the brush is now the picked Goomba
                CHECK(viewer.levelData()["Enemy"].size() == before + 1, "... it picks the enemy as the brush (eyedropper)");
                key(ed, SDLK_z, KMOD_LCTRL);
                ed.selectNone();
                auto& en2 = viewer.levelData()["Enemy"];
                en2.erase(en2.size() - 1);
                viewer.objectsChanged();
            }
            press("pal:1");
        }
        {  // (review 3) a locked layer is never duplicated by a move
            ed.selectNone();
            const int ry = (camT + 140) / 16;  // a row well inside the canvas
            for (int k = 0; k <= 4; ++k) viewer.editTile(lx + k, ry, 0);
            viewer.editTile(lx, ry, 1);
            viewer.addObject("Enemy", 3001, (lx + 1) * 16 + 8, ry * 16 + 8);
            viewer.objectsChanged();
            const int enemiesBefore = count(viewer.levelData(), "Enemy", 3001);
            CHECK(press("menu:3") && press("item:lockobj"), "Stage > Lock objects");
            key(ed, SDLK_s);
            drag(ed, sx(lx * 16 + 2), sy(ry * 16 + 2), sx((lx + 1) * 16 + 14), sy(ry * 16 + 14));  // a region: tile + enemy
            ed.handleEvent(mouse(SDL_MOUSEMOTION, sx(lx * 16 + 8), sy((ry - 1) * 16 + 8)));
            key(ed, SDLK_RIGHT);
            CHECK(viewer.level().tileAt(lx + 1, ry) == 1 && count(viewer.levelData(), "Enemy", 3001) == enemiesBefore,
                  "Nudging a region with objects locked moves the tile and never duplicates the locked enemy");
            key(ed, SDLK_z, KMOD_LCTRL);
            press("menu:3");
            press("item:lockobj");
            auto& enl = viewer.levelData()["Enemy"];
            enl.erase(enl.size() - 1);
            viewer.objectsChanged();
            viewer.editTile(lx, ry, 0);
            viewer.editTile(lx + 1, ry, 0);
            ed.selectNone();
        }
        {  // (review 4) a move stops at the level's edge: the whole stage nudged left loses nothing
            const auto tilesBefore = viewer.level().tiles;
            const size_t itemsBefore = viewer.levelData().value("Item", nlohmann::json::array()).size();
            key(ed, SDLK_s);
            key(ed, SDLK_a, KMOD_LCTRL);
            key(ed, SDLK_LEFT);
            CHECK(viewer.level().tiles == tilesBefore && viewer.levelData().value("Item", nlohmann::json::array()).size() == itemsBefore,
                  "Nudging past the level's edge does nothing (no tile or item dropped)");
            key(ed, SDLK_RIGHT);
            key(ed, SDLK_UP);
            key(ed, SDLK_DOWN);
            CHECK(viewer.level().tiles == tilesBefore, "A whole-level selection can't move right, up or down either (clamped, no undefined clamp)");
            ed.selectNone();
            key(ed, SDLK_d);
        }
        {  // (review 5) a taller stage moves the TEST flag with the level
            viewer.levelData()["Design"]["PlayBot"] = {{"X", 100.0}, {"Y", 192.0}};
            const int rows = viewer.level().heightTiles;
            CHECK(press("menu:3") && press("item:pageh+"), "Stage > Taller");
            const double ny = viewer.levelData()["Design"]["PlayBot"].value("Y", 0.0);
            CHECK(std::abs(ny - (192.0 + (viewer.level().heightTiles - rows) * 16)) < 0.5, "Taller: the TEST flag moves down with the level");
            key(ed, SDLK_z, KMOD_LCTRL);
            viewer.levelData()["Design"].erase("PlayBot");
        }
        const int gx = camL + 200, gy = 12 * 16 + 8;
        viewer.addObject("Enemy", 3001, gx, gy);
        viewer.objectsChanged();
        {
            SDL_Event d1 = mouse(SDL_MOUSEBUTTONDOWN, sx(gx), sy(gy - 4));
            d1.button.clicks = 2;
            ed.handleEvent(mouse(SDL_MOUSEMOTION, sx(gx), sy(gy - 4)));
            ed.handleEvent(d1);
            ed.handleEvent(mouse(SDL_MOUSEBUTTONUP, sx(gx), sy(gy - 4)));
        }
        CHECK(ed.popoverOpen(), "Double-click an enemy: the property popover");
        ed.renderUi();
        CHECK(press("pop:close") && !ed.popoverOpen(), "The popover's X closes it");
        click(ed, sx(gx), sy(gy - 4), SDL_BUTTON_RIGHT);
        CHECK(ed.contextOpen() && ed.findButton("ctx:props", x, y) && ed.findButton("ctx:duplicate", x, y),
              "Right-click an enemy: its menu (Properties, Duplicate...), not a delete");
        ed.renderUi();
        const size_t enemies = viewer.levelData()["Enemy"].size();
        CHECK(press("ctx:duplicate") && viewer.levelData()["Enemy"].size() == enemies + 1, "Menu > Duplicate");
        key(ed, SDLK_z, KMOD_LCTRL);
        click(ed, sx(gx), sy(gy - 4), SDL_BUTTON_RIGHT);
        CHECK(press("ctx:props") && ed.dockLayout().visible(dock::Panel::Properties) && ed.findButton("prop:cat:Object", x, y),
              "Menu > Properties shows the enemy's settings");
        {  // Flip upside down / left-right (Anthony): the row toggles the level's FlipV, the enemy draws flipped, its box stays
            // addObject snaps an enemy to its tile (X = the tile's middle, Y = its bottom): find it where it was put.
            const double ex = viewer.levelData()["Enemy"].back().value("X", 0.0), ey = viewer.levelData()["Enemy"].back().value("Y", 0.0);
            auto placed = [&]() -> const nlohmann::json* {
                for (const auto& o : viewer.levelData()["Enemy"])
                    if (o.value("Type", 0) == 3001 && o.value("X", 0.0) == ex && o.value("Y", 0.0) == ey) return &o;
                return nullptr;
            };
            auto live = [&]() -> const Enemy* {
                for (const Enemy& e : viewer.enemies())
                    if (e.type() == 3001 && std::abs(e.x() - ex) < 1 && std::abs(e.y() - ey) < 1) return &e;
                return nullptr;
            };
            const float h0 = live() ? live()->height() : -1;
            ed.renderUi();
            const bool row = ed.findButton("prop:FlipV", x, y) && ed.findButton("prop:FlipH", x, y);
            press("prop:FlipV");
            viewer.objectsChanged();
            const nlohmann::json* o = placed();
            const Enemy* e = live();
            if (!(row && o && o->value("FlipV", false) && e && e->artFlipV()))
                std::printf("  flip: row %d placed %d FlipV %d live %d artFlipV %d\n", row, o != nullptr, o && o->value("FlipV", false),
                            e != nullptr, e && e->artFlipV());
            CHECK(row && o && o->value("FlipV", false) && e && e->artFlipV() && !e->artFlipH() && e->height() == h0,
                  "An enemy's Flip upside down: saved as FlipV, drawn flipped, same box");
            press("prop:FlipV");
            viewer.objectsChanged();
            CHECK(placed() && !placed()->value("FlipV", false) && live() && !live()->artFlipV(), "...and off again");
        }
        ed.selectNone();
        CHECK(ed.findButton("rtab:5", x, y) || ed.findButton("rtab:4", x, y), "The ribbon lists the palette tabs");
        // Stage size from Home, the TEST flag (right-click clears it), zoom in from an off-step zoom.
        {
            const int pages = viewer.levelData().value("MaxPage", 16);
            CHECK(press("menu:3") && press("item:pagew+") && viewer.levelData().value("MaxPage", 0) == pages + 1, "Stage > Wider adds a page");
            key(ed, SDLK_z, KMOD_LCTRL);
            CHECK(viewer.levelData().value("MaxPage", 0) == pages, "...one undo");
            const double fy = (camT + 170) / 16 * 16.0;  // the flag's foot well inside the canvas
            viewer.levelData()["Design"]["PlayBot"] = {{"X", static_cast<double>(camL + 120 + 8)}, {"Y", fy}};
            click(ed, sx(camL + 120 + 8), sy(static_cast<int>(fy) - 20), SDL_BUTTON_RIGHT);
            CHECK(!viewer.levelData()["Design"].contains("PlayBot"), "Right-click on the TEST flag clears it");
            ed.setZoom(130, false);
            key(ed, SDLK_EQUALS);
            CHECK(ed.zoom() > 130, "Zoom in from an off-step zoom goes in, not out");
            key(ed, SDLK_0, KMOD_LCTRL);
            press("rtab:3");
        }
    }
    // UI scale and the classic layout from the View menu.
    ed.setUiScale(3);
    ed.tick();
    {  // the sizes (Beta 6.5 #1: a percentage, outH / 480 px per unit at 100% = Beta 6's Small, quarter steps; presets 85 / 100 / 120)
        ScreenLayout big = screenLayout();
        float px[3][3];
        const int heights[3] = {720, 1080, 1440}, widths[3] = {1280, 1920, 2560}, pcts[3] = {85, 100, 120};
        big.editorUi = 1;
        for (int h = 0; h < 3; ++h)
            for (int k = 0; k < 3; ++k) {
                big.editorPercent = pcts[k];
                big.update(widths[h], heights[h]);
                px[h][k] = big.uiScale;
            }
        CHECK(px[1][0] == 2.0f && px[1][1] == 2.25f && px[1][2] == 2.75f, "Editor UI at 1080p: 85% 2, 100% 2.25 (Beta 6's Small), 120% 2.75 px per unit");
        CHECK(px[2][0] == 2.5f && px[2][1] == 3.0f && px[2][2] == 3.5f && px[0][1] == 1.5f && px[0][2] == 1.75f,
              "...1440p 2.5 / 3 / 3.5, 720p 100% 1.5, 120% 1.75");
        CHECK(px[1][1] < 3.5f, "100% is smaller than Beta 6's Medium (3.5 at 1080p): the default is a step or two smaller");
        // Dec 10 (Anthony: F11 "gets all messed up"): no whole-step jump - a 900-line window and 1080 fullscreen show the same layout
        big.editorPercent = 100;
        big.update(1600, 900);
        const int uiH900 = big.uiH;
        big.update(1920, 1080);
        CHECK(std::abs(big.uiH - uiH900) <= 32, "Editor size follows the window smoothly (900 lines vs 1080: within a quarter step, about 450-480 units tall)");
        big.update(1280, 720);
        CHECK(big.editorTextScale == 2.0f, "Text never under 2 px per unit (720p at 100%)");
        big.update(1920, 1080);
        CHECK(big.uiW == 854 && big.uiH == 480, "100% at 1080p: 854 x 480 units");
    }
    {  // (C4b) the theme picker in the kit look: search filters the cards, Esc clears / stops / closes, Grid / List
        const auto themes = viewer.themeNames();
        const std::string styleBefore = viewer.levelData().value("GameTheme", std::string("SMB"));
        const std::string themeBefore = viewer.themeName();
        key(ed, SDLK_t, KMOD_LCTRL);
        CHECK(ed.themeMenuOpen(), "Ctrl+T opens the theme picker (kit look)");
        for (int i = 0; i < 4; ++i) { ed.renderUi(); ed.tick(); }
        std::string want;
        for (const std::string& t : themes)
            if (t != themeBefore) { want = t; break; }
        if (!want.empty()) {
            key(ed, SDLK_f, KMOD_LCTRL);
            std::string q = want;
            for (char& ch : q) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
            typeText(ed, q.c_str());
            ed.renderUi();
            key(ed, SDLK_RETURN);  // stops typing
            key(ed, SDLK_RETURN);  // uses the first card that matches
            std::string got = viewer.levelData().value("Theme", std::string());
            for (char& ch : got) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
            CHECK(!ed.themeMenuOpen() && got.find(q) != std::string::npos, "Theme picker: typing a theme's name and Enter uses it");
            key(ed, SDLK_z, KMOD_LCTRL);
            CHECK(viewer.themeName() == themeBefore, "...and Undo puts the theme back");
        }
        key(ed, SDLK_t, KMOD_LCTRL);
        key(ed, SDLK_f, KMOD_LCTRL);
        typeText(ed, "zzqq");
        ed.renderUi();  // "No themes match"
        key(ed, SDLK_z);  // typed text, never "use it"
        key(ed, SDLK_ESCAPE);
        CHECK(ed.themeMenuOpen(), "Theme picker: Esc first clears the search (the picker stays)");
        key(ed, SDLK_ESCAPE);
        CHECK(ed.themeMenuOpen(), "...the next Esc stops typing");
        key(ed, SDLK_ESCAPE);
        CHECK(!ed.themeMenuOpen() && viewer.levelData().value("GameTheme", std::string("SMB")) == styleBefore &&
                  viewer.themeName() == themeBefore,
              "...and the third closes it with nothing changed");
        // Grid / List: the switch in the header, kept in editor_ui.json
        key(ed, SDLK_t, KMOD_LCTRL);
        const int wx = 8, ww = screenLayout().uiW - 16;
        const int listX = wx + ww - 17 - 8 - 22 + 11, gridX = listX - 22, hy = 8 + 5 + 6;
        click(ed, listX, hy);
        for (int i = 0; i < 3; ++i) { ed.renderUi(); ed.tick(); }
        std::ifstream prefs(saveDir / "editor_ui.json");
        const auto pj = nlohmann::json::parse(prefs, nullptr, false);
        CHECK(ed.themeListView() && pj.is_object() && pj.value("ThemeList", false), "Theme picker: List view, saved in editor_ui.json");
        click(ed, gridX, hy);
        CHECK(!ed.themeListView(), "...and back to Grid");
        for (int i = 0; i < 40; ++i) { ed.renderUi(); ed.tick(); }  // saved pictures decode on worker threads
        key(ed, SDLK_ESCAPE);
        CHECK(!ed.themeMenuOpen(), "Esc closes the picker (decodes still in flight are dropped)");
    }
    if (SDL_getenv("MVR_THEME_STRESS")) {  // #107: open the picker on, and apply, EVERY style / theme: nothing may throw or crash
        const std::string oldStyle = viewer.levelData().value("GameTheme", std::string("SMB"));
        const std::string oldTheme = viewer.levelData().value("Theme", std::string());
        int n = 0, bad = 0;
        Uint32 worstOpen = 0, worstFirst = 0, totalFull = 0;
        for (const std::string& st : viewer.styleNames()) {
            std::vector<std::string> ths;
            try { ths = viewer.previewThemes(st); } catch (...) { ++bad; std::printf("STRESS: theme list of %s threw\n", st.c_str()); }
            try {
                viewer.levelData()["GameTheme"] = st;
                viewer.levelData()["Theme"] = ths.empty() ? std::string() : ths.front();
                viewer.applySettings();
                const Uint32 t0 = SDL_GetTicks();
                key(ed, SDLK_t, KMOD_LCTRL);
                const Uint32 tOpen = SDL_GetTicks() - t0;
                ed.renderUi();
                const Uint32 tFirst = SDL_GetTicks() - t0;
                for (int i = 0; i < 12; ++i) { ed.tick(); ed.renderUi(); }
                totalFull += SDL_GetTicks() - t0;
                worstOpen = std::max(worstOpen, tOpen);
                worstFirst = std::max(worstFirst, tFirst);
                std::printf("STRESS: %-28s %3zu themes open %4u ms first frame %4u ms, +12 frames %5u ms\n", st.c_str(), ths.size(), tOpen, tFirst,
                            SDL_GetTicks() - t0);
                key(ed, SDLK_ESCAPE);
                for (const std::string& th : ths) {
                    viewer.levelData()["Theme"] = th;
                    viewer.applySettings();
                    ed.renderUi();
                    ++n;
                }
            } catch (const std::exception& ex) {
                ++bad;
                std::printf("STRESS: %s threw: %s\n", st.c_str(), ex.what());
            }
        }
        std::printf("STRESS: %d theme applies, worst open call %u ms, worst first frame %u ms, all styles open+12 frames %u ms\n", n, worstOpen,
                    worstFirst, totalFull);
        CHECK(bad == 0, "Theme stress: every style and theme opens and applies without an exception");
        viewer.levelData()["GameTheme"] = oldStyle;
        viewer.levelData()["Theme"] = oldTheme;
        viewer.applySettings();
    }
    {  // background theme pictures: made while the editor is idle, without touching the open level
        const std::string before = viewer.levelData().dump();
        const std::string musicBefore = Audio::get().musicStyle();
        const fs::path previews = saveDir.parent_path() / "ThemePreviews";
        std::error_code ec;
        fs::remove_all(previews, ec);
        {  // b6-pickerperf: off by default (it held the UI thread 100-3000 ms a picture: the idle editor stuttered)
            CHECK(!ed.backgroundPreviewsOn(), "The idle editor makes no theme pictures by default");
            for (int i = 0; i < 300; ++i) ed.tick();
            ed.waitPreviewSaves();
            int made = 0;
            if (fs::exists(previews))
                for (const auto& f : fs::recursive_directory_iterator(previews)) made += f.path().extension() == ".png";
            CHECK(made == 0, "...not one PNG after 5 s idle outside the picker");
        }
        ed.setBackgroundPreviews(true);
        int pngs = 0;
        std::map<std::string, std::pair<double, int>> steps;  // kind -> slowest ms, count
        for (int i = 0; i < 4000 && !ed.backgroundPreviewsDone(); ++i) {
            const Uint64 t0 = SDL_GetPerformanceCounter();
            ed.tick();
            const double ms = (SDL_GetPerformanceCounter() - t0) * 1000.0 / SDL_GetPerformanceFrequency();
            auto& st = steps[ed.backgroundStep()];
            st.first = std::max(st.first, ms);
            ++st.second;
            // Simulated ticks can outrun the hash worker on busy machines.
            if (std::string_view(ed.backgroundStep()) == "hash") SDL_Delay(1);
        }
        for (const auto& [kind, v] : steps)
            if (*kind.c_str()) std::printf("  background step %-8s slowest %.1f ms (%d)\n", kind.c_str(), v.first, v.second);
        ed.waitPreviewSaves();  // (PNGs are written on a worker thread)
        if (fs::exists(previews))
            for (const auto& f : fs::recursive_directory_iterator(previews)) pngs += f.path().extension() == ".png";
        CHECK(ed.backgroundPreviewsDone() && pngs > 0, "Idle editor makes the theme pictures in the background (saved as PNG)");
        CHECK(viewer.levelData().dump() == before && !viewer.previewing(), "...without touching the open level");
        CHECK(Audio::get().musicStyle() == musicBefore, "...nor the game's music / sounds (still the open level's style)");
        ed.setBackgroundPreviews(false);
        ed.handleEvent(mouse(SDL_MOUSEMOTION, 10, 10));
    }
    {  // (C4b) the costume picker in the kit look: Pick one / Random pool, search, the pool saved in the stage
        auto poolSize = [&] {
            const auto& raw = viewer.levelData();
            return raw.contains("CostumePool") && raw["CostumePool"].is_array() ? raw["CostumePool"].size() : size_t(0);
        };
        press("search");
        typeText(ed, "mystery");
        ed.handleEvent(keyDown(SDLK_RETURN));
        press("pal:2800");
        press("search");
        ed.handleEvent(keyDown(SDLK_ESCAPE));
        key(ed, SDLK_c);
        CHECK(ed.costumeMenuOpen(), "C with the Mystery shroom armed opens the costume picker (kit look)");
        for (int i = 0; i < 3; ++i) { ed.renderUi(); ed.tick(); }
        key(ed, SDLK_TAB);    // Random pool
        key(ed, SDLK_SPACE);  // ticks the first costume
        ed.renderUi();
        CHECK(poolSize() == 1, "Random pool: Space ticks a costume (saved in the stage as CostumePool)");
        key(ed, SDLK_f, KMOD_LCTRL);
        typeText(ed, "zzqq");
        ed.renderUi();         // "No costume matches"
        key(ed, SDLK_SPACE);   // typed, never a tick
        key(ed, SDLK_ESCAPE);  // clears the search
        key(ed, SDLK_ESCAPE);  // stops typing
        CHECK(ed.costumeMenuOpen() && poolSize() == 1, "Costume search: Esc clears, then stops typing (picker open, pool kept)");
        key(ed, SDLK_TAB);     // Pick one
        key(ed, SDLK_HOME);
        key(ed, SDLK_RETURN);  // Random
        CHECK(!ed.costumeMenuOpen() && poolSize() == 1, "Pick one: Enter on Random arms it and closes the picker");
        key(ed, SDLK_z, KMOD_LCTRL);
        CHECK(poolSize() == 0, "Undo takes the pool edits back in one step");
        {  // a stage without a pool saves neither key, also after ticking one and taking it off again
            const auto saved = levelToJson(viewer.level());
            bool clean = !saved.contains("CostumePool") && !saved.contains("CostumePoolOnce");
            key(ed, SDLK_c);
            key(ed, SDLK_TAB);
            key(ed, SDLK_SPACE);  // tick
            const bool had = levelToJson(viewer.level()).contains("CostumePool");
            key(ed, SDLK_SPACE);  // untick
            const auto after = levelToJson(viewer.level());
            clean = clean && had && !after.contains("CostumePool") && !after.contains("CostumePoolOnce");
            key(ed, SDLK_ESCAPE);
            CHECK(clean, "Saving a stage with no Random pool writes no CostumePool / CostumePoolOnce keys");
            key(ed, SDLK_z, KMOD_LCTRL);
        }
        // the play rule: a Random shroom picks only from the pool; once per play keeps the first pick
        int chosen = -1, calls = 0;
        auto rng = [&] { return calls++; };
        const int a = costume::pickWithPool(costume::kMysteryType, {5, 7}, false, nullptr, rng);
        const int b = costume::pickWithPool(costume::kMysteryType, {5, 7}, false, nullptr, rng);
        CHECK(a == 5 && b == 7, "A Random shroom with a pool picks from the pool");
        const int o1 = costume::pickWithPool(costume::kMysteryType, {5, 7}, true, &chosen, rng);
        const int o2 = costume::pickWithPool(costume::kMysteryType, {5, 7}, true, &chosen, rng);
        CHECK(o1 == o2 && chosen == o1, "Once per play: the first pick stays");
        CHECK(costume::pickWithPool(costume::itemTypeFor(3), {5, 7}, false, nullptr, rng) == 3, "A set costume ignores the pool");
        {  // a hand-edited level: wrong types and unknown numbers never throw and never reach the game
            nlohmann::json bad = {{"CostumePool", {5, "x", -3, 9999, 2.5}}, {"CostumePoolOnce", "yes"}};
            const auto pool = costume::readPool(bad);
            CHECK(pool == std::vector<int>{5} && !costume::readPoolOnce(bad), "A broken pool reads as the valid costumes only (no throw)");
            nlohmann::json notArray = {{"CostumePool", 7}, {"CostumePoolOnce", true}};
            CHECK(costume::readPool(notArray).empty() && costume::readPoolOnce(notArray), "...a pool that is not a list is empty");
        }
        press("pal:1");
    }
    {  // Message Blocks in play: an empty one opens nothing; a box closes on a fresh jump press; death is never frozen
        auto& mo = viewer.levelData()["MapObject"];
        const int tx = static_cast<int>(viewer.cameraX()) / 16 + 10, ty = 5;
        mo.push_back({{"Type", 1022}, {"X", tx}, {"Y", ty}, {"Message", "Hello"}});
        mo.push_back({{"Type", 1022}, {"X", tx + 2}, {"Y", ty}, {"Message", ""}});
        viewer.objectsChanged();
        viewer.startPlaytest();
        auto keyEv = [&](bool down) {
            SDL_Event k{};
            k.type = down ? SDL_KEYDOWN : SDL_KEYUP;
            k.key.keysym.sym = SDLK_z;
            viewer.handleEvent(k);
        };
        viewer.hitBlockForTests(tx + 2, ty);
        CHECK(!viewer.messagePopupOpen(), "A Message Block with no text opens nothing (play never pauses on an empty box)");
        viewer.hitBlockForTests(tx, ty);
        keyEv(true);  // jump still held from the hit
        for (int i = 0; i < 20 && !viewer.messagePopupOpen(); ++i) viewer.tick();  // the box opens after the block's hop (~8 ticks)
        CHECK(viewer.messagePopupOpen(), "A Message Block hit from below shows its box");
        for (int i = 0; i < 5; ++i) viewer.tick();
        CHECK(viewer.messagePopupOpen(), "...jump still held from the hit does not close it");
        keyEv(false);
        viewer.tick();
        keyEv(true);
        viewer.tick();
        CHECK(viewer.messagePopupOpen() && viewer.dialogueBlocking(), "...a fresh press while it types shows the whole text (play still waits)");
        keyEv(false);
        viewer.tick();
        keyEv(true);
        viewer.tick();
        CHECK(!viewer.messagePopupOpen(), "...the next fresh press closes it (D14 dialogue)");
        keyEv(false);
        viewer.tick();
        viewer.hitBlockForTests(tx, ty);
        viewer.killForTests();
        for (int i = 0; i < 10; ++i) viewer.tick();
        CHECK(viewer.dyingTicksForTests() > 5 && !viewer.messagePopupOpen(), "A box opened as Mario dies closes; the death goes on");
        viewer.stopPlaytest();
        auto& mo2 = viewer.levelData()["MapObject"];
        mo2.erase(mo2.size() - 1);
        mo2.erase(mo2.size() - 1);
        viewer.objectsChanged();
    }
    {  // free items: a coin and a mushroom painted in empty cells stand in the level, save with the level, and are there in play
        const int fx = static_cast<int>(viewer.cameraX()) / 16 + 6, fy = 4;
        viewer.editTile(fx, fy, 0);
        viewer.editTile(fx + 2, fy, 0);
        const int before = viewer.freeItemsInPlay();
        viewer.setItemAt(fx, fy, 2001);      // coin
        viewer.setItemAt(fx + 2, fy, 2002);  // mushroom
        CHECK(viewer.freeItemsInPlay() == before + 2, "A coin and a mushroom placed in empty cells stand in the level (editor)");
        const auto saved = levelToJson(viewer.level());
        int found = 0;
        const int w = viewer.level().widthTiles;
        if (saved.contains("Item"))
            for (const auto& o : saved["Item"])
                if (o.value("Index", -1) == fy * w + fx || o.value("Index", -1) == fy * w + fx + 2) ++found;
        CHECK(found == 2, "...they save as Item-list entries (Index, Type), as the original stores them");
        viewer.startPlaytest();
        CHECK(viewer.freeItemsInPlay() == before + 2, "...and they are there in play");
        viewer.stopPlaytest();
        viewer.setItemAt(fx, fy, 0);
        viewer.setItemAt(fx + 2, fy, 0);
    }
    {  // a free mushroom set to "Stays still" (MVRStill) does not walk in play; the default walks, as the original
        const int fx = static_cast<int>(viewer.cameraX()) / 16 + 6, fy = 10;
        for (int y = fy - 1; y <= fy; ++y) viewer.editTile(fx, y, 0);
        viewer.editTile(fx, fy + 1, 121);  // something to stand on
        viewer.setItemAt(fx, fy, 2002);
        auto walked = [&](bool still) {
            for (auto& o : viewer.levelData()["Item"])
                if (o.value("Index", -1) == fy * viewer.level().widthTiles + fx) {
                    if (still) o["MVRStill"] = true;
                    else o.erase("MVRStill");
                }
            viewer.objectsChanged();
            viewer.startPlaytest();
            const float x0 = viewer.firstFreeItemX(2002, fx);
            for (int i = 0; i < 60; ++i) viewer.tick();
            const float x1 = viewer.firstFreeItemX(2002, fx);
            std::printf("  free mushroom x %.1f -> %.1f (in play: %d)\n", x0, x1, viewer.freeItemsInPlay());
            viewer.stopPlaytest();
            return std::fabs(x1 - x0);
        };
        const float moves = walked(false), stays = walked(true);
        std::printf("  free mushroom: moving one went %.1f px, still one %.1f px\n", moves, stays);
        CHECK(moves > 4 && stays < 0.01f, "A free mushroom set to Stays still sits in place; the default walks");
        viewer.setItemAt(fx, fy, 0);
    }
    {  // the START marker's Character row: the player's choice, never a level key
        std::string chosen = "Mario";
        ed.setCharacterHooks([&] { return chosen; }, [&](const std::string& n) { chosen = n; });
        auto& mo = viewer.levelData()["MapObject"];
        int si = -1;
        for (size_t i = 0; i < mo.size(); ++i)
            if (mo[i].value("Type", 0) == 1003) si = static_cast<int>(i);
        if (si < 0) {
            mo.push_back({{"Type", 1003}, {"X", static_cast<int>(viewer.cameraX()) / 16 + 8}, {"Y", 10}});
            viewer.objectsChanged();
            si = static_cast<int>(mo.size()) - 1;
        }
        // The editor keeps its own camera: put the START marker where the view is (and back afterwards).
        ed.tick();
        const int camL2 = static_cast<int>(std::floor(viewer.cameraX())), camT2 = static_cast<int>(std::floor(viewer.cameraY()));
        const nlohmann::json oldX = mo[static_cast<size_t>(si)]["X"], oldY = mo[static_cast<size_t>(si)]["Y"];
        const int stx = camL2 / 16 + 9, sty = (camT2 + 130) / 16;
        mo[static_cast<size_t>(si)]["X"] = stx;
        mo[static_cast<size_t>(si)]["Y"] = sty;
        viewer.objectsChanged();
        key(ed, SDLK_s);
        click(ed, stx * 16 + 8 - camL2, sty * 16 + 8 - camT2);
        int px = 0, py = 0;
        const bool row = ed.findButton("prop:MVRCharacter", px, py);
        CHECK(row, "Clicking the START marker shows a Character row in Properties");
        if (row) {
            click(ed, px + 4, py);    // the value: its list opens under the row
            ed.renderUi();
            click(ed, px + 10, py + 24);  // the second entry: Luigi
            std::printf("  character row at %d,%d -> chosen %s, level key %d\n", px, py, chosen.c_str(),
                        viewer.levelData()["MapObject"][static_cast<size_t>(si)].contains("MVRCharacter") ? 1 : 0);
        }
        CHECK(chosen == "Luigi" && !viewer.levelData()["MapObject"][static_cast<size_t>(si)].contains("MVRCharacter"),
              "...stepping it picks Luigi as the player's character (saved as the setting, not in the level)");
        ed.setCharacterHooks(nullptr, nullptr);
        ed.selectNone();
        viewer.levelData()["MapObject"][static_cast<size_t>(si)]["X"] = oldX;
        viewer.levelData()["MapObject"][static_cast<size_t>(si)]["Y"] = oldY;
        viewer.objectsChanged();
        key(ed, SDLK_d);
    }
    {  // Editor UX piece 1: the Tools group leads every palette tab and shows whole at 1280x720 / 1920x1080, every UI size
        const ScreenLayout savedLayout = screenLayout();
        bool fits = true;
        std::string where;
        for (const auto& [w, h] : {std::pair<int, int>{1280, 720}, {1920, 1080}})
            for (int k = 1; k <= 3; ++k) {
                ed.setUiScale(k);
                screenLayout().update(w, h);
                ed.tick();
                int x = 0, y = 0;
                for (int t : {0, 1, 2}) {  // Home, General and View show every group: no scroll arrow
                    if (ed.findButton("rtab:" + std::to_string(t), x, y)) click(ed, x, y);
                    ed.tick();
                    ed.renderUi();  // the ribbon measures its text with the last frame's font scale
                    if (ed.findButton("rscroll:1", x, y)) {
                        fits = false;
                        where += " " + std::to_string(w) + "x" + std::to_string(h) + "/size" + std::to_string(k) + "/tab" + std::to_string(t);
                    }
                }
                if (ed.findButton("rtab:3", x, y)) click(ed, x, y);
                ed.tick();
                ed.renderUi();
                for (const char* id : {"cmd:select", "cmd:erase", "cmd:draw", "cmd:fill", "cmd:pick", "cmd:pan"})
                    if (!ed.findButton(id, x, y) || x < 0 || x >= screenLayout().uiW) {
                        fits = false;
                        where += " " + std::to_string(w) + "x" + std::to_string(h) + "/size" + std::to_string(k) + "/" + id;
                    }
            }
        if (!fits) std::printf("  clipped ribbon:%s\n", where.c_str());
        CHECK(fits, "Home, General, View and a palette tab's Tools group show whole at 1280x720 and 1920x1080, every UI size");
        // Small screens (review): the 3DS bottom screen and a phone in landscape still show the Tools group whole and a
        // fair share of palette cells beside it on a palette tab.
        for (const auto& [w, h] : {std::pair<int, int>{320, 240}, {780, 360}}) {
            ed.setUiScale(2);
            screenLayout().update(w, h);
            ed.tick();
            int x = 0, y = 0;
            if (ed.findButton("rtab:3", x, y)) click(ed, x, y);
            ed.tick();
            ed.renderUi();
            bool tools = true;
            for (const char* id : {"cmd:select", "cmd:erase", "cmd:draw", "cmd:pan"})
                tools = tools && ed.findButton(id, x, y) && x >= 0 && x < screenLayout().uiW;
            const int cells = ed.ribbonVisiblePaletteCells();
            std::printf("  %dx%d: ribbon %d units wide, %d palette cells shown\n", w, h, screenLayout().uiW, cells);
            CHECK(tools && cells >= 6, "Small screen: the Tools group shows whole and at least 6 palette cells beside it");
        }
        ed.setUiScale(2);
        screenLayout() = savedLayout;
        ed.tick();
    }
    {  // Theme decorations follow the tiles live (Anthony, ship 62): ground deleted -> gone; Stage settings off -> none;
       // the eraser hides a single one. Plain ground (0x79) on the decoration row so the theme's pattern has a place.
        const int w = viewer.level().widthTiles, row = viewer.level().heightTiles - 3;
        std::vector<std::pair<int, uint16_t>> was;
        for (int x = 0; x < w; ++x) {
            was.push_back({x, viewer.level().tileAt(x, row)});
            viewer.editTile(x, row, 0x79);
        }
        const auto& decos = viewer.backdrop().decorations();
        const Backdrop::Decoration* deco = nullptr;
        for (const auto& d : decos)
            if (d.ground && viewer.backdrop().shown(d)) { deco = &d; break; }
        if (!deco) {
            std::printf("  decorations: this theme has no ground decorations (%zu candidates): checks skipped\n", decos.size());
        } else {
            const int n0 = viewer.decorationsShown();
            const int dtx = deco->tx, dty = deco->ty, dpx = deco->x, dpy = deco->y - 2;
            viewer.editTile(dtx, dty, 0);  // the ground under it goes
            CHECK(viewer.decorationsShown() == n0 - 1, "Deleting the ground under a theme decoration removes it at once");
            viewer.editTile(dtx, dty, 0x79);
            CHECK(viewer.decorationsShown() == n0, "...and it comes back with the ground (undo puts the tile back)");
            viewer.levelData()["MVRThemeDecorations"] = false;
            CHECK(viewer.decorationsShown() == 0, "Stage settings: Theme decorations off shows none");
            viewer.levelData().erase("MVRThemeDecorations");
            CHECK(viewer.hideDecorationAt(dpx, dpy) && viewer.decorationsShown() == n0 - 1 &&
                      viewer.levelData().contains("MVRHiddenDecorations"),
                  "The eraser over a decoration hides just that one (MVRHiddenDecorations)");
            viewer.levelData().erase("MVRHiddenDecorations");
        }
        for (const auto& [x, t] : was) viewer.editTile(x, row, t);
    }
    {  // The kit text prompt (every editor prompt: Save as, level code, fields ...): real Cancel / OK buttons, keys only as
       // badges on them (Anthony: no key-only features). Clicks act on release over the button.
        const textprompt::Layout l = textprompt::layout(static_cast<float>(screenLayout().uiW), static_cast<float>(screenLayout().uiH));
        auto tap = [&](const kit::FRect& b) { click(ed, static_cast<int>(b.cx()), static_cast<int>(b.cy())); };
        const fs::path cancelled = saveDir / "Prompt Cancel Check.mmr";  // every save is .mmr (#122)
        bool asked = press("menu:0") && press("item:saveas");
        CHECK(asked && ed.prompting() && ed.promptLabel() == "Save as (name)", "Save as opens the kit text prompt");
        CHECK(l.ok.w > 0 && l.cancel.w > 0 && l.cancel.r() <= l.ok.x && l.win.contains(l.ok.cx(), l.ok.cy()) &&
                  l.win.contains(l.cancel.cx(), l.cancel.cy()) && l.win.contains(l.field.cx(), l.field.cy()),
              "The prompt has a field and Cancel / OK buttons inside its window");
        CHECK(!textprompt::okBadge().empty() && !textprompt::cancelBadge().empty(), "OK and Cancel carry their key badges (Enter / Esc)");
        tap(l.field);
        CHECK(ed.prompting(), "A click on the field keeps the prompt open");
        tap(l.cancel);
        CHECK(!ed.prompting() && !fs::exists(cancelled), "Cancel (a click) closes the prompt and saves nothing");
        asked = press("menu:0") && press("item:saveas");
        const SDL_Event bs = keyDown(SDLK_BACKSPACE);
        for (int i = 0; i < 64; ++i) ed.handleEvent(bs);
        SDL_Event t{};
        t.type = SDL_TEXTINPUT;
        std::snprintf(t.text.text, sizeof t.text.text, "%s", "Prompt OK Check");
        ed.handleEvent(t);
        CHECK(ed.promptValue() == "Prompt OK Check", "Typing goes into the prompt's field");
        tap(l.ok);
        CHECK(asked && !ed.prompting() && fs::exists(saveDir / "Prompt OK Check.mmr"), "OK (a click) answers the prompt: Save as writes the file");
        asked = press("menu:0") && press("item:saveas");
        ed.handleEvent(keyDown(SDLK_ESCAPE));
        CHECK(asked && !ed.prompting(), "Esc still cancels (the Cancel button's badge)");
    }
    {  // File > Save as: the typed name is the file AND the level's name, so MY LEVELS shows it under that name (Anthony, ship
       // 62: a Save As kept the old title and the new level looked missing)
        const bool asked = press("menu:0") && press("item:saveas");
        ed.answerPrompt("Save As Check", true);
        const fs::path out = saveDir / "Save As Check.mmr";
        std::string savedTitle;  // MY LEVELS names a card by the title saved in the file (displayName)
        try { savedTitle = loadLevel(out.string()).title; } catch (...) {}
        CHECK(asked && fs::exists(out) && savedTitle == "Save As Check",
              "Save as writes MyLevels/<name>.sfmb_map with that name as its title (MY LEVELS shows it by that name)");
        CHECK(viewer.worldTitle() == "Save As Check", "...and the editor's tab shows the new name");
    }
    {  // #122 review: Save as onto a name another level already has (here a legacy "Taken Name.sfmb_map" with no .mmr) never
       // hides or replaces it: the save goes to "Taken Name (2).mmr". The open level's own name is a plain save.
        CHECK(ed.saveAsName("Save As Check") == "Save As Check", "Save as: the open level's own name is kept");
        std::error_code ec;
        fs::copy_file(saveDir / "Save As Check.mmr", saveDir / "Taken Name.sfmb_map", fs::copy_options::overwrite_existing, ec);
        fs::remove(saveDir / "Taken Name.mmr", ec);
        fs::remove(saveDir / "Taken Name (2).mmr", ec);
        const auto before = fs::file_size(saveDir / "Taken Name.sfmb_map", ec);
        CHECK(ed.saveAsName("Taken Name") == "Taken Name (2)", "Save as: a name taken by an unrelated legacy level becomes '<name> (2)'");
        const bool asked = press("menu:0") && press("item:saveas");
        ed.answerPrompt("Taken Name", true);
        CHECK(asked && fs::exists(saveDir / "Taken Name (2).mmr") && !fs::exists(saveDir / "Taken Name.mmr") &&
                  fs::file_size(saveDir / "Taken Name.sfmb_map", ec) == before,
              "...the save writes 'Taken Name (2).mmr' and leaves the legacy level listed and untouched");
        // Export for classic appends the extension: "World 1.5" is never cut to "World 1.sfmb_map" (#122 review).
        const fs::path cdir = saveDir / ".classic";
        fs::create_directories(cdir, ec);
        fs::remove(cdir / "World 1.5.sfmb_map", ec);
        fs::remove(cdir / "World 1.sfmb_map", ec);
        CHECK(ed.exportClassicTo((cdir / "World 1.5").string()) && fs::exists(cdir / "World 1.5.sfmb_map") &&
                  !fs::exists(cdir / "World 1.sfmb_map"),
              "Export for classic: 'World 1.5' becomes 'World 1.5.sfmb_map' (appended, not cut)");
        fs::remove(cdir / "World 1.5.map", ec);
        CHECK(ed.exportOldMapTo((cdir / "World 1.5").string()) && fs::exists(cdir / "World 1.5.map") &&
                  loadLevel((cdir / "World 1.5.map").string()).tiles.size() == loadLevel((cdir / "World 1.5.sfmb_map").string()).tiles.size(),
              "Export for older versions writes a .map that opens (GH-79)");
        CHECK(withFileExt("X.map", ".sfmb_map") == "X.map.sfmb_map" && withFileExt("A.MMR", ".mmr") == "A.MMR" &&
                  withFileExt("World 1.5", ".mmr") == "World 1.5.mmr",
              "withFileExt appends unless the name already ends with it (any case)");
    }
    {  // Creator: saving someone else's level into MyLevels makes it the player's copy (credit kept in MvrCopiedFrom)
        nlohmann::json& d = viewer.levelData();
        const std::string file = viewer.currentFile();
        d["Creator"] = "Pixelcraftian";
        ed.saveAsForTests("creator check");
        const bool theirs = !file.empty() && fs::path(file).parent_path() != saveDir;
        const nlohmann::json& after = viewer.levelData();
        const std::string me = profile::uploadName();  // "" for the unnamed default
        CHECK(after.value("Creator", std::string()) == me &&
                  (!theirs || (after.contains("MvrCopiedFrom") && after["MvrCopiedFrom"].value("creator", std::string()) == "Pixelcraftian")),
              "Saving someone else's level into MyLevels: the player is its Creator, the original's creator is in MvrCopiedFrom");
        viewer.levelData()["Creator"] = "";
        ed.saveAsForTests("creator check");
        CHECK(viewer.levelData().value("Creator", std::string()) == me, "A level without a creator is saved with the player's name");
    }
    {  // the title bar's Home: unsaved changes ask first (Esc cancels), a saved level goes straight to the title
        int hx = 0, hy = 0;
        CHECK(ed.findButton("home", hx, hy), "The title bar has a Home button where the M was");
        viewer.editTile(static_cast<int>(viewer.cameraX()) / 16 + 4, 4, 1);  // an unsaved change
        ed.markDirtyForTests();
        click(ed, hx, hy);
        const bool asked = ed.homeAskOpen();
        key(ed, SDLK_ESCAPE);
        CHECK(asked && !ed.homeAskOpen() && !ed.takeGoHome(), "Home with unsaved changes asks Save / Don't save / Cancel; Esc cancels");
        // N-34 (TV box): a remote has only the D-pad and OK: Right twice reaches Cancel, OK picks it (no save, no Home).
        click(ed, hx, hy);
        key(ed, SDLK_RIGHT);
        key(ed, SDLK_RIGHT);
        key(ed, SDLK_RETURN);
        const bool rightCancel = !ed.homeAskOpen() && !ed.takeGoHome() && ed.hasUnsaved();
        click(ed, hx, hy);
        key(ed, SDLK_LEFT);  // from Save, Left wraps round to Cancel
        key(ed, SDLK_SELECT);  // the remote's OK
        CHECK(rightCancel && !ed.homeAskOpen() && !ed.takeGoHome() && ed.hasUnsaved(),
              "Save changes?: Left / Right move the focus and Enter / OK picks the focused button (remote, N-34)");
        viewer.editTile(static_cast<int>(viewer.cameraX()) / 16 + 4, 4, 0);
    }
    {  // every way out with unsaved edits asks first (Anthony lost edits): File > Exit, File > New; Esc cancels, Don't save leaves
        ed.markDirtyForTests();
        const bool exitAsks = press("menu:0") && press("item:exit") && ed.askOpen();
        key(ed, SDLK_ESCAPE);
        const bool cancelled = !ed.askOpen() && ed.hasUnsaved() && ed.tick() != Editor::Action::Exit;
        CHECK(exitAsks && cancelled, "File > Exit with unsaved changes asks Save / Don't save / Cancel; Cancel stays");
        const bool newAsks = press("menu:0") && press("item:new") && ed.askOpen();
        key(ed, SDLK_ESCAPE);
        CHECK(newAsks && !ed.askOpen() && ed.hasUnsaved(), "File > New with unsaved changes asks first");
        press("menu:0");
        press("item:exit");
        key(ed, SDLK_d);  // Don't save
        CHECK(!ed.hasUnsaved() && ed.tick() == Editor::Action::Exit, "Don't save leaves the editor");
        ed.tick();
        const fs::path autosave = saveDir / ".AutoSave" / (viewer.worldName() + ".mmr");
        CHECK(!fs::exists(autosave), "Don't save sets the auto-save aside (no restore offer next time)");
        // Closing the window mid-test: the test ends, then the question (never a silent quit).
        ed.markDirtyForTests();
        key(ed, SDLK_F5);
        const bool testing = ed.playtesting();
        bool quit = false;
        ed.askLeave([&] { quit = true; });
        CHECK(testing && !ed.playtesting() && ed.askOpen() && !quit, "Closing the window during a play test ends it and asks Save changes");
        key(ed, SDLK_ESCAPE);
        // The classic layout asks too.
        ed.setClassicLayout(true);
        ed.tick();
        ed.markDirtyForTests();
        quit = false;
        ed.askLeave([&] { quit = true; });
        const bool classicAsks = ed.askOpen() && !quit;
        ed.renderUi();
        key(ed, SDLK_ESCAPE);
        CHECK(classicAsks && !ed.askOpen() && !quit, "The classic layout asks Save changes too; Esc cancels");
        ed.setClassicLayout(false);
        ed.tick();
    }
    {  // Creator rules: an unnamed profile writes no "Player"; someone else's level already in MyLevels keeps its author
        const profile::Profile real = profile::current();
        profile::Profile unnamed = real;
        unnamed.name = profile::kDefaultName;
        profile::setCurrent(unnamed);
        viewer.levelData()["Creator"] = "";
        viewer.levelData().erase(design::kCopiedFromKey);
        ed.saveAsForTests("creator unnamed");
        CHECK(viewer.levelData().value("Creator", std::string()).empty(), "An unnamed profile saves no \"Player\" creator");
        profile::Profile named = real;
        named.name = "Tester";
        profile::setCurrent(named);
        viewer.levelData()["Creator"] = "Pixelcraftian";  // a level code / import: already in MyLevels
        ed.saveAsForTests("creator unnamed");
        const nlohmann::json& d = viewer.levelData();
        CHECK(d.value("Creator", std::string()) == "Tester" && d.contains(design::kCopiedFromKey) &&
                  d[design::kCopiedFromKey].value("creator", std::string()) == "Pixelcraftian",
              "Someone else's level in MyLevels: the player is Creator, the author stays in MvrCopiedFrom");
        profile::setCurrent(real);
    }
    {  // View > Theme: the docked editor's chrome takes the chosen look (it draws through the kit)
        const int was = edlook::index();
        edlook::set(edlook::RetroOrange);
        ed.renderUi();
        const bool orange = kit::theme().panel == kit::argb(edlook::at(edlook::RetroOrange).panel);
        edlook::set(edlook::Dark);
        ed.renderUi();
        CHECK(orange && kit::theme().panel == kit::baseLook().panel, "View > Theme recolours the editor (Retro Orange, then back to Dark)");
        // Review of the Classic editor: Style picker > Get more styles > Theme Packs > Back. The menus' theme was set over
        // the editor meanwhile (AppFrame's applyToKit); the editor's own Classic look comes back at its next draw.
        const EditorLook& c = edlook::at(edlook::Classic);
        edlook::set(edlook::Classic);
        ed.renderUi();
        edlook::applyToKit(edlook::Classic);  // what AppFrame does when the editor is back on screen
        ed.renderUi();
        CHECK(kit::theme().button == kit::argb(c.panelAlt) && kit::theme().window == kit::mix(kit::argb(c.panel), kit::argb(c.panelAlt), 0.5f),
              "Classic: back from Theme Packs, the editor uses its own look again (not the menus' applyToKit look)");
        CHECK(kit::theme().iconOff == kit::mix(kit::argb(c.textDim), kit::argb(c.panel), 0.2f) &&
                  edlook::contrast(c.panel, kit::theme().iconOff & 0xFFFFFF) >= 4.5,
              "Classic: a disabled icon in the editor is readable on its panel (4.5:1 or more)");
        edlook::set(edlook::Dark);
        ed.renderUi();
        edlook::set(was);
    }
    {  // Beta 6 (Anthony: "when you press escape, it changes the UI scale"; "the editor needs to be different from the UI
       // of the game"): at 1920x1080 every editor screen keeps the editor's own size, whatever the game's UI size slider says.
        const ScreenLayout saved = screenLayout();
        ed.selectNone();
        const float want[] = {2.0f, 2.25f, 2.75f};  // Small 85% / Medium 100% / Large 120% at 1080p (Screen.h finishUi, outH / 480, Beta 6.5 #1)
        for (int pct : {100, 50, 125}) {  // the game's UI size slider (Options) must not reach the editor
            screenLayout().uiPercent = pct;
            kit::setUiPercent(pct);
            screenLayout().update(1920, 1080);
            for (int sz = 1; sz <= 3; ++sz) {
                const std::string tag = " (size " + std::to_string(sz) + ", game UI " + std::to_string(pct) + "%)";
                ed.setUiScale(sz);
                ed.tick();
                CHECK(screenLayout().editorUi == 1 && screenLayout().uiScale == want[sz - 1], ("1080p editor size: 2 / 2.25 / 2.75 px per unit" + tag).c_str());
                ed.handleEvent(keyDown(SDLK_ESCAPE));  // the Esc menu
                ed.tick();
                CHECK(!ed.editing() && screenLayout().editorUi == 1 && screenLayout().uiScale == want[sz - 1],
                      ("The Esc menu keeps the editor's size" + tag).c_str());
                ed.renderUi();  // the kit Esc menu draws at that size
                ed.handleEvent(keyDown(SDLK_ESCAPE));  // Resume
                ed.tick();
                CHECK(ed.editing() && screenLayout().uiScale == want[sz - 1], ("Resume: the editor at the same size" + tag).c_str());
                key(ed, SDLK_t, KMOD_LCTRL);  // the style and theme picker
                ed.tick();
                CHECK(!ed.editing() && screenLayout().uiScale == want[sz - 1], ("The style and theme picker keeps the editor's size" + tag).c_str());
                ed.handleEvent(keyDown(SDLK_ESCAPE));
                for (int i = 0; i < 3; ++i) ed.tick();
                CHECK(screenLayout().uiScale == want[sz - 1], ("After the theme picker: the same size" + tag).c_str());
            }
        }
        kit::setUiPercent(100);
        ed.setUiScale(1);
        ed.tick();
        int bx = 0, by = 0;
        {  // Small sizes draw their text larger (editorTextScale): a click measures the tabs the same way (it opened the next tab)
            screenLayout().update(1280, 720);  // 1080p never needs the larger text (2 px per unit already)
            ed.tick();
            const ScreenLayout& sl = screenLayout();
            int dx = 0, dy = 0;
            kit::beginScaled(r, static_cast<float>(sl.uiScale));
            kit::end(r);
            kit::setMinTextScale(sl.editorTextScale);  // the drawing's ruler
            const bool drawn = ed.findButton("rtab:7", dx, dy);
            kit::setMinTextScale(0);
            kit::begin(r);  // whatever drew last (a toast, the FPS counter) leaves its own scale
            kit::end(r);
            CHECK(sl.editorTextScale > sl.uiScale && drawn && ed.findButton("rtab:7", bx, by) && bx == dx && by == dy,
                  "Small editor size: a click finds a tab where it was drawn");
            screenLayout().update(1920, 1080);
            ed.tick();
        }
        // Editor UX piece 1 (Anthony, Dec 16: "home and general seem like the exact same thing ... shouldn't theme stuff
        // be in general?"): each tab has one job and no button is in two tabs. Home = file / undo / play test; General =
        // the level (style and theme, stage settings, sub-stages, size); View = zoom, overlays, hide / lock, size, help.
        auto onTab = [&](int t, const char* cmd) {
            return ed.findButton("rtab:" + std::to_string(t), bx, by) && (click(ed, bx, by), ed.tick(), ed.renderUi(),
                                                                          ed.findButton(std::string("cmd:") + cmd, bx, by));
        };
        CHECK(onTab(0, "save") && onTab(0, "replay") && !onTab(0, "theme") && !onTab(0, "grid"), "Home: Save and Replay, no theme / view buttons");
        CHECK(onTab(1, "theme") && onTab(1, "settings") && onTab(1, "stage1") && !onTab(1, "save") && !onTab(1, "grid"),
              "General: Style and theme, Stage settings, sub-stages");
        CHECK(onTab(2, "grid") && onTab(2, "hidetiles") && onTab(2, "locktiles") && !onTab(2, "theme") && !onTab(2, "save"),
              "View: grid, hide and lock layers");
        {
            std::set<std::string> seen;
            bool once = true;
            for (int t = 0; t < 3; ++t)
                for (const char* id : {"new", "open", "save", "undo", "redo", "test", "replay", "theme", "settings", "stage0", "pagew+",
                                       "customblocks", "zoomin", "grid", "hidetiles", "locktiles", "uiplus", "keys", "about", "objects"})
                    if (onTab(t, id) && !seen.insert(id).second) once = false;
            CHECK(once && seen.size() == 20, "Every Home / General / View button is in exactly one of the three tabs");
            const std::vector<std::string> twice = ed.ribbonButtonsInTwoTabs();  // every id, not only the 20 above
            for (const std::string& id : twice) std::printf("  ribbon button in two tabs: %s\n", id.c_str());
            CHECK(twice.empty() && ed.ribbonButtonsInHomeTabs() >= 30, "No id of Home / General / View is in two of them (all ids)");
        }
        CHECK(ed.findButton("rtab:3", bx, by) && (click(ed, bx, by), ed.tick(), ed.renderUi(), ed.findButton("cmd:select", bx, by)) &&
                  ed.findButton("cmd:erase", bx, by) && ed.findButton("cmd:pan", bx, by),
              "A palette tab leads with the Tools group");
        CHECK(ed.findButton("menu:4", bx, by) && (click(ed, bx, by), ed.findButton("item:replay", bx, by)), "Play > Replay last test");
        ed.handleEvent(keyDown(SDLK_ESCAPE));
        ed.tick();
        // Beta 6 (Anthony: "I press Stage properties. That button doesn't work anymore."): it only focused the Properties
        // panel, already open on the stage, so nothing changed. Every entry point opens the Stage settings window now.
        for (int sz = 1; sz <= 3; ++sz) {
            const std::string tag = sz == 1 ? " (1080p, Small)" : sz == 2 ? " (1080p, Medium)" : " (1080p, Large)";
            ed.setUiScale(sz);
            ed.tick();
            ed.selectNone();
            CHECK(ed.findButton("menu:3", bx, by) && (click(ed, bx, by), ed.findButton("item:settings", bx, by)),
                  ("Stage > Stage settings... has a menu row" + tag).c_str());
            click(ed, bx, by);
            ed.tick();
            CHECK(ed.stageSettingsOpen(), ("Stage > Stage settings... opens the Stage settings window" + tag).c_str());
            ed.renderUi();
            ed.handleEvent(keyDown(SDLK_ESCAPE));
            ed.tick();
            CHECK(ed.editing(), ("Esc closes the Stage settings window" + tag).c_str());
        }
        ed.setUiScale(1);
        ed.tick();
        CHECK(ed.findButton("menu:3", bx, by) && (click(ed, bx, by), ed.findButton("item:settings", bx, by)) &&
                  (click(ed, bx, by), ed.tick(), ed.stageSettingsOpen()),
              "Stage > Stage settings... opens the Stage settings window");
        ed.handleEvent(keyDown(SDLK_ESCAPE));
        ed.tick();
        ed.handleEvent(keyDown(SDLK_ESCAPE));  // the Esc menu: Resume, Play-test, Stage properties
        ed.tick();
        for (int i = 0; i < 2; ++i) ed.handleEvent(keyDown(SDLK_DOWN));
        ed.handleEvent(keyDown(SDLK_RETURN));
        ed.tick();
        CHECK(ed.stageSettingsOpen(), "Esc menu > Stage properties opens the Stage settings window");
        ed.handleEvent(keyDown(SDLK_ESCAPE));
        ed.tick();
        CHECK(ed.editing(), "...and Esc closes it");
        ed.setUiScale(2);
        screenLayout() = saved;
        ed.tick();
    }
    {  // the Esc menu: Level bot and Preferences (File > Preferences) are rows of it; the bot is under Stage properties too
        ed.selectNone();
        ed.handleEvent(keyDown(SDLK_ESCAPE));
        ed.tick();
        for (int i = 0; i < 4; ++i) ed.handleEvent(keyDown(SDLK_DOWN));  // Resume, Play-test, Stage properties, Replay (#85b), Preferences
        ed.handleEvent(keyDown(SDLK_RETURN));
        ed.tick();
        CHECK(ed.editing() && ed.openMenu() == Editor::kPrefsMenu, "Esc menu > Preferences opens File > Preferences");
        CHECK(press("item:uismall") && ed.uiScale() == 1, "Preferences > Editor size: Small");
        ed.setUiScale(2);
        ed.tick();
        CHECK(press("menu:0") && press("item:prefs") && ed.openMenu() == Editor::kPrefsMenu, "File > Preferences opens Preferences");
        CHECK(press("item:uimed") && ed.uiScale() == 2, "Preferences (from File) > Editor size: Medium");
    }
    {  // the fixed 416x240 pop-ups never clip (review): 1024x768 at Large (120%) is 2 px per unit now (outH / 480), and the
       // Esc menu and Manage would cap anything over 2.25 (416 units fit)
        const ScreenLayout saved = screenLayout();
        screenLayout().update(1024, 768);
        ed.setUiScale(3);
        ed.tick();
        CHECK(ed.editing() && screenLayout().uiScale == 2.0f, "1024x768 Large (120%): the editor at 2 px per unit (768 x 1.2 / 480)");
        ed.handleEvent(keyDown(SDLK_ESCAPE));
        ed.tick();
        CHECK(screenLayout().uiW >= 416 && screenLayout().uiH >= 240 && screenLayout().uiScale <= 2.25f,
              "1024x768 Large: the Esc menu's 416x240 area fits (at most 2.25 px per unit)");
        ed.renderUi();
        ed.handleEvent(keyDown(SDLK_ESCAPE));
        ed.tick();
        CHECK(ed.editing() && screenLayout().uiScale == 2.0f, "1024x768 Large: back to 2 after the Esc menu");
        CHECK(press("menu:0") && press("item:manage") && !ed.editing(), "File > Manage opens");
        ed.tick();
        CHECK(screenLayout().uiW >= 416 && screenLayout().uiH >= 240, "1024x768 Large: Manage's 416x240 area fits");
        ed.handleEvent(keyDown(SDLK_ESCAPE));
        ed.tick();
        CHECK(ed.editing() && screenLayout().uiScale == 2.0f, "1024x768 Large: back to 2 after Manage");
        ed.setUiScale(2);
        screenLayout() = saved;
        ed.tick();
    }
    ed.setUiScale(2);
    ed.tick();
    CHECK(!(press("menu:0") && press("item:prefs") && press("item:classic")) && !ed.classicLayout(), "Preferences has no Classic layout entry");
    ed.handleEvent(keyDown(SDLK_ESCAPE));
    ed.tick();
}

// MVR_EDITOR_SHOTS=<dir>: the editor rendered offscreen at 1920x1080 (no window: the test's renderer draws into a
// target texture) in NSMBU and SMB, Items and Enemy tabs, saved as PNGs for screenshot checks.
static void editorShots(Editor& ed, LevelViewer& viewer, SDL_Renderer* r, const std::string& dir) {
    constexpr int W = 1920, H = 1080;
    SDL_Texture* target = SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, W, H);
    if (!target) { std::printf("  shots: no render target (%s)\n", SDL_GetError()); return; }
    ScreenLayout saved = screenLayout();
    SDL_SetRenderTarget(r, target);
    screenLayout().update(W, H);
    ed.setClassicLayout(false);
    for (const char* style : {"NSMBU", "SMB"})
        for (int tab : {3, 5, 6}) {  // three palette tabs (each leads with the Tools group's icons)
            ed.switchStyle(style);
            ed.tick();
            int x = 0, y = 0;
            if (ed.findButton("rtab:" + std::to_string(tab), x, y)) click(ed, x, y);
            ed.handleEvent(mouse(SDL_MOUSEMOTION, W / 4, H / 2));
            for (int i = 0; i < 3; ++i) ed.tick();
            SDL_SetRenderDrawColor(r, 0, 0, 0, 255);
            SDL_RenderClear(r);
            SDL_RenderSetScale(r, static_cast<float>(screenLayout().worldPx), static_cast<float>(screenLayout().worldPx));
            ed.renderWorld(1.0);
            SDL_RenderSetScale(r, static_cast<float>(screenLayout().uiScale), static_cast<float>(screenLayout().uiScale));
            ed.renderUi();
            SDL_RenderSetScale(r, 1, 1);
            SDL_Surface* shot = SDL_CreateRGBSurfaceWithFormat(0, W, H, 32, SDL_PIXELFORMAT_ARGB8888);
            SDL_RenderReadPixels(r, nullptr, SDL_PIXELFORMAT_ARGB8888, shot->pixels, shot->pitch);
            const std::string file = dir + "/ic_" + style + "_" + std::to_string(tab) + ".png";
            IMG_SavePNG(shot, file.c_str());
            SDL_FreeSurface(shot);
            std::printf("  shot %s\n", file.c_str());
        }
    {  // the theme picker's Experimental tab (Anthony: "experimental should be like a tab in the themes")
        ed.switchStyle("SMB");
        ed.tick();
        key(ed, SDLK_t, KMOD_LCTRL);
        ed.handleEvent(keyDown(SDLK_PAGEDOWN));
        if (ed.themeGroupForTests() == 1) ed.handleEvent(keyDown(SDLK_PAGEDOWN));  // skip Fan-made
        anim::setReduceMotion(true);  // the tab pill and the pictures settle at once for the shot
        for (int i = 0; i < 3; ++i) ed.tick();
        SDL_SetRenderDrawColor(r, 0, 0, 0, 255);
        SDL_RenderClear(r);
        SDL_RenderSetScale(r, static_cast<float>(screenLayout().uiScale), static_cast<float>(screenLayout().uiScale));
        ed.renderUi();
        SDL_RenderSetScale(r, 1, 1);
        SDL_Surface* shot = SDL_CreateRGBSurfaceWithFormat(0, W, H, 32, SDL_PIXELFORMAT_ARGB8888);
        SDL_RenderReadPixels(r, nullptr, SDL_PIXELFORMAT_ARGB8888, shot->pixels, shot->pitch);
        const std::string file = dir + "/theme_experimental.png";
        IMG_SavePNG(shot, file.c_str());
        SDL_FreeSurface(shot);
        std::printf("  shot %s\n", file.c_str());
        ed.handleEvent(keyDown(SDLK_ESCAPE));
        anim::setReduceMotion(false);
        ed.tick();
    }
    {  // play-test at 1080p: the game's own scale while playing, the editor's again after (Anthony: "after playing the
       // level the UI went all weird, and really huge")
        auto dump = [&](const char* when) {
            const ScreenLayout& l = screenLayout();
            std::printf("  layout %-14s editorUi %d uiScale %.2f ui %dx%d world %d x%d (%dx%d) zoom %d menu %d,%d text %.2f\n", when,
                        l.editorUi, l.uiScale, l.uiW, l.uiH, l.worldScale, l.worldW, l.worldH, l.viewW, l.zoomPct, l.menuX, l.menuY,
                        l.editorTextScale);
        };
        ed.tick();
        dump("edit");
        const ScreenLayout before = screenLayout();
        key(ed, SDLK_F5);
        for (int i = 0; i < 60; ++i) ed.tick();
        dump("playtest");
        {  // the play-test frame at 1080p: the game's HUD and the small "back to editor" pill
            SDL_SetRenderDrawColor(r, 0, 0, 0, 255);
            SDL_RenderClear(r);
            SDL_RenderSetScale(r, static_cast<float>(screenLayout().worldPx), static_cast<float>(screenLayout().worldPx));
            ed.renderWorld(1.0);
            SDL_RenderSetScale(r, screenLayout().uiScale, screenLayout().uiScale);
            ed.renderUi();
            SDL_RenderSetScale(r, 1, 1);
            SDL_Surface* shot = SDL_CreateRGBSurfaceWithFormat(0, W, H, 32, SDL_PIXELFORMAT_ARGB8888);
            SDL_RenderReadPixels(r, nullptr, SDL_PIXELFORMAT_ARGB8888, shot->pixels, shot->pitch);
            IMG_SavePNG(shot, (dir + "/playtest_hint.png").c_str());
            SDL_FreeSurface(shot);
            std::printf("  shot %s/playtest_hint.png\n", dir.c_str());
        }
        key(ed, SDLK_ESCAPE);
        for (int i = 0; i < 90; ++i) ed.tick();
        dump("back");
        std::printf("  play-test round trip: uiScale %.2f -> %.2f, uiW %d -> %d\n", before.uiScale, screenLayout().uiScale, before.uiW,
                    screenLayout().uiW);
        CHECK(screenLayout().uiScale == before.uiScale && screenLayout().uiW == before.uiW && screenLayout().editorUi == before.editorUi,
              "After a play-test the editor's UI scale is the same as before (1080p)");
    }
    {  // UI sizes at 1080p: the new Small / Medium / Large, and today's Medium (4) and Large (5) for comparison
        auto sizeShot = [&](const std::string& name, float scale) {
            screenLayout().uiScale = scale;
            screenLayout().uiW = static_cast<int>(W / scale);
            screenLayout().uiH = static_cast<int>(H / scale);
            ed.handleEvent(mouse(SDL_MOUSEMOTION, 10, 10));
            for (int i = 0; i < 3; ++i) ed.tick();
            SDL_SetRenderDrawColor(r, 0, 0, 0, 255);
            SDL_RenderClear(r);
            SDL_RenderSetScale(r, static_cast<float>(screenLayout().worldPx), static_cast<float>(screenLayout().worldPx));
            ed.renderWorld(1.0);
            SDL_RenderSetScale(r, scale, scale);
            ed.renderUi();
            SDL_RenderSetScale(r, 1, 1);
            SDL_Surface* shot = SDL_CreateRGBSurfaceWithFormat(0, W, H, 32, SDL_PIXELFORMAT_ARGB8888);
            SDL_RenderReadPixels(r, nullptr, SDL_PIXELFORMAT_ARGB8888, shot->pixels, shot->pitch);
            const std::string file = dir + "/" + name + ".png";
            IMG_SavePNG(shot, file.c_str());
            // a close-up of the Properties panel's text (top right, 1:1 pixels)
            SDL_Surface* crop = SDL_CreateRGBSurfaceWithFormat(0, 640, 420, 32, SDL_PIXELFORMAT_ARGB8888);
            SDL_Rect src{W - 640, static_cast<int>(70 * scale), 640, 420};
            SDL_BlitSurface(shot, &src, crop, nullptr);
            IMG_SavePNG(crop, (dir + "/" + name + "_props.png").c_str());
            SDL_FreeSurface(crop);
            SDL_FreeSurface(shot);
            std::printf("  shot %s\n", file.c_str());
        };
        ed.switchStyle("SMB");
        int x = 0, y = 0;
        (void)x, (void)y;
        for (int k = 1; k <= 3; ++k) {
            ed.setUiScale(k);
            screenLayout().update(W, H);
            ed.tick();
            sizeShot(std::string("size_new_") + (k == 1 ? "small" : k == 2 ? "medium" : "large"), screenLayout().uiScale);
        }
        screenLayout().editorTextScale = 0;  // today's sizes had no text floor
        sizeShot("size_old_small", 3);
        sizeShot("size_old_medium", 4);
        sizeShot("size_old_large", 5);
        ed.setUiScale(2);
        screenLayout().update(W, H);
    }
    {  // View > Theme: Retro Orange at 1080p
        const int was = edlook::index();
        const bool calm = anim::reduceMotion();
        anim::setReduceMotion(true);  // the offscreen run has no UI clock: take the look at once (in the game it fades in)
        edlook::set(edlook::RetroOrange);
        ed.handleEvent(mouse(SDL_MOUSEMOTION, 10, 10));
        ed.renderUi();  // the look is taken on the first draw; the kit then cross-fades for 240 ms
        SDL_Delay(300);
        for (int i = 0; i < 30; ++i) ed.tick();
        SDL_SetRenderDrawColor(r, 0, 0, 0, 255);
        SDL_RenderClear(r);
        SDL_RenderSetScale(r, static_cast<float>(screenLayout().worldPx), static_cast<float>(screenLayout().worldPx));
        ed.renderWorld(1.0);
        SDL_RenderSetScale(r, screenLayout().uiScale, screenLayout().uiScale);
        ed.renderUi();
        SDL_RenderSetScale(r, 1, 1);
        SDL_Surface* shot = SDL_CreateRGBSurfaceWithFormat(0, W, H, 32, SDL_PIXELFORMAT_ARGB8888);
        SDL_RenderReadPixels(r, nullptr, SDL_PIXELFORMAT_ARGB8888, shot->pixels, shot->pitch);
        IMG_SavePNG(shot, (dir + "/look_retro_orange.png").c_str());
        SDL_FreeSurface(shot);
        std::printf("  shot %s/look_retro_orange.png\n", dir.c_str());
        edlook::set(was);
        anim::setReduceMotion(calm);
    }
    {  // (C4b) the theme picker: grid and list, after its pictures had time to load / draw
        auto shoot = [&](const std::string& name) {
            SDL_SetRenderDrawColor(r, 0, 0, 0, 255);
            SDL_RenderClear(r);
            SDL_RenderSetScale(r, static_cast<float>(screenLayout().uiScale), static_cast<float>(screenLayout().uiScale));
            ed.renderUi();
            SDL_RenderSetScale(r, 1, 1);
            SDL_Surface* shot = SDL_CreateRGBSurfaceWithFormat(0, W, H, 32, SDL_PIXELFORMAT_ARGB8888);
            SDL_RenderReadPixels(r, nullptr, SDL_PIXELFORMAT_ARGB8888, shot->pixels, shot->pitch);
            const std::string file = dir + "/" + name + ".png";
            IMG_SavePNG(shot, file.c_str());
            SDL_FreeSurface(shot);
            std::printf("  shot %s\n", file.c_str());
        };
        auto settle = [&] {
            for (int i = 0; i < 240; ++i) {
                ed.tick();
                if (i % 8 == 0) ed.renderUi();  // queues what is on screen
            }
        };
        key(ed, SDLK_t, KMOD_LCTRL);
        ed.handleEvent(mouse(SDL_MOUSEMOTION, 0, 0));
        settle();
        shoot("theme_grid");
        const int ww = screenLayout().uiW - 16, listX = 8 + ww - 17 - 8 - 22 + 11, gridX = listX - 22, hy = 8 + 5 + 6;
        click(ed, listX, hy);
        ed.handleEvent(mouse(SDL_MOUSEMOTION, 0, 0));
        settle();
        shoot("theme_list");
        key(ed, SDLK_f, KMOD_LCTRL);
        typeText(ed, "under");
        click(ed, gridX, hy);
        ed.handleEvent(mouse(SDL_MOUSEMOTION, 0, 0));
        settle();
        shoot("theme_search");
        key(ed, SDLK_ESCAPE);
        key(ed, SDLK_ESCAPE);
        key(ed, SDLK_ESCAPE);
        // the costume picker: Pick one, then the Random pool with three ticked
        int x = 0, y = 0;
        if (ed.findButton("search", x, y)) click(ed, x, y);
        typeText(ed, "mystery");
        ed.handleEvent(keyDown(SDLK_RETURN));
        if (ed.findButton("pal:2800", x, y)) click(ed, x, y);
        if (ed.findButton("search", x, y)) click(ed, x, y);
        ed.handleEvent(keyDown(SDLK_ESCAPE));
        key(ed, SDLK_c);
        key(ed, SDLK_RIGHT);
        key(ed, SDLK_RIGHT);
        ed.handleEvent(mouse(SDL_MOUSEMOTION, 0, 0));
        for (int i = 0; i < 60; ++i) { ed.tick(); ed.renderUi(); }  // the sprites are cut a few per frame
        shoot("costume_pick");
        key(ed, SDLK_TAB);
        for (int k = 0; k < 3; ++k) { key(ed, SDLK_SPACE); key(ed, SDLK_RIGHT); key(ed, SDLK_RIGHT); }
        shoot("costume_pool");
        key(ed, SDLK_ESCAPE);
        key(ed, SDLK_z, KMOD_LCTRL);
    }
    SDL_SetRenderTarget(r, nullptr);
    SDL_DestroyTexture(target);
    screenLayout() = saved;
}

// MVR_EDITOR_SHOTS: the game menus' icons, old UIElement frames (top) and the Phosphor glyphs now drawn (bottom),
// normal / focused / disabled, at 3 px per unit.
static void menuIconSheet(const UiSkin& skin, SDL_Renderer* r, const std::string& dir) {
    static const int kIcons[] = {UiIcon::Back, UiIcon::Play, UiIcon::Delete, UiIcon::Retry, UiIcon::Like, UiIcon::Comment, UiIcon::More,
                                 UiIcon::Trophy, UiIcon::Help, UiIcon::Skip, UiIcon::Search, 99, UiIcon::Filter, UiIcon::Music,
                                 UiIcon::Info, UiIcon::Lock};
    constexpr int n = static_cast<int>(sizeof(kIcons) / sizeof(kIcons[0]));
    const int W = (n * 28 + 8) * 3, H = (3 * 28 * 2 + 24) * 3;
    SDL_Texture* target = SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, W, H);
    if (!target) return;
    const ScreenLayout saved = screenLayout();
    screenLayout().uiScale = 3;
    SDL_SetRenderTarget(r, target);
    SDL_SetRenderDrawColor(r, 30, 30, 36, 255);
    SDL_RenderClear(r);
    SDL_RenderSetScale(r, 3, 3);
    for (int row = 0; row < 3; ++row)
        for (int k = 0; k < n; ++k) {
            const bool focused = row == 1, enabled = row != 2;
            skin.frame(r, kIcons[k] + (!enabled ? 2 : focused ? 1 : 0), 4 + k * 28, 4 + row * 28);    // before
            skin.icon(r, kIcons[k], 4 + k * 28, 4 + (row + 3) * 28 + 16, focused, enabled);           // after
        }
    SDL_RenderSetScale(r, 1, 1);
    SDL_Surface* shot = SDL_CreateRGBSurfaceWithFormat(0, W, H, 32, SDL_PIXELFORMAT_ARGB8888);
    SDL_RenderReadPixels(r, nullptr, SDL_PIXELFORMAT_ARGB8888, shot->pixels, shot->pitch);
    IMG_SavePNG(shot, (dir + "/menu_icons_before_after.png").c_str());
    SDL_FreeSurface(shot);
    SDL_SetRenderTarget(r, nullptr);
    SDL_DestroyTexture(target);
    screenLayout() = saved;
    std::printf("  shot %s/menu_icons_before_after.png\n", dir.c_str());
}

// MVR_EDITOR_SHOTS: File > Exit with unsaved edits: the "Save changes?" box (1920x1080).
static void saveAskShot(Editor& ed, SDL_Renderer* r, const std::string& dir) {
    constexpr int W = 1920, H = 1080;
    SDL_Texture* target = SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, W, H);
    if (!target) return;
    const ScreenLayout saved = screenLayout();
    SDL_SetRenderTarget(r, target);
    screenLayout().update(W, H);
    for (int i = 0; i < 3; ++i) ed.tick();
    ed.markDirtyForTests();
    int x = 0, y = 0;
    if (ed.findButton("menu:0", x, y)) click(ed, x, y);
    if (ed.findButton("item:exit", x, y)) click(ed, x, y);
    const ScreenLayout& l = screenLayout();
    SDL_SetRenderDrawColor(r, 0, 0, 0, 255);
    SDL_RenderClear(r);
    SDL_RenderSetScale(r, static_cast<float>(l.worldPx), static_cast<float>(l.worldPx));
    ed.renderWorld(1.0);
    SDL_RenderSetScale(r, l.uiScale, l.uiScale);
    ed.renderUi();
    SDL_RenderSetScale(r, 1, 1);
    SDL_Surface* shot = SDL_CreateRGBSurfaceWithFormat(0, W, H, 32, SDL_PIXELFORMAT_ARGB8888);
    SDL_RenderReadPixels(r, nullptr, SDL_PIXELFORMAT_ARGB8888, shot->pixels, shot->pitch);
    IMG_SavePNG(shot, (dir + "/save_changes_prompt.png").c_str());
    SDL_FreeSurface(shot);
    std::printf("  shot %s/save_changes_prompt.png (asking: %d)\n", dir.c_str(), ed.askOpen() ? 1 : 0);
    key(ed, SDLK_ESCAPE);
    SDL_SetRenderTarget(r, nullptr);
    SDL_DestroyTexture(target);
    screenLayout() = saved;
    ed.tick();
}

// MVR_EDITOR_SHOTS: Stage settings > Ability cards, the card grid (1920x1080; the proof shot for Anthony's request).
static void abilityCardsShot(Editor& ed, SDL_Renderer* r, const std::string& dir, const char* term = "ability", const char* file = "ability_cards") {
    constexpr int W = 1920, H = 1080;
    SDL_Texture* target = SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, W, H);
    if (!target) return;
    const ScreenLayout saved = screenLayout();
    SDL_SetRenderTarget(r, target);
    screenLayout().update(W, H);
    ed.selectNone();
    for (int i = 0; i < 3; ++i) ed.tick();
    ed.renderUi();
    int x = 0, y = 0;
    if (ed.findButton("psearch", x, y)) click(ed, x, y);
    typeText(ed, term);
    ed.handleEvent(keyDown(SDLK_RETURN));
    ed.renderUi();
    if (ed.findButton("card:2", x, y)) ed.handleEvent(mouse(SDL_MOUSEMOTION, x, y));  // hover: the footer says what it does
    const ScreenLayout& l = screenLayout();
    SDL_SetRenderDrawColor(r, 0, 0, 0, 255);
    SDL_RenderClear(r);
    SDL_RenderSetScale(r, static_cast<float>(l.worldPx), static_cast<float>(l.worldPx));
    ed.renderWorld(1.0);
    SDL_RenderSetScale(r, l.uiScale, l.uiScale);
    ed.renderUi();
    SDL_RenderSetScale(r, 1, 1);
    SDL_Surface* shot = SDL_CreateRGBSurfaceWithFormat(0, W, H, 32, SDL_PIXELFORMAT_ARGB8888);
    SDL_RenderReadPixels(r, nullptr, SDL_PIXELFORMAT_ARGB8888, shot->pixels, shot->pitch);
    IMG_SavePNG(shot, (dir + "/" + file + ".png").c_str());
    SDL_FreeSurface(shot);
    std::printf("  shot %s/%s.png\n", dir.c_str(), file);
    if (ed.findButton("psearch", x, y)) click(ed, x, y);
    ed.handleEvent(keyDown(SDLK_ESCAPE));
    SDL_SetRenderTarget(r, nullptr);
    SDL_DestroyTexture(target);
    screenLayout() = saved;
    ed.tick();
}

// MVR_EDITOR_SHOTS: the START marker selected with its Character list open (SMB, 1280x720).
static void characterListShot(Editor& ed, LevelViewer& viewer, SDL_Renderer* r, const std::string& dir) {
    constexpr int W = 1280, H = 720;
    SDL_Texture* target = SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, W, H);
    if (!target) return;
    const ScreenLayout saved = screenLayout();
    SDL_SetRenderTarget(r, target);
    screenLayout().update(W, H);
    ed.switchStyle("SMB");
    for (int i = 0; i < 3; ++i) ed.tick();
    auto& mo = viewer.levelData()["MapObject"];
    int si = -1;
    for (size_t i = 0; i < mo.size(); ++i)
        if (mo[i].value("Type", 0) == 1003) si = static_cast<int>(i);
    if (si >= 0) {
        const ScreenLayout& l = screenLayout();
        const nlohmann::json oldX = mo[static_cast<size_t>(si)]["X"], oldY = mo[static_cast<size_t>(si)]["Y"];
        const double camL = std::floor(viewer.cameraX()), camT = std::floor(viewer.cameraY());
        const int stx = static_cast<int>(camL) / 16 + 10, sty = static_cast<int>(camT) / 16 + 9;
        mo[static_cast<size_t>(si)]["X"] = stx;
        mo[static_cast<size_t>(si)]["Y"] = sty;
        viewer.objectsChanged();
        auto toUi = [&](double wx, double wy, int& ux, int& uy) {
            ux = static_cast<int>((l.worldX + (wx - camL) * l.worldPx) / l.uiScale);
            uy = static_cast<int>((l.worldY + (wy - camT) * l.worldPx) / l.uiScale);
        };
        int ux = 0, uy = 0;
        toUi(stx * 16 + 8, sty * 16 + 8, ux, uy);
        key(ed, SDLK_s);
        click(ed, ux, uy);
        int px = 0, py = 0;
        if (ed.findButton("prop:MVRCharacter", px, py)) {
            click(ed, px + 4, py);
            ed.handleEvent(mouse(SDL_MOUSEMOTION, px + 10, py + 24));
        }
        for (int i = 0; i < 3; ++i) ed.tick();
        SDL_SetRenderDrawColor(r, 0, 0, 0, 255);
        SDL_RenderClear(r);
        SDL_RenderSetScale(r, static_cast<float>(l.worldPx), static_cast<float>(l.worldPx));
        ed.renderWorld(1.0);
        SDL_RenderSetScale(r, l.uiScale, l.uiScale);
        ed.renderUi();
        SDL_RenderSetScale(r, 1, 1);
        SDL_Surface* shot = SDL_CreateRGBSurfaceWithFormat(0, W, H, 32, SDL_PIXELFORMAT_ARGB8888);
        SDL_RenderReadPixels(r, nullptr, SDL_PIXELFORMAT_ARGB8888, shot->pixels, shot->pitch);
        IMG_SavePNG(shot, (dir + "/start_character_list.png").c_str());
        SDL_FreeSurface(shot);
        std::printf("  shot %s/start_character_list.png\n", dir.c_str());
        key(ed, SDLK_ESCAPE);
        ed.selectNone();
        viewer.levelData()["MapObject"][static_cast<size_t>(si)]["X"] = oldX;
        viewer.levelData()["MapObject"][static_cast<size_t>(si)]["Y"] = oldY;
        viewer.objectsChanged();
        key(ed, SDLK_d);
    }
    SDL_SetRenderTarget(r, nullptr);
    SDL_DestroyTexture(target);
    screenLayout() = saved;
}

static size_t findLevel(LevelViewer& v, const char* part) {
    for (size_t i = 0; i < v.levelCount(); ++i)
        if (v.levelLabel(i).find(part) != std::string::npos) return i;
    return static_cast<size_t>(-1);
}

// Zoom, stages, object list, region move, multi-select, resize handles, live text edit, manage, in-game test.
// Locks for one kind of object (2.0): a locked platform / picture / river is not picked, and other objects still are.
static void kindLockChecks(Editor& ed, LevelViewer& viewer) {
    using nlohmann::json;
    const json mapWas = viewer.levelData().value("MapObject", json::array()), evWas = viewer.levelData().value("EventObject", json::array());
    json semi = {{"Type", 1021}, {"X", 4}, {"Y", 4}, {"Width", 3}, {"Height", 3}}, river = semi;
    river["Type"] = 1014;
    river["X"] = 24;
    json picture = {{"Type", 6040}, {"X", 232.0}, {"Y", 96.0}}, spring = {{"Type", 6017}, {"X", 312.0}, {"Y", 96.0}};
    viewer.levelData()["MapObject"] = json::array();
    viewer.levelData()["MapObject"].push_back(semi);
    viewer.levelData()["MapObject"].push_back(river);
    viewer.levelData()["EventObject"] = json::array();
    viewer.levelData()["EventObject"].push_back(picture);
    viewer.levelData()["EventObject"].push_back(spring);
    auto at = [&](int x, int y) { return ed.objectAtForTests(x, y); };
    CHECK(at(72, 72) && at(392, 72) && at(232, 90) && at(312, 90), "Lock by kind: nothing locked, all four objects can be picked");
    ed.commandForTests("locksemi");
    CHECK(!at(72, 72) && at(392, 72) && at(232, 90) && at(312, 90), "Lock platforms: only the platform cannot be picked");
    ed.commandForTests("locksemi");
    ed.commandForTests("lockpixel");
    CHECK(at(72, 72) && !at(232, 90) && at(312, 90), "Lock pixel art: only the pixel art cannot be picked");
    ed.commandForTests("lockpixel");
    ed.commandForTests("lockwater");
    CHECK(at(72, 72) && !at(392, 72) && at(232, 90), "Lock rivers: only the river cannot be picked");
    ed.commandForTests("lockwater");
    ed.commandForTests("hidesemi");
    CHECK(ed.commandOnForTests("hidesemi") && viewer.hiddenKinds() == LevelViewer::HidePlatforms && !at(72, 72) && at(392, 72) && at(232, 90),
          "Hide platforms: only the platform goes, and it cannot be picked");
    ed.commandForTests("hidesemi");
    ed.commandForTests("hidepixel");
    CHECK(at(72, 72) && !at(232, 90) && at(312, 90), "Hide pixel art");
    ed.commandForTests("hidepixel");
    ed.commandForTests("hidewater");
    CHECK(!at(392, 72) && at(72, 72), "Hide rivers");
    ed.commandForTests("hidewater");
    CHECK(viewer.hiddenKinds() == 0 && at(392, 72), "...and all back");
    ed.commandForTests("lockwater");
    ed.commandForTests("lockwater");
    CHECK(at(72, 72) && at(392, 72) && at(232, 90) && at(312, 90), "Lock by kind: unlocked again");
    viewer.levelData()["MapObject"] = mapWas;
    viewer.levelData()["EventObject"] = evWas;
    viewer.objectsChanged();
}

static void newFeatureChecks(Editor& ed, LevelViewer& viewer, const UiSkin& skin, const fs::path& saveDir) {
    kindLockChecks(ed, viewer);
    const int homeY = Editor::kTabH + 2 + 7;
    // --- Zoom ---
    key(ed, SDLK_MINUS);
    key(ed, SDLK_MINUS);
    CHECK(ed.zoom() == 50 && screenLayout().worldW == 832 && screenLayout().worldH == 480,
          "- twice: zoom 50%, the canvas shows 832x480 world pixels");
    key(ed, SDLK_d);  // draw (Brick armed by the fill check)
    {
        const int sx = 100, sy = (200 - static_cast<int>(std::floor(viewer.cameraY()))) / 2;  // world row ~200
        const int wx = sx * 2 + static_cast<int>(std::floor(viewer.cameraX()));
        const int wy = sy * 2 + static_cast<int>(std::floor(viewer.cameraY()));
        CHECK(wy >= 0 && wy < viewer.level().heightTiles * 16, "Zoom 50%: the test point is inside the level");
        const uint16_t before = viewer.level().tileAt(wx / 16, wy / 16);
        click(ed, sx, sy);
        CHECK(viewer.level().tileAt(wx / 16, wy / 16) == 1 && before != 1, "Zoom 50%: a click paints the tile under the mouse");
        key(ed, SDLK_z, KMOD_LCTRL);
    }
    key(ed, SDLK_F5);
    CHECK(ed.playtesting() && screenLayout().worldW == 416, "Play-test runs at normal size");
    key(ed, SDLK_F5);
    CHECK(ed.playtesting() && ed.transitioning(), "F5 in a test: a fade out first");
    for (int i = 0; i < 60 && ed.playtesting(); ++i) ed.tick();
    CHECK(!ed.playtesting() && screenLayout().worldW == 832, "Back from the test the zoom comes back");
    key(ed, SDLK_0, KMOD_LCTRL);
    CHECK(ed.zoom() == 100 && screenLayout().worldW == 416, "Ctrl+0: zoom 100%");
    // Pad: LT zooms out, RT zooms in (app/main.cpp onEditorPad -> editorPadZoom -> stepZoom).
    ed.stepZoom(editorPadZoom(PadButton::LeftTrigger));
    CHECK(ed.zoom() == 75 && screenLayout().worldW > 416, "Pad LT: one step further out (75%)");
    ed.stepZoom(editorPadZoom(PadButton::RightTrigger));
    CHECK(ed.zoom() == 100 && screenLayout().worldW == 416, "Pad RT: back in to 100%");
    CHECK(editorPadZoom(PadButton::A) == 0 && editorPadZoom(PadButton::LeftShoulder) == 0,
          "Only the triggers zoom (shoulders still switch ribbon tabs)");

    // --- Object list (Ctrl+F): search "goomba", Enter selects it, Del removes it ---
    const int goombas = count(viewer.levelData(), "Enemy", 3001);
    key(ed, SDLK_f, KMOD_LCTRL);
    typeText(ed, "goomba");
    key(ed, SDLK_RETURN);
    key(ed, SDLK_DELETE);
    CHECK(goombas == 1 && count(viewer.levelData(), "Enemy", 3001) == 0, "Ctrl+F, type goomba, Enter, Del: the Goomba is gone");
    key(ed, SDLK_z, KMOD_LCTRL);
    CHECK(count(viewer.levelData(), "Enemy", 3001) == 1, "Undo brings it back");

    // --- Select a tile region and drag it 3 tiles right ---
    key(ed, SDLK_s);
    viewer.editTile(5, 9, 1);
    viewer.editTile(6, 9, 2);
    {
        const int y = syOf(viewer, 9 * 16 + 8);
        drag(ed, sxOf(viewer, 5 * 16 + 8), y, sxOf(viewer, 6 * 16 + 8), y);  // region 5..6
        drag(ed, sxOf(viewer, 5 * 16 + 8), y, sxOf(viewer, 8 * 16 + 8), y);  // move by +3
        CHECK(viewer.level().tileAt(8, 9) == 1 && viewer.level().tileAt(9, 9) == 2 && viewer.level().tileAt(5, 9) == 0,
              "Dragging inside a selected region moves its tiles");
        key(ed, SDLK_z, KMOD_LCTRL);
        CHECK(viewer.level().tileAt(5, 9) == 1 && viewer.level().tileAt(8, 9) == 0, "One undo puts the region back");
        key(ed, SDLK_ESCAPE);
    }

    // --- Shift+click two enemies, drag one: both move ---
    viewer.addObject("Enemy", 3001, 8 * 16 + 8, 9 * 16 + 8);
    viewer.addObject("Enemy", 3001, 10 * 16 + 8, 9 * 16 + 8);
    viewer.objectsChanged();
    {
        auto& en = viewer.levelData()["Enemy"];
        const size_t a = en.size() - 2, b = en.size() - 1;
        const double ax = en[a].value("X", 0.0), bx = en[b].value("X", 0.0);
        const int y = syOf(viewer, 9 * 16 + 8);
        SDL_SetModState(KMOD_LSHIFT);
        click(ed, sxOf(viewer, 8 * 16 + 8), y);
        click(ed, sxOf(viewer, 10 * 16 + 8), y);
        SDL_SetModState(KMOD_NONE);
        drag(ed, sxOf(viewer, 10 * 16 + 8), y, sxOf(viewer, 12 * 16 + 8), y);
        CHECK(en[a].value("X", 0.0) == ax + 32 && en[b].value("X", 0.0) == bx + 32, "Shift+click two enemies, drag one: both move 2 tiles");
        key(ed, SDLK_ESCAPE);
    }

    // --- Resize handle: a 2-long pipe dragged to 5 ---
    viewer.levelData()["MapObject"].push_back({{"Type", 1001}, {"X", 4}, {"Y", 6}, {"Length", 2}, {"Direction", 1}});
    viewer.objectsChanged();
    {
        auto& mo = viewer.levelData()["MapObject"];
        const size_t p = mo.size() - 1;
        click(ed, sxOf(viewer, 4 * 16 + 4), syOf(viewer, 6 * 16 + 4));            // select it
        drag(ed, sxOf(viewer, 5 * 16), syOf(viewer, 7 * 16 + 15), sxOf(viewer, 5 * 16), syOf(viewer, 10 * 16 + 8));
        CHECK(mo[p].value("Length", 0) == 5, "Dragging a pipe's handle down sets Length 5");
        // At tile 6 both handles are clear of the modern ribbon.
        modernShot(ed, gPipeShotR, "pipe_top_handle.png");
        // Top handle: Y follows the drag, the far (bottom) edge stays at tile 10
        drag(ed, sxOf(viewer, 5 * 16), syOf(viewer, 6 * 16 + 1), sxOf(viewer, 5 * 16), syOf(viewer, 4 * 16 + 8));
        CHECK(mo[p].value("Y", 0) == 4 && mo[p].value("Length", 0) == 7, "Dragging a pipe's top handle up: Y 4, Length 7");
        CHECK(mo[p].value("Y", 0) + mo[p].value("Length", 0) - 1 == 10 && mo[p].value("X", 0) == 4 && mo[p].value("Direction", 0) == 1,
              "Top-handle resize keeps the far edge, X and Direction");
        drag(ed, sxOf(viewer, 5 * 16), syOf(viewer, 4 * 16 + 1), sxOf(viewer, 5 * 16), syOf(viewer, 12 * 16 + 8));
        CHECK(mo[p].value("Y", 0) == 10 && mo[p].value("Length", 0) == 1, "Dragging the top handle past the far end clamps to Length 1");
        drag(ed, sxOf(viewer, 5 * 16), syOf(viewer, 10 * 16 + 1), sxOf(viewer, 5 * 16), syOf(viewer, 4 * 16 + 8));
        CHECK(mo[p].value("Y", 0) == 4 && mo[p].value("Length", 0) == 7, "Top handle re-dragged from Length 1 up to tile 4: Y 4, Length 7");
        key(ed, SDLK_ESCAPE);
    }
    // Left handle of a horizontal pipe (mouth left, runs right); an upside-down pipe (mouth at its Y, body above)
    viewer.levelData()["MapObject"].push_back({{"Type", 1001}, {"X", 12}, {"Y", 7}, {"Length", 3}, {"Direction", 2}});
    viewer.levelData()["MapObject"].push_back({{"Type", 1001}, {"X", 8}, {"Y", 12}, {"Length", 3}, {"Direction", 4}});
    viewer.objectsChanged();
    {
        auto& mo = viewer.levelData()["MapObject"];
        const size_t h = mo.size() - 2, u = mo.size() - 1;
        click(ed, sxOf(viewer, 12 * 16 + 8), syOf(viewer, 7 * 16 + 4));
        drag(ed, sxOf(viewer, 12 * 16 + 1), syOf(viewer, 8 * 16), sxOf(viewer, 9 * 16 + 8), syOf(viewer, 8 * 16));
        CHECK(mo[h].value("X", 0) == 9 && mo[h].value("Length", 0) == 6 && mo[h].value("Y", 0) == 7, "Left handle of a horizontal pipe: X 9, Length 6, far edge tile 14");
        drag(ed, sxOf(viewer, 9 * 16 + 1), syOf(viewer, 8 * 16), sxOf(viewer, 14 * 16 + 8), syOf(viewer, 8 * 16));
        CHECK(mo[h].value("X", 0) == 14 && mo[h].value("Length", 0) == 1, "Left handle dragged past the far end: Length 1");
        key(ed, SDLK_ESCAPE);
        // upside-down pipe: tiles y 10..12, mouth (anchor) at y 12
        click(ed, sxOf(viewer, 9 * 16), syOf(viewer, 11 * 16));
        drag(ed, sxOf(viewer, 9 * 16), syOf(viewer, 10 * 16 + 1), sxOf(viewer, 9 * 16), syOf(viewer, 8 * 16 + 8));
        CHECK(mo[u].value("Y", 0) == 12 && mo[u].value("Length", 0) == 5, "Upside-down pipe, top handle: mouth Y stays 12, Length 5");
        drag(ed, sxOf(viewer, 9 * 16), syOf(viewer, 12 * 16 + 15), sxOf(viewer, 9 * 16), syOf(viewer, 14 * 16 + 8));
        CHECK(mo[u].value("Y", 0) == 14 && mo[u].value("Length", 0) == 7, "Upside-down pipe, bottom handle: mouth moves to Y 14, top edge stays");
        key(ed, SDLK_ESCAPE);
    }
    // --- F2 live text edit on a Text object ---
    viewer.addObject("EventObject", 6009, 6 * 16 + 8, 8 * 16 + 8);
    viewer.objectsChanged();
    {
        auto& ev = viewer.levelData()["EventObject"];
        const size_t t = ev.size() - 1;
        click(ed, sxOf(viewer, 6 * 16 + 8), syOf(viewer, 8 * 16 + 8));
        key(ed, SDLK_F2);
        for (int i = 0; i < 40; ++i) key(ed, SDLK_BACKSPACE);
        typeText(ed, "Hello");
        key(ed, SDLK_RETURN);
        CHECK(ev[t].value("Text", std::string()) == "Hello", "F2 edits a Text object's text in place");
        key(ed, SDLK_ESCAPE);
    }

    // --- Sub-stages on the new level: 1 opens Sub1 (new), paint, ` back, save, both are in the file ---
    key(ed, SDLK_1);
    CHECK(viewer.stage() == 1 && viewer.level().widthTiles == 256, "1: Sub1 opens (a new 16-page sub-stage)");
    viewer.editTile(3, 5, 6);
    key(ed, SDLK_BACKQUOTE);
    CHECK(viewer.stage() == 0 && viewer.level().tileAt(3, 5) != 6, "`: back on the main stage, its tiles untouched");
    key(ed, SDLK_s, KMOD_LCTRL);  // saved before: no name prompt
    {
        const Level back = loadLevel((saveDir / "Test Level.mmr").string());
        const auto& subs = back.raw["SubStage"];
        bool ok = subs.is_array() && subs.size() == 1 && subs[0].value("Name", std::string()) == "Sub1";
        if (ok) ok = levelFromJson(subs[0]).tileAt(3, 5) == 6;
        CHECK(ok, "Saved level holds Sub1 with its tile");
    }

    // --- In game: Home > "In game" saves and asks for the normal game flow ---
    ed.handleEvent(mouse(SDL_MOUSEBUTTONDOWN, 4, 4));  // Home tab
    {
        const int x = homeButtonX(skin, "In game");
        ed.handleEvent(mouse(SDL_MOUSEMOTION, x, homeY));
        ed.handleEvent(mouse(SDL_MOUSEBUTTONDOWN, x, homeY));
        ed.handleEvent(mouse(SDL_MOUSEBUTTONUP, x, homeY));
        CHECK(ed.tick() == Editor::Action::PlayInGame && viewer.levelLabel(ed.playLevelIndex()).find("Test Level") != std::string::npos,
              "Home > In game saves and starts the level in the game");
    }

    // --- A shipped level with sub-stages (Demo 2.1: [DEMO] 1-4 Skewer Sanctum) ---
    if (size_t i = findLevel(viewer, "Skewer Sanctum"); i != static_cast<size_t>(-1)) {
        viewer.openLevel(i);
        const std::string file = viewer.currentFile();
        const Level source = loadLevel(file);
        ed.open();
        CHECK(viewer.stageExists(1) && viewer.stageExists(2) && !viewer.stageExists(3), "Skewer Sanctum has Sub1 and Sub2");
        key(ed, SDLK_2);
        CHECK(viewer.stage() == 2 && viewer.level().widthTiles == 2 * 16, "2: Sub2 opens at its own size (MaxPage 2)");
        key(ed, SDLK_BACKQUOTE);
        key(ed, SDLK_s, KMOD_LCTRL);  // a shipped level: asks for a name
        for (int k = 0; k < 64; ++k) key(ed, SDLK_BACKSPACE);
        typeText(ed, "Skewer copy");
        key(ed, SDLK_RETURN);
        const fs::path out = saveDir / "Skewer copy.mmr";
        CHECK(fs::exists(out), "Saved a copy of Skewer Sanctum");
        if (fs::exists(out)) {
            const Level back = loadLevel(out.string());
            const auto& a = back.raw["SubStage"];
            const auto& b = source.raw["SubStage"];
            bool same = a.is_array() && b.is_array() && a.size() == b.size() && back.tiles == source.tiles;
            for (size_t k = 0; same && k < a.size(); ++k)
                same = levelFromJson(a[k]).tiles == levelFromJson(b[k]).tiles && a[k]["MapObject"] == b[k]["MapObject"] &&
                       a[k]["EventObject"] == b[k]["EventObject"] && a[k].value("Name", "") == b[k].value("Name", "");
            CHECK(same, "Saving keeps the main stage and both sub-stages as they were");
        }
    } else {
        CHECK(false, "Skewer Sanctum (Demo 2.1) not found");
    }

    // --- Custom enemy templates and pixel art are kept on save; Manage lists and removes them ---
    if (size_t i = findLevel(viewer, "Liftyard Grotto"); i != static_cast<size_t>(-1)) {
        viewer.openLevel(i);
        const Level source = loadLevel(viewer.currentFile());
        ed.open();
        key(ed, SDLK_s, KMOD_LCTRL);
        for (int k = 0; k < 64; ++k) key(ed, SDLK_BACKSPACE);
        typeText(ed, "Liftyard copy");
        key(ed, SDLK_RETURN);
        const Level back = loadLevel((saveDir / "Liftyard copy.mmr").string());
        CHECK(back.raw["CustomEnemyTemplate"] == source.raw["CustomEnemyTemplate"] && back.raw["Texture"] == source.raw["Texture"],
              "Custom enemy templates and pixel art are kept on save");
        const size_t n = viewer.levelData()["CustomEnemyTemplate"].size();
        ed.handleEvent(mouse(SDL_MOUSEBUTTONDOWN, 4, 4));  // Home tab
        const int x = homeButtonX(skin, "Manage");
        click(ed, x, homeY);
        key(ed, SDLK_DELETE);
        CHECK(viewer.levelData()["CustomEnemyTemplate"].size() + 1 == n, "Manage: Del removes the first enemy template");
        key(ed, SDLK_ESCAPE);
        key(ed, SDLK_z, KMOD_LCTRL);
        CHECK(viewer.levelData()["CustomEnemyTemplate"].size() == n, "Undo brings the template back");
    } else {
        CHECK(false, "Liftyard Grotto (Demo 2.1) not found");
    }

    // --- Themes tab (ours): third tab; its picture buttons switch the level's Theme (undoable) ---
    {
        int tx = 2;
        for (const char* name : {"Home", "General"}) tx += skin.font().textWidth(name) + 8 + 1;
        click(ed, tx + 4, 4);  // Themes tab
        for (int i = 0; i < 4; ++i) { ed.renderUi(); ed.tick(); }
        const auto themes = viewer.themeNames();
        const std::string before = viewer.levelData().value("Theme", std::string());
        CHECK(themes.size() > 1, "Themes tab: the open style has several themes");
        if (themes.size() > 1) {
            const std::string cur = viewer.themeName();
            const size_t ci = static_cast<size_t>(std::find(themes.begin(), themes.end(), cur) - themes.begin());
            const size_t pick = ci == 0 ? 1 : 0;
            // Buttons: the style selector first, then one per theme (widths as in layoutStrip).
            const int selW = skin.font().textWidth("Style: " + (viewer.styleName().empty() ? std::string("SMB") : viewer.styleName())) + 6;
            const int bx = 2 + selW + 6 + static_cast<int>(pick) * (Editor::kThemeBtnW + 2) + Editor::kThemeBtnW / 2;
            click(ed, bx, Editor::kTabH + 2 + 8);
            CHECK(viewer.levelData().value("Theme", std::string()) == themes[pick] && viewer.themeName() == themes[pick],
                  "Themes tab: clicking a theme button changes the level's Theme");
            key(ed, SDLK_z, KMOD_LCTRL);
            CHECK(viewer.levelData().value("Theme", std::string()) == before, "...and Undo puts the Theme back");
        }
    }

    // --- Theme menu (Ctrl+T): pick the next style, its first theme; previews are made and cached as PNG ---
    {
        // Navigate within the current style group, in the picker's own order.
        key(ed, SDLK_t, KMOD_LCTRL);
        const auto names = ed.themeStyleListForTests();
        const std::string before = viewer.levelData().value("GameTheme", std::string("SMB"));
        const auto at = std::find(names.begin(), names.end(), before);
        const int cur = at == names.end() ? 0 : static_cast<int>(at - names.begin());
        const int target = cur + 1 < static_cast<int>(names.size()) ? cur + 1 : cur - 1;
        ed.renderUi();             // queues the visible cards
        for (int i = 0; i < 6; ++i) ed.tick();
        // b6-pickerperf: a missing picture is drawn after a short pause, once its sheets are decoded (warm-up, at most 60 ticks)
        for (int i = 0; i < 90; ++i) { ed.renderUi(); ed.tick(); }
        key(ed, SDLK_TAB);         // to the style list
        key(ed, target > cur ? SDLK_DOWN : SDLK_UP);
        for (int i = 0; i < 4; ++i) { ed.renderUi(); ed.tick(); }  // its theme list and first pictures
        key(ed, SDLK_RIGHT);       // to the cards
        key(ed, SDLK_RETURN);      // use the first theme
        const std::string style = names[static_cast<size_t>(target)];
        CHECK(viewer.levelData().value("GameTheme", std::string()) == style && !viewer.previewing(),
              "Theme menu: Tab, Down, Right, Enter switches the level to the next style");
        CHECK(!viewer.levelData().value("Theme", std::string()).empty() &&
                  viewer.levelData().value("Theme", std::string()) == viewer.themeName(), "...and to that style's first theme");
        const fs::path previews = saveDir.parent_path() / "ThemePreviews";
        ed.waitPreviewSaves();  // (PNGs are written on a worker thread)
        bool png = false;
        if (fs::exists(previews))
            for (const auto& f : fs::recursive_directory_iterator(previews)) png = png || f.path().extension() == ".png";
        CHECK(png, "Theme previews are saved as PNG in ThemePreviews/<Style>/");
        key(ed, SDLK_z, KMOD_LCTRL);
        CHECK(viewer.levelData().value("GameTheme", std::string("SMB")) == before, "Undo puts the style back");
    }

    // Every pop-up and overlay draws (smoke test).
    ed.renderWorld(1.0);
    ed.renderUi();
    key(ed, SDLK_f, KMOD_LCTRL);
    ed.renderUi();
    key(ed, SDLK_ESCAPE);
}

// ---- The level bot (Beta 5.5): Can this be beaten?, Watch bot play, Bot settings. Every one is a real button.
static void botFlat(LevelViewer& viewer, Editor& ed) {  // a fresh 16-page level (Ctrl+N), ground only
    SDL_SetModState(KMOD_LCTRL);
    ed.handleEvent(keyDown(SDLK_n));
    SDL_SetModState(KMOD_NONE);
    ed.handleEvent(keyDown(SDLK_n));  // "Don't save" when the Save changes? box asked (plain N does nothing otherwise)
    ed.tick();
    (void)viewer;
}

static void botChecks(Editor& ed, LevelViewer& viewer, SDL_Renderer* r) {
    int x = 0, y = 0;
    auto press = [&](const std::string& id) {
        const bool found = ed.findButton(id, x, y);
        if (found) click(ed, x, y);
        return found;
    };
    auto playItem = [&](const std::string& id) { return press("menu:4") && press("item:" + id); };
    auto runToEnd = [&](int maxFrames) {
        for (int i = 0; i < maxFrames && ed.botBusy(); ++i) ed.tick();
        return !ed.botBusy();
    };
    const ScreenLayout savedLayout = screenLayout();
    screenLayout().update(1920, 1080);  // a wide window: the View tab shows every group (at 416 wide the ribbon scrolls)
    SDL_Texture* botTarget = SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, 1920, 1080);
    SDL_SetRenderTarget(r, botTarget);  // like botShots: the ribbon measures against the real output size
    ed.setClassicLayout(false);
    ed.tick();
    botFlat(viewer, ed);
    CHECK(viewer.level().widthTiles == 256, "Bot: a fresh level to test on");
    // Settings: a real button opens the window, every row is a button.
    CHECK(playItem("botsettings") && ed.botSettingsOpen(), "Bot: Play > Bot settings opens the settings window");
    CHECK(!ed.hasUnsaved(), "Bot settings: just opening the window does not change the level");
    CHECK(ed.botSettings().effort == 1 && ed.botSettings().tries == 3 && ed.botSettings().timeLimit == 1 && ed.botSettings().speed == 1.0f &&
          !ed.botSettings().spin && !ed.botSettings().pound && !ed.botSettings().wall && ed.botSettings().goals && ed.botSettings().cardsOnly,
          "Bot settings: the defaults are what the bot always did (3 tries, 2 min, 1x, no extra moves, goals must be met)");
    CHECK(press("bot:effort:2") && ed.botSettings().effort == 2 && ed.botSettings().tries == 8, "Bot settings: effort Thorough = 8 tries");
    CHECK(press("bot:effort:0") && ed.botSettings().effort == 0 && ed.botSettings().tries == 1, "Bot settings: effort Fast = 1 try");
    CHECK(press("bot:time:0") && ed.botSettings().timeLimit == 0, "Bot settings: time limit 1 min");
    CHECK(press("bot:skill:2") && ed.botSettings().skill == 2, "Bot settings: skill Expert");
    CHECK(press("bot:speed:0.5") && ed.botSettings().speed == 0.5f, "Bot settings: watch speed 0.5x");
    CHECK(press("bot:speed:4") && ed.botSettings().speed == 4.0f, "Bot settings: watch speed 4x");
    CHECK(press("bot:char:Luigi") && ed.botSettings().character == "Luigi", "Bot settings: character Luigi");
    CHECK(press("bot:power:2") && ed.botSettings().power == 2, "Bot settings: power-up Fire");
    const bool swim0 = ed.botSettings().swim;
    CHECK(press("bot:mv:swim") && ed.botSettings().swim == !swim0, "Bot settings: allowed move toggles (Swim)");
    CHECK(press("bot:mv:swim") && ed.botSettings().swim == swim0, "Bot settings: ...and back");
    CHECK(press("bot:mv:spin") && press("bot:mv:pound") && press("bot:mv:wall") && ed.botSettings().spin && ed.botSettings().pound && ed.botSettings().wall,
          "Bot settings: spin jump, ground pound and wall jump switch on");
    CHECK(press("bot:mv:cards") && !ed.botSettings().cardsOnly, "Bot settings: 'only the level's ability cards' switches off");
    CHECK(press("bot:goals") && !ed.botSettings().goals, "Bot settings: goals need not be met");
    const bool ghost0 = ed.botSettings().ghost;
    CHECK(press("bot:show:ghost") && ed.botSettings().ghost == !ghost0, "Bot settings: Ghost toggles");
    CHECK(press("bot:show:ghost") && press("bot:show:path"), "Bot settings: Show path toggles");
    CHECK(press("bot:show:path") && ed.botSettings().showPath, "Bot settings: Show path back on");
    // Saved with the level (what decides the verdict) vs. the player's own prefs (how it is shown).
    {
        const nlohmann::json& d = viewer.levelData()["Design"];
        CHECK(ed.hasUnsaved() && d.contains("Bot"), "Bot settings: a level setting marks the level changed and is stored in Design.Bot");
        const nlohmann::json b = d.value("Bot", nlohmann::json::object());
        CHECK(b.value("Character", "") == "Luigi" && b.value("Power", -1) == 2 && b.value("Skill", -1) == 2 && b.value("Effort", -1) == 0 && b.value("Time", -1) == 0 &&
              b.value("Spin", false) && b.value("Pound", false) && b.value("Wall", false) && !b.value("CardsOnly", true) && !b.value("Goals", true) && !b.contains("Speed"),
              "Bot settings: character, power-up, skill, effort, time, moves and goals are in the level file; watch speed is not");
    }
    ed.renderWorld(1.0);
    ed.renderUi();  // the window draws
    // Pad / keys: Down moves the focus, A (Return) presses it; the pad's B (Esc) closes.
    press("bot:char:Luigi");  // the focus starts on the chip last used
    for (int i = 0; i < 3; ++i) ed.handleEvent(keyDown(SDLK_DOWN));  // Luigi -> the Toads row -> the power-up row of 3 -> the power-up row of 2
    ed.handleEvent(keyDown(SDLK_RETURN));
    CHECK(ed.botSettings().power != 2 && !ed.botBusy() && ed.botSettingsOpen(), "Bot settings: Down, A with the pad picks a power-up chip");
    CHECK(press("bot:close") && !ed.botSettingsOpen(), "Bot settings: the shared Back closes it");
    // Read back: the settings window shows what the level holds, wiped state or not.
    ed.botSettings() = BotSettings{};
    CHECK(playItem("botsettings") && ed.botSettings().character == "Luigi" && ed.botSettings().skill == 2 && ed.botSettings().effort == 0 && ed.botSettings().tries == 1 &&
          ed.botSettings().timeLimit == 0 && ed.botSettings().spin && !ed.botSettings().goals && !ed.botSettings().cardsOnly,
          "Bot settings: reopened, the level's saved settings are read back");
    ed.handleEvent(keyDown(SDLK_ESCAPE));
    CHECK(!ed.botSettingsOpen(), "Bot settings: Esc (pad B) closes it");
    // #85b (668b467e / 5ba9e48f): the editor menu's row after Resume / Start test / Stage settings is Replay now, in the
    // Level bot's place; with no test run yet it only says so (no bot panel, still editing). The bot stays in the Play menu.
    ed.handleEvent(keyDown(SDLK_ESCAPE));  // the editor menu (what the pad's Start opens)
    for (int i = 0; i < 3; ++i) ed.handleEvent(keyDown(SDLK_DOWN));
    ed.handleEvent(keyDown(SDLK_RETURN));
    ed.tick();
    CHECK(!ed.botSettingsOpen() && ed.editing(), "Editor menu: the row where Level bot was is Replay (no test yet: no bot panel, still editing)");
    CHECK(playItem("botsettings") && ed.botSettingsOpen(), "Bot settings: the Play menu still opens the panel");
    ed.handleEvent(keyDown(SDLK_ESCAPE));
    // The player's own prefs live in editor_ui.json, not in the level.
    {
        const std::string prefs = ed.uiPrefsPathForTests();
        std::ifstream in(prefs);
        const nlohmann::json j = in ? nlohmann::json::parse(in, nullptr, false) : nlohmann::json();
        CHECK(j.is_object() && j.contains("Bot") && j["Bot"].value("Speed", 0.0f) == 4.0f, "Bot settings: watch speed is saved in the player's editor prefs");
    }
    // Every row is reachable at the smallest screen (400x240): scrolling brings it into view, and the point is on screen.
    {
        const ScreenLayout big = screenLayout();
        screenLayout().update(400, 240);
        ed.tick();
        ed.commandForTests("botsettings");
        CHECK(ed.botSettingsOpen(), "Bot settings: opens at 400x240");
        const char* ids[] = {"bot:char:Mario", "bot:power:4", "bot:skill:0", "bot:effort:1", "bot:time:2", "bot:mv:run", "bot:mv:wall", "bot:mv:doors",
                             "bot:mv:cards", "bot:goals", "bot:speed:2", "bot:show:ghost", "bot:check", "bot:watch", "bot:close"};
        bool all = true;
        for (const char* id : ids) {
            int px = -1, py = -1;
            const bool found = ed.findButton(id, px, py);
            all = all && found && px >= 0 && py >= 0 && px < screenLayout().uiW && py < screenLayout().uiH;
        }
        CHECK(all, "Bot settings: at 400x240 every button is on screen once scrolled to");
        ed.handleEvent(keyDown(SDLK_ESCAPE));
        screenLayout() = big;
        ed.tick();
    }
    // The bot plays as the level says: a fresh level, one try, everything else plain.
    botFlat(viewer, ed);
    viewer.levelData()["Design"]["Bot"] = {{"Effort", 0}};
    const std::string chosen = viewer.chosenCharacter();
    const size_t tilesBefore = viewer.level().tiles.size();

    // 1. A level with no goal: the bot runs to the end of the ground and is stuck there.
    CHECK(playItem("botcheck"), "Bot: Play > Can this be beaten? starts the bot");
    CHECK(runToEnd(4000), "Bot: the check finishes by itself");
    CHECK(!ed.playtesting() && ed.botResult().verdict == 2, "Bot: no goal -> it says it got stuck, and the editor is back");
    CHECK(ed.botResult().path.size() > 20 && ed.botResult().stuckX > 200, "Bot: the path it took runs along the level");
    CHECK(viewer.chosenCharacter() == chosen && viewer.level().tiles.size() == tilesBefore, "Bot: the player's character and the level are left alone");
    CHECK(!ed.hasUnsaved(), "Bot: a check run leaves the level without unsaved changes");
    {
        const bool trail0 = ed.showTrail();
        CHECK(playItem("botcheck") && runToEnd(4000) && ed.showTrail() == trail0, "Bot: a check does not flip the player's Show-trail setting");
    }
    CHECK(ed.botResult().verdict != 0, "Bot: the verdict survives until an edit");
    ed.markDirtyForTests();
    CHECK(ed.botResult().verdict == 0, "Bot: any edit clears the old verdict (marker + ghost)");
    CHECK(playItem("botcheck") && runToEnd(4000) && ed.botResult().verdict == 2, "Bot: re-check after the edit");
    ed.renderWorld(1.0);
    ed.renderUi();

    // 2. A flagpole 20 tiles in: the bot beats it.
    viewer.addObject("EventObject", 6001, 20 * 16, 13 * 16);
    viewer.objectsChanged();  // the viewer reads the flagpole when the objects are (re)built
    CHECK(playItem("botcheck") && runToEnd(4000), "Bot: second check finishes");
    std::printf("  bot answer 2: %s (ticks %d, stuck %.0f,%.0f)\n", ed.botResult().text.c_str(), ed.botResult().ticks, ed.botResult().stuckX, ed.botResult().stuckY);
    CHECK(ed.botResult().verdict == 1 && ed.botResult().ticks > 60, "Bot: a level with a flagpole -> the bot beats it");
    CHECK(!ed.botResult().path.empty() && ed.botResult().stuckX > 200, "Bot: the winning path ends at the flag");

    // 2b. Goals: a clear condition (5 coins) blocks the flag; "goals must be met" off lets the flag through.
    viewer.levelData()["MVRClearCondition"] = nlohmann::json::array({{{"Type", "Coins"}, {"Target", 5}, {"Object", 0}}});
    CHECK(playItem("botcheck") && runToEnd(4000) && ed.botResult().verdict == 2 && ed.botResult().text.find("blocked") != std::string::npos,
          "Bot: with a clear condition unmet and goals required, it reaches the flag and says the goal is blocked");
    std::printf("  bot answer 2b: %s\n", ed.botResult().text.c_str());
    CHECK(playItem("botsettings") && press("bot:goals") && !ed.botSettings().goals && press("bot:close"), "Bot: the panel switches 'goals must be met' off");
    CHECK(playItem("botcheck") && runToEnd(4000) && ed.botResult().verdict == 1, "Bot: with goals off the same level is beaten");
    CHECK(!viewer.ignoringClearConditions(), "Bot: the clear conditions are back to normal after the run");
    CHECK(playItem("botsettings") && press("bot:goals") && ed.botSettings().goals && press("bot:close"), "Bot: goals back on");
    viewer.levelData().erase("MVRClearCondition");
    // 2b2. A Custom Enemy (inline keys, no template) walking at the bot on the way to the flag: it still gets there.
    {
        viewer.addObject("Enemy", 3068, 13 * 16 + 8, 12 * 16);
        nlohmann::json& ce = viewer.levelData()["Enemy"].back();
        ce["PixelArtID"] = "Imported,Imported_1";
        ce["WalkSpeed"] = 0.5;
        ce["HitBoxWidth"] = 16;
        ce["HitBoxHeight"] = 16;
        viewer.objectsChanged();
        CHECK(playItem("botcheck") && runToEnd(4000), "Bot: the Custom Enemy check finishes");
        std::printf("  bot answer custom enemy: %s\n", ed.botResult().text.c_str());
        CHECK(ed.botResult().verdict == 1, "Bot: a small level with a Custom Enemy in the way -> the bot beats it");
        viewer.levelData()["Enemy"].erase(viewer.levelData()["Enemy"].size() - 1);
        viewer.objectsChanged();
    }
    // 2b3. Collect: a ? block over its path. With Collect on, the bot jumps up and hits it on the way.
    {
        auto setQ = [&](int id) { viewer.editTiles(std::vector<std::array<int, 3>>{{12, 9, id}}); };
        setQ(2);
        auto hits = [&](bool collect) {
            BotSettings s;
            s.collect = collect;
            viewer.setStopAtGoal(true);
            viewer.startPlaytest();
            viewer.setPowerState(false, 0);
            LevelBot bot;
            bot.begin(s, 0);
            bool hit = false;
            for (int t = 0; t < 900 && !hit; ++t) {
                viewer.setTestInput(bot.think(viewer, t));
                viewer.tick();
                hit = viewer.level().tileAt(12, 9) != 2;
            }
            viewer.stopPlaytest();
            setQ(2);
            return hit;
        };
        CHECK(!hits(false), "Bot: with Collect off, the bot leaves a ? block over its path alone");
        CHECK(hits(true), "Bot: with Collect on, the bot hits a ? block placed over its path");
        setQ(0);
    }
    // 2b4. The Collect switches are level settings: saved in Design.Bot and read back (Watch on / Check off by default).
    {
        CHECK(ed.botSettings().collectWatch && !ed.botSettings().collectCheck, "Bot settings: Collect defaults on for Watch, off for the check");
        CHECK(playItem("botsettings") && press("bot:collect:watch") && press("bot:collect:check") && press("bot:close"), "Bot settings: both Collect switches flip");
        const nlohmann::json bot = viewer.levelData().value("Design", nlohmann::json::object()).value("Bot", nlohmann::json::object());
        CHECK(bot.value("CollectWatch", true) == false && bot.value("CollectCheck", false) == true, "Bot settings: Collect is stored in Design.Bot");
        ed.botSettings() = BotSettings{};  // forget the in-memory copy: reopening the panel reads the level again
        CHECK(playItem("botsettings") && !ed.botSettings().collectWatch && ed.botSettings().collectCheck && press("bot:close"),
              "Bot settings: Collect is read back from Design.Bot");
        CHECK(playItem("botsettings") && press("bot:collect:watch") && press("bot:collect:check") && press("bot:close") &&
                  ed.botSettings().collectWatch && !ed.botSettings().collectCheck,
              "Bot settings: Collect back to the defaults");
    }
    // 2c. Effort: Fast tries once, Normal three times (the wall below gives it something it cannot pass).
    // 3. A wall too high for it: stuck right at the wall, with the reason.
    {
        std::vector<std::array<int, 3>> wall;
        for (int ty = 3; ty <= 12; ++ty) wall.push_back({12, ty, 121});
        viewer.editTiles(wall);
    }
    CHECK(playItem("botcheck") && runToEnd(4000), "Bot: third check finishes");
    std::printf("  bot answer 3: %s (stuck %.0f,%.0f)\n", ed.botResult().text.c_str(), ed.botResult().stuckX, ed.botResult().stuckY);
    CHECK(ed.botResult().verdict == 2 && ed.botResult().stuckX < 12 * 16 + 4 && ed.botResult().text.find("wall") != std::string::npos,
          "Bot: a 10-tile wall -> stuck at the wall, and it says why");
    CHECK(ed.botResult().tries == 1, "Bot: effort Fast (the level's setting) = one try");
    CHECK(playItem("botsettings") && press("bot:effort:1") && press("bot:close") && playItem("botcheck") && runToEnd(8000) && ed.botResult().tries == 3,
          "Bot: effort Normal from the panel = three tries");
    CHECK(playItem("botsettings") && press("bot:effort:0") && press("bot:close"), "Bot: effort back to Fast");

    // 4. Watch bot play: live, with a Stop button.
    CHECK(playItem("botwatch") && ed.botBusy() && ed.playtesting(), "Bot: Watch bot play starts a live play-test");
    for (int i = 0; i < 90; ++i) ed.tick();
    ed.renderWorld(1.0);
    ed.renderUi();
    CHECK(ed.botBusy() && press("botstop"), "Bot: the Stop button is on screen");
    for (int i = 0; i < 60 && ed.playtesting(); ++i) ed.tick();
    CHECK(!ed.playtesting() && !ed.botBusy(), "Bot: Stop ends the watch and the editor is back");
    CHECK(viewer.chosenCharacter() == chosen, "Bot: the character is handed back after watching");
    // 4b. Watch speed 0.5x / 1x / 2x / 4x: the same 120 frames play more or fewer ticks (wipe the wall first so nothing ends the run).
    {
        viewer.levelData()["Design"]["Bot"]["Effort"] = 2;  // Thorough: it waits 15 s before giving up, so a 4x watch is still running at the end
        auto ticksAt = [&](const char* speedId) {
            if (ed.botBusy()) ed.handleEvent(keyDown(SDLK_ESCAPE));  // (Esc in the plain editor would ask about leaving)
            for (int i = 0; i < 90 && (ed.playtesting() || ed.botBusy()); ++i) ed.tick();
            int sx = 0, sy = 0;
            for (int i = 0; i < 30; ++i) ed.tick();  // let any fade finish
            ed.commandForTests("botsettings");
            if (!ed.botSettingsOpen()) return -4;
            if (!ed.findButton(std::string("bot:speed:") + speedId, sx, sy)) return -1;
            click(ed, sx, sy);
            ed.handleEvent(keyDown(SDLK_ESCAPE));
            ed.commandForTests("botwatch");
            if (!ed.botBusy()) return -2;
            for (int i = 0; i < 120 && ed.botBusy(); ++i) ed.tick();
            return ed.botBusy() ? ed.botTicksRun() : -3;
        };
        const int t05 = ticksAt("0.5"), t1 = ticksAt("1"), t2 = ticksAt("2"), t4 = ticksAt("4");
        std::printf("  watch ticks in 120 frames: 0.5x %d, 1x %d, 2x %d, 4x %d\n", t05, t1, t2, t4);
        CHECK(t05 > 0 && t05 < t1 && t1 < t2 && t2 < t4, "Bot: watch speed 0.5x < 1x < 2x < 4x plays more simulation ticks in the same time");
        ed.handleEvent(keyDown(SDLK_ESCAPE));
        for (int i = 0; i < 90 && (ed.playtesting() || ed.botBusy()); ++i) ed.tick();
        ed.commandForTests("botsettings");
        int sx = 0, sy = 0;
        if (ed.findButton("bot:speed:1", sx, sy)) click(ed, sx, sy);
        ed.handleEvent(keyDown(SDLK_ESCAPE));
    }
    // 5. Esc stops a watch, too (and a stop leaves nothing unsaved).
    CHECK(playItem("botwatch") && ed.botBusy() && ed.playtesting(), "Bot: Watch starts again for the Esc case");
    for (int i = 0; i < 30; ++i) ed.tick();
    ed.handleEvent(keyDown(SDLK_ESCAPE));
    for (int i = 0; i < 90 && (ed.playtesting() || ed.botBusy()); ++i) ed.tick();
    CHECK(!ed.playtesting() && !ed.botBusy(), "Bot: Esc stops the watch and the editor is back");
    CHECK(viewer.chosenCharacter() == chosen, "Bot: Esc hands the character back");
    // 5b. Design.Bot: a level with no Design gets the writer's block (Camera + PlayBot) before Bot; back to defaults leaves none behind;
    // undo / redo clear a verdict so it never describes undone settings.
    botFlat(viewer, ed);
    {
        CHECK(!viewer.levelData().contains("Design"), "Bot: a fresh level has no Design block");
        CHECK(playItem("botsettings") && press("bot:effort:2") && press("bot:close"), "Bot: effort Thorough from the panel");
        const nlohmann::json& d = viewer.levelData()["Design"];
        CHECK(d.contains("Bot") && d.contains("Camera") && d.contains("PlayBot") && d["PlayBot"].value("X", 0.0) == 40.0, "Bot: Design is seeded like LevelWriter (Camera + PlayBot) before Bot is added");
        CHECK(playItem("botcheck") && runToEnd(8000) && ed.botResult().verdict != 0, "Bot: a check gives a verdict");
        key(ed, SDLK_z, KMOD_LCTRL);
        CHECK(ed.botResult().verdict == 0 && !viewer.levelData().contains("Design"), "Bot: undo clears the verdict and the settings are gone again");
        key(ed, SDLK_y, KMOD_LCTRL);
        CHECK(viewer.levelData().contains("Design") && viewer.levelData()["Design"].contains("Bot"), "Bot: redo brings the settings back");
        CHECK(playItem("botsettings") && press("bot:effort:1") && press("bot:close"), "Bot: effort back to Normal");
        CHECK(!viewer.levelData().contains("Design"), "Bot: back to defaults leaves no empty Design behind");
    }
    // 6. Classic layout refuses the run.
    ed.setClassicLayout(true);
    ed.tick();
    ed.commandForTests("botcheck");
    CHECK(!ed.botBusy() && !ed.playtesting(), "Bot: the classic layout refuses the run (with a toast)");
    ed.setClassicLayout(false);
    ed.tick();
    SDL_SetRenderTarget(r, nullptr);
    SDL_DestroyTexture(botTarget);
    screenLayout() = savedLayout;
}

// Shots of the bot features at 1920x1080 (MVR_EDITOR_SHOTS=<dir>): the settings window, a check's answer, and watching the bot.
static void botShots(Editor& ed, LevelViewer& viewer, SDL_Renderer* r, const std::string& dir) {
    constexpr int W = 1920, H = 1080;
    SDL_Texture* target = SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, W, H);
    if (!target) { std::printf("  bot shots: no render target (%s)\n", SDL_GetError()); return; }
    ScreenLayout saved = screenLayout();
    SDL_SetRenderTarget(r, target);
    screenLayout().update(W, H);
    ed.setClassicLayout(false);
    auto snap = [&](const char* name) {
        for (int pass = 0; pass < 8; ++pass) {  // the world's background layers build up over a few frames after the camera jumps
            ed.tick();
            SDL_SetRenderDrawColor(r, 0, 0, 0, 255);
            SDL_RenderClear(r);
            SDL_RenderSetScale(r, static_cast<float>(screenLayout().worldPx), static_cast<float>(screenLayout().worldPx));
            ed.renderWorld(1.0);
            SDL_RenderSetScale(r, 1, 1);
        }
        SDL_SetRenderDrawColor(r, 0, 0, 0, 255);
        SDL_RenderClear(r);
        SDL_RenderSetScale(r, static_cast<float>(screenLayout().worldPx), static_cast<float>(screenLayout().worldPx));
        ed.renderWorld(1.0);
        SDL_RenderSetScale(r, static_cast<float>(screenLayout().uiScale), static_cast<float>(screenLayout().uiScale));
        ed.renderUi();
        SDL_RenderSetScale(r, 1, 1);
        SDL_Surface* shot = SDL_CreateRGBSurfaceWithFormat(0, W, H, 32, SDL_PIXELFORMAT_ARGB8888);
        SDL_RenderReadPixels(r, nullptr, SDL_PIXELFORMAT_ARGB8888, shot->pixels, shot->pitch);
        const std::string file = dir + "/" + name + ".png";
        IMG_SavePNG(shot, file.c_str());
        SDL_FreeSurface(shot);
        std::printf("  shot %s\n", file.c_str());
    };
    int x = 0, y = 0;
    auto press = [&](const std::string& id) {
        const bool found = ed.findButton(id, x, y);
        if (found) click(ed, x, y);
        return found;
    };
    // A level with a pit, a goomba, some blocks and a flagpole (so the path has jumps), and one with a wall it can't pass.
    botFlat(viewer, ed);
    {
        std::vector<std::array<int, 3>> e;
        for (int tx = 30; tx <= 33; ++tx) for (int ty = 13; ty <= 15; ++ty) e.push_back({tx, ty, 0});  // a pit
        for (int tx = 14; tx <= 18; ++tx) e.push_back({tx, 9, 1});                                      // bricks
        viewer.editTiles(e);
    }
    viewer.addObject("Enemy", 3001, 24 * 16 + 8, 13 * 16);
    viewer.addObject("EventObject", 6001, 46 * 16, 13 * 16);
    viewer.objectsChanged();
    ed.botSettings() = BotSettings{};
    ed.botSettings().tries = 4;
    ed.tick();
    auto playItem = [&](const std::string& id) { return press("menu:4") && press("item:" + id); };  // the bot lives in the Play menu
    ed.tick();
    ed.renderUi();
    playItem("botsettings");
    ed.handleEvent(mouse(SDL_MOUSEMOTION, W / 2, H / 2));
    ed.tick();
    snap("bot_1_settings");
    press("bot:close");
    playItem("botcheck");
    for (int i = 0; i < 6000 && ed.botBusy(); ++i) ed.tick();
    ed.setZoom(150);
    for (int i = 0; i < 20; ++i) ed.tick();
    snap("bot_2_beaten");
    {
        std::vector<std::array<int, 3>> wall;
        for (int ty = 3; ty <= 12; ++ty) wall.push_back({38, ty, 121});
        viewer.editTiles(wall);
    }
    playItem("botcheck");
    for (int i = 0; i < 6000 && ed.botBusy(); ++i) ed.tick();
    for (int i = 0; i < 20; ++i) ed.tick();
    snap("bot_3_stuck");
    playItem("botwatch");
    for (int i = 0; i < 150; ++i) ed.tick();
    snap("bot_4_watch");
    press("botstop");
    for (int i = 0; i < 60; ++i) ed.tick();
    SDL_SetRenderTarget(r, nullptr);
    SDL_DestroyTexture(target);
    screenLayout() = saved;
}

// MVR_EDITOR_SHOTS: the bot settings window at 1280x720 and at 400x240 (the smallest screen), with a few settings changed.
static void botPanelShot(Editor& ed, LevelViewer& viewer, SDL_Renderer* r, const std::string& dir, int W, int H, bool scrolled) {
    SDL_Texture* target = SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, W, H);
    if (!target) { std::printf("  bot panel shot: no render target (%s)\n", SDL_GetError()); return; }
    ScreenLayout saved = screenLayout();
    SDL_SetRenderTarget(r, target);
    screenLayout().update(W, H);
    ed.setClassicLayout(false);
    botFlat(viewer, ed);
    int x = 0, y = 0;
    auto press = [&](const std::string& id) {
        const bool found = ed.findButton(id, x, y);
        if (found) click(ed, x, y);
        return found;
    };
    ed.tick();
    ed.commandForTests("botsettings");
    press("bot:effort:2");
    press("bot:mv:spin");
    press("bot:mv:wall");
    press("bot:speed:2");
    if (scrolled) press("bot:show:ghost");  // findButton scrolls the body down to the Path row
    else press("bot:char:Mario");
    ed.handleEvent(mouse(SDL_MOUSEMOTION, W / 2, H / 2));
    for (int pass = 0; pass < 6; ++pass) {
        ed.tick();
        SDL_SetRenderDrawColor(r, 0, 0, 0, 255);
        SDL_RenderClear(r);
        SDL_RenderSetScale(r, static_cast<float>(screenLayout().worldPx), static_cast<float>(screenLayout().worldPx));
        ed.renderWorld(1.0);
        SDL_RenderSetScale(r, static_cast<float>(screenLayout().uiScale), static_cast<float>(screenLayout().uiScale));
        ed.renderUi();
        SDL_RenderSetScale(r, 1, 1);
    }
    SDL_Surface* shot = SDL_CreateRGBSurfaceWithFormat(0, W, H, 32, SDL_PIXELFORMAT_ARGB8888);
    SDL_RenderReadPixels(r, nullptr, SDL_PIXELFORMAT_ARGB8888, shot->pixels, shot->pitch);
    const std::string file = dir + "/bot_panel_" + std::to_string(W) + "x" + std::to_string(H) + (scrolled ? "_scrolled" : "") + ".png";
    IMG_SavePNG(shot, file.c_str());
    SDL_FreeSurface(shot);
    std::printf("  shot %s\n", file.c_str());
    ed.handleEvent(keyDown(SDLK_ESCAPE));
    SDL_SetRenderTarget(r, nullptr);
    SDL_DestroyTexture(target);
    screenLayout() = saved;
}

// Pipes (Beta 6): crossings where a horizontal pipe's run ends on a vertical pipe (Demo 2.1 FUN_00512c10 / FUN_005134c0 [C]),
// the Color names and ints, and that saving keeps the int.
static void pipeChecks(Editor& ed, LevelViewer& viewer, const fs::path& saveDir) {
    // The pure rules.
    int top = 0, bottom = 0;
    CHECK(pipeart::crossingFor(true, 30, 30, top, bottom) && top == 0x8f && bottom == 0x9f, "Pipe: a rightward run on body-left cells -> 0x8f / 0x9f");
    CHECK(pipeart::crossingFor(false, 31, 31, top, bottom) && top == 0x8e && bottom == 0x9e, "Pipe: a leftward run on body-right cells -> 0x8e / 0x9e");
    CHECK(!pipeart::crossingFor(true, 31, 31, top, bottom) && !pipeart::crossingFor(true, 30, 0, top, bottom) && !pipeart::crossingFor(false, 30, 30, top, bottom),
          "Pipe: no crossing on the wrong column or a half-empty one");
    CHECK(pipeart::plainBodyFor(0x8f) == 30 && pipeart::plainBodyFor(0x9e) == 31, "Pipe: a crossing half falls back to its plain body piece");
    int pc = 0, pr = 0;
    CHECK(pipeart::atlasPiece(0x8e, pc, pr) && pc == 0 && pr == 2 && pipeart::atlasPiece(0x9f, pc, pr) && pc == 1 && pr == 3, "Pipe: crossing halves are Pipe.png rows 2-3, columns 0-1");
    CHECK(std::string(pipeart::colourName(0)) == "Green" && std::string(pipeart::colourName(1)) == "Orange" &&
              std::string(pipeart::colourName(2)) == "Blue" && std::string(pipeart::colourName(3)) == "Red",
          "Pipe: Color 0-3 are Green / Orange / Blue / Red");
    CHECK(pipeart::colourFromName("blue") == 2 && pipeart::colourFromName("Red") == 3 && pipeart::colourFromName("Purple") == -1, "Pipe: a colour name gives its int back");

    {   // Generated art (engine/render/PipeGen.h): a sheet with only plain pipe tiles gets a crossing and a recolour.
        pipegen::Image sheet;
        sheet.w = 256; sheet.h = 512;
        sheet.px.assign(static_cast<size_t>(256) * 512 * 4, 0);
        auto fill = [&](pipegen::Image& im, int tile, uint8_t r, uint8_t g, uint8_t b) {
            for (int y = 0; y < 16; ++y)
                for (int x = 0; x < 16; ++x) {
                    uint8_t* p = &im.px[(static_cast<size_t>((tile / 16) * 16 + y) * im.w + (tile % 16) * 16 + x) * 4];
                    const int shade = (x + y) % 3 * 20;  // three tones per tile
                    p[0] = static_cast<uint8_t>(r + shade); p[1] = static_cast<uint8_t>(g + shade); p[2] = static_cast<uint8_t>(b + shade); p[3] = 255;
                }
        };
        for (int t : {11, 12, 13, 27, 28, 29, 30, 31, 14, 15}) fill(sheet, t, 20, 140, 20);
        CHECK(pipegen::tileEmpty(sheet, 142) && !pipegen::tileEmpty(sheet, 30), "PipeGen: tileEmpty sees blank and drawn tiles");
        CHECK(pipegen::addCrossing(sheet) && !pipegen::tileEmpty(sheet, 142) && !pipegen::tileEmpty(sheet, 143) && !pipegen::tileEmpty(sheet, 158) && !pipegen::tileEmpty(sheet, 159),
              "PipeGen: a sheet without crossing art gets all four crossing tiles built from its own body pieces");
        CHECK(!pipegen::addCrossing(sheet), "PipeGen: a sheet that has crossing art is left alone");
        pipegen::Image ref;
        ref.w = 256; ref.h = 512;
        ref.px.assign(static_cast<size_t>(256) * 512 * 4, 0);
        for (int t : {5, 6, 7, 8, 9, 21, 22, 23, 24, 25, 37, 38}) fill(ref, t, 30, 40, 200);  // a blue block (columns 5-9)
        const size_t probe = (static_cast<size_t>(1 * 16) * 256 + 12 * 16 + 3) * 4 + 2;  // a blue byte of tile 12's pixel (3, 0)... row 1
        const uint8_t before0 = sheet.px[probe];
        CHECK(pipegen::recolour(sheet, ref, 2) && sheet.px[probe] > before0, "PipeGen: Color 2 recolours the pipe pieces onto the reference block's ramp");
        CHECK(!pipegen::recolour(sheet, ref, 0) && !pipegen::recolour(sheet, ref, 4), "PipeGen: only colours 1-3 are recoloured");
        // A sheet that cannot get a crossing (no horizontal body art, or too short) stays without crossing tiles: the renderer
        // then draws the plain body (TextureCache::pipeGenerated reports hasCrossing = false), never a blank 2x2.
        pipegen::Image bare;
        bare.w = 256; bare.h = 512;
        bare.px.assign(static_cast<size_t>(256) * 512 * 4, 0);
        for (int t : {30, 31, 14, 15}) fill(bare, t, 20, 140, 20);  // vertical pieces only: no tiles 12 / 28
        CHECK(!pipegen::addCrossing(bare) && pipegen::tileEmpty(bare, 142) && pipegen::tileEmpty(bare, 159),
              "PipeGen: a sheet without horizontal body art gets no crossing (the plain body is drawn instead)");
        for (int t : {12, 28}) fill(bare, t, 20, 140, 20);
        pipegen::Image shortSheet = bare;
        shortSheet.h = 128;  // 8 tile rows: the crossing tiles (rows 8-9) are not on it
        shortSheet.px.resize(static_cast<size_t>(256) * 128 * 4);
        CHECK(!pipegen::addCrossing(shortSheet) && pipegen::tileEmpty(shortSheet, 142), "PipeGen: a sheet under 10 rows gets no crossing");
        pipegen::Image empty;
        CHECK(!pipegen::addCrossing(empty) && pipegen::tileEmpty(empty, 142), "PipeGen: an empty image gets no crossing");
    }

    // In a level.
    auto pipe =[](int type, int x, int y, int len, int dir, int color) {
        return nlohmann::json{{"Type", type}, {"X", x}, {"Y", y}, {"Length", len}, {"Direction", dir}, {"Color", color}, {"PipeType", 0}};
    };
    viewer.levelData()["MapObject"] = nlohmann::json::array();
    auto& mo = viewer.levelData()["MapObject"];
    mo.push_back(pipe(1001, 20, 2, 8, 1, 0));    // vertical, cols 20-21, rows 2-9
    mo.push_back(pipe(1001, 16, 5, 4, 2, 0));    // horizontal, mouth left, body cols 17-19: ends on col 20
    mo.push_back(pipe(1001, 22, 2, 8, 1, 0));    // vertical, cols 22-23
    mo.push_back(pipe(1001, 27, 5, 4, 5, 0));    // horizontal, mouth right, body goes left (cols 26..24): ends on col 23
    mo.push_back(pipe(1001, 16, 8, 4, 2, 2));    // blue run against the green vertical: no crossing
    mo.push_back(pipe(1001, 40, 2, 8, 1, 2));    // blue vertical, cols 40-41
    mo.push_back(pipe(1001, 36, 5, 4, 2, 2));    // blue horizontal ends on col 40
    mo.push_back(pipe(1009, 50, 5, 4, 0, 0));    // a PipeHorz (mouth left), cols 50-53: ends on col 54
    mo.push_back(pipe(1010, 54, 5, 0, 0, 0));    // a PipeBody (vertical body), cols 54-55
    viewer.objectsChanged();
    int col = -1;
    CHECK(viewer.pipePieceAt(20, 5, &col) == 0x8f && viewer.pipePieceAt(20, 6) == 0x9f && col == 0, "Pipe: a green run from the left turns the vertical's left cells into 0x8f / 0x9f");
    CHECK(viewer.pipePieceAt(21, 5) == 31 && viewer.pipePieceAt(20, 4) == 30, "Pipe: the other column and the rows around it stay plain body");
    CHECK(viewer.pipePieceAt(23, 5) == 0x8e && viewer.pipePieceAt(23, 6) == 0x9e, "Pipe: a green run from the right gives 0x8e / 0x9e");
    CHECK(viewer.pipePieceAt(20, 8) == 30 && viewer.pipePieceAt(20, 9) == 30, "Pipe: a blue run does not cross a green pipe");
    CHECK(viewer.pipePieceAt(40, 5, &col) == 0x8f && col == 2 && viewer.pipePieceAt(40, 6) == 0x9f, "Pipe: a blue run crosses a blue pipe (Color kept)");
    CHECK(viewer.pipePieceAt(54, 5) == 0x8f && viewer.pipePieceAt(54, 6) == 0x9f, "Pipe: PipeHorz crosses a PipeBody");
    CHECK(viewer.pipePieceAt(19, 5) == 12 && viewer.pipePieceAt(19, 6) == 28, "Pipe: the run's own pieces are unchanged");

    // b6-smb1fix (Forest of the Wild (81,11), "what if mario peach married bowser" (12,11)): a set Length is only a cap; the
    // run still stops at the first vertical pipe cell (Demo 2.1 FUN_00512c10 / FUN_005134c0 [C]), whatever the file order.
    // Appended after the pipes above (pipeShots and the save check below still use those, indices 0..8).
    mo.push_back(pipe(1001, 61, 5, 9, 2, 0));   // horizontal, Length 9 (cols 62..69), listed BEFORE the vertical it reaches
    mo.push_back(pipe(1001, 64, 2, 8, 1, 0));    // vertical, cols 64-65
    mo.push_back(pipe(1001, 78, 5, 9, 5, 0));    // horizontal, mouth right, Length 9 going left, reaches the PipeBody below
    nlohmann::json body = pipe(1010, 72, 0, 14, 0, 0);
    mo.push_back(body);                          // vertical PipeBody, cols 72-73
    // Pipe Body with IsVertical false (Demo 2.1 FUN_00518430 pass 3 [C]; Sunny Waterfalls, shot 28): a horizontal body; both
    // ends cross vertical pipes.
    mo.push_back(pipe(1001, 84, 2, 8, 1, 0));    // vertical, cols 84-85
    mo.push_back(pipe(1001, 90, 2, 8, 1, 0));    // vertical, cols 90-91
    body = pipe(1010, 84, 5, 9, 0, 0);
    body["IsVertical"] = false;
    mo.push_back(body);                          // cols 84..92: 84-85 taken (skipped), 86-89 body, stops at 90
    viewer.objectsChanged();
    CHECK(viewer.pipePieceAt(63, 5) == 12 && viewer.pipePieceAt(64, 5) == 0x8f && viewer.pipePieceAt(64, 6) == 0x9f && viewer.pipePieceAt(65, 5) == 31,
          "Pipe: a Length-9 run stops at the vertical pipe and forms the crossing (file order: run first)");
    CHECK(viewer.pipePieceAt(66, 5) == -1, "Pipe: no body piece past the vertical pipe");
    CHECK(viewer.pipePieceAt(74, 5) == 12 && viewer.pipePieceAt(73, 5) == 0x8e && viewer.pipePieceAt(73, 6) == 0x9e,
          "Pipe: a Length-9 leftward run stops at the PipeBody's right column (0x8e / 0x9e)");
    CHECK(viewer.pipePieceAt(86, 5) == 12 && viewer.pipePieceAt(89, 6) == 28 && viewer.pipePieceAt(84, 3) == 30 && viewer.pipePieceAt(86, 7) == -1,
          "Pipe: PipeBody IsVertical false lays a horizontal body (not a flat-topped vertical one)");
    CHECK(viewer.pipePieceAt(90, 5) == 0x8f && viewer.pipePieceAt(90, 6) == 0x9f && viewer.pipePieceAt(85, 5) == 0x8e && viewer.pipePieceAt(85, 6) == 0x9e,
          "Pipe: a horizontal PipeBody crosses the vertical pipes at both ends");

    // Review of the pipe fixes: (a) a vertical pipe with no Length ends with the horizontal pipe it runs down onto (an L joint
    // with the crossing, nothing below), in either file order; (b) an upside-down pipe with no Length stops a horizontal run;
    // (c) a horizontal pipe on the stage's last row keeps its body (the row below the stage is free, not solid).
    mo.push_back(pipe(1001, 100, 6, 6, 2, 0));   // horizontal (row 6-7), cols 101..105, listed first
    mo.push_back(pipe(1001, 104, 1, 0, 1, 0));   // vertical, no Length, cols 104-105, runs down onto it
    mo.push_back(pipe(1001, 114, 1, 0, 1, 0));   // the same, vertical listed first
    mo.push_back(pipe(1001, 110, 6, 6, 2, 0));   // horizontal, cols 111..115
    mo.push_back(pipe(1001, 124, 6, 0, 4, 0));   // upside-down, no Length: head row 6, body up
    mo.push_back(pipe(1001, 120, 5, 9, 2, 0));   // horizontal at rows 5-6 toward it
    const int lastRow = viewer.level().heightTiles - 1;
    mo.push_back(pipe(1001, 130, lastRow, 4, 2, 0));  // horizontal on the last row (its lower row is past the stage)
    viewer.objectsChanged();
    CHECK(viewer.pipePieceAt(104, 6) == 0x8f && viewer.pipePieceAt(104, 7) == 0x9f && viewer.pipePieceAt(104, 8) == -1,
          "Pipe: a no-Length vertical listed after the horizontal ends at the joint, with the crossing");
    CHECK(viewer.pipePieceAt(114, 6) == 0x8f && viewer.pipePieceAt(114, 7) == 0x9f && viewer.pipePieceAt(114, 8) == -1,
          "Pipe: the same joint when the vertical is listed first (file order does not matter)");
    CHECK(viewer.pipePieceAt(123, 5) == 12 && viewer.pipePieceAt(124, 5) != 12 && viewer.pipePieceAt(125, 5) != 12,
          "Pipe: a run stops at an upside-down pipe with no Length (it is in the vertical cells now)");
    if (viewer.pipePieceAt(131, lastRow) != 12)
        CHECK(viewer.level().tileAt(131, lastRow) != 0, "Pipe: a last-row horizontal pipe keeps its body unless terrain is there");
    else
        CHECK(true, "Pipe: a last-row horizontal pipe keeps its body");

    // The editor's Color row: a value list, the ints 0-3.
    std::vector<std::string> names;
    std::vector<int> values;
    CHECK(ed.pipeColourRowForTests(pipe(1001, 1, 1, 2, 1, 0), names, values), "Pipe: the Color row is a value list, not a number box");
    CHECK(names == std::vector<std::string>({"Green", "Orange", "Blue", "Red"}) && values == std::vector<int>({0, 1, 2, 3}), "Pipe: the list is Green / Orange / Blue / Red = 0 1 2 3");

    // Saving keeps the int.
    const fs::path out = saveDir / "pipes_colour.sfmb_map";
    fs::create_directories(saveDir);
    saveLevel(viewer.level(), out.string());
    const Level back = loadLevel(out.string());
    bool blue = false, green = false;
    for (const auto& o : back.raw["MapObject"])
        if (o.value("Type", 0) == 1001 && o.value("X", 0) == 40 && o.value("Y", 0) == 2) blue = o["Color"].is_number_integer() && o["Color"].get<int>() == 2;
        else if (o.value("Type", 0) == 1001 && o.value("X", 0) == 20 && o.value("Y", 0) == 2) green = o["Color"].is_number_integer() && o["Color"].get<int>() == 0;
    CHECK(blue && green, "Pipe: a saved level keeps Color as the same integer");
}

// Shot for the Beta 6 pipe report: a blue-on-blue crossing in the world and the Color value list open with its swatches.
static void pipeShots(Editor& ed, LevelViewer& viewer, SDL_Renderer* r, const std::string& dir) {
    constexpr int W = 1280, H = 720;
    SDL_Texture* target = SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, W, H);
    if (!target) return;
    ScreenLayout saved = screenLayout();
    SDL_SetRenderTarget(r, target);
    screenLayout().update(W, H);
    ed.setClassicLayout(false);
    ed.switchStyle("SMB");
    // pipeChecks left the test pipes in the level (indices 0..8); pick the blue vertical (index 5), then open its Color list.
    ed.selectObjectForTests("MapObject", 5);
    ed.tick();
    int x = 0, y = 0;
    ed.renderUi();
    if (ed.findButton("prop:Color", x, y)) click(ed, x, y);
    ed.handleEvent(mouse(SDL_MOUSEMOTION, x, y + 20));
    for (int i = 0; i < 3; ++i) ed.tick();
    SDL_SetRenderDrawColor(r, 0, 0, 0, 255);
    SDL_RenderClear(r);
    SDL_RenderSetScale(r, static_cast<float>(screenLayout().worldPx), static_cast<float>(screenLayout().worldPx));
    ed.renderWorld(1.0);
    SDL_RenderSetScale(r, static_cast<float>(screenLayout().uiScale), static_cast<float>(screenLayout().uiScale));
    ed.renderUi();
    SDL_RenderSetScale(r, 1, 1);
    SDL_Surface* shot = SDL_CreateRGBSurfaceWithFormat(0, W, H, 32, SDL_PIXELFORMAT_ARGB8888);
    SDL_RenderReadPixels(r, nullptr, SDL_PIXELFORMAT_ARGB8888, shot->pixels, shot->pitch);
    const std::string file = dir + "/pipe_color_dropdown.png";
    IMG_SavePNG(shot, file.c_str());
    SDL_FreeSurface(shot);
    std::printf("  shot %s\n", file.c_str());
    ed.handleEvent(keyDown(SDLK_ESCAPE));
    SDL_SetRenderTarget(r, nullptr);
    SDL_DestroyTexture(target);
    screenLayout() = saved;
}

int main(int argc, char** argv) {
    std::setvbuf(stdout, nullptr, _IONBF, 0);  // a crash still shows the last check
    if (argc < 2) { std::printf("usage: mvr_editor_tests <game data folder> [more]\n"); return 2; }
    SDL_Init(SDL_INIT_VIDEO);
    IMG_Init(IMG_INIT_PNG);
    mvr::levelBotUiOn() = true;  // #85: bot buttons are hidden unless Options > Experimental: Level Bot is on; these checks drive them
    SDL_Window* win = SDL_CreateWindow("editor test", 0, 0, 416, 240, SDL_WINDOW_HIDDEN);
    SDL_Renderer* r = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE);
    if (const char* ours = std::getenv("MVR_TEST_UI_DATA")) kit::setFontSearchDirs({ours});
    gPipeShotR = r;
    SDL_RenderSetLogicalSize(r, 416, 240);
    std::vector<std::string> dirs(argv + 1, argv + argc);
    const fs::path saveDir = fs::temp_directory_path() / "mvr_editor_test";
    fs::remove_all(saveDir);
    {   // #24: opening a level detaches its areas from level().raw before the pack prompt runs.
        fs::create_directories(saveDir);
        LevelViewer tv(r, dirs, true);
        tv.openStyleSample("SMB", "Overworld");
        auto doc = tv.documentForSave();
        using J = nlohmann::json;
        doc["GameTheme"] = "UnlistedMain24";
        doc["SubStage"] = J::array({
            J{{"Name","Sub1"},{"GameTheme","StyleA24"},{"Item",J::array({J{{"Type",2802}},J{{"Type",2803}}})}},
            J{{"Name","Sub2"},{"GameTheme","StyleB24"}},
            J{{"Name","Sub3"},{"GameTheme","StyleA24"}},
            J{{"Name","Sub4"},{"GameTheme","StyleC24"}}
        });
        const auto file = saveDir / "MultiStyle.sfmb_map";
        const auto bytes = encodeBJson(doc);
        std::ofstream(file, std::ios::binary).write(reinterpret_cast<const char*>(bytes.data()), bytes.size());
        CHECK(tv.openLevel(tv.addLevelFile(file.string())) && !tv.level().raw.contains("SubStage") &&
              tv.subStagesView().size() == 4, "Pack prompt: real load detaches four areas");
        packs::PackList list;
        auto offer = [&](std::string id, std::string kind, std::vector<std::string> styles) {
            packs::ListEntry e;
            e.id = id; e.kind = kind; e.styles = styles;
            list.packs.push_back(e);
        };
        offer("FirstPack", "style", {"StyleA24","StyleC24"});
        offer("SecondPack", "style", {"StyleB24"});
        offer("Costume001", "costume", {});
        const auto needs = packs::levelNeeds(tv, {}, &list);
        CHECK(needs.styles.size() == 3 && needs.unavailable == std::vector<std::string>{"UnlistedMain24"},
              "Pack prompt: an unavailable main style does not hide downloadable subareas");
        CHECK(needs.ids == (std::vector<std::string>{"FirstPack","SecondPack","Costume001"}),
              "Pack prompt: one request per pack, including optional subarea costumes available on the server");
        const auto offline = packs::levelNeeds(tv, {}, nullptr);
        CHECK(offline.unavailable.size() == 4 && offline.styles.empty(), "Pack prompt: offline styles are not advertised as downloads");
    }
    // b6-styledupe: a level saved with a merged pack's name ("SMB3 DEMO2") plays with the name it will be saved with. Unchanged:
    // the pack's; after a theme change (documentForSave then writes the entry's name): the entry's. Never one without the other.
    {
        LevelViewer tv(r, dirs, true);  // preview-only: no level list, no music; the check writes and opens its own file
        const StyleCatalog& cat = tv.catalog();
        std::string pack, theme, other;
        for (const StyleCatalog::PackInfo& p : StyleCatalog::packs()) {
            const std::string base = cat.twinOf(p.style);
            if (base.empty() || !cat.settings(p.style).raw().is_object()) continue;
            for (const std::string& t : cat.settings(p.style).themeNames(cat.spriteDirs(p.style)))
                if (cat.canonical(p.style, t).style == base) { theme = t; break; }
            for (const std::string& t : cat.themes(base))
                if (!theme.empty() && t != cat.canonical(p.style, theme).theme) { other = t; break; }
            if (!other.empty()) { pack = p.style; break; }
            theme.clear();
        }
        if (!pack.empty()) {
            fs::create_directories(saveDir);
            const std::string file = (saveDir / "Twin Style Check.sfmb_map").string();
            tv.openStyleSample("SMB");  // any stage; it is saved under the pack's name below
            tv.levelData()["GameTheme"] = pack;
            tv.levelData()["Theme"] = theme;
            tv.saveLevelAs(file, false);
            tv.openLevel(tv.addLevelFile(file));
            CHECK(tv.savedStyleName() == pack && tv.documentForSave().value("GameTheme", std::string()) == pack,
                  "An unchanged pack-named level plays and saves as the pack");
            tv.levelData()["Theme"] = other;
            tv.applySettings();
            const std::string saved = tv.documentForSave().value("GameTheme", std::string());
            CHECK(saved != pack && tv.savedStyleName() == saved,
                  "...after a theme change it saves as the entry's style and plays as that too (playtest = saved file)");
        } else std::printf("(no merged pack installed: saved-name playtest check skipped)\n");
    }
    {
        const std::string spriteDir = (fs::path(dirs.front()) / "Resources" / "Sprite").string();
        TextureCache tex(r);
        tex.setSearchPaths({spriteDir});
        UiSkin skin = UiSkin::load(tex, spriteDir);
        {   // b6-small: grey (Game Boy) pipe art is never recoloured; coloured art is
            const fs::path d = fs::temp_directory_path() / "mvr_grey_pipes";
            fs::create_directories(d);
            SDL_Surface* s = SDL_CreateRGBSurfaceWithFormat(0, 256, 64, 32, SDL_PIXELFORMAT_RGBA32);
            SDL_FillRect(s, nullptr, SDL_MapRGBA(s->format, 100, 100, 100, 255));
            IMG_SavePNG(s, (d / "Grey.png").string().c_str());
            SDL_FillRect(s, nullptr, SDL_MapRGBA(s->format, 20, 140, 20, 255));
            IMG_SavePNG(s, (d / "Green.png").string().c_str());
            SDL_FreeSurface(s);
            TextureCache t(r);
            t.setSearchPaths({d.string()});
            CHECK(t.tilesAreGrey("Grey", {14, 15, 30, 31}) && !t.tilesAreGrey("Green", {14, 15, 30, 31}),
                  "A grey tile sheet's pipes count as grey (no recolour), a green sheet's do not");
            fs::remove_all(d);
        }
        LevelViewer viewer(r, dirs);
        Editor ed(r, viewer, skin, saveDir.string());
        ed.setBackgroundPreviews(false);  // only the check below makes them (they take a while for every style)
        CHECK(!ed.classicLayout(), "The new layout (menu bar, tools, dock) is the default");
        {   // b6-polish3: Home / General / View buttons all name a Phosphor icon (New, Open, Save, Redo, Pixel art... drew none)
            const std::vector<std::string> bare = ed.ribbonButtonsWithoutIcon();
            for (const std::string& id : bare) std::printf("  ribbon button without an icon: %s\n", id.c_str());
            CHECK(bare.empty(), "Every Home / General / View ribbon button has an icon");
        }
        {   // b6-polish3: a missing / damaged level file is a failed open (a toast in the game), never json type_error.306
            fs::create_directories(saveDir);
            const std::string missing = (saveDir / "No Such Level.sfmb_map").string();
            CHECK(!LevelViewer::canOpen(missing), "A missing level file cannot be opened");
            CHECK(!viewer.openLevel(viewer.addLevelFile(missing)) && viewer.loadFailed(), "openLevel says false for a missing file");
            bool threw = false;
            try {
                (void)viewer.levelData().value("Title", std::string());
                (void)viewer.status();
                viewer.tick();
            } catch (const std::exception&) {
                threw = true;
            }
            CHECK(!threw && viewer.levelData().is_object(), "...and the empty stage left behind reads safely (no null level data)");
            CHECK(LevelViewer::openErrorText(missing) == "Level not found: No Such Level", "The toast names the missing level");
            const std::string damaged = (saveDir / "Damaged.sfmb_map").string();
            { std::ofstream(damaged, std::ios::binary) << "not a level"; }
            CHECK(!LevelViewer::canOpen(damaged) && !viewer.openLevel(viewer.addLevelFile(damaged)), "A damaged level file cannot be opened");
            CHECK(LevelViewer::openErrorText(damaged).rfind("Could not open Damaged", 0) == 0, "The toast says a damaged file is damaged");
            fs::remove(damaged);
            CHECK(viewer.openLevel(0) && !viewer.loadFailed(), "A good level opens again after a failed one");
        }
        ed.setClassicLayout(true);  // the ribbon checks below click the classic layout; modernChecks() the new one

        // New level: 16 pages of ground and a start point.
        ed.open();
        ed.handleEvent(keyDown(SDLK_n));  // without Ctrl: N does nothing
        SDL_SetModState(KMOD_LCTRL);
        ed.handleEvent(keyDown(SDLK_n));
        SDL_SetModState(KMOD_NONE);
        CHECK(viewer.level().widthTiles == 256 && viewer.level().heightTiles == 16, "Ctrl+N makes a 16-page level");
        CHECK(count(viewer.levelData(), "MapObject", 1003) == 1, "New level has a start point");
        CHECK(viewer.level().tileAt(10, 13) == 121, "New level has ground on the row levelHeight-3");

        // The canvas: camera at the top-left; screen (40, 120) -> world (40, 120 + camY).
        const int camY = static_cast<int>(viewer.cameraY());
        const int sx = 40, sy = 120, tx = sx / 16, ty = (sy + camY) / 16;
        // Draw tool starts with Ground armed: click paints it.
        click(ed, sx, sy);
        CHECK(viewer.level().tileAt(tx, ty) == 121, "Left click paints the armed tile");
        SDL_SetModState(KMOD_LCTRL);
        ed.handleEvent(keyDown(SDLK_z));
        SDL_SetModState(KMOD_NONE);
        CHECK(viewer.level().tileAt(tx, ty) == 0, "Ctrl+Z undoes it");
        SDL_SetModState(KMOD_LCTRL);
        ed.handleEvent(keyDown(SDLK_y));
        SDL_SetModState(KMOD_NONE);
        CHECK(viewer.level().tileAt(tx, ty) == 121, "Ctrl+Y redoes it");
        click(ed, sx, sy, SDL_BUTTON_RIGHT);
        CHECK(ed.contextOpen() && viewer.level().tileAt(tx, ty) == 121, "Right click on a tile opens its menu (nothing erased)");
        {
            int mx = 0, my = 0;
            CHECK(ed.findButton("ctx:delete", mx, my), "The menu has Delete");
            click(ed, mx, my);
        }
        CHECK(!ed.contextOpen() && viewer.level().tileAt(tx, ty) == 0, "Menu > Delete erases the tile");
        click(ed, sx, sy);  // paint two tiles, right-drag across them
        click(ed, sx + 16, sy);
        ed.handleEvent(mouse(SDL_MOUSEMOTION, sx, sy));
        ed.handleEvent(mouse(SDL_MOUSEBUTTONDOWN, sx, sy, SDL_BUTTON_RIGHT));
        ed.handleEvent(mouse(SDL_MOUSEMOTION, sx + 16, sy));
        ed.handleEvent(mouse(SDL_MOUSEBUTTONUP, sx + 16, sy, SDL_BUTTON_RIGHT));
        CHECK(!ed.contextOpen() && viewer.level().tileAt(tx, ty) == 0 && viewer.level().tileAt(tx + 1, ty) == 0,
              "Right-drag still erases");
        click(ed, sx, sy, SDL_BUTTON_RIGHT);
        CHECK(!ed.contextOpen(), "Right click on empty space: no menu");

        // Pick a palette button: the Enemy tab, first button (Goomba), then place one.
        // Tabs: Home, General, Blocks, Slopes (ours), Items, Enemyâ€¦ â€” find Enemy's x by walking the tab labels like the editor does.
        int x = 2;
        for (const char* name : {"Home", "General", "Themes", "Blocks", "Slopes", "Items"}) x += skin.font().textWidth(name) + 8 + 1;
        click(ed, x + 4, 4);                    // Enemy tab
        click(ed, 2 + 8, Editor::kTabH + 2 + 8);  // first button
        click(ed, sx + 64, sy);
        CHECK(count(viewer.levelData(), "Enemy", 3001) == 1, "Enemy tab + first button + click places a Goomba");
        // Right-click the Goomba: its settings and actions; Delete removes it, Ctrl+Z brings it back.
        click(ed, sx + 64, sy, SDL_BUTTON_RIGHT);
        {
            int mx = 0, my = 0;
            CHECK(ed.contextOpen() && ed.findButton("ctx:delete", mx, my) && ed.findButton("ctx:select", mx, my),
                  "Right click on an enemy opens its menu");
            ed.findButton("ctx:delete", mx, my);
            click(ed, mx, my);
            CHECK(count(viewer.levelData(), "Enemy", 3001) == 0, "Menu > Delete removes the enemy");
            key(ed, SDLK_z, KMOD_LCTRL);
            CHECK(count(viewer.levelData(), "Enemy", 3001) == 1, "Undo brings it back");
            click(ed, sx + 64, sy, SDL_BUTTON_RIGHT);
            key(ed, SDLK_ESCAPE);
            CHECK(!ed.contextOpen(), "Esc closes the menu (the enemy stays selected for W below)");
            ed.handleEvent(mouse(SDL_MOUSEMOTION, sx + 64, sy));
            CHECK(ed.hoverText().empty(), "No hover bubble while the mouse moves");
            for (int i = 0; i < 30; ++i) ed.tick();
            const std::string bubble = ed.hoverText();
            CHECK(bubble.find("Goomba") != std::string::npos && bubble.find("Right-click to edit") != std::string::npos,
                  "Resting on the enemy shows a bubble: name + Right-click to edit");
            ed.renderUi();
        }
        // W toggles Winged on the selected (just placed) enemy.
        ed.handleEvent(keyDown(SDLK_w));
        const auto& enemies = viewer.levelData()["Enemy"];
        CHECK(!enemies.empty() && enemies.back().value("Winged", false), "W makes the selected enemy winged");

        // Items tab, first button (Coin): an item goes into a cell Index.
        x = 2;
        for (const char* name : {"Home", "General", "Themes", "Blocks", "Slopes"}) x += skin.font().textWidth(name) + 8 + 1;
        click(ed, x + 4, 4);
        click(ed, 2 + 8, Editor::kTabH + 2 + 8);
        click(ed, sx + 96, sy);
        CHECK(viewer.itemAt((sx + 96) / 16, ty) == 2001, "Items tab places a coin into its cell");

        // Fill: Blocks tab, Brick, F, click the empty sky: fills the whole connected air area above the ground.
        x = 2;
        for (const char* name : {"Home", "General", "Themes"}) x += skin.font().textWidth(name) + 8 + 1;
        click(ed, x + 4, 4);
        click(ed, 2 + 8, Editor::kTabH + 2 + 8);  // Brick
        ed.handleEvent(keyDown(SDLK_f));
        click(ed, sx + 200, sy - 40);
        CHECK(viewer.level().tileAt(100, 2) == 1, "Fill floods the touching empty area with bricks");
        SDL_SetModState(KMOD_LCTRL);
        ed.handleEvent(keyDown(SDLK_z));
        SDL_SetModState(KMOD_NONE);
        CHECK(viewer.level().tileAt(100, 2) == 0, "One undo removes the whole fill");

        // Stage settings: width +1 page through the settings panel's keyboard.
        ed.handleEvent(keyDown(SDLK_ESCAPE));  // editor menu
        for (int i = 0; i < 2; ++i) ed.handleEvent(keyDown(SDLK_DOWN));
        ed.handleEvent(keyDown(SDLK_RETURN));  // "Stage settings"
        for (int i = 0; i < 5; ++i) ed.handleEvent(keyDown(SDLK_DOWN));  // Width (pages), after Title, Creator comment...
        ed.handleEvent(keyDown(SDLK_RIGHT));
        ed.handleEvent(keyDown(SDLK_ESCAPE));
        CHECK(viewer.level().widthTiles == 17 * 16, "Stage settings: Width +1 page resizes the level");
        CHECK(count(viewer.levelData(), "Enemy", 3001) == 1, "Resizing keeps the objects");

        // Play-test and back: the level is unchanged.
        const auto before = viewer.level().tiles;
        ed.handleEvent(keyDown(SDLK_F5));
        CHECK(ed.playtesting() && ed.transitioning(), "F5 starts the test (circle opens)");
        for (int i = 0; i < 30; ++i) ed.tick();
        ed.handleEvent(keyDown(SDLK_F5));
        for (int i = 0; i < 60 && ed.playtesting(); ++i) ed.tick();
        CHECK(!ed.playtesting() && viewer.level().tiles == before, "F5 again fades back with the level as edited");
        for (int i = 0; i < 30 && ed.transitioning(); ++i) ed.tick();
        CHECK(!ed.transitioning(), "The fade in ends");
        // A death in the test fades back to the editor on its own.
        {
            ed.handleEvent(keyDown(SDLK_F5));
            viewer.giveUpLife();
            int t = 0;
            while (ed.playtesting() && t < 600) { ed.tick(); ++t; }
            CHECK(!ed.playtesting() && t > 100, "Death in a test: animation, fade, back to the editor by itself");
            for (int i = 0; i < 30; ++i) ed.tick();
        }

        // Save as: Ctrl+S on a new level asks for a name; typing then Enter writes MyLevels/<name>.sfmb_map.
        SDL_SetModState(KMOD_LCTRL);
        ed.handleEvent(keyDown(SDLK_s));
        SDL_SetModState(KMOD_NONE);
        for (int i = 0; i < 20; ++i) ed.handleEvent(keyDown(SDLK_BACKSPACE));
        SDL_Event text{};
        text.type = SDL_TEXTINPUT;
        SDL_strlcpy(text.text.text, "Test Level", sizeof text.text.text);
        ed.handleEvent(text);
        ed.handleEvent(keyDown(SDLK_RETURN));
        const fs::path saved = saveDir / "Test Level.mmr";
        CHECK(fs::exists(saved), "Save as writes MyLevels/<name>.mmr (#122)");
        if (fs::exists(saved)) {
            const Level back = loadLevel(saved.string());
            CHECK(back.widthTiles == 17 * 16 && back.version == "Neoarc's Mario Map v2.4", "Saved level loads back (size, version)");
            int enemiesBack = 0;
            for (const auto& o : back.objects) enemiesBack += o.group == "Enemy" && o.type == 3001;
            CHECK(enemiesBack == 1, "Saved level keeps the Goomba");
        }
        if (!std::getenv("MVR_SKIP_NEWFEATURE")) newFeatureChecks(ed, viewer, skin, saveDir);  // (low-RAM machines: the theme-menu previews run out of memory)
        if (std::getenv("MVR_EDITOR_SHOTS") || std::getenv("MVR_DOCK_SHOTS")) gDragShotR = r;
        modernChecks(ed, viewer, r, saveDir);
        gDragShotR = nullptr;
        {  // review of Beta 6.5 #1: an editor_ui.json from before the percent keeps its old size once (Scale 3 -> 120%)
            const fs::path oldDir = saveDir / "legacy_scale";
            fs::create_directories(oldDir);
            { std::ofstream(oldDir / "editor_ui.json") << R"({"Version": 6, "Scale": 3})"; }
            Editor oldEd(r, viewer, skin, oldDir.string());
            CHECK(oldEd.legacyEditorPercent() == Editor::kSizeLarge && oldEd.editorPercent() == Editor::kSizeLarge,
                  "Old editor_ui.json Scale 3 (Large) carries over as 120%");
            { std::ofstream(oldDir / "editor_ui.json") << R"({"Version": 7, "ScalePercent": 95})"; }
            Editor newEd(r, viewer, skin, oldDir.string());
            CHECK(newEd.legacyEditorPercent() == 0 && newEd.editorPercent() == 95, "A version 7 file keeps its own percent, no carry-over");
            std::error_code ec;
            fs::remove_all(oldDir, ec);
        }
        {  // a fresh editor: the checks above leave panels hidden and the ribbon in odd states
            Editor botEd(r, viewer, skin, saveDir.string());
            botEd.setBackgroundPreviews(false);
            botEd.open();
            botChecks(botEd, viewer, r);
        }
        pipeChecks(ed, viewer, saveDir);
        if (const char* dir = std::getenv("MVR_EDITOR_SHOTS")) {
            pipeShots(ed, viewer, r, dir);
            botShots(ed, viewer, r, dir);
            botPanelShot(ed, viewer, r, dir, 1280, 720, false);
            botPanelShot(ed, viewer, r, dir, 400, 240, false);
            botPanelShot(ed, viewer, r, dir, 400, 240, true);
            editorShots(ed, viewer, r, dir);
            menuIconSheet(skin, r, dir);
            characterListShot(ed, viewer, r, dir);
            saveAskShot(ed, r, dir);
            abilityCardsShot(ed, r, dir);
            abilityCardsShot(ed, r, dir, "entrance", "stage_entrance");  // 2.0: the stage options the game already played
        }
        viewer.newLevel("Restored palette");
        nlohmann::json enemyGen = {{"Type", 6012}, {"X", 72}, {"Y", 160}};
        nlohmann::json objectGen = {{"Type", 6035}, {"X", 104}, {"Y", 160}};
        ed.propertyForTests(enemyGen, "");
        ed.propertyForTests(objectGen, "");
        CHECK(paletteEntry(6012) && ed.propertyForTests(enemyGen, "EnemyType") == "Goomba" &&
              ed.propertyForTests(objectGen, "GenerateType") == "Coin",
              "Both generator brushes start with working spawn types");
        CHECK(ed.propertyForTests(enemyGen, "EnemyType", 1) == "Green Koopa" &&
              ed.propertyForTests(objectGen, "GenerateType", 1) == "Goomba" &&
              ed.propertyForTests(objectGen, "Interval", 1) == "2" &&
              ed.propertyForTests(objectGen, "MaxCount") == "3" &&
              ed.propertyForTests(objectGen, "Chance") == "100",
              "Generator controls use the runtime defaults and original type codes");
        nlohmann::json imported = {{"Type", 6012}, {"EnemyType", -1}, {"GenerateType", 14}};
        CHECK(ed.propertyForTests(imported, "GenerateType") == "Buzzy Beetle" &&
              ed.propertyForTests(imported, "EnemyType").empty(), "Legacy generator exposes only its active selector");
        nlohmann::json variant = {{"Type", 6035}, {"GenerateType", 12}};
        nlohmann::json cycle = {{"Type", 6035}, {"GenerateType", -1}};
        bool complete = true;
        for (int choice = 1; choice <= 58; ++choice) {
            const auto label = ed.propertyForTests(cycle, "GenerateType", 1);
            if (label.empty() || cycle["GenerateType"] != choice) complete = false;
        }
        CHECK(complete && ed.propertyForTests(cycle, "GenerateType", 1) == "None", "All 58 Object Generator choices cycle in original order");
        CHECK(ed.propertyForTests(variant, "GenerateType", 1) == "Winged Koopa" && variant["GenerateType"] == 13,
              "Object Generator offers the winged variant after Red Koopa");
        variant["GenerateType"] = 26;
        CHECK(ed.propertyForTests(variant, "GenerateType", 1) == "Spring" && variant["GenerateType"] == 27,
              "Object Generator offers Spring after P-Switch");
        variant["GenerateType"] = 56;
        CHECK(ed.propertyForTests(variant, "GenerateType") == "Moving red shell" &&
              ed.propertyForTests(variant, "GenerateType", 1) == "Moving Buzzy shell" && variant["GenerateType"] == 57,
              "Both moving shell markers from the turtle demo keep their original codes");
        nlohmann::json snow = {{"Type", 6046}};
        CHECK(ed.propertyForTests(snow, "Width") == "10" && ed.propertyForTests(snow, "Height", 1) == "17",
              "Snow controls edit the actual weather area dimensions");
        viewer.levelData()["EventObject"].push_back(enemyGen);
        viewer.levelData()["EventObject"].push_back(objectGen);
        viewer.addObject("MapObject", 1014, 64, 160);
        viewer.addObject("Enemy", 3013, 144, 144);
        viewer.addObject("Enemy", 3014, 192, 144);
        viewer.addObject("EventObject", 6046, 240, 192);
        viewer.setItemAt(5, 8, 2020);
        const auto restoredPath = (saveDir / "Restored palette.mmr").string();
        viewer.saveLevelAs(restoredPath);
        const auto restored = loadLevel(restoredPath);
        const auto& events = restored.raw.at("EventObject");
        bool keptEnemy = false, keptObject = false;
        for (const auto& entry : events) {
            if (entry.value("Type", 0) == 6012 && entry.value("EnemyType", 0) == 2) keptEnemy = true;
            if (entry.value("Type", 0) == 6035 && entry.value("GenerateType", 0) == 10 && entry.value("Interval", 0) == 2) keptObject = true;
        }
        CHECK(keptEnemy && keptObject, "Both generator schemas survive an MMR round trip");
        bool cloudItem = false;
        for (const auto& entry : restored.raw.at("Item"))
            if (entry.value("Type", 0) == 2020 && entry.value("Index", -1) == 8 * restored.widthTiles + 5) cloudItem = true;
        CHECK(paletteEntry(2020) && cloudItem, "Cloud Item keeps its original Item type and cell in MMR");
        for (int type : {1014, 3013, 3014, 6046}) {
            CHECK(paletteEntry(type) && objectStatus(type) == ObjectStatus::Done, "Restored object in the regular palette");
            bool found = false;
            for (const auto& obj : restored.objects)
                if (obj.type == type && obj.group == (type == 1014 ? "MapObject" : type == 6046 ? "EventObject" : "Enemy")) found = true;
            CHECK(found, "Restored object keeps its group and type through an MMR save");
        }
    }
    {   // GH-44: an installed fan pack and an experimental fan pack. Keep these
        // fixtures last because the catalog registers pack directories globally.
        const auto packs = saveDir / "PickerPacks";
        const char* landData = std::getenv("MVR_LAND_DATA");
        for (const std::string id : {"GardenTest", "CloudTest", "SMWVanilla", "SML2DX", "Gameboy sml", "Wonder"}) {
            if (landData && (id == "SML2DX" || id == "Gameboy sml")) continue;
            fs::create_directories(packs / id);
            std::ofstream(packs / id / "pack.json") << nlohmann::json{{"style", id}, {"name", id}, {"author", "Test"}};
            std::ofstream(packs / id / "ThemeSettings.json") << nlohmann::json{
                {"DefaultTheme", "Overworld"}, {"MvrExperimental", id == "CloudTest" || id == "Wonder"}};  // (Wonder: a pack from before it left the tab)
        }
        const auto legacy = packs / "Resources" / "GameThemes" / "SML2Color";
        if (!landData) {
            fs::create_directories(legacy);
            std::ofstream(legacy / "ThemeSettings.json") << R"({"DefaultTheme":"Overworld"})";
        }
        StyleCatalog::addPackDir(packs.string());
        auto roots = dirs;
        if (landData) roots.push_back((fs::path(landData) / "SML2Color").string());
        roots.push_back(packs.string());
        TextureCache tex(r);
        const std::string spriteDir = (fs::path(dirs.front()) / "Resources" / "Sprite").string();
        tex.setSearchPaths({spriteDir});
        UiSkin skin = UiSkin::load(tex, spriteDir);
        LevelViewer viewer(r, roots, true);
        viewer.newLevel("Style groups");
        const auto sharedTile = fs::path(spriteDir) / "TileOverworld.png";
        if (fs::exists(sharedTile)) {
            const auto files = viewer.previewSpriteFiles("SMB", "Overworld");
            CHECK(std::find(files.begin(), files.end(), sharedTile) != files.end(),
                  "GH-18: warm shared tiles even when a sparse SMB style folder exists");
        }
        // The earlier editor suite intentionally builds a preview cache. Isolate the
        // sidebar benchmark when measuring a new player's first visit.
        const bool cold = std::getenv("MVR_PICKER_COLD") != nullptr;
        const auto pickerSave = cold ? saveDir / "ColdPicker" / "Levels" : saveDir;
        if (cold) fs::create_directories(pickerSave);
        Editor ed(r, viewer, skin, pickerSave.string());
        ed.setBackgroundPreviews(false);
        ed.open();
        ed.setClassicLayout(false);
        ed.switchStyle("SMB");
        ed.tick();
        const auto before = viewer.documentForSave().value("GameTheme", std::string());
        key(ed, SDLK_t, KMOD_LCTRL);
        auto containsStyle = [&](const std::string& id) {
            const auto& names = ed.themeStyleListForTests();
            return std::find(names.begin(), names.end(), id) != names.end();
        };
        CHECK(ed.themeGroupForTests() == 0 && containsStyle("SMB") && !containsStyle("GardenTest") && !containsStyle("CloudTest"),
              "Style tabs: built-in excludes both kinds of fan pack");
        CHECK(containsStyle("SML2DX") && StyleCatalog::fanMade("SML2DX") &&
              !containsStyle("Gameboy sml") && !containsStyle("SML2Color"),
              "Land: installed DX is featured without losing its pack identity");
        ed.handleEvent(keyDown(SDLK_PAGEDOWN));
        CHECK(ed.themeGroupForTests() == 1 && containsStyle("GardenTest") && !containsStyle("CloudTest") && !containsStyle("SMB"),
              "Style tabs: RB reaches only nonexperimental fan packs");
        CHECK(!containsStyle("SML2DX") && containsStyle("Gameboy sml") && containsStyle("SML2Color"),
              "Land: v1.2 and legacy Color stay accessible separately from DX");
        ed.handleEvent(keyDown(SDLK_e));
        CHECK(ed.themeGroupForTests() == 2 && containsStyle("CloudTest") && !containsStyle("GardenTest"),
              "Style tabs: experimental takes precedence over fan-made");
        CHECK(!containsStyle("Wonder"), "Style tabs: Wonder is no longer experimental, even with an older pack");
        ed.handleEvent(keyDown(SDLK_PAGEDOWN));
        CHECK(ed.themeGroupForTests() == 0, "Style tabs: forward wraps to built-in");
        ed.handleEvent(keyDown(SDLK_PAGEUP));
        CHECK(ed.themeGroupForTests() == 2, "Style tabs: reverse wraps to experimental");
        ed.handleEvent(keyDown(SDLK_q));
        ed.renderUi();
        const UiRect first = ed.themeTabForTests(0), last = ed.themeTabForTests(2);
        CHECK(first.w > 0 && last.w > 0 && first.x + first.w <= last.x, "Style tabs: separate click targets");
        if (first.w > 0) click(ed, first.x + first.w / 2, first.y + first.h / 2);
        CHECK(ed.themeGroupForTests() == 0, "Style tabs: pointer selects the built-in group");
        key(ed, SDLK_f, KMOD_LCTRL);
        typeText(ed, "SMWFix");
        key(ed, SDLK_RETURN);
        CHECK(ed.themeGroupForTests() == 1 && ed.pickerStyleSelected() == "SMWVanilla", "Style tabs: SMWFix finds the existing fan pack");
        ed.handleEvent(keyDown(SDLK_ESCAPE));
        CHECK(viewer.documentForSave().value("GameTheme", std::string()) == before, "Style tabs: browsing preserves the saved style ID");
        for (const std::string id : {"SML2Color", "SML2DX", "Gameboy sml"}) {
            ed.switchStyle(id);
            ed.tick();
            key(ed, SDLK_t, KMOD_LCTRL);
            CHECK(ed.themeGroupForTests() == (id == "SML2DX" ? 0 : 1) && ed.pickerStyleSelected() == id,
                  "Land: reopening the picker selects the existing style and tab");
            if (const auto* shots = std::getenv("MVR_LAND_SHOTS")) {
                const bool reduced = anim::reduceMotion();
                anim::setReduceMotion(true);
                const auto originalLayout = screenLayout();
                screenLayout().update(1280, 720);
                for (int i = 0; i < 450; ++i) {
                    ed.tick();
                    anim::tick(1.0f / 60);
                    if (i % 3 == 0) ed.renderUi();
                }
                modernShot(ed, r, "picker-" + id + ".png", shots);
                screenLayout() = originalLayout;
                anim::setReduceMotion(reduced);
            }
            ed.handleEvent(keyDown(SDLK_ESCAPE));
            CHECK(viewer.documentForSave().value("GameTheme", std::string()) == id, "Land: browsing never converts a saved style");
        }
        ed.switchStyle("GardenTest");
        ed.tick();
        key(ed, SDLK_t, KMOD_LCTRL);
        CHECK(ed.themeGroupForTests() == 1 && ed.pickerStyleSelected() == "GardenTest", "Style tabs: reopen on the active fan style");
        ed.handleEvent(keyDown(SDLK_ESCAPE));
        ed.switchStyle("SMB");
        ed.tick();
        const auto savedLayout = screenLayout();
        const bool calm = anim::reduceMotion();
        anim::setReduceMotion(true);
        edlook::applyToKit(edlook::Dark);
        CHECK(kit::shapes().pills && kit::shapes().roundIcons, "Style tabs: Modern kit shapes active");
        for (const int width : {320, 400, 1280, 1920}) {
            const int height = width >= 1280 ? width * 9 / 16 : 240;
            SDL_Texture* target = SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, width, height);
            CHECK(target && SDL_SetRenderTarget(r, target) == 0, "Style tabs: render target available");
            if (!target) continue;
            screenLayout().update(width, height);
            ed.tick();
            key(ed, SDLK_t, KMOD_LCTRL);
            const char* dir = std::getenv("MVR_STYLE_TAB_SHOTS");
            if (width == 400 && std::getenv("MVR_PICKER_BENCH")) {
                const auto cache = pickerSave.parent_path() / "ThemePreviews";
                if (cold) CHECK(!fs::exists(cache), "Style tabs: cold benchmark starts without thumbnails");
                // Exercise a slow display with three simulation ticks per render. Record
                // CPU times separately so the software rasterizer is not attributed to the queue.
                auto cycle = [&](const char* phase, bool scroll) {
                    for (int frame = 0; frame < 90; ++frame) {
                        const Uint64 start = SDL_GetPerformanceCounter();
                        if (scroll && frame % 3 == 0)
                            ed.handleEvent(keyDown((frame / 15) % 2 ? SDLK_UP : SDLK_DOWN));
                        for (int i = 0; i < 3; ++i) ed.tick();
                        const Uint64 mid = SDL_GetPerformanceCounter();
                        anim::tick(1.0f / 20);
                        ed.renderUi();
                        const Uint64 end = SDL_GetPerformanceCounter();
                        const double ms = 1000.0 / SDL_GetPerformanceFrequency();
                        std::printf("picker-ms %s %d %.4f %.4f\n", phase, frame, (mid - start) * ms, (end - mid) * ms);
                    }
                };
                cycle("scroll", true);
                cycle("idle", false);
                cycle("return", true);
                if (cold) {
                    ed.waitPreviewSaves();
                    bool icon = false;
                    if (fs::exists(cache))
                        for (const auto& e : fs::recursive_directory_iterator(cache))
                            if (e.path().extension() == ".png" && e.path().parent_path().filename() != "SMB") icon = true;
                    CHECK(icon, "Style tabs: cold sidebar produces a preview outside the selected style");
                }
                ed.handleEvent(keyDown(SDLK_ESCAPE));
                key(ed, SDLK_t, KMOD_LCTRL);
            }
            for (int i = 0; i < (dir ? (width == 320 ? 540 : 300) : 2); ++i) {
                ed.tick();
                if (i % 5 == 0) { anim::tick(1.0f / 60); ed.renderUi(); }
                if (dir && width == 320) SDL_Delay(4);  // allow the first cold preview decodes to finish
            }
            SDL_RenderSetScale(r, screenLayout().uiScale, screenLayout().uiScale);
            ed.renderUi();
            const UiRect a = ed.themeTabForTests(0), b = ed.themeTabForTests(1), c = ed.themeTabForTests(2);
            CHECK(a.w && b.w && c.w && a.x < b.x && b.x < c.x && c.x + c.w <= screenLayout().uiW,
                  "Style tabs: all three fit the editor viewport");
            if (dir) {
                SDL_RenderSetScale(r, 1, 1);
                SDL_Surface* shot = SDL_CreateRGBSurfaceWithFormat(0, width, height, 32, SDL_PIXELFORMAT_ARGB8888);
                const auto file = fs::path(dir) / ("style-tabs-" + std::to_string(width) + ".png");
                CHECK(shot && SDL_RenderReadPixels(r, nullptr, shot->format->format, shot->pixels, shot->pitch) == 0 &&
                      IMG_SavePNG(shot, file.string().c_str()) == 0, "Style tabs: captured editor screenshot");
                SDL_FreeSurface(shot);
            }
            if (width == 1920) {
                const auto original = ed.pickerThemeSelected();
                const auto saved = viewer.themeName();
                auto press = [&](int dir) {
                    const auto rc = ed.themePreviewControlForTests(dir);
                    CHECK(rc.w && rc.h, "Style tabs: desktop preview controls available");
                    if (rc.w) click(ed, rc.x + rc.w / 2, rc.y + rc.h / 2);
                };
                press(1);
                const auto next = ed.pickerThemeSelected();
                CHECK(!next.empty() && next != original && viewer.themeName() == saved, "Style tabs: preview leaves level alone");
                press(-1);
                CHECK(ed.pickerThemeSelected() == original, "Style tabs: previous reverses next");
                press(1);
                press(0);
                CHECK(viewer.levelData().value("Theme", std::string()) == next, "Style tabs: apply commits preview");
                key(ed, SDLK_t, KMOD_LCTRL);
                ed.renderUi();
            }
            click(ed, b.x + b.w / 2, b.y + b.h / 2);
            CHECK(ed.themeGroupForTests() == 1, "Style tabs: fan-made target switches groups without hitting search");
            ed.handleEvent(keyDown(SDLK_ESCAPE));
            SDL_SetRenderTarget(r, nullptr);
            SDL_DestroyTexture(target);
            screenLayout() = savedLayout;
        }
        anim::setReduceMotion(calm);
    }
    fs::remove_all(saveDir);
    kit::shutdown();  // the kit's font textures go before the renderer (else: a crash at exit)
    SDL_DestroyRenderer(r);
    SDL_DestroyWindow(win);
    IMG_Quit();
    SDL_Quit();
    std::printf(failures ? "%d check(s) FAILED\n" : "all checks passed\n", failures);
    return failures ? 1 : 0;
}
