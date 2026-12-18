#pragma once
// The display layer (D1b, docs/screens_refactor.md). Primary target: the window (world pass, then the UI canvas;
// Window::beginWorld / beginUi). Secondary target: the New 3DS bottom screen (Window::beginBottom; hasSecondary() is
// false elsewhere). D17 adds the Wii U GamePad as another secondary target and lets screens draw to it.
#include <SDL.h>
#include "engine/platform/Screen.h"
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
    // Where a screen's menu goes on the New 3DS (Beta 5 two-screen layout): Top = as on the PC (play, intro, result, world
    // map, editor; Options draws its own bottom panel); Native = the menu drawn on the bottom screen at 320x240 (screens
    // that lay out to the canvas: title, kit screens, pause...); Scaled = a 416x240 menu (the fixed menu-area screens)
    // drawn into a picture and shown on the bottom screen at 320 px wide. The top screen then shows the game / attract.
    enum class Bottom { Top, Native, Scaled };
    Bottom bottomMode() const;
    bool menuOnBottom() const { return bottomMode() != Bottom::Top; }
    // The loading spinner (b55) goes where the player is looking at the menu: the touch screen when it carries the menu, the
    // keyboard, the editor or Options; otherwise the top screen.
    bool loadingOnBottom() const;
    // The layout a bottom-screen menu is drawn and touched with (UI units = bottom-screen pixels, or the 416x240 canvas).
    ScreenLayout bottomLayout(Bottom mode) const;
    // The 3DS bottom screen's touch -> window mapping for what it shows now (the editor keeps its own mirror).
    n3ds::TouchMap touchMap() const;
#endif
    // The on-screen touch controls, on the window's own pixels (after endUi).
    void drawTouchOverlay(SDL_Renderer* r, const ScreenFlags& flags);
    bool touchVisible() const;
    // The secondary screen's frame (3DS bottom screen: the HUD, the editor's touch copy, Options, the stats cards).
    void drawSecondary(SDL_Renderer* r, const ScreenFlags& flags);

private:
    AppContext& a;
#ifdef __3DS__
    SDL_Texture* menuCanvas_ = nullptr;  // the 416x240 picture a Scaled menu is drawn into
#endif
};

}  // namespace mvr
