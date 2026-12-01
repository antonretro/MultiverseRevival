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
        a.pause.pointer(p.mx + mvr::screenLayout().menuX, p.my + mvr::screenLayout().menuY, p.click);  // window-UI coordinates (kit)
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
        case mvr::PauseMenu::Action::EditLevel:  // Open in Editor: the player's own file, or a MyLevels copy (run progress ends)
            if (!a.openInEditor(a.viewer.currentFile(), a.fromHub)) a.screen = ScreenId::Play;
            break;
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
    if (!mvr::Window::hasBottomScreen()) a.viewer.renderHud();
    const UiSkin& s = a.playSkin();
    a.pause.draw(r, s, &s != &a.skin);  // a kit window over the whole canvas; the style's own UIElement art when it ships one
}

}  // namespace mvr::screens
