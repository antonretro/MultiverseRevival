// Classic Adventure: a slot's world select.
// D1b: was the `Worlds` code of app/main.cpp (tick, frame, event loop).
#include "game/screens/AppContext.h"
#include "game/screens/Screens.h"
#include "engine/ui/Kit.h"

namespace mvr::screens {

bool Worlds::event(SDL_Event& e) {
    if (e.type == SDL_MOUSEWHEEL) {  // D13: the world list scrolls
        a.worldScreen.wheel(e.wheel.y);
        return true;
    }
    if (e.type == SDL_KEYDOWN && e.key.keysym.sym == SDLK_e && !e.key.repeat) {  // Edit (Open in Editor)
        a.worldScreen.requestEdit();
        return true;
    }
    if (e.type == SDL_MOUSEMOTION || e.type == SDL_MOUSEBUTTONDOWN) {
        const MenuPointer p = menuPointer(e);
        a.worldScreen.pointer(p.mx, p.my, p.click);
        return true;
    }
    return false;
}

void Worlds::update(const UiInput& in) {
    switch (a.worldScreen.update(in)) {
        case mvr::WorldSelectScreen::Action::Back: a.slotScreen.open(a.saves, a.advPath, a.advSlot); a.screen = ScreenId::Adventure; break;
        case mvr::WorldSelectScreen::Action::Play: {
            // Onto the map at the chosen world's island (its start); without a map, play its course.
            int area = 0, node = 0;
            const int c = a.worldScreen.course();
            if (a.advSlot >= 0 && c >= 0 && c < static_cast<int>(a.advPath.courses.size()) &&
                a.worldMap.findCourse(a.advPath.courses[static_cast<size_t>(c)].stem, area, node)) {
                mvr::adventure::Slot& s = a.saves.slot(a.advSlot);
                s.map.area = area;
                s.map.node = a.worldMap.areas[static_cast<size_t>(area)].nodes[static_cast<size_t>(node)].id;
                a.fadeThrough([&] { a.openMap(); });
            } else {
                a.playCourse(c);
            }
            break;
        }
        case mvr::WorldSelectScreen::Action::Edit: {  // Open in Editor: the course Play would start, as a MyLevels copy
            const int c = a.worldScreen.course();
            if (c >= 0 && c < static_cast<int>(a.advPath.courses.size()))
                a.openInEditor(a.advPath.courses[static_cast<size_t>(c)].path, false);
            break;
        }
        default: break;
    }
}

bool Worlds::pad(const PadEvent& p) {
    if (p.down && p.button == mvr::PadButton::X) {
        a.worldScreen.requestEdit();
        return true;
    }
    return false;
}

void Worlds::music() {
    a.audio.playBGM(mvr::LevelsHub::kBgm);
}

const MenuScreenBase* Worlds::menu() {
    return &a.worldScreen;
}

void Worlds::drawUi(SDL_Renderer* r, int uw, int uh) {
    a.worldScreen.setClassic(a.config.classicMenus);
    if (a.config.classicMenus) {  // Options > Menu look: Classic (the Beta 4 orange boxes, in the menu area)
        a.skin.dim(r, uw, uh);
        a.menuArea([&] { a.worldScreen.drawClassic(r, a.skin); });
        return;
    }
    // D13: a kit window with its own scrim over the whole canvas
    mvr::kit::setStyle(a.viewer.styleName(), 0, mvr::kit::AntonCutRed);  // Adventure area red (design pass; kit::setArea later)
    a.worldScreen.draw(r, a.skin);
}

}  // namespace mvr::screens
