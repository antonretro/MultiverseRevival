#pragma once
#include <string>
#include "engine/ui/UiKit.h"
#include "game/states/MenuScreens.h"
#include "game/update/UpdateCheck.h"

namespace mvr {

// "Update available": opened from the title banner. Shows the new version, its date and title, the What's new lines, and three
// buttons: open the download page (the caller opens the link in the system browser), "Later", and "Turn off update checks".
// Where there is no browser (the Wii U) the link is shown as text instead and the first button is "Back".
// D13: a kit window (version badge, scrolling What's new list, buttons in the footer, the glide rim); the wheel scrolls the list.
// Pointer coordinates are window-UI units (menu-area units + the menu offset).
class UpdateScreen : public MenuScreenBase {
public:
    enum class Action { None, OpenLink, Back, TurnOff };

    // `canOpenLink`: the platform can open a browser. `link` = update::linkFor(info, platform).
    void open(const update::Info& info, const std::string& link, bool canOpenLink);
    void pointer(int x, int y, bool click);
    void wheel(int dy);
    Action update(const UiInput& in);
    void draw(SDL_Renderer* r, const UiSkin& skin) const;
    const std::string& link() const { return link_; }
    const UiMenu& menu() const { return menu_; }

private:
    update::Info info_;
    std::string link_;
    bool canOpen_ = true;
    UiMenu menu_;
    int ptrX_ = -1, ptrY_ = -1, pendingWheel_ = 0;
    bool pendingMove_ = false, pendingClick_ = false, dragBar_ = false;
    mutable pane::Chrome chrome_;
    mutable kit::FocusRim rim_;
    mutable anim::SpringValue sv_;  // the shown scroll of the changes list (u)
    mutable float top_ = 0, maxTop_ = 0, px_ = -1, py_ = -1;
    struct Hits {
        bool valid = false;
        kit::FRect win, list, track;
        std::vector<kit::FRect> btn;
    };
    mutable Hits hits_;
};

}  // namespace mvr
