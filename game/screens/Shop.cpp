// The Shop (title Shop icon): coins buy extras (the name change coupon); Beta 7: costumes are free Packs downloads.
#include "game/screens/AppContext.h"
#include "game/screens/Screens.h"

namespace mvr::screens {

bool Shop::event(SDL_Event& e) {
    if (e.type == SDL_MOUSEWHEEL) {
        a.shopScreen.wheel(e.wheel.y);
        return true;
    }
    if (e.type == SDL_MOUSEMOTION || e.type == SDL_MOUSEBUTTONDOWN) {
        const MenuPointer p = menuPointer(e);
        a.shopScreen.pointer(p.mx + mvr::screenLayout().menuX, p.my + mvr::screenLayout().menuY, p.click);
        return true;
    }
    return false;
}

void Shop::update(const UiInput& in) {
    if (a.shopScreen.update(in) == mvr::ShopScreen::Action::Back) {
        a.shopScreen.close();
        if (a.shopReturn == ScreenId::Profile) {  // sent here from Profile > Name: back to Profile
            a.shopReturn = ScreenId::Title;
            a.screen = ScreenId::Profile;
        } else {
            a.title->showMenu();
            a.screen = ScreenId::Title;
        }
    }
}

// The title music keeps playing under it.
void Shop::music() { a.playTitleBgm(); }

void Shop::drawUi(SDL_Renderer* r, [[maybe_unused]] int uw, [[maybe_unused]] int uh) {
    a.shopScreen.draw(r, a.skin);
}

}  // namespace mvr::screens
