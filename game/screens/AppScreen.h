#pragma once
// One app screen (D1b, docs/screens_refactor.md): everything one ScreenId does, in one class and one file
// (game/screens/<Name>.cpp). AppInput / AppFrame call the current screen's hooks at the points where the old
// `screen == Screen::X` code used to run, so the order of every check stays the same.
#include <SDL.h>
#include <array>
#include <memory>
#include "game/screens/ScreenId.h"

namespace mvr {

struct AppContext;
struct UiInput;
struct PadEvent;
struct TouchEdge;
class MenuScreenBase;

class AppScreen {
public:
    explicit AppScreen(AppContext& app) : a(app) {}
    virtual ~AppScreen() = default;

    // --- input (AppInput.cpp) ---
    // Before the F6 workshop / overlay keys (Options' text boxes). true = used: the event loop moves on.
    virtual bool earlyEvent(SDL_Event&) { return false; }
    // After the global keys, overlays, touch fingers and pads: mouse, wheel, typing, the screen's own keys. true = used.
    virtual bool event(SDL_Event&) { return false; }
    // Every key event left after the key -> menu input mapping (Play: pause, keys to the level).
    virtual void key(SDL_Event&, int /*action*/) {}
    // A pad button, before the generic pad -> menu input mapping (and before releases are dropped). true = used.
    virtual bool pad(const PadEvent&) { return false; }
    // A touch control edge, before the generic touch -> menu input mapping (and before releases are dropped). true = used.
    virtual bool touch(const TouchEdge&) { return false; }

    // --- tick (AppFrame.cpp) ---
    virtual void update(const UiInput& in) = 0;  // the screen's old `case` in the tick
    virtual void music() {}                      // the screen's old menu-music branch
    virtual const MenuScreenBase* menu() { return nullptr; }  // whose sound cue plays after update

    // --- frame (AppFrame.cpp) ---
    virtual void drawWorld(double alpha);  // the world pass; default: the level (viewer.render)
    virtual void drawUi(SDL_Renderer* r, int uw, int uh) = 0;  // the screen's old `case` in the UI pass

protected:
    // A mouse event in menu-area units (the old `mx` / `my`: UI canvas minus the centred 416x240 menu area's corner).
    struct MenuPointer {
        int mx = 0, my = 0;
        bool motion = false, click = false;  // click: a left button press
    };
    MenuPointer menuPointer(const SDL_Event& e) const;

    AppContext& a;
};

// The screens by id (one object each, made once). The current id is AppContext::screen; where Back goes stays in
// optionsReturn / changelogReturn / profileNav (docs/screens_refactor.md, "ScreenStack").
class ScreenStack {
public:
    void add(ScreenId id, std::unique_ptr<AppScreen> s) { screens_[static_cast<size_t>(id)] = std::move(s); }
    AppScreen* get(ScreenId id) const { return screens_[static_cast<size_t>(id)].get(); }

private:
    std::array<std::unique_ptr<AppScreen>, kScreenCount> screens_;
};

// Screens.cpp: every screen class, registered by id.
void makeScreens(AppContext& a, ScreenStack& stack);

}  // namespace mvr
