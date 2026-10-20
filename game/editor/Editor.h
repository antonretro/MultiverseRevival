#pragma once
#include <cstdint>
#include <functional>
#include <map>
#include <string>
#include <vector>
#include <nlohmann/json.hpp>
#include "engine/ui/UiKit.h"
#include "game/editor/Palette.h"
#include "game/states/LevelViewer.h"
#include "game/states/MenuScreens.h"

union SDL_Event;
struct SDL_Renderer;

namespace mvr {

// The in-app level editor, laid out like the original SFMB MapEditor v8.3 (docs/editor.md) but drawn in the game's own
// UI style, inside the game: building and play-testing use the same engine.
//
// Screen (the world view is 416x240; the UI is drawn over it at the UI scale, engine/platform/Screen.h):
//   ribbon tabs     Home · General · Blocks · Items · Enemy · Gizmos · Events · Etc (the original ribbon's tabs)
//   ribbon strip    Home/General: command buttons; palette tabs: the original's buttons with DesignPalette icons,
//                   grouped by panel. A button holding several types (the original's drop-down) shows a corner mark;
//                   right-click it to pick the next type. Tab key hides the ribbon.
//   canvas          the level
//   property panel  the selected object's settings (right side)
//   status bar      mode · object name · GAME x,y · TILE x,y · stage · camera (the original's status bar fields)
//
// Tools (original): Select, Draw (armed by a palette button), Eraser, Fill ("Fill here with selected Tile"),
// Test start ("PlayBot": where Start test begins), Pick (middle click).
// Keys (original where they don't clash): F5 / P start-stop test, Ctrl+F5 test from the start point, Esc cancel / menu,
// Del delete, E eraser, S select, F fill, W winged and + / P? power-up on the selected enemy (W only), Ctrl+Z/Y undo/redo,
// Ctrl+C/X/V copy/cut/paste, Ctrl+N new, Ctrl+O open, Ctrl+S save, Ctrl+Shift+S save as, G grid, Tab ribbon,
// arrows / WASD / wheel scroll (Shift+wheel: vertical).
class Editor {
public:
    enum class Action { None, Exit };

    Editor(SDL_Renderer* r, LevelViewer& viewer, const UiSkin& skin, std::string saveDir);

    void open();
    void handleEvent(const SDL_Event& e);
    Action tick();
    // World pass (416x240, Window::beginWorld): the level and the grid / markers over it.
    void renderWorld(double alpha);
    // UI pass (Window::beginUi, UI units): ribbon, status bar, property panel, pop-ups. Mouse events must already be
    // in UI units (Window::toUi).
    void renderUi();

    bool playtesting() const { return mode_ == Mode::Playtest; }
    // Game pad (app/main.cpp drives it with synthetic keys and mouse events): true on the canvas with no pop-up,
    // and next / previous ribbon tab for the shoulder buttons.
    bool editing() const { return mode_ == Mode::Edit; }
    void cycleTab(int dir);

    static constexpr int kTabH = 11, kStripH = 20, kStatusH = 10;

private:
    enum class Mode { Edit, Playtest, Menu, Settings, Open, Prompt };
    enum class Tool { Select, Draw, Erase, Fill, PlayBot };
    struct ObjRef { std::string group; int index = -1; bool valid() const { return index >= 0; } };
    struct Region { int x0 = 0, y0 = 0, x1 = -1, y1 = -1; bool valid() const { return x1 >= x0 && y1 >= y0; } };
    struct Clip { int w = 0, h = 0; std::vector<uint16_t> tiles; nlohmann::json objects = nlohmann::json::object(); };
    struct Field {  // one row in the property / settings panels
        std::string key, label;
        enum Kind { Int, Float, Bool, Text, Enum, Choice } kind = Int;
        std::vector<std::string> options;  // Enum: labels for 0..n-1 (or values list); Choice: string values
        std::vector<int> values;           // Enum: stored values (empty = 0..n-1)
        double step = 1, min = -1e9, max = 1e9;
    };

    // --- actions ---
    void pushUndo();
    void undo();
    void redo();
    void markDirty() { dirty_ = true; }
    void save(bool askName);
    void saveTo(const std::string& name);
    void newLevel();
    void togglePlaytest(bool fromStart = false);
    void toast(std::string text);
    void command(const std::string& id);

    // --- canvas ---
    bool worldAt(int sx, int sy, int& wx, int& wy) const;  // screen -> world pixels, false over the UI
    int canvasTop() const { return ribbon_ ? kTabH + kStripH : 0; }
    int canvasBottom() const;
    ObjRef objectAt(int wx, int wy) const;
    nlohmann::json* objectJson(const ObjRef& ref);
    void applyDraw(int wx, int wy, bool startOfStroke);
    void eraseAt(int wx, int wy);
    void fillAt(int tx, int ty);
    void pick(int wx, int wy);
    void deleteSelection();
    void copySelection(bool cut);
    void paste(int tx, int ty);
    void moveSelectedTo(int wx, int wy);
    void toggleSelectedKey(const char* key);
    bool locked(ObjectGroup g) const;

    // --- panels ---
    std::vector<Field> objectFields(const nlohmann::json& o) const;
    std::vector<Field> settingsFields() const;
    std::string fieldValue(const Field& f, const nlohmann::json& data) const;
    void stepField(const Field& f, nlohmann::json& data, int dir, bool big);
    void editField(const Field& f, nlohmann::json* data, std::function<void(const std::string&)> changed);
    void prompt(std::string label, std::string value, std::function<void(const std::string&)> done);

    // --- input / drawing ---
    void handleEditEvent(const SDL_Event& e);
    // Returns true when the event was used by the panel.
    bool handlePanelEvent(const SDL_Event& e, const std::vector<Field>& fields, nlohmann::json& data, int& focus,
                          UiRect rc, const std::function<void(const std::string&)>& changed);
    void settingsChanged(const std::string& key);
    struct HitButton { UiRect rc; int tab = -1, panel = -1, button = -1; std::string command; };
    std::vector<HitButton> layoutStrip() const;
    // A palette button's types the open style allows (StyleRules); buttons with none are not shown.
    std::vector<PaletteEntry> shownVariants(int tab, int panel, int button) const;
    void drawRibbon();
    void drawStatus();
    void drawOverlays();
    void drawPanel(const char* title, const std::vector<Field>& fields, const nlohmann::json& data, int focus, UiRect rc);
    bool drawIcon(int icon, int x, int y, int size = 16, uint8_t alpha = 255);
    UiRect propertyRect() const;
    UiRect settingsRect() const;

    SDL_Renderer* r_;
    LevelViewer& viewer_;
    const UiSkin& skin_;
    std::string saveDir_;
    Mode mode_ = Mode::Edit;
    Tool tool_ = Tool::Draw;
    UiMenu menu_;
    StageSelectScreen openList_;

    // ribbon
    bool ribbon_ = true;
    int tab_ = 2;  // starts on the Blocks palette, like an armed Draw tool
    int stripScroll_ = 0;
    PaletteEntry current_{121, "Ground", 3};
    std::map<int, int> variant_;  // chosen variant per palette button (key tab*10000 + panel*100 + button)

    // canvas state
    int mouseX_ = -1, mouseY_ = -1;
    bool leftDown_ = false, rightDown_ = false, dragging_ = false;
    int dragStartX_ = 0, dragStartY_ = 0;  // world px
    bool grid_ = true;
    bool lockTiles_ = false, lockItems_ = false, lockObjects_ = false;
    bool hideTiles_ = false, hideItems_ = false, hideObjects_ = false;
    int scrollX_ = 0, scrollY_ = 0;
    double camX_ = 0, camY_ = 0;
    ObjRef selected_;
    Region region_;
    Clip clip_;
    int panelFocus_ = 0, settingsFocus_ = 0;
    bool panelHasKeys_ = false;  // arrow keys go to the property panel (after clicking it)

    // text prompt
    std::string promptLabel_, promptText_;
    std::function<void(const std::string&)> promptDone_;
    Mode promptReturn_ = Mode::Edit;

    // undo (whole-level snapshots, like the original's snapshot buffer)
    std::vector<LevelViewer::Snapshot> undo_, redo_;
    bool dirty_ = false;
    uint64_t lastAutoSave_ = 0;

    bool exit_ = false;
    std::string toast_;
    int toastTicks_ = 0;
    std::string hoverName_;
    uint64_t ticks_ = 0;
};

}  // namespace mvr
