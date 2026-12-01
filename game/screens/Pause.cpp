// The pause menu (Continue, Restart Stage, Give up 1 life, Sound settings, Go to Title); the stage music is held.
// D1b: was the `Pause` code of app/main.cpp (tick, frame, event loop).
#include "game/screens/AppContext.h"
#include "game/screens/Screens.h"

namespace mvr::screens {

using Fx = AppContext::Fx;
using Run = AppContext::Run;

bool Pause::event(SDL_Event& e) {
    if (e.type == SDL_MOUSEWHEEL) return true;
    if (e.type == SDL_MOUSEMOTION || e.type == SDL_MOUSEBUTTONDOWN) {
        const MenuPointer p = menuPointer(e);
        a.pause.pointer(p.mx, p.my, p.click);
        return true;
    }
    return false;
}

void Pause::update(const UiInput& in) {
    switch (a.pause.update(in)) {
        case mvr::PauseMenu::Action::Continue: a.screen = ScreenId::Play; break;
        case mvr::PauseMenu::Action::Restart:
            a.confirm.open("ARE YOU SURE TO RESTART ?!?");
            a.screen = ScreenId::Confirm;
            break;
        case mvr::PauseMenu::Action::GiveUp: a.viewer.giveUpLife(); a.screen = ScreenId::Play; break;
        case mvr::PauseMenu::Action::SoundSettings: a.openOptions(ScreenId::Pause); break;
        case mvr::PauseMenu::Action::GoToTitle:
            a.transition(Fx::FadeOut, 30, [&] {  // ours
                a.toTitle(false);
                if (a.fromHub) { a.levelsHub->resume(); a.screen = ScreenId::Levels; }  // a LEVELS stage goes back there
                else if (a.run != Run::None) a.runToPicker();  // a run goes back to its list (progress lost)
            });
            break;
        default: break;
    }
}

const MenuScreenBase* Pause::menu() {
    return &a.pause;
}

void Pause::drawUi(SDL_Renderer* r, [[maybe_unused]] int uw, [[maybe_unused]] int uh) {
    if (!mvr::Window::hasBottomScreen()) a.viewer.renderHud(); a.menuArea([&] { a.pause.draw(r, a.playSkin()); });
}

}  // namespace mvr::screens
