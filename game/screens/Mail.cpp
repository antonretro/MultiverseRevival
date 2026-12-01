// Mail (title icon row): the local inbox.
#include "game/screens/AppContext.h"
#include "game/screens/Screens.h"

namespace mvr::screens {

bool Mail::event(SDL_Event& e) {
    if (e.type == SDL_KEYDOWN && !e.key.repeat) a.mailScreen.key(e.key.keysym.sym);  // Delete / U / A / Y; the arrows and Esc still map to the menu input
    if (e.type == SDL_MOUSEWHEEL) {
        a.mailScreen.wheel(e.wheel.y);
        return true;
    }
    if (e.type == SDL_MOUSEMOTION || e.type == SDL_MOUSEBUTTONDOWN) {
        const MenuPointer p = menuPointer(e);
        a.mailScreen.pointer(p.mx + mvr::screenLayout().menuX, p.my + mvr::screenLayout().menuY, p.click);
        return true;
    }
    return false;
}

void Mail::update(const UiInput& in) {
    if (a.mailScreen.update(in) == mvr::MailScreen::Action::Back) {
        a.mailScreen.close();
        a.title->showMenu();
        a.screen = ScreenId::Title;
    }
}

// The title music keeps playing under it.
void Mail::music() { a.audio.playBGM(mvr::TitleScreen::kBgm); }

void Mail::drawUi(SDL_Renderer* r, [[maybe_unused]] int uw, [[maybe_unused]] int uh) {
    a.mailScreen.draw(r, a.skin);
}

}  // namespace mvr::screens
