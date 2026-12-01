// Options > Profile (R6, ours): name, flag, avatar, icon colour.
// D1b: was the `Profile` code of app/main.cpp (tick, frame, event loop).
#include "game/screens/AppContext.h"
#include "game/screens/Screens.h"
#include "game/profile/Shop.h"

namespace mvr::screens {

bool Profile::event(SDL_Event& e) {
    if (e.type == SDL_MOUSEWHEEL) {
        a.profileScreen.wheel(e.wheel.y);
        return true;
    }
    if (e.type == SDL_MOUSEMOTION || e.type == SDL_MOUSEBUTTONDOWN) {
        const MenuPointer p = menuPointer(e);
        a.profileScreen.pointer(p.mx, p.my, p.click);
        return true;
    }
    if (a.profileScreen.editingName() && e.type == SDL_KEYDOWN) {
        if (a.profileScreen.typeKey(e.key.keysym.sym, (SDL_GetModState() & KMOD_SHIFT) != 0) ==
            mvr::ProfileScreen::Action::Changed)
            a.saveConfig();
        return true;
    }
    return false;
}

void Profile::update(const UiInput& in) {
    switch (a.profileScreen.update(in)) {
        case mvr::ProfileScreen::Action::Changed: a.saveConfig(); break;
        case mvr::ProfileScreen::Action::PaintAvatar:  // the icon grid; "Paint my own" opens the painter
            a.avatarPick.open(a.avatarIcons, mvr::profile::current().avatar, mvr::profile::current().slots, mvr::profile::current().activeSlot);
            a.screen = ScreenId::PickIcon;
            break;
        case mvr::ProfileScreen::Action::EditName:
            if (mvr::shop::state().coupons <= 0) {  // renaming costs a Name change coupon: send the player to the Shop for one
                a.shopScreen.open(a.args.dataDirs, "Renaming costs one Name change coupon (" + std::to_string(mvr::shop::kCouponPrice) + " coins).");
                a.shopReturn = ScreenId::Profile;
                a.screen = ScreenId::Shop;
                break;
            }
            a.nameNeedsCoupon = true;
            a.namePrompt.open(mvr::profile::current().name, false);
            a.screen = ScreenId::Name;
            break;
        case mvr::ProfileScreen::Action::Stats: a.openStats(); break;  // the stats screen opens over this one; Esc / Back returns
        case mvr::ProfileScreen::Action::Back:
            if (a.profileNav.leave() == ScreenId::Title) {  // opened from the title's chip: back to the title
                a.screen = ScreenId::Title;
                a.title->showMenu();
            } else {
                a.options.config = a.config;
                a.options.resume();
                a.screen = ScreenId::Options;
            }
            break;
        default: break;
    }
}

void Profile::music() {
    if (a.optionsReturn == ScreenId::Title) a.audio.playBGM(mvr::TitleScreen::kBgm);  // Options over the title
}

const MenuScreenBase* Profile::menu() {
    return &a.profileScreen;
}

void Profile::drawUi(SDL_Renderer* r, int uw, int uh) {
    a.skin.dim(r, uw, uh);
    a.menuArea([&] { a.profileScreen.draw(r, a.skin); });
}

}  // namespace mvr::screens
