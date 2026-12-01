#pragma once
// Wii controllers for Multiverse Revival (ours): Wii Remote (sideways for play, IR pointer for menus and the editor),
// Nunchuk, Classic Controller and GameCube pads, read straight from libogc (WPAD / PAD) instead of SDL's joystick driver.
// Buttons become the game's pad buttons (engine/platform/GamePad.h, mapping in WiiInputMap.h); the pointer becomes the
// SDL mouse (motion, left / right buttons), so every screen that takes a mouse takes the pointer. An arrow is drawn
// where it points. Only built for the Wii (tools/build_wii.py).
#ifdef __WII__
#include <SDL.h>
#include <vector>
#include "engine/platform/GamePad.h"
#include "platform/wii/WiiInputMap.h"

namespace mvr::wii {

class WiiInput {
public:
    void init();
    // Once per frame, before SDL_PollEvent: reads every controller, sends the pointer to SDL as mouse motion / clicks
    // (when `pointerAllowed`: menus and the editor, not while playing), and appends pad button edges to `out`.
    // `quit` is set when Home is pressed.
    void poll(SDL_Window* window, SDL_Renderer* r, bool pointerAllowed, std::vector<PadEvent>& out, bool& quit);
    PadStyle style() const { return style_; }
    // The pointer arrow, in the renderer's output pixels (call after the UI pass, at scale 1).
    void drawCursor(SDL_Renderer* r) const;

private:
    Raw before_;
    uint32_t pad_ = 0;
    bool clickL_ = false, clickR_ = false, homeHeld_ = false;
    bool irOn_ = false;
    int irX_ = 0, irY_ = 0;
    uint32_t irSeenAt_ = 0;
    int resW_ = 0, resH_ = 0;
    PadStyle style_ = PadStyle::WiiRemote;
};

}  // namespace mvr::wii
#endif
