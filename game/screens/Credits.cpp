// Credits (title > Credits).
// D1b: was the `Credits` code of app/main.cpp (tick, frame, event loop).
#include "game/screens/AppContext.h"
#include "game/screens/Screens.h"

namespace mvr::screens {

bool Credits::event(SDL_Event& e) {
    if (e.type == SDL_MOUSEWHEEL) {
        a.credits.wheel(e.wheel.y);
        return true;
    }
    if (e.type == SDL_MOUSEMOTION || e.type == SDL_MOUSEBUTTONDOWN) {
        const MenuPointer p = menuPointer(e);
        a.credits.pointer(p.mx + mvr::screenLayout().menuX, p.my + mvr::screenLayout().menuY, p.click);
        return true;
    }
    return false;
}

void Credits::update(const UiInput& in) {
    if (a.credits.update(in) == mvr::CreditsScreen::Action::Back) {
        a.title->showMenu();
        a.screen = ScreenId::Title;
    }
}

void Credits::music() {
    a.audio.playBGM("CreditsMenu");
}

const MenuScreenBase* Credits::menu() {
    return &a.credits;
}

void Credits::drawUi(SDL_Renderer* r, [[maybe_unused]] int uw, [[maybe_unused]] int uh) {
    a.credits.draw(r, a.skin);
}

}  // namespace mvr::screens
