// The stage intro card (world name and lives) before a stage; the world pass is black.
// D1b: was the `Intro` code of app/main.cpp (tick, frame).
#include "game/screens/AppContext.h"
#include "game/screens/Screens.h"

namespace mvr::screens {

using Fx = AppContext::Fx;

bool Intro::event(SDL_Event& e) {
    if (e.type != SDL_MOUSEBUTTONDOWN) return false;
    const MenuPointer p = menuPointer(e);  // menu-area units; + the menu offset = window-UI units (like the Shop)
    a.intro.pointer(p.mx + mvr::screenLayout().menuX, p.my + mvr::screenLayout().menuY, p.click);
    return true;
}

void Intro::update(const UiInput& in) {
    // StageIntro -> Play: 30-frame fade out, then a cut (FUN_004EDBE0, confirmed).
    const mvr::StageIntroCard::Action act = a.intro.update(in);
    if (const std::string pick = a.intro.takeCharacterChange(); !pick.empty()) {  // the character row (D4): the stage is played as that hero
        a.config.character = pick;
        a.viewer.setCharacter(pick);
    }
    if (act == mvr::StageIntroCard::Action::Done)
        a.transition(Fx::FadeOut, mvr::StageIntroCard::kTransitionFrames, [&] { a.screen = ScreenId::Play; });
}

void Intro::music() {
    a.audio.stopBGM();  // the stage intro card is silent (inferred)
}

const MenuScreenBase* Intro::menu() {
    return &a.intro;
}

void Intro::drawWorld(double alpha) { a.viewer.render(alpha); }  // the level's start view: the intro dims and masks it into its window

void Intro::drawUi(SDL_Renderer* r, [[maybe_unused]] int uw, [[maybe_unused]] int uh) {
    a.intro.draw(r, a.skin);  // draws on the kit canvas over the whole screen (no 416 px menu area)
}

}  // namespace mvr::screens
