// Editor checks: drives the real editor with simulated mouse and keyboard events on a hidden window.
// Run: build/mvr_editor_tests <game data folder> [more folders]   (needs the original data; nothing is written to it)
#include <SDL.h>
#include <SDL_image.h>
#include <cstdio>
#include <filesystem>
#include <string>
#include "engine/assets/Level.h"
#include "engine/render/TextureCache.h"
#include "engine/ui/UiKit.h"
#include "game/editor/Editor.h"
#include "game/states/LevelViewer.h"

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

int main(int argc, char** argv) {
    if (argc < 2) { std::printf("usage: mvr_editor_tests <game data folder> [more]\n"); return 2; }
    SDL_Init(SDL_INIT_VIDEO);
    IMG_Init(IMG_INIT_PNG);
    SDL_Window* win = SDL_CreateWindow("editor test", 0, 0, 416, 240, SDL_WINDOW_HIDDEN);
    SDL_Renderer* r = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE);
    SDL_RenderSetLogicalSize(r, 416, 240);
    std::vector<std::string> dirs(argv + 1, argv + argc);
    const fs::path saveDir = fs::temp_directory_path() / "mvr_editor_test";
    fs::remove_all(saveDir);
    {
        const std::string spriteDir = (fs::path(dirs.front()) / "Resources" / "Sprite").string();
        TextureCache tex(r);
        tex.setSearchPaths({spriteDir});
        UiSkin skin = UiSkin::load(tex, spriteDir);
        LevelViewer viewer(r, dirs);
        Editor ed(r, viewer, skin, saveDir.string());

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
        CHECK(viewer.level().tileAt(tx, ty) == 0, "Right click erases");

        // Pick a palette button: the Enemy tab, first button (Goomba), then place one.
        // Tabs: Home, General, Blocks, Items, Enemy… — find Enemy's x by walking the tab labels like the editor does.
        int x = 2;
        for (const char* name : {"Home", "General", "Blocks", "Items"}) x += skin.font().textWidth(name) + 8 + 1;
        click(ed, x + 4, 4);                    // Enemy tab
        click(ed, 2 + 8, Editor::kTabH + 2 + 8);  // first button
        click(ed, sx + 64, sy);
        CHECK(count(viewer.levelData(), "Enemy", 3001) == 1, "Enemy tab + first button + click places a Goomba");
        // W toggles Winged on the selected (just placed) enemy.
        ed.handleEvent(keyDown(SDLK_w));
        const auto& enemies = viewer.levelData()["Enemy"];
        CHECK(!enemies.empty() && enemies.back().value("Winged", false), "W makes the selected enemy winged");

        // Items tab, first button (Coin): an item goes into a cell Index.
        x = 2;
        for (const char* name : {"Home", "General", "Blocks"}) x += skin.font().textWidth(name) + 8 + 1;
        click(ed, x + 4, 4);
        click(ed, 2 + 8, Editor::kTabH + 2 + 8);
        click(ed, sx + 96, sy);
        CHECK(viewer.itemAt((sx + 96) / 16, ty) == 2001, "Items tab places a coin into its cell");

        // Fill: Blocks tab, Brick, F, click the empty sky: fills the whole connected air area above the ground.
        x = 2;
        for (const char* name : {"Home", "General"}) x += skin.font().textWidth(name) + 8 + 1;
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
        for (int i = 0; i < 4; ++i) ed.handleEvent(keyDown(SDLK_DOWN));  // Width (pages)
        ed.handleEvent(keyDown(SDLK_RIGHT));
        ed.handleEvent(keyDown(SDLK_ESCAPE));
        CHECK(viewer.level().widthTiles == 17 * 16, "Stage settings: Width +1 page resizes the level");
        CHECK(count(viewer.levelData(), "Enemy", 3001) == 1, "Resizing keeps the objects");

        // Play-test and back: the level is unchanged.
        const auto before = viewer.level().tiles;
        ed.handleEvent(keyDown(SDLK_F5));
        CHECK(ed.playtesting(), "F5 starts the test");
        for (int i = 0; i < 30; ++i) ed.tick();
        ed.handleEvent(keyDown(SDLK_F5));
        CHECK(!ed.playtesting() && viewer.level().tiles == before, "F5 again returns with the level as edited");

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
        const fs::path saved = saveDir / "Test Level.sfmb_map";
        CHECK(fs::exists(saved), "Save as writes MyLevels/<name>.sfmb_map");
        if (fs::exists(saved)) {
            const Level back = loadLevel(saved.string());
            CHECK(back.widthTiles == 17 * 16 && back.version == "Neoarc's Mario Map v2.4", "Saved level loads back (size, version)");
            int enemiesBack = 0;
            for (const auto& o : back.objects) enemiesBack += o.group == "Enemy" && o.type == 3001;
            CHECK(enemiesBack == 1, "Saved level keeps the Goomba");
        }
    }
    fs::remove_all(saveDir);
    SDL_DestroyRenderer(r);
    SDL_DestroyWindow(win);
    IMG_Quit();
    SDL_Quit();
    std::printf(failures ? "%d check(s) FAILED\n" : "all checks passed\n", failures);
    return failures ? 1 : 0;
}
