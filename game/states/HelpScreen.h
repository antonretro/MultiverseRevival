#pragma once
#include <SDL_keycode.h>
#include <algorithm>
#include <string>
#include <vector>
#include "engine/ui/Anim.h"
#include "engine/ui/Kit.h"
#include "engine/ui/UiKit.h"
#include "game/states/GameConfig.h"
#include "game/states/HelpContent.h"

struct SDL_Renderer;

namespace mvr {

// Help (title ? icon, ours): its own screen, separate from Options. Four pages on sliding tabs (Controls, How to play, Editor,
// Tips; game/states/HelpContent.h has the text, with the player's real key and pad bindings), a scrolling body, Back and an
// Options button (Options stays one click away). Keys / pad: Left / Right or Q / E (L / R) change the page, Up / Down scroll,
// Esc (B) goes back, Enter (A) on the Options button opens Options. Mouse / touch: click a tab or a button, wheel or drag to
// scroll. The first line is always fully reachable (clamped scrolling, like the jukebox).
class HelpScreen {
public:
    enum class Action { None, Back, Options, Tour };  // Tour (Beta 7): the title's menu tour again

    void open(const GameConfig& cfg);  // reads the bindings now; the screen opens on the Controls page
    bool active() const { return active_; }
    void close() { active_ = false; }

    Action update(const UiInput& in);
    void pointer(int uiX, int uiY, bool click, bool held = false);
    void wheel(int dy);
    void draw(SDL_Renderer* r, const UiSkin& skin);

    // State (tests, screenshots).
    int page() const { return page_; }
    void setPage(int p);
    const std::vector<help::Page>& pages() const { return pages_; }
    bool wikiOpen() const { return wikiOpen_; }
    int focusedButton() const { return focus_; }  // 0 = the page body / tabs, 1 = Back, 2 = Options
    // Scroll model (draw() sets the real numbers; tests set their own).
    void setLayout(float contentH, float viewH);
    float scrollOffset() const { return scroll_; }
    float maxScroll() const { return std::max(0.0f, contentH_ - viewH_); }
    void scrollBy(float dy);

private:
    bool active_ = false, pendingBack_ = false, pendingOptions_ = false, pendingTour_ = false, down_ = false, dragging_ = false;
    bool wikiOpen_ = false;
    kit::FRect wiki_{};
    kit::FRect tour_{};  // the footer's "Menu tour" button
    std::vector<help::Page> pages_;
    int page_ = 0, focus_ = 0;
    float scroll_ = 0, contentH_ = 0, viewH_ = 100;
    float px_ = -1, py_ = -1, pressY_ = 0, pressScroll_ = 0;
    std::vector<kit::FRect> tabRects_;
    kit::FRect back_{}, options_{}, body_{};
};

}  // namespace mvr
