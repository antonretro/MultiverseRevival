#pragma once
// The display layer (D1b, docs/screens_refactor.md). Primary target: the window (world pass, then the UI canvas;
// Window::beginWorld / beginUi). Secondary target: the New 3DS bottom screen (Window::beginBottom; hasSecondary() is
// false elsewhere). D17 adds the Wii U GamePad as another secondary target and lets screens draw to it.
#include <SDL.h>
#include "engine/platform/Window.h"
#ifdef __3DS__
#include "platform/3ds/N3dsSystem.h"
#endif

namespace mvr {

struct AppContext;
struct ScreenFlags;

class Display {
public:
    explicit Display(AppContext& app) : a(app) {}
    static constexpr bool hasSecondary() { return Window::hasBottomScreen(); }
#ifdef __3DS__
    // The 3DS bottom screen's touch -> window mapping for what it shows now (the editor keeps its own mirror).
    n3ds::TouchMap touchMap() const;
#endif
    // The on-screen touch controls, on the window's own pixels (after endUi).
    void drawTouchOverlay(SDL_Renderer* r, const ScreenFlags& flags);
    // The secondary screen's frame (3DS bottom screen: the HUD, the editor's touch copy, Options, the stats cards).
    void drawSecondary(SDL_Renderer* r, const ScreenFlags& flags);

private:
    AppContext& a;
};

}  // namespace mvr
