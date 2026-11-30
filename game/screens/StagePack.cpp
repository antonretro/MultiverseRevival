// Stage Pack: the pack list (title > Stage Pack); a pack is played as a run.
// D1b: was the `StagePack` code of app/main.cpp (tick, frame, event loop).
#include "game/screens/AppContext.h"
#include "game/screens/Screens.h"

namespace mvr::screens {

bool StagePack::event(SDL_Event& e) {
    if (e.type == SDL_MOUSEWHEEL) {
        a.packScreen.wheel(e.wheel.y);
        return true;
    }
    if (e.type == SDL_MOUSEMOTION || e.type == SDL_MOUSEBUTTONDOWN) {
        const MenuPointer p = menuPointer(e);
        a.packScreen.pointer(p.mx, p.my, p.click);
        return true;
    }
    return false;
}

void StagePack::update(const UiInput& in) {
    switch (a.packScreen.update(in)) {
        case mvr::StagePackScreen::Action::Back: a.title->showMenu(); a.screen = ScreenId::Title; break;
        case mvr::StagePackScreen::Action::Play: a.startPack(static_cast<size_t>(a.packScreen.selected())); break;
        default: break;
    }
}

void StagePack::music() {
    a.audio.playBGM(mvr::LevelsHub::kBgm);
}

const MenuScreenBase* StagePack::menu() {
    return &a.packScreen;
}

void StagePack::drawUi(SDL_Renderer* r, [[maybe_unused]] int uw, [[maybe_unused]] int uh) {
    mvr::kit::setStyle(a.viewer.styleName(), 0, a.config.uiAccent); a.packScreen.draw(r, a.skin);
}

}  // namespace mvr::screens
