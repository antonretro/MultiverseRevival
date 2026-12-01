// Wii controllers (ours; see WiiInput.h and the mapping in WiiInputMap.h).
#ifdef __WII__
#include "platform/wii/WiiInput.h"
#include <ogc/pad.h>
#include <wiiuse/wpad.h>
#include <cmath>
#include <fstream>
#include <sstream>
#include "engine/platform/Vfs.h"

// SDL's own mouse senders (SDL_mouse_c.h). They are internal, but libSDL2.a is linked statically, so they resolve; unlike
// SDL_PushEvent they also update SDL_GetMouseState(), which the menus and the editor read for "button held".
extern "C" int SDL_SendMouseMotion(SDL_Window* window, Uint32 mouseID /* SDL_MouseID */, int relative, int x, int y);
extern "C" int SDL_SendMouseButton(SDL_Window* window, Uint32 mouseID /* SDL_MouseID */, Uint8 state, Uint8 button);

// Our replacement for SDL's Wii event pump (devkitPro SDL ogc-sdl-2.28, src/video/ogc/SDL_ogcevents.c). Its version reads
// WPAD a second time and turns the pointer into the mouse with B = left click and A = right click, also while playing; we
// want A = click, B = erase, and no pointer in play (WiiInput::poll does that). Defining all three of that file's symbols
// here keeps its object out of the link. Power / Reset (set by SDL2main's callbacks) still quit cleanly, and a USB keyboard
// still types.
extern "C" {
bool OGC_PowerOffRequested = false;
bool OGC_ResetRequested = false;
void OGC_PumpKeyboardEvents(void* videoDevice);
void OGC_PumpEvents(void* videoDevice) {
    if (OGC_ResetRequested || OGC_PowerOffRequested) {
        SDL_Event ev{};
        ev.type = SDL_QUIT;
        SDL_PushEvent(&ev);
        if (OGC_PowerOffRequested) SYS_ResetSystem(SYS_POWEROFF, 0, 0);
    }
    OGC_PumpKeyboardEvents(videoDevice);
}
}

namespace mvr::wii {
namespace {

constexpr uint32_t kPointerHideMs = 1500;  // the arrow goes away this long after the Remote stops pointing at the screen (ours)

void stickXY(const joystick_t& js, float& x, float& y) {
    // libogc: ang is in degrees from straight up, clockwise; mag 0..1.
    if (!(js.mag > 0.0f)) { x = y = 0; return; }
    const float a = js.ang * 3.14159265f / 180.0f;
    x = js.mag * std::sin(a);
    y = js.mag * std::cos(a);
}

uint32_t remoteBits(uint32_t h) {
    uint32_t b = 0;
    if (h & WPAD_BUTTON_UP) b |= Remote::Up;
    if (h & WPAD_BUTTON_DOWN) b |= Remote::Down;
    if (h & WPAD_BUTTON_LEFT) b |= Remote::Left;
    if (h & WPAD_BUTTON_RIGHT) b |= Remote::Right;
    if (h & WPAD_BUTTON_A) b |= Remote::A;
    if (h & WPAD_BUTTON_B) b |= Remote::B;
    if (h & WPAD_BUTTON_1) b |= Remote::One;
    if (h & WPAD_BUTTON_2) b |= Remote::Two;
    if (h & WPAD_BUTTON_PLUS) b |= Remote::Plus;
    if (h & WPAD_BUTTON_MINUS) b |= Remote::Minus;
    if (h & WPAD_BUTTON_HOME) b |= Remote::Home;
    return b;
}

uint32_t classicBits(uint32_t h) {
    const struct { uint32_t from, to; } m[] = {
        {WPAD_CLASSIC_BUTTON_UP, Classic::Up}, {WPAD_CLASSIC_BUTTON_DOWN, Classic::Down},
        {WPAD_CLASSIC_BUTTON_LEFT, Classic::Left}, {WPAD_CLASSIC_BUTTON_RIGHT, Classic::Right},
        {WPAD_CLASSIC_BUTTON_A, Classic::A}, {WPAD_CLASSIC_BUTTON_B, Classic::B}, {WPAD_CLASSIC_BUTTON_X, Classic::X},
        {WPAD_CLASSIC_BUTTON_Y, Classic::Y}, {WPAD_CLASSIC_BUTTON_FULL_L, Classic::L},
        {WPAD_CLASSIC_BUTTON_FULL_R, Classic::R}, {WPAD_CLASSIC_BUTTON_ZL, Classic::ZL},
        {WPAD_CLASSIC_BUTTON_ZR, Classic::ZR}, {WPAD_CLASSIC_BUTTON_PLUS, Classic::Plus},
        {WPAD_CLASSIC_BUTTON_MINUS, Classic::Minus}, {WPAD_CLASSIC_BUTTON_HOME, Classic::Home}};
    uint32_t b = 0;
    for (const auto& e : m)
        if (h & e.from) b |= e.to;
    return b;
}

uint32_t cubeBits(uint16_t h) {
    const struct { uint16_t from; uint32_t to; } m[] = {
        {PAD_BUTTON_UP, Cube::Up}, {PAD_BUTTON_DOWN, Cube::Down}, {PAD_BUTTON_LEFT, Cube::Left},
        {PAD_BUTTON_RIGHT, Cube::Right}, {PAD_BUTTON_A, Cube::A}, {PAD_BUTTON_B, Cube::B}, {PAD_BUTTON_X, Cube::X},
        {PAD_BUTTON_Y, Cube::Y}, {PAD_TRIGGER_Z, Cube::Z}, {PAD_TRIGGER_L, Cube::L}, {PAD_TRIGGER_R, Cube::R},
        {PAD_BUTTON_START, Cube::Start}};
    uint32_t b = 0;
    for (const auto& e : m)
        if (h & e.from) b |= e.to;
    return b;
}

}  // namespace

void WiiInput::init() {
    WPAD_Init();  // harmless when SDL's video driver already did
    PAD_Init();
    WPAD_SetDataFormat(WPAD_CHAN_ALL, WPAD_FMT_BTNS_ACC_IR);
    // SDL's Wii hand, set as an ordinary cursor: SDL's *default* cursor hides itself unless WPAD reports a valid IR
    // point for the mouse's id (so it never showed for a scripted pointer, a GameCube-pad cursor or an IR glitch).
    // poll() shows / hides it (SDL_ShowCursor). Only the hand's tilt with the Remote is lost.
    if (SDL_Cursor* hand = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_HAND)) SDL_SetCursor(hand);
    std::ifstream f(vfs::baseDir() + "wii_script.txt");
    if (f) {
        std::stringstream ss;
        ss << f.rdbuf();
        script_ = parseScript(ss.str());
        SDL_Log("WiiInput: wii_script.txt, %d steps", static_cast<int>(script_.size()));
    }
}

void WiiInput::runScript(SDL_Window* window, std::vector<PadEvent>& out, bool& quit) {
    if (scriptAt_ >= script_.size()) return;
    if (!startMs_) startMs_ = SDL_GetTicks();
    const double t = (SDL_GetTicks() - startMs_) / 1000.0;
    while (scriptAt_ < script_.size() && script_[scriptAt_].at <= t) {
        const ScriptStep& s = script_[scriptAt_++];
        SDL_Log("WiiInput script %.1f s: %s %d %d", s.at, s.what.c_str(), s.a, s.b);
        if (s.what == "shot") shot_ = true;
        else if (s.what == "quit") quit = true;
        else if (s.what == "pad") out.push_back({s.a, s.b != 0});
        else if (s.what == "point") {
            irX_ = s.a;
            irY_ = s.b;
            irSeenAt_ = SDL_GetTicks();
            SDL_SendMouseMotion(window, 0, 0, s.a, s.b);
        } else if (s.what == "click" || s.what == "rclick") {
            const Uint8 b = s.what == "click" ? SDL_BUTTON_LEFT : SDL_BUTTON_RIGHT;
            SDL_SendMouseButton(window, 0, SDL_PRESSED, b);
            SDL_SendMouseButton(window, 0, SDL_RELEASED, b);
        }
    }
}

void WiiInput::poll(SDL_Window* window, SDL_Renderer* r, bool pointerAllowed, std::vector<PadEvent>& out, bool& quit) {
    int ow = 640, oh = 480;
    if (r) SDL_GetRendererOutputSize(r, &ow, &oh);
    if (ow != resW_ || oh != resH_) {
        resW_ = ow;
        resH_ = oh;
        WPAD_SetVRes(WPAD_CHAN_ALL, static_cast<u32>(ow), static_cast<u32>(oh));
    }
    WPAD_ScanPads();
    PAD_ScanPads();

    Raw in;
    bool irNow = false;
    for (int ch = 0; ch < 4; ++ch) {
        WPADData* d = WPAD_Data(ch);
        if (!d || d->err != WPAD_ERR_NONE) continue;
        uint32_t b = remoteBits(d->btns_h);
        if (d->exp.type == WPAD_EXP_NUNCHUK) {
            in.nunchuk = true;
            if (d->btns_h & WPAD_NUNCHUK_BUTTON_Z) b |= Remote::Z;
            if (d->btns_h & WPAD_NUNCHUK_BUTTON_C) b |= Remote::C;
            float x, y;
            stickXY(d->exp.nunchuk.js, x, y);
            if (std::fabs(x) + std::fabs(y) > std::fabs(in.nx) + std::fabs(in.ny)) in.nx = x, in.ny = y;
        } else if (d->exp.type == WPAD_EXP_CLASSIC) {
            in.classic = true;
            in.classicButtons |= classicBits(d->btns_h);
            float x, y;
            stickXY(d->exp.classic.ljs, x, y);
            if (std::fabs(x) + std::fabs(y) > std::fabs(in.cx) + std::fabs(in.cy)) in.cx = x, in.cy = y;
        }
        in.remote |= b;
        if (!irNow && d->ir.valid) {  // the first Remote pointing at the screen drives the pointer
            irNow = true;
            irX_ = static_cast<int>(d->ir.x);
            irY_ = static_cast<int>(d->ir.y);
        }
    }
    for (int ch = 0; ch < 4; ++ch) {
        in.cube |= cubeBits(PAD_ButtonsHeld(ch));
        const float gx = PAD_StickX(ch) / 80.0f, gy = PAD_StickY(ch) / 80.0f;  // about +-80 at full tilt (ours)
        if (std::fabs(gx) + std::fabs(gy) > std::fabs(in.gx) + std::fabs(in.gy)) in.gx = gx, in.gy = gy;
    }

    const uint32_t now = SDL_GetTicks();
    if (irNow) irSeenAt_ = now;
    irOn_ = pointerAllowed && irNow;
    in.pointer = irOn_;
    style_ = styleFor(in, before_, style_);
    const Mapped m = mapInput(in);
    before_ = in;

    if (irOn_) SDL_SendMouseMotion(window, 0, 0, irX_, irY_);
    // Clicks: press only while pointing; a release is always sent so a button never sticks when the pointer leaves.
    const bool wantL = irOn_ && m.clickLeft, wantR = irOn_ && m.clickRight;
    if (wantL != clickL_) SDL_SendMouseButton(window, 0, wantL ? SDL_PRESSED : SDL_RELEASED, SDL_BUTTON_LEFT);
    if (wantR != clickR_) SDL_SendMouseButton(window, 0, wantR ? SDL_PRESSED : SDL_RELEASED, SDL_BUTTON_RIGHT);
    clickL_ = wantL;
    clickR_ = wantR;

    const uint32_t changed = m.pad ^ pad_;
    for (int b = 0; b < PadButton::Count; ++b)
        if (changed & (1u << b)) out.push_back({b, (m.pad >> b & 1u) != 0});
    pad_ = m.pad;

    if (m.home && !homeHeld_) quit = true;  // back to the Homebrew Channel
    homeHeld_ = m.home;
    runScript(window, out, quit);

    // The pointer: SDL's own Wii hand cursor (drawn by its video driver at the mouse position on every flip), shown in
    // menus and the editor while the Remote points at the screen and for a moment after; never while playing.
    const bool show = pointerAllowed && irSeenAt_ != 0 && now - irSeenAt_ <= kPointerHideMs;
    if (show != cursorShown_) {
        SDL_ShowCursor(show ? SDL_ENABLE : SDL_DISABLE);
        cursorShown_ = show;
    }
}

}  // namespace mvr::wii
#endif
