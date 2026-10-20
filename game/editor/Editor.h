#pragma once
#include <cstdint>
#include <string>
#include <vector>
#include "engine/ui/UiKit.h"

union SDL_Event;
struct SDL_Renderer;

namespace mvr {

class LevelViewer;

// The in-app level editor. It edits the level open in the LevelViewer, so building and playing use the same engine:
// press P to play-test from the start point and P again to come back to the level as edited.
// This first version paints tiles; objects, level settings and the original editor's full tool set follow
// (docs/editor.md). Layout and controls are ours (placed by eye) in the game's own UI style.
//
// Mouse: left = paint, right = erase, middle = pick the tile under the cursor. Wheel = scroll (Shift: vertical).
// Keys:  arrows / WASD scroll, 1-9 choose a toolbar slot, T = tile picker, G = grid, Ctrl+Z / Ctrl+Y undo / redo,
//        Ctrl+S save, P = play-test, Esc = editor menu (Resume, Play test, Save, Exit editor).
class Editor {
public:
    enum class Action { None, Exit };

    Editor(SDL_Renderer* r, LevelViewer& viewer, const UiSkin& skin, std::string saveDir);

    void open();  // entering the editor (keeps the level the viewer has open)
    void handleEvent(const SDL_Event& e);
    Action tick();
    void render(double alpha);

    bool playtesting() const { return mode_ == Mode::Playtest; }
    uint16_t currentTile() const { return slots_[slot_]; }

    static constexpr int kToolbarH = 22;

private:
    enum class Mode { Edit, Picker, Menu, Playtest };
    struct Edit { int tx, ty; uint16_t before, after; };

    void paintAt(int sx, int sy, uint16_t id);
    void endStroke();
    void undo();
    void redo();
    void save();
    void togglePlaytest();
    void toast(std::string text);
    bool overToolbar(int sy) const { return sy >= 240 - kToolbarH; }
    int pickerHit(int sx, int sy) const;  // tile id under the cursor in the picker, or -1
    void drawToolbar();
    void drawPicker();

    SDL_Renderer* r_;
    LevelViewer& viewer_;
    const UiSkin& skin_;
    std::string saveDir_;
    Mode mode_ = Mode::Edit;
    UiMenu menu_;

    // Toolbar slots: ground, brick, "?", hidden, used, hard block, coin-ish defaults until the original palette is in.
    std::vector<uint16_t> slots_{121, 1, 2, 3, 5, 4, 0x3A, 6, 7};
    int slot_ = 0;

    int mouseX_ = -1, mouseY_ = -1;
    bool painting_ = false, erasing_ = false;
    bool grid_ = true;
    bool exit_ = false;
    int scrollX_ = 0, scrollY_ = 0;  // held direction keys
    double camX_ = 0, camY_ = 0;
    int pickerScroll_ = 0;

    std::vector<Edit> stroke_;
    std::vector<std::vector<Edit>> undo_, redo_;

    std::string toast_;
    int toastTicks_ = 0;
    uint64_t ticks_ = 0;
};

}  // namespace mvr
