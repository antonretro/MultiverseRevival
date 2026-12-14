// The stage intro card (world name and lives) before a stage; the world pass is black.
// D1b: was the `Intro` code of app/main.cpp (tick, frame).
#include "game/screens/AppContext.h"
#include "game/screens/Screens.h"
#include "engine/ui/Anim.h"

namespace mvr::screens {

using Fx = AppContext::Fx;

bool Intro::event(SDL_Event& e) {
    if (e.type != SDL_MOUSEBUTTONDOWN && e.type != SDL_MOUSEMOTION) return false;  // motion: the Start pill's hover
    const MenuPointer p = menuPointer(e);  // menu-area units; + the menu offset = window-UI units (like the Shop)
    // A click during the fade in / out is no pick (b6-inputlock): only the settled card takes the select's clicks.
    a.intro.pointer(p.mx + mvr::screenLayout().menuX, p.my + mvr::screenLayout().menuY, p.click && !a.fx.active());
    return !p.motion;  // a motion stays visible to the rest of the app (cursor)
}

void Intro::update(const UiInput& in) {
    // StageIntro -> Play: 30-frame fade out, then a cut (FUN_004EDBE0, confirmed).
    // b6-inputlock: while the card fades in nothing switches the hero; the 2.1 select takes Left / Right / confirm once the card
    // is the settled screen (the fade out to play skips this update altogether).
    const mvr::StageIntroCard::Action act = a.intro.update(a.fx.active() ? mvr::UiInput{} : in);
    if (const std::string pick = a.intro.takeCharacterChange(); !pick.empty()) {  // the character row (D4): the stage is played as that hero
        a.config.character = pick;
        a.viewer.setCharacter(pick);
    }
    // Demo 2.1 FUN_0065de60 state 8 (the card leaves for the stage) plays "StageIntroCurtainOpen" [C].
    if (act == mvr::StageIntroCard::Action::Done) a.audio.playSE("StageIntroCurtainOpen");
    if (act == mvr::StageIntroCard::Action::Done)
        a.transition(Fx::FadeOut, mvr::StageIntroCard::kTransitionFrames, [&] { a.screen = ScreenId::Play; });
}

void Intro::music() {
    a.audio.stopBGM();  // the stage intro card is silent (inferred)
}

const MenuScreenBase* Intro::menu() {
    return &a.intro;
}

// The level's start view behind the card (it dims it), drifting slowly right (StageIntroCard::panOffset); still with Reduce motion.
// The camera is moved for this draw only and put back, so Play starts from the start view.
void Intro::drawWorld(double alpha) {
    const double dx = mvr::anim::reduceMotion() ? 0.0 : a.intro.panOffset(alpha);
    if (dx <= 0) { a.viewer.render(alpha); return; }
    const double x = a.viewer.cameraX(), y = a.viewer.cameraY();
    a.viewer.setCamera(x + dx, y);
    a.viewer.render(1.0);
    a.viewer.setCamera(x, y);
}

void Intro::drawUi(SDL_Renderer* r, [[maybe_unused]] int uw, [[maybe_unused]] int uh) {
    a.intro.draw(r, a.skin);  // draws on the kit canvas over the whole screen (no 416 px menu area)
}

}  // namespace mvr::screens
