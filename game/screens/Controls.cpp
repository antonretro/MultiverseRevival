// Options > Controls: key and pad bindings.
// D1b: was the `Controls` code of app/main.cpp (tick, frame, event loop).
#include "game/screens/AppContext.h"
#include "game/screens/Screens.h"
#include "engine/platform/GamePad.h"

namespace mvr::screens {

bool Controls::event(SDL_Event& e) {
    if (e.type == SDL_MOUSEWHEEL) return true;
    if (e.type == SDL_MOUSEMOTION || e.type == SDL_MOUSEBUTTONDOWN) {
        const MenuPointer p = menuPointer(e);
        a.controls.pointer(p.mx + mvr::screenLayout().menuX, p.my + mvr::screenLayout().menuY, p.click);
        return true;
    }
    if (e.type == SDL_KEYDOWN && !e.key.repeat && a.controls.waiting()) {  // waiting for a key to bind
        if (a.controls.capture(e.key.keysym.sym) == mvr::ControlsScreen::Action::Changed) {
            a.config = a.controls.config;
            a.saveConfig();
        }
        return true;
    }
    return false;
}

bool Controls::pad(const PadEvent& p) {
    if (p.down && a.controls.waiting()) {  // waiting for a pad button to bind
        a.padRepeat.clear();  // a d-pad direction being bound is still held: no repeat after it
        if (a.controls.capturePad(p.button) == mvr::ControlsScreen::Action::Changed) {
            a.config = a.controls.config;
            a.saveConfig();
        }
        return true;
    }
    return false;
}

bool Controls::touch(const TouchEdge& t) {
    return a.controls.waiting();  // binding: the touch controls do nothing
}

void Controls::update(const UiInput& in) {
    switch (a.controls.update(in)) {
        case mvr::ControlsScreen::Action::Changed: a.config = a.controls.config; a.saveConfig(); break;
        case mvr::ControlsScreen::Action::Back:
            a.options.config = a.config;
            a.options.resume();
            a.screen = ScreenId::Options;
            break;
        default: break;
    }
}

void Controls::music() {
    if (a.optionsReturn == ScreenId::Title) a.audio.playBGM(mvr::TitleScreen::kBgm);  // Options over the title
}

const MenuScreenBase* Controls::menu() {
    return &a.controls;
}

void Controls::drawUi(SDL_Renderer* r, [[maybe_unused]] int uw, [[maybe_unused]] int uh) {
    a.controls.draw(r, a.skin);
}

}  // namespace mvr::screens
