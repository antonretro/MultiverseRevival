// The stage intro card (world name and lives) before a stage; the world pass is black.
// D1b: was the `Intro` code of app/main.cpp (tick, frame).
#include "game/screens/AppContext.h"
#include "game/screens/Screens.h"

namespace mvr::screens {

using Fx = AppContext::Fx;

void Intro::update(const UiInput& in) {
    // StageIntro -> Play: 30-frame fade out, then a cut (FUN_004EDBE0, confirmed).
    if (a.intro.update(in) == mvr::StageIntroCard::Action::Done)
        a.transition(Fx::FadeOut, mvr::StageIntroCard::kTransitionFrames, [&] { a.screen = ScreenId::Play; });
}

void Intro::music() {
    a.audio.stopBGM();  // the stage intro card is silent (inferred)
}

const MenuScreenBase* Intro::menu() {
    return &a.intro;
}

void Intro::drawWorld([[maybe_unused]] double alpha) {}

void Intro::drawUi(SDL_Renderer* r, [[maybe_unused]] int uw, [[maybe_unused]] int uh) {
    a.menuArea([&] { a.intro.draw(r, a.skin); });
}

}  // namespace mvr::screens
