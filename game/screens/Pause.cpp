// The pause menu (Continue, Restart Stage, Give up 1 life, Options, Go to Title); the stage music is held.
// D1b: was the `Pause` code of app/main.cpp (tick, frame, event loop).
#include "game/screens/AppContext.h"
#include "game/screens/Screens.h"

namespace mvr::screens {

using Fx = AppContext::Fx;
using Run = AppContext::Run;

bool Pause::event(SDL_Event& e) {
    if (e.type == SDL_MOUSEWHEEL) {
        if (e.wheel.y) a.pause.guideStep(e.wheel.y > 0 ? -1 : 1);
        return true;
    }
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
        case mvr::PauseMenu::Action::Options: a.openOptions(ScreenId::Pause); break;  // the same Options as the title (Beta 6 #23)
        case mvr::PauseMenu::Action::EditLevel:  // Open in Editor: the player's own file, or a MyLevels copy (run progress ends)
            if (!a.openInEditor(a.viewer.currentFile(), a.fromHub)) a.screen = ScreenId::Play;
            break;
        case mvr::PauseMenu::Action::Screenshot:  // F12 for pad / touch: close the pause, save the next (clean) frame, toast
            a.screen = ScreenId::Play;
            a.screenshotQueued = true;
            break;
        case mvr::PauseMenu::Action::BugReport:  // Report a bug (Shift+F12): close the pause, zip the next (clean) frame + level + log, toast
            a.screen = ScreenId::Play;
            a.bugReportQueued = true;
            break;
        case mvr::PauseMenu::Action::GoToTitle:  // "Back to ...": where the stage was started from (AppContext::leavePlay)
            a.leavePlay();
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
    // A kit window over the whole canvas. The style's own UIElement art only with Options > Classic pause menus (Anthony, Beta 6: the
    // modern menu is the default in every style); the style skin `s` still gives the area colour either way.
    a.pause.draw(r, s, a.config.classicPauseMenus && &s != &a.skin, a.viewer.abilityFlags(), &a.intro.abilitySheet(), &a.config);
}

}  // namespace mvr::screens
