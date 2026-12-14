// Help (the title's ? icon): its own screen, separate from Options (which is the gear icon and a button inside Help).
#include "game/screens/AppContext.h"
#include "game/screens/Screens.h"

namespace mvr::screens {

bool Help::event(SDL_Event& e) {
    if (e.type == SDL_MOUSEWHEEL) {
        a.helpScreen.wheel(e.wheel.y);
        return true;
    }
    if (e.type == SDL_MOUSEMOTION || e.type == SDL_MOUSEBUTTONDOWN || e.type == SDL_MOUSEBUTTONUP) {
        const MenuPointer p = menuPointer(e);
        const bool held = e.type == SDL_MOUSEBUTTONDOWN ? e.button.button == SDL_BUTTON_LEFT
                          : e.type == SDL_MOUSEMOTION  ? (e.motion.state & SDL_BUTTON_LMASK) != 0
                                                       : false;
        a.helpScreen.pointer(p.mx + mvr::screenLayout().menuX, p.my + mvr::screenLayout().menuY, e.type == SDL_MOUSEBUTTONDOWN && p.click, held);
        return true;
    }
    return false;
}

void Help::update(const UiInput& in) {
    switch (a.helpScreen.update(in)) {
        case mvr::HelpScreen::Action::Back:
            a.helpScreen.close();
            a.title->showMenu();
            a.screen = ScreenId::Title;
            break;
        case mvr::HelpScreen::Action::Tour:  // Beta 7: back to the title with the menu tour
            a.helpScreen.close();
            a.title->showMenu();
            a.title->startTour();
            a.screen = ScreenId::Title;
            break;
        case mvr::HelpScreen::Action::Options:  // Options, with Back returning to the title
            a.helpScreen.close();
            a.openOptions(ScreenId::Title);
            break;
        default: break;
    }
}

// The title music keeps playing under it.
void Help::music() { a.playTitleBgm(); }

void Help::drawUi(SDL_Renderer* r, [[maybe_unused]] int uw, [[maybe_unused]] int uh) {
    a.helpScreen.draw(r, a.skin);
}

}  // namespace mvr::screens
