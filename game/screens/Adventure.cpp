// Classic Adventure (1.0 Beta 4, ours): the three save slots.
// D1b: was the `Adventure` code of app/main.cpp (tick, frame, event loop).
#include "game/screens/AppContext.h"
#include "game/screens/Screens.h"
#include "engine/ui/Kit.h"

namespace mvr::screens {

bool Adventure::event(SDL_Event& e) {
    if (e.type == SDL_MOUSEWHEEL) return true;
    if (e.type == SDL_MOUSEMOTION || e.type == SDL_MOUSEBUTTONDOWN) {
        const MenuPointer p = menuPointer(e);
        a.slotScreen.pointer(p.mx, p.my, p.click);
        return true;
    }
    return false;
}

void Adventure::update(const UiInput& in) {
    switch (a.slotScreen.update(in)) {
        case mvr::AdventureSlotScreen::Action::Back: a.title->showMenu(); a.screen = ScreenId::Title; break;
        case mvr::AdventureSlotScreen::Action::Continue:
            a.advSlot = a.slotScreen.slot();
            a.advFrames = 0;
            a.fadeThrough([&] { a.openMap(); });
            break;
        case mvr::AdventureSlotScreen::Action::NewGame:
            a.advSlot = a.slotScreen.slot();
            a.saves.slot(a.advSlot) = mvr::adventure::newSlot(mvr::profile::current(), a.advPath);
            a.advFrames = 0;
            a.saveAdventure(false);
            a.fadeThrough([&] { a.openMap(); });
            break;
        case mvr::AdventureSlotScreen::Action::Worlds:
            a.advSlot = a.slotScreen.slot();
            a.worldScreen.open(a.saves.slot(a.advSlot), a.advPath);
            a.screen = ScreenId::Worlds;
            break;
        case mvr::AdventureSlotScreen::Action::Delete: {
            const int i = a.slotScreen.slot();
            a.askYesNo("Delete save " + std::to_string(i + 1) + " (" + a.saves.slot(i).name + ")? It can't be undone.",
                     "No, keep it", "Yes, delete it", [&, i](bool yes) {
                         if (yes && !a.saves.erase(i)) SDL_Log("Could not save %s", a.saves.file().c_str());
                         a.slotScreen.open(a.saves, a.advPath, i);
                         a.screen = ScreenId::Adventure;
                     });
            break;
        }
        default: break;
    }
}

void Adventure::music() {
    a.audio.playBGM(mvr::LevelsHub::kBgm);
}

const MenuScreenBase* Adventure::menu() {
    return &a.slotScreen;
}

void Adventure::drawUi(SDL_Renderer* r, int uw, int uh) {
    a.slotScreen.setClassic(a.config.classicMenus);
    if (a.config.classicMenus) {  // Options > Menu look: Classic (the Beta 4 orange boxes, in the menu area)
        a.skin.dim(r, uw, uh);
        a.menuArea([&] { a.slotScreen.drawClassic(r, a.skin); });
        return;
    }
    // D13: a kit window with its own scrim over the whole canvas
    mvr::kit::setStyle(a.viewer.styleName(), 0, mvr::kit::AntonCutRed);  // Adventure area red (design pass; kit::setArea later)
    a.slotScreen.draw(r, a.skin);
}

}  // namespace mvr::screens
