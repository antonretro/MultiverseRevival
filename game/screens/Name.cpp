// The name screen (Options > Profile > Name, and once on the first launch): on-screen keyboard and typing.
// D1b: was the `Name` code of app/main.cpp (tick, frame, event loop).
#include "game/screens/AppContext.h"
#include "game/screens/Screens.h"
#include "game/profile/Shop.h"
#include "game/profile/NameFilter.h"

namespace mvr::screens {

bool Name::event(SDL_Event& e) {
    if (e.type == SDL_MOUSEWHEEL) return true;
    if (e.type == SDL_MOUSEMOTION || e.type == SDL_MOUSEBUTTONDOWN) {
        const MenuPointer p = menuPointer(e);
        a.namePrompt.pointer(p.mx, p.my, p.click);
        return true;
    }
    if (e.type == SDL_KEYDOWN) {  // typing; arrows still move the on-screen keyboard
        const SDL_Keycode k = e.key.keysym.sym;
        if ((k >= SDLK_a && k <= SDLK_z) || (k >= SDLK_0 && k <= SDLK_9) || k == SDLK_SPACE || k == SDLK_BACKSPACE ||
            k == SDLK_MINUS || k == SDLK_PERIOD || k == SDLK_RETURN || k == SDLK_ESCAPE) {
            a.namePrompt.typeKey(k, (SDL_GetModState() & KMOD_SHIFT) != 0);  // Enter / Esc finish on the next update
            return true;
        }
    }
    return false;
}

bool Name::pad(const PadEvent& p) {
    if (!p.down || p.repeat) return false;
    using namespace PadButton;
    if (p.button == Start) { a.namePrompt.pressKey("OK"); return true; }
    if (p.button == X) { a.namePrompt.pressKey("Del"); return true; }
    if (p.button == Y) { a.namePrompt.pressKey("Space"); return true; }
    return false;
}

void Name::update(const UiInput& in) {
#ifdef __3DS__
    if (a.wantsOsk() && !a.osk.active() && !nameOskShown_) {  // pad / touch: type on the shared on-screen keyboard
        nameOskShown_ = true;
        a.osk.open(a.namePrompt.rejected() ? mvr::namefilter::kRejectedText : "What's your name?", a.namePrompt.name(), mvr::profile::kMaxName, mvr::OnScreenKeyboard::Kind::Name,
                   [this](const std::string& t) { a.namePrompt.setName(t); a.namePrompt.pressKey("OK"); },
                   [this] { a.namePrompt.pressKey(a.firstRunSetup ? "Skip" : "Cancel"); });
        return;
    }
#endif
    // Everywhere else the screen's own big keyboard (kit pills) serves pad, touch and mouse: no second keyboard on top of it.
    if (const auto act = a.namePrompt.update(in); act != mvr::NamePromptScreen::Action::None) {
        nameOskShown_ = false;
        if (act == mvr::NamePromptScreen::Action::Done && !a.namePrompt.name().empty() && !mvr::namefilter::check(a.namePrompt.name()).ok) {
            a.namePrompt.reject();  // "That name can't be used, try another one.": stay on the name screen
            return;
        }
        if (act == mvr::NamePromptScreen::Action::Done && !a.namePrompt.name().empty()) {
            mvr::profile::Profile p = mvr::profile::current();
            const std::string newName = mvr::profile::cleanName(a.namePrompt.name());
            if (a.nameNeedsCoupon && !a.firstRunSetup && newName != p.name && mvr::shop::state().coupons > 0) mvr::shop::useCoupon();  // a rename costs a coupon
            p.name = newName;
            mvr::profile::setCurrent(p);
            a.saveConfig();
        }
        a.nameNeedsCoupon = false;
        if (a.firstRunSetup) {
            a.avatarPick.open(a.avatarIcons, mvr::profile::current().avatar, mvr::profile::current().slots, mvr::profile::current().activeSlot);
            a.screen = ScreenId::PickIcon;
        } else {
            a.profileScreen.resume();
            a.screen = ScreenId::Profile;
        }
    }
}

const MenuScreenBase* Name::menu() {
    return &a.namePrompt;
}

void Name::drawUi(SDL_Renderer* r, int uw, int uh) {
    a.namePrompt.setClassic(a.config.classicMenus);
    if (a.config.classicMenus) {  // Options > Menu look: Classic (the Beta 4 gold frame, in the menu area)
        a.skin.dim(r, uw, uh); a.menuArea([&] { a.namePrompt.draw(r, a.skin); });
        return;
    }
    mvr::kit::setStyle(a.viewer.styleName(), 0, a.config.uiAccent);  // the kit window with its own scrim
    a.namePrompt.draw(r, a.skin);
}

}  // namespace mvr::screens
