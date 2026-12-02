// The avatar painter (R6, ours), opened from the icon picker: Save keeps the picture, Esc / Cancel goes back.
// D1b: was the `Avatar` code of app/main.cpp (tick, frame, event loop).
#include <algorithm>
#include "game/screens/AppContext.h"
#include "game/screens/Screens.h"

namespace mvr::screens {

// Where the painter sits: the menu area, but never off the screen's left edge (the 3DS top screen's menu area starts at
// -8), and as wide as the screen allows (416, 400 or 320: the painter's right column follows; design pass 3DS fit).
static void placePainter(mvr::PixelArtEditor& p) {
    const mvr::ScreenLayout& L = mvr::screenLayout();
    const int ox = std::max(0, L.menuX);
    p.setOrigin(ox, L.menuY);
    mvr::PixelArtEditor::setLayoutWidth(std::min(416, L.uiW - ox));
}

bool Avatar::event(SDL_Event& e) {
    if (e.type == SDL_MOUSEMOTION || e.type == SDL_MOUSEBUTTONDOWN || e.type == SDL_MOUSEBUTTONUP) {
        // The painter takes menu-area coordinates: the window offset is taken off here.
        SDL_Event h = e;
        a.window.toUi(h);
        const bool motion = e.type == SDL_MOUSEMOTION;
        placePainter(a.avatarPaint);
        const int mx = (motion ? h.motion.x : h.button.x) - std::max(0, mvr::screenLayout().menuX);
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
    a.avatarResult(a.avatarPaint.pad(p.button, p.down));  // the painter's pad mapping (paint, tools, colours, save)
    return true;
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
    placePainter(a.avatarPaint);
    a.avatarPaint.draw(r, a.skin);
}

}  // namespace mvr::screens
