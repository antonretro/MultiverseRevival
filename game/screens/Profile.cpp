// The Profile screen (1.0): tabs Profile | Stats | Items, opened by the title's player card and by Options > Profile.
// D1b: was the `Profile` code of app/main.cpp (tick, frame, event loop). The screen itself is game/states/ProfileHub.
#include "engine/assets/StyleCatalog.h"
#include "game/screens/AppContext.h"
#include "engine/platform/GamePad.h"
#include "game/screens/Screens.h"
#include "game/profile/Shop.h"

namespace mvr::screens {

bool Profile::event(SDL_Event& e) {
    if (e.type == SDL_MOUSEWHEEL) {
        a.profileScreen.wheel(e.wheel.y);
        return true;
    }
    if (e.type == SDL_MOUSEMOTION || e.type == SDL_MOUSEBUTTONDOWN || e.type == SDL_MOUSEBUTTONUP) {
        const MenuPointer p = menuPointer(e);
        a.profileScreen.pointer(p.mx + mvr::screenLayout().menuX, p.my + mvr::screenLayout().menuY, e.type == SDL_MOUSEBUTTONDOWN, e.type == SDL_MOUSEBUTTONUP);
        return true;
    }
    return false;
}

bool Profile::pad(const PadEvent& p) {
    if (!p.down || a.profileScreen.tab() != mvr::ProfileHub::kStats) return false;
    if (p.button == PadButton::LeftTrigger) { a.statsScreen.key(SDLK_PAGEUP); return true; }
    if (p.button == PadButton::RightTrigger) { a.statsScreen.key(SDLK_PAGEDOWN); return true; }
    return false;
}

void Profile::update(const UiInput& in) {
    switch (a.profileScreen.update(in)) {
        case mvr::ProfileHub::Action::Changed: a.saveConfig(); break;
        case mvr::ProfileHub::Action::PaintAvatar:  // the icon grid; "Paint my own" opens the painter
            a.avatarPick.open(a.avatarIcons, mvr::profile::current().avatar, mvr::profile::current().slots, mvr::profile::current().activeSlot);
            a.screen = ScreenId::PickIcon;
            break;
        case mvr::ProfileHub::Action::EditName:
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
        case mvr::ProfileHub::Action::OpenShop:  // the Items tab's button
            a.profileScreen.close();
            a.shopScreen.open(a.args.dataDirs);
            a.shopReturn = ScreenId::Profile;
            a.screen = ScreenId::Shop;
            break;
        case mvr::ProfileHub::Action::Back:
            a.profileScreen.close();
            if (a.profileNav.leave() == ScreenId::Title) {  // opened from the title's player card: back to the title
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

void Profile::drawUi(SDL_Renderer* r, [[maybe_unused]] int uw, [[maybe_unused]] int uh) {
    const std::string& style = a.args.profileStyle.empty() ? a.viewer.styleName() : a.args.profileStyle;
    mvr::kit::setStyle(style, 0, a.config.uiAccent);
    a.statsScreen.setHd(mvr::StyleCatalog::isHdStyle(a.viewer.dataDirs(), style));  // HD style: the stat art scales smoothly
    a.profileScreen.draw(r, a.skin);
}

}  // namespace mvr::screens
