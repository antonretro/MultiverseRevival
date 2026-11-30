// Stage select (the old level list; LEVELS replaced it on the title).
// D1b: was the `StageSelect` code of app/main.cpp (tick, frame, event loop).
#include "game/screens/AppContext.h"
#include "game/screens/Screens.h"

namespace mvr::screens {

bool StageSelect::event(SDL_Event& e) {
    if (e.type == SDL_MOUSEWHEEL) {
        a.stageSelect.wheel(e.wheel.y);
        return true;
    }
    if (e.type == SDL_MOUSEMOTION || e.type == SDL_MOUSEBUTTONDOWN) {
        const MenuPointer p = menuPointer(e);
        a.stageSelect.pointer(p.mx + mvr::screenLayout().menuX, p.my + mvr::screenLayout().menuY, p.click);
        return true;
    }
    return false;
}

void StageSelect::update(const UiInput& in) {
    switch (a.stageSelect.update(in)) {
        case mvr::StageSelectScreen::Action::Play:
            a.startFromTitle(static_cast<size_t>(a.stageSelect.selected()));
            break;
        case mvr::StageSelectScreen::Action::Back: a.title->showMenu(); a.screen = ScreenId::Title; break;
        default: break;
    }
}

void StageSelect::music() {
    a.audio.playBGM(mvr::LevelsHub::kBgm);
}

const MenuScreenBase* StageSelect::menu() {
    return &a.stageSelect;
}

void StageSelect::drawUi(SDL_Renderer* r, [[maybe_unused]] int uw, [[maybe_unused]] int uh) {
    a.stageSelect.draw(r, a.skin);
}

}  // namespace mvr::screens
