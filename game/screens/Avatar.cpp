// The avatar painter (R6, ours), opened from the icon picker: Save keeps the picture, Esc / Cancel goes back.
// D1b: was the `Avatar` code of app/main.cpp (tick, frame, event loop).
#include "game/screens/AppContext.h"
#include "game/screens/Screens.h"

namespace mvr::screens {

bool Avatar::event(SDL_Event& e) {
    if (e.type == SDL_MOUSEMOTION || e.type == SDL_MOUSEBUTTONDOWN || e.type == SDL_MOUSEBUTTONUP) {
        // The painter takes menu-area coordinates: the window offset is taken off here.
        SDL_Event h = e;
        a.window.toUi(h);
        const bool motion = e.type == SDL_MOUSEMOTION;
        const int mx = (motion ? h.motion.x : h.button.x) - mvr::screenLayout().menuX;
        const int my = (motion ? h.motion.y : h.button.y) - mvr::screenLayout().menuY;
        if (motion) { h.motion.x = mx; h.motion.y = my; }
        else { h.button.x = mx; h.button.y = my; }
        a.handleAvatar(h);
        return true;
    }
    if (e.type == SDL_KEYDOWN) { a.handleAvatar(e); return true; }
    return false;
}

bool Avatar::pad(const PadEvent& p) {
    if (p.down && (p.button == mvr::PadButton::B || p.button == mvr::PadButton::Back)) {
        a.handleAvatar(a.keyEvent(SDLK_ESCAPE, true));
        return true;
    }
    return false;
}

bool Avatar::touch(const TouchEdge& t) {
    if (t.down && (t.button == mvr::TouchButton::Run || t.button == mvr::TouchButton::Back)) {
        a.handleAvatar(a.keyEvent(SDLK_ESCAPE, true));
        return true;
    }
    return false;
}

void Avatar::update([[maybe_unused]] const UiInput& in) {}

void Avatar::music() {
    if (a.optionsReturn == ScreenId::Title) a.audio.playBGM(mvr::TitleScreen::kBgm);  // Options over the title
}

void Avatar::drawUi(SDL_Renderer* r, int uw, int uh) {
    (void)uw; (void)uh;  // the painter draws its own scrim (kit)
    a.avatarPaint.setOrigin(mvr::screenLayout().menuX, mvr::screenLayout().menuY);  // its 416x240 area = the menu area
    a.avatarPaint.draw(r, a.skin);
}

}  // namespace mvr::screens
