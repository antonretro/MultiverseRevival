// Challenge mode: difficulty and lives, then random planets (title > Challenge).
// D1b: was the `Challenge` code of app/main.cpp (tick, frame, event loop).
#include "game/screens/AppContext.h"
#include "game/screens/Screens.h"
#include "game/profile/Profile.h"

namespace mvr::screens {

using Run = AppContext::Run;

bool Challenge::event(SDL_Event& e) {
    if (e.type == SDL_MOUSEWHEEL) return true;
    if (e.type == SDL_MOUSEMOTION || e.type == SDL_MOUSEBUTTONDOWN) {
        const MenuPointer p = menuPointer(e);
        a.challengeScreen.pointer(p.mx, p.my, p.click);
        return true;
    }
    return false;
}

void Challenge::update(const UiInput& in) {
    switch (a.challengeScreen.update(in)) {
        case mvr::ChallengeScreen::Action::Back: a.title->showMenu(); a.screen = ScreenId::Title; break;
        case mvr::ChallengeScreen::Action::Lan:
#if MVR_LAN
            a.ui = {};
            a.padRepeat.clear();
            a.lanGame.openChallenge(profile::current().name, a.config.character, int(a.challengeScreen.difficulty()),
                                    a.challengeScreen.lifeMode() == ChallengeLifeMode::OneLife);
#endif
            break;
        case mvr::ChallengeScreen::Action::Start: {
            // Planets: the single stages of every data folder (files straight in Map/) and MY LEVELS
            // (ours: the original drew rated Stage World uploads).
            std::vector<std::string> pool;
            for (const mvr::LevelInfo& lv : mvr::scanGameLevels(a.args.dataDirs))
                if (lv.group.size() >= 13 && lv.group.compare(lv.group.size() - 13, 13, "Single stages") == 0) pool.push_back(lv.path);
            for (const mvr::LevelInfo& lv : mvr::scanMyLevels(a.saveDir)) pool.push_back(lv.path);
            if (pool.empty()) break;
            a.challenge.start(std::move(pool), a.challengeScreen.difficulty(), a.challengeScreen.lifeMode(), SDL_GetTicks() ^ static_cast<uint32_t>(std::time(nullptr)));
            const mvr::ChallengeRules rules = a.challenge.rules();
            a.run = Run::Challenge;
            a.fromHub = false;
            a.viewer.newGame();
            a.viewer.setRunStats(rules.startLives, 0, 0);
            a.viewer.setTimePercent(rules.timePercent);
            a.openPlanet();
            break;
        }
        default: break;
    }
}

void Challenge::music() {
    a.audio.playBGM("Challenge");  // GameStateChallengeMode menu BGM (confirmed)
}

const MenuScreenBase* Challenge::menu() {
    return &a.challengeScreen;
}

void Challenge::drawUi(SDL_Renderer* r, [[maybe_unused]] int uw, [[maybe_unused]] int uh) {
    mvr::kit::setStyle(a.viewer.styleName(), 0, a.config.uiAccent); a.challengeScreen.draw(r, a.skin);
}

}  // namespace mvr::screens
