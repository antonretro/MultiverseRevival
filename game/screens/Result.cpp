// TIME UP / GAME OVER banners; the world pass is black.
// D1b: was the `Result` code of app/main.cpp (tick, frame).
#include "game/screens/AppContext.h"
#include "game/screens/Screens.h"

namespace mvr::screens {

using Run = AppContext::Run;

using Fx = AppContext::Fx;

bool Result::event(SDL_Event& e) {
    if (e.type == SDL_MOUSEWHEEL) return true;
    if (a.result.choices() && (e.type == SDL_MOUSEMOTION || e.type == SDL_MOUSEBUTTONDOWN)) {  // the GAME OVER pills
        const MenuPointer p = menuPointer(e);
        a.result.pointer(p.mx + mvr::screenLayout().menuX, p.my + mvr::screenLayout().menuY, p.click);
        return true;
    }
    if (e.type == SDL_MOUSEMOTION) return true;
    if (e.type == SDL_MOUSEBUTTONDOWN) {  // mouse or a tap (SDL turns touches into mouse events): skip, as confirm does
        a.result.click();
        return true;
    }
    return false;
}

void Result::update(const UiInput& in) {
    const mvr::ResultBanner::Action act = a.result.update(in);
    // Game over in an Adventure: the slot keeps its course and score; lives back to the start, power-up gone (ours).
    auto resetSlot = [&] {
        if (a.run != Run::Adventure || a.advSlot < 0) return;
        mvr::adventure::Slot& s = a.saves.slot(a.advSlot);
        s.lives = mvr::adventure::kStartLives;
        s.big = false;
        s.form = 0;
        a.saveAdventure(false);
    };
    // The way out of a game over by the run (the exit pill, and the timed banner of old): its own list / summary.
    auto leave = [&] {
        if (a.run == Run::Adventure || a.run == Run::Tutorial || a.run == Run::Pack) {
            resetSlot();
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
    };
    if (act == mvr::ResultBanner::Action::Continue) {  // the stage again from its start, fresh lives (7.8 single-stage Retry [C])
        if (a.run == Run::Adventure && a.advSlot >= 0) {  // this course again with the slot's starting lives
            resetSlot();
            a.playCourse(a.advCourse);
        } else if (a.run != Run::None && !a.runStage.empty()) {  // a pack / tutorial / challenge stage again, inside the run
            const int lives = a.run == Run::Challenge ? a.challenge.rules().startLives : -1;
            const std::string path = a.runStage;
            a.transition(Fx::FadeOut, 20, [&, lives, path] {
                a.viewer.newGame();
                if (lives >= 0) a.viewer.setRunStats(lives, 0, 0);
                a.openRunStage(path, false);
            });
        } else {
            a.transition(Fx::FadeOut, 20, [&] { a.viewer.newGame(); a.startLevel(a.viewer.currentLevel()); });
        }
        return;
    }
    if (act == mvr::ResultBanner::Action::Exit) {  // where the stage was started from (the label names it)
        leave();
        return;
    }
    if (act == mvr::ResultBanner::Action::MainMenu) {  // a run's third pill: straight to the title's menu, the run ended
        resetSlot();
        if (a.run == Run::Challenge) a.challenge.end();
        a.viewer.newGame();
        a.endRun();
        a.openAttract();
        a.toTitle(false);
        return;
    }
    if (act == mvr::ResultBanner::Action::Done) {
        if (a.result.kind() == mvr::ResultBanner::Kind::TimeUp && a.viewer.lives() < 0) {
            a.result.open(mvr::ResultBanner::Kind::GameOver, a.gameOverExit(), a.gameOverMenu());  // GameStateTimeUp -> GameOver
        } else if (a.result.kind() == mvr::ResultBanner::Kind::TimeUp) {
            a.viewer.continueAfterDeath();  // GameStateTimeUp -> StageIntro
            a.showIntro(true);
        } else {
            leave();
        }
    }
}

void Result::music() {
    if (a.result.kind() == mvr::ResultBanner::Kind::GameOver) a.audio.playBGM("GameOver", false);
    else if (a.viewer.stageMusicPlaying()) a.audio.stopBGM();  // TIME UP: the stage's music stops (#119)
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
