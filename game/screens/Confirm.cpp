// Pause > Restart Stage: "ARE YOU SURE TO RESTART ?!?".
// D1b: was the `Confirm` code of app/main.cpp (tick, frame, event loop).
#include "game/screens/AppContext.h"
#include "game/screens/Screens.h"

namespace mvr::screens {

using Fx = AppContext::Fx;

bool Confirm::event(SDL_Event& e) {
    if (e.type == SDL_MOUSEWHEEL) return true;
    if (e.type == SDL_MOUSEMOTION || e.type == SDL_MOUSEBUTTONDOWN) {
        const MenuPointer p = menuPointer(e);
        a.confirm.pointer(p.mx + mvr::screenLayout().menuX, p.my + mvr::screenLayout().menuY, p.click);
        return true;
    }
    return false;
}

void Confirm::update(const UiInput& in) {
    switch (a.confirm.update(in)) {
        case mvr::ConfirmDialog::Action::Yes:
            a.transition(Fx::FadeOut, 20, [&] { a.startLevel(a.viewer.currentLevel()); });  // stage intro fades in
            break;
        case mvr::ConfirmDialog::Action::No: a.pause.resume(); a.screen = ScreenId::Pause; break;
        default: break;
    }
}

const MenuScreenBase* Confirm::menu() {
    return &a.confirm;
}

void Confirm::drawUi(SDL_Renderer* r, [[maybe_unused]] int uw, [[maybe_unused]] int uh) {
    if (!mvr::Window::hasBottomScreen()) a.viewer.renderHud();
    const UiSkin& s = a.playSkin();
    a.pause.draw(r, s, a.config.classicPauseMenus && &s != &a.skin);  // Options > Classic pause menus (Pause::drawUi)
    a.confirm.draw(r, s);
}

}  // namespace mvr::screens
