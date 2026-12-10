// STAGE CLEAR result card after a free-play clear (game/states/StageClearScreen.h; 7.8 GameStateSingleStageClear content).
#include "game/screens/AppContext.h"
#include "game/screens/Screens.h"
#include "engine/ui/Kit.h"

namespace mvr::screens {

using Fx = AppContext::Fx;

bool StageClear::event(SDL_Event& e) {
    if (e.type == SDL_MOUSEWHEEL) return true;
    if (e.type == SDL_MOUSEMOTION || e.type == SDL_MOUSEBUTTONDOWN) {
        const MenuPointer p = menuPointer(e);
        a.stageClear.pointer(p.mx + mvr::screenLayout().menuX, p.my + mvr::screenLayout().menuY, p.click);
        return true;
    }
    return false;
}

// #119: the clear jingle finishes; the stage's own looping music (a clear with no jingle, e.g. a clear event) never plays on
// under the card and into the menus after it.
void StageClear::music() {
    if (a.viewer.stageMusicPlaying()) a.audio.stopBGM();
}

void StageClear::update(const UiInput& in) {
    switch (a.stageClear.update(in)) {
        case mvr::StageClearScreen::Action::Back: a.leaveClearedStage(); break;
        case mvr::StageClearScreen::Action::Retry:  // the stage again from its start (stage intro first)
            a.transition(Fx::FadeOut, 20, [&] { a.startLevel(a.viewer.currentLevel()); });
            break;
        case mvr::StageClearScreen::Action::Edit:  // Open in Editor: the player's own file, or a MyLevels copy
            a.openInEditor(a.viewer.currentFile(), a.fromHub);
            break;
        default: break;
    }
}

const MenuScreenBase* StageClear::menu() {
    return &a.stageClear;
}

void StageClear::drawUi(SDL_Renderer* r, [[maybe_unused]] int uw, [[maybe_unused]] int uh) {
    mvr::kit::setArea(mvr::kit::Area::Levels);  // the card in the LEVELS colour (design pass: pipe green)
    a.stageClear.draw(r, a.skin);
}

}  // namespace mvr::screens
