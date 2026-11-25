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
#include "game/states/MenuScreens.h"

namespace mvr {

class AvatarPickScreen : public MenuScreenBase {
public:
    enum class Action { None, Pick, Paint, Back };
    static constexpr int kCols = 11, kCell = 34;
    void open(std::vector<std::pair<std::string, pixelart::Bitmap>> icons, const pixelart::Bitmap& current);
    Action update(const UiInput& in);
    void pointer(int x, int y, bool click);
    void draw(SDL_Renderer* r, const UiSkin& skin) const;
    // After Action::Pick: the chosen icon.
    const pixelart::Bitmap& picked() const { return icons_[static_cast<size_t>(focus_ - 1)].second; }
    int focus() const { return focus_; }  // 0 = Paint my own, 1.. = icons
    int count() const { return static_cast<int>(icons_.size()) + 1; }

private:
    UiRect cellRect(int i) const;
    std::vector<std::pair<std::string, pixelart::Bitmap>> icons_;
    int focus_ = 0, current_ = -1;
    std::string hoverSound_;  // set by pointer(), played once by update()
    int clicked_ = -1, lastX_ = -1, lastY_ = -1;
};

class NamePromptScreen : public MenuScreenBase {
public:
    enum class Action { None, Done, Skip };
    void open(const std::string& name, bool firstRun);
    Action update(const UiInput& in);
    // Physical keyboard: letters, digits, space, Backspace, Enter (done), Escape (skip).
    Action typeKey(SDL_Keycode key, bool shift);
    void pointer(int x, int y, bool click);
    void draw(SDL_Renderer* r, const UiSkin& skin) const;
    const std::string& name() const { return draft_; }

private:
    Action press(int key);  // an on-screen key
    UiRect keyRect(int i) const;
    std::vector<std::string> keys_;  // one entry per on-screen key: a character, or "Space" / "Del" / "Skip" / "OK"
    std::string draft_;
    bool firstRun_ = false;
    int focus_ = 0, frame_ = 0;
    int clicked_ = -1, lastX_ = -1, lastY_ = -1;
    Action pending_ = Action::None;  // Enter / Escape typed on the keyboard
};

}  // namespace mvr
