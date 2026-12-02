// TIME UP / GAME OVER banners; the world pass is black.
// D1b: was the `Result` code of app/main.cpp (tick, frame).
#include "game/screens/AppContext.h"
#include "game/screens/Screens.h"

namespace mvr::screens {

using Run = AppContext::Run;

bool Result::event(SDL_Event& e) {
    if (e.type == SDL_MOUSEWHEEL || e.type == SDL_MOUSEMOTION) return true;
    if (e.type == SDL_MOUSEBUTTONDOWN) {  // mouse or a tap (SDL turns touches into mouse events): skip, as confirm does
        a.result.click();
        return true;
    }
    return false;
}

void Result::update(const UiInput& in) {
    if (a.result.update(in) == mvr::ResultBanner::Action::Done) {
        if (a.result.kind() == mvr::ResultBanner::Kind::TimeUp && a.viewer.lives() < 0) {
            a.result.open(mvr::ResultBanner::Kind::GameOver);  // GameStateTimeUp -> GameOver
        } else if (a.result.kind() == mvr::ResultBanner::Kind::TimeUp) {
            a.viewer.continueAfterDeath();  // GameStateTimeUp -> StageIntro
            a.showIntro();
        } else if (a.run == Run::Adventure) {
            // Game over: the slot keeps its course and score; lives back to the start, power-up gone (ours).
            if (a.advSlot >= 0) {
                mvr::adventure::Slot& s = a.saves.slot(a.advSlot);
                s.lives = mvr::adventure::kStartLives;
                s.big = false;
                s.form = 0;
                a.saveAdventure(false);
            }
            a.viewer.newGame();
            a.runToPicker();
        } else if (a.run == Run::Tutorial) {
            a.viewer.newGame();
            a.runToPicker();
        } else if (a.run == Run::Pack) {
            a.viewer.newGame();  // a pack's game over goes back to the pack list (inferred)
            a.runToPicker();
        } else if (a.run == Run::Challenge) {
            a.openAttract();
            a.finishChallenge("Challenge over");  // GameStateChallengeSummary
        } else {
            a.viewer.newGame();  // GameStateGameOver -> Title; a stage from LEVELS / MY LEVELS / the editor goes back there (ours)
            if (a.playFrom == AppContext::PlayFrom::Title) a.toTitle(true);
            else a.leavePlay();
        }
    }
}

void Result::music() {
    if (a.result.kind() == mvr::ResultBanner::Kind::GameOver) a.audio.playBGM("GameOver", false);
}

const MenuScreenBase* Result::menu() {
    return &a.result;
}

void Result::drawWorld([[maybe_unused]] double alpha) {}

void Result::drawUi(SDL_Renderer* r, [[maybe_unused]] int uw, [[maybe_unused]] int uh) {
    const bool own = a.viewer.styleHasBanner(a.result.kind() == mvr::ResultBanner::Kind::GameOver ? mvr::Hud::Banner::GameOver
                                                                                                 : mvr::Hud::Banner::TimeUp);
    a.menuArea([&] { a.result.draw(r, a.playSkin(), a.hud, own); });  // no banner art of its own: the style's letters
}

}  // namespace mvr::screens
