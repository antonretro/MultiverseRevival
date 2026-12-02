// Chat / Friends (title icon row): what the feature will do, the player card, and a way to the Online settings.
#include "game/screens/AppContext.h"
#include "game/screens/Screens.h"

namespace mvr::screens {

bool Social::event(SDL_Event& e) {
    if (e.type == SDL_MOUSEWHEEL) return true;
    if (e.type == SDL_MOUSEMOTION || e.type == SDL_MOUSEBUTTONDOWN) {
        const MenuPointer p = menuPointer(e);
        a.socialScreen.pointer(p.mx + mvr::screenLayout().menuX, p.my + mvr::screenLayout().menuY, p.click);
        return true;
    }
    return false;
}

void Social::update(const UiInput& in) {
    switch (a.socialScreen.update(in)) {
        case mvr::SocialScreen::Action::Back:
            a.socialScreen.close();
            a.title->showMenu();
            a.screen = ScreenId::Title;
            break;
        case mvr::SocialScreen::Action::OnlineSettings:  // Options > Server, with Back going on to the title
            a.socialScreen.close();
            a.openOptions(ScreenId::Title);
            a.openServerScreen();
            break;
        default: break;
    }
}

// The title music keeps playing under it.
void Social::music() { a.audio.playBGM(mvr::TitleScreen::kBgm); }

void Social::drawUi(SDL_Renderer* r, [[maybe_unused]] int uw, [[maybe_unused]] int uh) {
    a.socialScreen.draw(r, a.skin);
}

}  // namespace mvr::screens
