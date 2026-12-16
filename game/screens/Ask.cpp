// A yes / no question over the current screen (delete a save, the tutorial offer, the castle save prompt).
// D1b: was the `Ask` code of app/main.cpp (tick, frame, event loop).
#include "game/screens/AppContext.h"
#include "game/screens/Screens.h"

namespace mvr::screens {

bool Ask::event(SDL_Event& e) {
    if (e.type == SDL_MOUSEWHEEL) return true;
    if (e.type == SDL_MOUSEMOTION || e.type == SDL_MOUSEBUTTONDOWN) {
        const MenuPointer p = menuPointer(e);
        a.ask.pointer(p.mx + mvr::screenLayout().menuX, p.my + mvr::screenLayout().menuY, p.click);
        return true;
    }
    return false;
}

void Ask::update(const UiInput& in) {
    if (const auto act = a.ask.update(in); act != mvr::ConfirmDialog::Action::None) {
        auto then = std::move(a.askThen);
        a.askThen = nullptr;
        if (then) then(act == mvr::ConfirmDialog::Action::Yes);
    }
}

void Ask::music() {
    if (a.askOverPause) return;  // over a paused stage (Pause > Options): its music stays as the pause left it
    if (a.askOverMap || a.askOverHub) a.audio.playBGM(mvr::LevelsHub::kBgm);
    else a.playTitleBgm();  // over the world map: its music
}

const MenuScreenBase* Ask::menu() {
    return &a.ask;
}

void Ask::drawUi(SDL_Renderer* r, int uw, int uh) {
    if (a.askOverMap) {
        a.mapScreen.drawSea(r, uw, uh, mvr::screenLayout().menuX, mvr::screenLayout().menuY);
        a.menuArea([&] { a.mapScreen.draw(r, a.skin); });
    }
    if (a.askOverHub && a.levelsHub) {  // the missing-pack question: the list the level was opened from stays behind it
        if (a.playFrom == AppContext::PlayFrom::MyLevels) a.myLevels.draw(r, a.skin);
        else {
            mvr::kit::setStyle(a.viewer.styleName(), 0, a.config.uiAccent);
            a.levelsHub->draw(r, a.skin);
        }
    }
    a.ask.draw(r, a.skin);
}

}  // namespace mvr::screens
