// A run's summary card (stage pack / adventure / tutorial clear, challenge over).
// D1b: was the `Summary` code of app/main.cpp (tick, frame, event loop).
#include "game/screens/AppContext.h"
#include "game/screens/Screens.h"

namespace mvr::screens {

bool Summary::event(SDL_Event& e) {
    if (e.type == SDL_MOUSEWHEEL) return true;
    if (e.type == SDL_MOUSEMOTION || e.type == SDL_MOUSEBUTTONDOWN) {
        const MenuPointer p = menuPointer(e);
        if (p.click) a.summary.click();
        return true;
    }
    return false;
}

void Summary::music() {
    if (a.viewer.stageMusicPlaying()) a.audio.stopBGM();  // a run's summary: the last stage's music stops (#119)
}

void Summary::update(const UiInput& in) {
    if (a.summary.update(in) == mvr::RunSummaryScreen::Action::Done) a.runToPicker();
}

const MenuScreenBase* Summary::menu() {
    return &a.summary;
}

void Summary::drawUi(SDL_Renderer* r, [[maybe_unused]] int uw, [[maybe_unused]] int uh) {
    mvr::kit::setStyle(a.viewer.styleName(), 0, a.config.uiAccent); a.summary.draw(r, a.skin);
}

}  // namespace mvr::screens
