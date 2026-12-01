// The jukebox (title > Music icon): every BGM track the installed games ship, by style. 1.0 title icon row.
#include "game/screens/AppContext.h"
#include "game/screens/Screens.h"

namespace mvr::screens {

bool Music::event(SDL_Event& e) {
    if (e.type == SDL_MOUSEWHEEL) {
        a.musicScreen.wheel(e.wheel.y);
        return true;
    }
    if (e.type == SDL_MOUSEMOTION || e.type == SDL_MOUSEBUTTONDOWN) {
        const MenuPointer p = menuPointer(e);
        a.musicScreen.pointer(p.mx + mvr::screenLayout().menuX, p.my + mvr::screenLayout().menuY, p.click);
        return true;
    }
    return false;
}

void Music::update(const UiInput& in) {
    if (a.musicScreen.update(in) == mvr::MusicScreen::Action::Back) {
        a.musicScreen.close();  // puts the title's audio folders back and stops the jukebox
        a.title->showMenu();
        a.screen = ScreenId::Title;
    }
}

// The jukebox plays its own tracks: no menu music here.
void Music::music() {}

void Music::drawUi(SDL_Renderer* r, [[maybe_unused]] int uw, [[maybe_unused]] int uh) {
    a.musicScreen.draw(r, a.skin);
}

}  // namespace mvr::screens
