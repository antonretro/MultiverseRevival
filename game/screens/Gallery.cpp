// Screenshots (title Screenshots icon, was the Gallery): the pictures F12 took.
#include "game/screens/AppContext.h"
#include "game/screens/Screens.h"

namespace mvr::screens {

bool Gallery::event(SDL_Event& e) {
    if (e.type == SDL_MOUSEWHEEL) {
        a.galleryScreen.wheel(e.wheel.y);
        return true;
    }
    if (e.type == SDL_KEYDOWN && !e.key.repeat && e.key.keysym.sym == SDLK_DELETE) {
        a.galleryScreen.askDelete();
        return true;
    }
    if (e.type == SDL_MOUSEMOTION || e.type == SDL_MOUSEBUTTONDOWN) {
        const MenuPointer p = menuPointer(e);
        a.galleryScreen.pointer(p.mx + mvr::screenLayout().menuX, p.my + mvr::screenLayout().menuY, p.click);
        return true;
    }
    return false;
}

void Gallery::update(const UiInput& in) {
    if (a.galleryScreen.update(in) == mvr::GalleryScreen::Action::Back) {
        a.galleryScreen.close();
        a.title->showMenu();
        a.screen = ScreenId::Title;
    }
}

// The title music keeps playing under it.
void Gallery::music() { a.audio.playBGM(mvr::TitleScreen::kBgm); }

void Gallery::drawUi(SDL_Renderer* r, [[maybe_unused]] int uw, [[maybe_unused]] int uh) {
    a.galleryScreen.draw(r, a.skin);
}

}  // namespace mvr::screens
