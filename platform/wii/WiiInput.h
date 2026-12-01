#pragma once
// Wii controllers for Multiverse Revival (ours): Wii Remote (sideways for play, IR pointer for menus and the editor),
// Nunchuk, Classic Controller and GameCube pads, read straight from libogc (WPAD / PAD) instead of SDL's joystick driver.
// Buttons become the game's pad buttons (engine/platform/GamePad.h, mapping in WiiInputMap.h); the pointer becomes the
// SDL mouse (motion, left / right buttons), so every screen that takes a mouse takes the pointer; SDL's Wii video driver
// draws its hand cursor there. WiiInput.cpp also replaces SDL's Wii event pump. Only built for the Wii (tools/build_wii.py).
#ifdef __WII__
#include <SDL.h>
#include <vector>
#include "engine/platform/GamePad.h"
#include "platform/wii/WiiInputMap.h"
#include "platform/wii/WiiScript.h"

namespace mvr::wii {

class WiiInput {
public:
    void init();
    // Once per frame, before SDL_PollEvent: reads every controller, sends the pointer to SDL as mouse motion / clicks
    // (when `pointerAllowed`: menus and the editor, not while playing), and appends pad button edges to `out`.
    // `quit` is set when Home is pressed.
    void poll(SDL_Window* window, SDL_Renderer* r, bool pointerAllowed, std::vector<PadEvent>& out, bool& quit);
    PadStyle style() const { return style_; }
    // wii_script.txt (WiiScript.h) asked for a screenshot this frame; reading it clears it.
    bool takeShot() { const bool s = shot_; shot_ = false; return s; }

private:
    Raw before_;
    uint32_t pad_ = 0;
    bool clickL_ = false, clickR_ = false, homeHeld_ = false;
    bool irOn_ = false, cursorShown_ = true;
    int irX_ = 0, irY_ = 0;
    uint32_t irSeenAt_ = 0;
    int resW_ = 0, resH_ = 0;
    PadStyle style_ = PadStyle::WiiRemote;
    std::vector<ScriptStep> script_;
    size_t scriptAt_ = 0;
    uint32_t startMs_ = 0;
    bool shot_ = false;
    void runScript(SDL_Window* window, std::vector<PadEvent>& out, bool& quit);
};

}  // namespace mvr::wii
#endif
