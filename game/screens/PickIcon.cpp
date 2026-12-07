// The avatar icon picker (Options > Profile > Avatar, and once on the first launch): presets, saved slots, Paint.
// D1b: was the `PickIcon` code of app/main.cpp (tick, frame, event loop).
#include "game/screens/AppContext.h"
#include "game/screens/Screens.h"

namespace mvr::screens {

bool PickIcon::event(SDL_Event& e) {
    if (e.type == SDL_MOUSEWHEEL) return true;
    if (e.type == SDL_MOUSEMOTION || e.type == SDL_MOUSEBUTTONDOWN) {
        const MenuPointer p = menuPointer(e);
        a.avatarPick.pointer(p.mx, p.my, p.click);
        return true;
    }
    if (e.type == SDL_KEYDOWN && !e.key.repeat) a.avatarPick.key(e.key.keysym.sym);  // E / D / Del on a slot (C1b)
    return false;
}

void PickIcon::update(const UiInput& in) {
    switch (const auto act = a.avatarPick.update(in); act) {
        case mvr::AvatarPickScreen::Action::Pick: {
            mvr::profile::Profile p = mvr::profile::current();
            p.avatar = a.avatarPick.picked();
            p.activeSlot = -1;  // a built-in icon, not one of the slots
            mvr::profile::setCurrent(p);
            a.saveConfig();
            if (a.firstRunSetup) { a.firstRunSetup = false; a.screen = ScreenId::Title; }
            else { a.profileScreen.resume(); a.screen = ScreenId::Profile; }
            break;
        }
        case mvr::AvatarPickScreen::Action::PickSlot: {  // C1b: a saved avatar becomes the current one
            mvr::profile::Profile p = mvr::profile::current();
            mvr::profile::useSlot(p, a.avatarPick.slot());
            mvr::profile::setCurrent(p);
            a.saveConfig();
            if (a.firstRunSetup) { a.firstRunSetup = false; a.screen = ScreenId::Title; }
            else { a.profileScreen.resume(); a.screen = ScreenId::Profile; }
            break;
        }
        case mvr::AvatarPickScreen::Action::Paint: a.firstRunSetup = false; a.openPaint(-1); break;
        case mvr::AvatarPickScreen::Action::EditSlot: a.openPaint(a.avatarPick.slot()); break;
        case mvr::AvatarPickScreen::Action::DuplicateSlot:
        case mvr::AvatarPickScreen::Action::DeleteSlot: {
            mvr::profile::Profile p = mvr::profile::current();
            if (a.avatarPick.slot() >= 0) {
                if (act == mvr::AvatarPickScreen::Action::DuplicateSlot) mvr::profile::duplicateSlot(p, a.avatarPick.slot());
                else mvr::profile::deleteSlot(p, a.avatarPick.slot());
            }
            mvr::profile::setCurrent(p);
            a.saveConfig();
            a.avatarPick.setSlots(mvr::profile::current().slots, mvr::profile::current().activeSlot);
            break;
        }
        case mvr::AvatarPickScreen::Action::Back:
            if (a.firstRunSetup) { a.firstRunSetup = false; a.screen = ScreenId::Title; }
            else { a.profileScreen.resume(); a.screen = ScreenId::Profile; }
            break;
        default: break;
    }
}

const MenuScreenBase* PickIcon::menu() {
    return &a.avatarPick;
}

void PickIcon::drawUi(SDL_Renderer* r, int uw, int uh) {
    a.avatarPick.setClassic(a.config.classicMenus);
    if (a.config.classicMenus) {  // Options > Menu look: Classic (the Beta 4 gold frame, in the menu area)
        a.skin.dim(r, uw, uh); a.menuArea([&] { a.avatarPick.draw(r, a.skin); });
        return;
    }
    mvr::kit::setStyle(a.viewer.styleName(), 0, a.config.uiAccent);  // the kit window with its own scrim
    a.avatarPick.draw(r, a.skin);
}

}  // namespace mvr::screens
