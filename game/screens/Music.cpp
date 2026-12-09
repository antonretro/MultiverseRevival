// The jukebox (title > Music icon): every BGM track the installed games ship, by style. 1.0 title icon row.
#include "game/screens/AppContext.h"
#include "game/screens/Screens.h"

namespace mvr::screens {

bool Music::event(SDL_Event& e) {
    if (e.type == SDL_MOUSEWHEEL) {
        a.musicScreen.wheel(e.wheel.y);
        return true;
    }
    if (e.type == SDL_MOUSEMOTION || e.type == SDL_MOUSEBUTTONDOWN || e.type == SDL_MOUSEBUTTONUP) {
        const MenuPointer p = menuPointer(e);
        // held: the left button is down (a press, or a motion with it down); a release ends a click / drag. Touch arrives as the same events.
        const bool held = e.type == SDL_MOUSEBUTTONDOWN ? e.button.button == SDL_BUTTON_LEFT
                          : e.type == SDL_MOUSEMOTION  ? (e.motion.state & SDL_BUTTON_LMASK) != 0
                                                       : false;
        a.musicScreen.pointer(p.mx + mvr::screenLayout().menuX, p.my + mvr::screenLayout().menuY, e.type == SDL_MOUSEBUTTONDOWN && p.click, held);
        return true;
    }
    return false;
}

bool Music::pad(const PadEvent& p) {
    if (!p.down) return false;
    if (p.button == PadButton::LeftTrigger) { a.musicScreen.seekBy(-5000); return true; }
    if (p.button == PadButton::RightTrigger) { a.musicScreen.seekBy(5000); return true; }
    return false;
}

void Music::update(const UiInput& in) {
    using Action = mvr::MusicScreen::Action;
    const Action action = a.musicScreen.update(in);
    bool keepPlaying = false;
    if (action == Action::TitleOriginal) a.setTitleBgm({});
    else if (action == Action::TitleShuffle) a.setTitleBgm("shuffle");
    else if (action == Action::TitleTrack) a.setTitleBgm(a.musicScreen.titleTrackPath());
    else if (action == Action::Back && a.musicScreen.playing()) {
        if (const auto* tr = a.musicScreen.nowPlaying()) {
            // Mario Odyssey-style jukebox: keep playing the song across the menus without restarting it.
            a.activeTitleMusic = tr->dir + "/" + tr->file;
            keepPlaying = true;
        }
    }
    if (action != Action::None) {
        a.musicScreen.close(keepPlaying);
        a.title->showMenu();
        a.screen = ScreenId::Title;
    }
}

// The jukebox plays its own tracks: no menu music here.
void Music::music() {}

void Music::drawUi(SDL_Renderer* r, [[maybe_unused]] int uw, [[maybe_unused]] int uh) {
    a.musicScreen.draw(r, a.skin);
}

}  // namespace mvr::screens
