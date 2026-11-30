// A challenge run's next planet (stage): Go, Skip or Quit.
// D1b: was the `Planet` code of app/main.cpp (tick, frame, event loop).
#include "game/screens/AppContext.h"
#include "game/screens/Screens.h"

namespace mvr::screens {

using Fx = AppContext::Fx;

bool Planet::event(SDL_Event& e) {
    if (e.type == SDL_MOUSEWHEEL) return true;
    if (e.type == SDL_MOUSEMOTION || e.type == SDL_MOUSEBUTTONDOWN) {
        const MenuPointer p = menuPointer(e);
        a.planetScreen.pointer(p.mx, p.my, p.click);
        return true;
    }
    return false;
}

void Planet::update(const UiInput& in) {
    switch (a.planetScreen.update(in)) {
        case mvr::ChallengePlanetScreen::Action::Go: {
            const std::string path = a.challenge.current();
            const bool keep = a.challenge.rules().keepPower;
            a.transition(Fx::CircleClose, 30, [&, path, keep] { a.openRunStage(path, keep); });
            break;
        }
        case mvr::ChallengePlanetScreen::Action::Skip:
            if (a.challenge.skip()) {
                if (a.challenge.finished()) a.finishChallenge("To be continued...");
                else a.openPlanet();
            }
            break;
        case mvr::ChallengePlanetScreen::Action::Quit: a.endRun(); a.challenge.end(); a.openChallenge(); break;
        default: break;
    }
}

void Planet::music() {
    a.audio.playBGM(mvr::challengeBgm(a.challenge.difficulty()));  // confirmed names
}

const MenuScreenBase* Planet::menu() {
    return &a.planetScreen;
}

void Planet::drawUi(SDL_Renderer* r, [[maybe_unused]] int uw, [[maybe_unused]] int uh) {
    mvr::kit::setStyle(a.viewer.styleName(), 0, a.config.uiAccent); a.planetScreen.draw(r, a.skin);
}

}  // namespace mvr::screens
