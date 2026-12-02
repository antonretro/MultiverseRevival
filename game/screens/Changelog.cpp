// What's new / welcome (game/ui/Changelog.h): at start after an update or on the first launch, or from Options.
// D1b: was the `Changelog` code of app/main.cpp (tick, frame, event loop).
#include "game/screens/AppContext.h"
#include "game/screens/Screens.h"
#include "engine/ui/Lang.h"

namespace mvr::screens {

bool Changelog::event(SDL_Event& e) {
    if (e.type == SDL_MOUSEWHEEL) {
        a.changelogScreen.wheel(e.wheel.y);
        return true;
    }
    if (e.type == SDL_MOUSEMOTION || e.type == SDL_MOUSEBUTTONDOWN) {
        const MenuPointer p = menuPointer(e);
        a.changelogScreen.pointer(p.mx + mvr::screenLayout().menuX, p.my + mvr::screenLayout().menuY, p.click);
        return true;
    }
    return false;
}

void Changelog::update(const UiInput& in) {
    const auto act = a.changelogScreen.update(in);
    if (act == mvr::ChangelogScreen::Action::Language) {  // the welcome's language pick: keep it (Options > Language shows the same)
        a.config.language = mvr::lang::current();
        a.options.config.language = a.config.language;
        a.saveConfig();
        return;
    }
    if (act == mvr::ChangelogScreen::Action::Done) {
        if (a.changelogReturn == ScreenId::Options) { a.options.resume(); a.screen = ScreenId::Options; }
        else if (a.changelogScreen.mode() == mvr::ChangelogScreen::Mode::Welcome) {  // first launch: name, then icon
            a.firstRunSetup = true;
            a.namePrompt.open(mvr::profile::current().name, true);
            a.screen = ScreenId::Name;
        } else a.screen = ScreenId::Title;
    }
}

void Changelog::music() {
    // The title's music when it opened at start, or from Options over the title.
    if (a.changelogReturn == ScreenId::Title || (a.changelogReturn == ScreenId::Options && a.optionsReturn == ScreenId::Title))
        a.audio.playBGM(mvr::TitleScreen::kBgm);
}

const MenuScreenBase* Changelog::menu() {
    return &a.changelogScreen;
}

void Changelog::drawUi(SDL_Renderer* r, [[maybe_unused]] int uw, [[maybe_unused]] int uh) {
    a.changelogScreen.draw(r, a.skin);
}

}  // namespace mvr::screens
