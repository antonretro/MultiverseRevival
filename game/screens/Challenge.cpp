// Challenge mode: difficulty and lives, then random planets (title > Challenge).
// D1b: was the `Challenge` code of app/main.cpp (tick, frame, event loop).
#include "game/screens/AppContext.h"
#include "game/screens/Screens.h"
#include "game/levels/ChallengePool.h"
#include "engine/assets/StyleCatalog.h"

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
    const auto action = a.challengeScreen.update(in);
    switch (action) {
        case mvr::ChallengeScreen::Action::Back: a.title->showMenu(); a.screen = ScreenId::Title; break;
        case mvr::ChallengeScreen::Action::Lan:
        case mvr::ChallengeScreen::Action::Start: {
            const bool noHd = a.challengeScreen.noHd();
            if (a.config.challengeNoHd != noHd) { a.config.challengeNoHd = noHd; a.saveConfig(); }
            std::vector<mvr::LevelInfo> all;
            for (mvr::LevelInfo& lv : mvr::scanGameLevels(a.args.dataDirs))
                if (challengeCourse(lv.group, lv.name)) all.push_back(std::move(lv));
            for (mvr::LevelInfo& lv : mvr::scanMyLevels(a.saveDir)) all.push_back(std::move(lv));
            // What the Levels hub already knows about each file; a file is only opened here for the HD switch.
            mvr::LevelMetaCache meta;
            meta.load((std::filesystem::path(a.saveDir) / ".thumbs" / "meta.json").string());
            std::vector<std::string> pool, personal;
            for (mvr::LevelInfo& lv : all) {
                if (!meta.fill(lv) && noHd) mvr::loadMeta(lv);
                if (challengeAllows(lv, noHd, [&](const std::string& s) { return mvr::StyleCatalog::isHdStyle(a.args.dataDirs, s); }))
                    // LAN never picks from a personal library without the host selecting it.
                    (action == mvr::ChallengeScreen::Action::Lan && lv.source != LevelSource::Game ? personal : pool).push_back(lv.path);
            }
            if (action == mvr::ChallengeScreen::Action::Lan) {
                // Joining does not require any local stages. Only the host draws the course.
                static_cast<Title*>(a.screens.get(ScreenId::Title))->challengeRace(std::move(pool), std::move(personal));
                return;
            }
            if (pool.empty()) {
                a.gameToasts.push(all.empty() ? "No levels found. Save or import a level in My Levels first."
                                              : "No levels left. Turn No HD styles off.", true);
                break;
            }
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
