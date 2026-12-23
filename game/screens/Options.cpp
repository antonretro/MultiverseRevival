// Options (from the title or the pause menu): the kit window over the live game (D1).
// D1b: was the `Options` code of app/main.cpp (tick, frame, event loop).
#include "game/editor/BotSwitch.h"
#include "game/screens/AppContext.h"
#include "game/screens/Screens.h"
#include "app/Version.h"
#include "engine/platform/Relaunch.h"
#include "game/packs/PackFileType.h"

namespace mvr::screens {

bool Options::earlyEvent(SDL_Event& e) {
    if (e.type == SDL_TEXTINPUT && a.options.typeText(e.text.text)) return true;
    if (e.type == SDL_KEYDOWN && !a.fx.blocksInput() &&
        a.options.typeKey(e.key.keysym.sym, (SDL_GetModState() & KMOD_CTRL) != 0))
        return true;
    return false;
}

bool Options::pad(const PadEvent& p) {
    if (p.down && !p.repeat && p.button == PadButton::Y) {  // the search box, typed on the on-screen keyboard
        a.options.typeKey(SDLK_SLASH, false);
        a.osk.open("Search options", a.options.query(), 24, mvr::OnScreenKeyboard::Kind::Text,
                   [this](const std::string& t) { a.options.setQuery(t); });
        return true;
    }
    return false;
}

bool Options::event(SDL_Event& e) {
    if (e.type == SDL_MOUSEWHEEL) {
        a.options.wheel(a.options.wheelRows(e.wheel));
        return true;
    }
    if (e.type == SDL_MOUSEMOTION || e.type == SDL_MOUSEBUTTONDOWN) {
        const MenuPointer p = menuPointer(e);
#ifdef __3DS__
        a.options.pointer(p.motion ? e.motion.x : e.button.x, p.motion ? e.motion.y : e.button.y, p.click);  // touch screen pixels
#else
        a.options.pointer(p.mx + mvr::screenLayout().menuX, p.my + mvr::screenLayout().menuY, p.click);
#endif
        return true;
    }
    return false;
}

void Options::update(const UiInput& in) {
    if (mvr::ProbeResult probe; a.onlineProbe.poll(probe))
        a.options.setOnlineStatus(probe.ok ? "OK " + std::to_string(probe.ms) + " ms" : probe.status ? "not ready" : "offline", probe.detail);
    switch (a.options.update(in)) {
        case mvr::OptionsScreen::Action::TestOnline: a.openServerScreen(); break;  // the screen has the list, the address box and the test
        case mvr::OptionsScreen::Action::Changed:
            a.config = a.options.config;
            a.saveConfig();
            if (a.neoarcService) a.neoarcService->setPicturesEnabled(a.config.neoarcPictures);
            a.applyWindow();
            a.applyLogo();  // Options > Logo
            a.audio.setVolumes(a.config.volumeBGM, a.config.volumeSE);
            mvr::levelBotUiOn() = a.config.experimentalLevelBot;  // Options > Experimental: Level Bot (#85)
            // Wonder 3D backgrounds picks the renderer at start: offer to restart for the player (Anthony: "Shouldn't it
            // restart it for me?"). Later = back to Options (the row keeps "Restart to apply").
            if (a.options.focusItem() == mvr::OptionsScreen::kWonder3D && a.options.restartNeeded() && mvr::relaunch::supported()) {
                // From the pause menu the paused stage stays still behind the question (ScreenFlags: askOverPause), and it
                // says the run's progress in this stage is lost.
                a.askOverPause = a.optionsReturn == ScreenId::Pause;
                a.askYesNo(mvr::OptionsScreen::restartQuestion(a.config.backdrop3dMode(), a.askOverPause), "Later", "Restart now", [this](bool yes) {
                               a.askOverPause = false;
                               a.screen = ScreenId::Options;
                               if (yes) a.restartGame();  // saves, starts the new copy, quits; on failure a toast and Options stays
                           }, mvr::kit::Icon::Reset);  // the badge: a restart arrow (b6-polish3; was the empty warning circle)
            }
            break;
        case mvr::OptionsScreen::Action::Profile:
            a.profileNav.enter(ScreenId::Options);
            a.profileScreen.open();
            a.screen = ScreenId::Profile;
            break;
        case mvr::OptionsScreen::Action::Controls:
            a.controls.config = a.config;
            a.controls.open();
            a.screen = ScreenId::Controls;
            break;
        case mvr::OptionsScreen::Action::WhatsNew:
            a.changelogScreen.open(mvr::ChangelogScreen::Mode::History, MVR_VERSION, a.changes);
            a.changelogReturn = ScreenId::Options;
            a.screen = ScreenId::Changelog;
            break;
        case mvr::OptionsScreen::Action::Tutorial:
            if (a.optionsReturn == ScreenId::Title) a.startTutorial(nullptr);  // not from the pause menu (a stage is open)
            break;
        case mvr::OptionsScreen::Action::PackFiles: {  // Windows: per-user file type, only on this press
            std::string error;
            if (mvr::packs::registerPackFileType(error) && mvr::packs::packFileTypeOverridden())  // Explorer's choice wins
                a.gameToasts.push("Done, but Windows is set to open .mvrpack files with another app: right-click one, "
                                  "Open with, pick Multiverse Revival and tick Always.", false);
            else if (error.empty())
                a.gameToasts.push("Done! Double-click a .mvrpack file to install it.", false);
            else
                a.gameToasts.push("Could not set it up: " + error, true);
            break;
        }
        case mvr::OptionsScreen::Action::PackFilesOff: {  // the undo: only our keys, only when they point at this exe
            std::string error;
            if (mvr::packs::unregisterPackFileType(error))
                a.gameToasts.push("Done. .mvrpack files no longer open with the game.", false);
            else
                a.gameToasts.push(error, true);
            break;
        }
        case mvr::OptionsScreen::Action::Back:
            a.screen = a.optionsReturn;
            if (a.screen == ScreenId::Title) a.title->showMenu();
            else a.pause.resume();
            break;
        default: break;
    }
}

void Options::music() {
    if (a.optionsReturn == ScreenId::Title) a.playTitleBgm();  // Options over the title
}

const MenuScreenBase* Options::menu() {
    return &a.options;
}

void Options::drawUi(SDL_Renderer* r, int uw, [[maybe_unused]] int uh) {
    // the kit window over the live game (D1); it draws its own 35% scrim
    mvr::kit::setStyle(a.viewer.styleName(), 0, a.config.uiAccent);
    if (mvr::Window::hasBottomScreen()) {  // New 3DS (D17): the real game + HUD + the row's card up here
        a.viewer.renderHudPreview(uw);
        a.options.drawTopInfo(r, a.skin);
    } else {
        a.options.draw(r, a.skin);
    }
}

}  // namespace mvr::screens
