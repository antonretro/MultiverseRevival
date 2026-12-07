#pragma once
// Player identity screens (ours, 1.0 Beta 4): the icon picker and "What's your name?". Both in the game's window style.
//   AvatarPickScreen  a grid of ready-made 16 x 16 icons (game/profile/AvatarPresets.h: character heads in a few styles,
//                     enemies, items), "Paint my own" as the first tile. Arrows / pad / mouse; confirm picks.
//   NamePromptScreen  the name, typed on the keyboard or on an on-screen keyboard (pad, TV remote, touch). Skippable.
// Shown on the first launch after the welcome screen, and from Options > Profile.
#include <SDL.h>
#include <string>
#include <utility>
#include <vector>
#include "engine/ui/UiKit.h"
#include "game/editor/PixelArtEditor.h"
#include "game/states/AdventureScreens.h"
#include "game/states/MenuScreens.h"

namespace mvr {

class AvatarPickScreen : public MenuScreenBase {
public:
    // C1b: the first row is "Paint" + the 10 saved slots (filled ones first), the built-in icons follow below.
    //   Pick          a built-in icon  (picked())
    //   PickSlot      a saved slot becomes the current avatar  (slot())
    //   Paint         paint a NEW avatar into the next free slot
    //   EditSlot      open slot slot() in the painter;  DuplicateSlot / DeleteSlot: copy / remove it (delete asks twice)
    enum class Action { None, Pick, PickSlot, Paint, EditSlot, DuplicateSlot, DeleteSlot, Back };
    static constexpr int kCols = 11, kCell = 34, kSlotCells = 10;
    void open(std::vector<std::pair<std::string, pixelart::Bitmap>> icons, const pixelart::Bitmap& current,
              std::vector<pixelart::Bitmap> slots = {}, int activeSlot = -1);
    // After an action changed the slots: shows the new list, keeps the focus where it was.
    void setSlots(std::vector<pixelart::Bitmap> slots, int activeSlot);
    Action update(const UiInput& in);
    // Keyboard shortcuts on a focused slot: E edit, D duplicate, Delete / X remove.
    void key(SDL_Keycode key);
    void pointer(int x, int y, bool click);
    // The dark kit window (striped header, pill buttons, the shared Back); Classic (Options > Menu look) = the Beta 4 gold pixel frame.
    void draw(SDL_Renderer* r, const UiSkin& skin) const;
    void drawClassic(SDL_Renderer* r, const UiSkin& skin) const;
    void setClassic(bool on) { classic_ = on; }
    // After Action::Pick: the chosen icon.
    const pixelart::Bitmap& picked() const { return icons_[static_cast<size_t>(focus_ - 1 - kSlotCells)].second; }
    int slot() const { return slot_; }    // after PickSlot / EditSlot / DuplicateSlot / DeleteSlot
    int focus() const { return focus_; }  // 0 = Paint, 1..10 = slots, 11.. = icons
    int count() const { return 1 + kSlotCells + static_cast<int>(icons_.size()); }
    bool deleteAsked() const { return deleteAsk_ >= 0; }  // the slot waits for a second Delete
    bool onSlot() const { return focus_ >= 1 && focus_ <= kSlotCells && focus_ - 1 < static_cast<int>(slots_.size()); }

private:
    UiRect cellRect(int i) const;
    UiRect barRect(int b) const;  // the Edit / Copy / Delete buttons under the grid (b = 0..2)
    Action slotAction(int which);  // 0 edit, 1 duplicate, 2 delete
    std::vector<std::pair<std::string, pixelart::Bitmap>> icons_;
    std::vector<pixelart::Bitmap> slots_;
    int activeSlot_ = -1;
    int focus_ = 0, current_ = -1, slot_ = -1, bar_ = -1, deleteAsk_ = -1;  // bar_: focused button, -1 = the grid
    std::string hoverSound_;  // set by pointer(), played once by update()
    int clicked_ = -1, lastX_ = -1, lastY_ = -1, clickedBar_ = -1;
    Action pending_ = Action::None;  // from key()
    struct Hits {
        bool valid = false;
        kit::FRect back, bar[3];
        std::vector<kit::FRect> cell;
    };
    mutable advui::Shell shell_;
    mutable Hits hits_;
    float ptrX_ = -1, ptrY_ = -1;  // the pointer in kit units
    bool classic_ = false;
};

class NamePromptScreen : public MenuScreenBase {
public:
    enum class Action { None, Done, Skip };
    void open(const std::string& name, bool firstRun);
    Action update(const UiInput& in);
    // Physical keyboard: letters, digits, space, Backspace, Enter (done), Escape (skip).
    Action typeKey(SDL_Keycode key, bool shift);
    // Pad shortcuts: presses the on-screen key with this label ("OK", "Del", "Space") on the next update.
    void pressKey(const std::string& label);
    void setName(const std::string& name) { draft_ = name; suggested_ = false; }  // the shared on-screen keyboard's text (typed, not suggested)
    // The typed name failed the name filter: shows "That name can't be used, try another one." (the caller keeps the prompt open).
    void reject() { error_ = true; errorFrame_ = frame_; sound_ = MenuSound::Pause; }
    bool rejected() const { return error_; }
    // The dice: a new random name ("Swift Koopa 42"), also the suggestion when the name is still the default.
    void rollName();
    void setSeedForTest(uint32_t s) { seed_ = s; }  // tests: the next dice roll is randomName(s + 1)
    void pointer(int x, int y, bool click);
    // The dark kit window: striped header, name field, big pill keys (3x the old ones at 1280x720, scaling with Options > UI size).
    void draw(SDL_Renderer* r, const UiSkin& skin) const;
    void drawClassic(SDL_Renderer* r, const UiSkin& skin) const;  // Options > Menu look: Classic (Beta 4 gold frame)
    void setClassic(bool on) { classic_ = on; }
    const std::string& name() const { return draft_; }
    int keyCount() const { return static_cast<int>(cells_.size()); }
    int focusKey() const { return focus_; }

private:
    Action press(int key);  // an on-screen key
    UiRect keyRect(int i) const;
    struct Cell {
        std::string label;  // a character (lower case; Shift capitalises it) or "Space" / "Del" / "Dice" / "Shift" / "Skip" / "Cancel" / "OK"
        int row;
        float x, w;  // position and width in key units (a row is 10 units wide)
    };
    void autoShift();  // Shift is on at the start of the name and after a space
    int moveRow(int from, int dir) const;
    std::vector<Cell> cells_;
    bool shift_ = true, classic_ = false;
    struct Hits {
        bool valid = false;
        kit::FRect back;
        std::vector<kit::FRect> key;
    };
    mutable advui::Shell shell_;
    mutable Hits hits_;
    float ptrX_ = -1, ptrY_ = -1;
    std::string draft_;
    bool firstRun_ = false, error_ = false, suggested_ = false;  // suggested_: the name is the random suggestion, the first key replaces it
    uint32_t seed_ = 1;
    int focus_ = 0, frame_ = 0, errorFrame_ = 0;
    int clicked_ = -1, lastX_ = -1, lastY_ = -1;
    Action pending_ = Action::None;  // Enter / Escape typed on the keyboard
};

}  // namespace mvr
