// "Update available" (the title notice: U key or a click / tap on it).
// D1b: was the `Update` code of app/main.cpp (tick, frame, event loop).
#include "game/screens/AppContext.h"
#include "game/screens/Screens.h"
#include "engine/platform/OpenLink.h"

namespace mvr::screens {

bool Update::event(SDL_Event& e) {
    if (e.type == SDL_MOUSEWHEEL) {
        a.updateScreen.wheel(e.wheel.y);
        return true;
    }
    if (e.type == SDL_MOUSEMOTION || e.type == SDL_MOUSEBUTTONDOWN) {
        const MenuPointer p = menuPointer(e);
        a.updateScreen.pointer(p.mx + mvr::screenLayout().menuX, p.my + mvr::screenLayout().menuY, p.click);
        return true;
    }
    return false;
}

void Update::update(const UiInput& in) {
    switch (a.updateScreen.update(in)) {
        case mvr::UpdateScreen::Action::OpenLink:
            if (mvr::update::allowedUrl(a.updateScreen.link())) mvr::links::open(a.updateScreen.link());  // https, allow-listed hosts only; no browser: link + QR (N-21)
            break;
        case mvr::UpdateScreen::Action::TurnOff:
            a.config.checkUpdates = false;
            a.options.config.checkUpdates = false;
            a.saveConfig();
            a.updateAvailable = false;
            a.title->setUpdateNotice("");
            a.title->showMenu();
            a.screen = ScreenId::Title;
            break;
        case mvr::UpdateScreen::Action::Back: a.title->showMenu(); a.screen = ScreenId::Title; break;
        default: break;
    }
}

void Update::music() {
    a.playTitleBgm();
}

const MenuScreenBase* Update::menu() {
    return &a.updateScreen;
}

void Update::drawUi(SDL_Renderer* r, [[maybe_unused]] int uw, [[maybe_unused]] int uh) {
    a.updateScreen.draw(r, a.skin);
}

}  // namespace mvr::screens
