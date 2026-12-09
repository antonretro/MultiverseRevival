#pragma once
// The shared shell of the D13 menu screens (credits, stage select, confirm, controls, update, server, what's new):
// the Options look in one place. A window over a scrim with a header strip (icon + title) and an optional footer strip,
// the open motion (scale 0.94 -> 1 + fade), button rows that stack when they do not fit, text wrapping, and the
// pointer conversion. Everything is the kit's (engine/ui/Kit.h); nothing here has its own colours.
#include <SDL_keycode.h>
#include <string>
#include <string_view>
#include <vector>
#include "engine/ui/Anim.h"
#include "engine/ui/Kit.h"

struct SDL_Renderer;

namespace mvr {

class UiSkin;

namespace pane {

using kit::FRect;
using kit::Icon;

constexpr float kSmall = 13.0f / 3, kBody = 14.0f / 3, kTitle = 20.0f / 3;

struct Frame {
    FRect win, head, body, foot;  // body lies between the header strip and the footer strip
    bool layered = false;
    float pOpen = 1;
    float px = 0;  // one device pixel in u
    bool compact = false;  // the 3DS-sized canvas (pixel font, 24 u touch targets)
    bool back = false;     // the shared Back shows in the top-left corner (setBack)
};

class Chrome {
public:
    void open() { openAt_ = anim::now(); }
    float openedFor() const { return anim::now() - openAt_; }
    // Loads the fonts, starts the kit canvas (draw in design units). Call before measuring text.
    const kit::Canvas& start(SDL_Renderer* r, const UiSkin& skin);
    // Scrim + window shell sized w x h (clamped to the canvas). headH / footH 0 = no strip.
    Frame shell(SDL_Renderer* r, float w, float h, float headH, float footH, float scrimAlpha = 0.55f);
    // The header's icon and title (left) and an optional right-aligned note.
    void title(SDL_Renderer* r, const Frame& f, Icon icon, std::string_view text, std::string_view note = {});
    // The glass rim, the open motion, the shared Back (when setBack), the end of the canvas.
    void finish(SDL_Renderer* r, const Frame& f);
    // The screen leaves through the shared Back (kit::backButton, design pass): shell() keeps the window under it and
    // finish() draws it with `st` (hover / pressed / focused). Its rect is kit::backRect(frame.compact).
    void setBack(bool on) { back_ = on; }
    void backState(kit::Interact st) { backSt_ = st; }
    // Frameless (the style's own pixel-art window draws the box, Classic box style): shell() lays out and dims but draws no kit
    // window, header strip, shadow or rim, and finish() no rounded rim, so nothing smooth or rounded shows round the art.
    void setFrameless(bool on) { frameless_ = on; }

private:
    kit::Layer layer_;
    float openAt_ = 0;
    bool back_ = false;
    bool frameless_ = false;
    kit::Interact backSt_;
};

// A UiSkin panel (the game's / the style's pixel-art window) over the kit rect `rc` (u), drawn at a whole number of device
// pixels per art pixel (floor of the canvas scale, at least 1) on whole device pixels: straight edges and crisp pixel-stepped
// corners at any window size, never resampled at a fractional scale. `plateText` (optional) is drawn centred on it in the
// skin's pixel font at that same scale.
void pixelPanel(SDL_Renderer* r, const UiSkin& skin, FRect rc, int style, std::string_view plateText = {});

// Window-UI coordinates (what main.cpp hands the pointer functions: menu-area units + the menu offset) -> kit units.
void toKit(int x, int y, float& px, float& py);
// The left mouse button is down (a finger on a touch screen counts: SDL turns touches into mouse events).
bool mouseHeld();

// One button of a footer / dialog row.
struct Btn {
    std::string label;
    Icon icon = Icon::None;
    bool primary = false;
};
float buttonW(const Btn& b, float height);
// Lays buttons out in `area`: one row, right-aligned (or left-aligned), when they fit; otherwise stacked full width from
// the top. `h` is each button's height.
std::vector<FRect> layoutButtons(const std::vector<Btn>& b, FRect area, float h, float gap, bool rightAlign = true);
// The height layoutButtons needs for `b` in a row `availW` wide.
float buttonsHeight(const std::vector<Btn>& b, float availW, float h, float gap);
// Height of a button: 16 u normally, 20 u on the touch-sized canvas.
float buttonH();

// Word wrap to maxW; `maxLines` 0 = no limit, else the last line is ellipsised.
std::vector<std::string> wrap(std::string_view s, float size, float maxW, int maxLines = 0, kit::Weight w = kit::Weight::Regular);

// A keycap-style pill with a label inside (key names in Controls); returns its width. Draws when r is non-null.
float keycap(SDL_Renderer* r, std::string_view label, float x, float cy, float height, bool accent = false);
// A thin scroll bar in `track`: `top` and `view` are in the same units as `total`.
void scrollbar(SDL_Renderer* r, FRect track, float top, float view, float total, bool hot);
// A soft fade of the window colour over the top / bottom `h` u of `area` (content scrolling under it).
void edgeFades(SDL_Renderer* r, FRect area, float h, bool top, bool bottom);

}  // namespace pane
}  // namespace mvr
