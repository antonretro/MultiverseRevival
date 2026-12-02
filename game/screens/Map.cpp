// Classic Adventure: the world map (SMW rules, SMB Deluxe look).
// D1b: was the `Map` code of app/main.cpp (tick, frame, event loop).
#include "game/screens/AppContext.h"
#include "game/screens/Screens.h"
#include "engine/ui/Kit.h"

namespace mvr::screens {

bool Map::event(SDL_Event& e) {
    if (e.type == SDL_MOUSEWHEEL) return true;
    if (e.type == SDL_MOUSEMOTION || e.type == SDL_MOUSEBUTTONDOWN) {
        const MenuPointer p = menuPointer(e);
        a.mapScreen.pointer(p.mx, p.my, p.click);
        return true;
    }
    return false;
}

void Map::update(const UiInput& in) {
    ++a.advFrames;
    if (a.castlePrompt && !a.mapScreen.revealing()) {  // SMW: a save prompt after a castle
        a.castlePrompt = false;
        a.askOverMap = true;
        a.askYesNo("Castle cleared! Save your game?", "Not now", "Yes, save", [&](bool yes) {
            a.askOverMap = false;
            if (yes) { a.saveAdventure(false); mvr::playSE(mvr::MenuSound::Confirm); }
            a.screen = ScreenId::Map;
        });
        return;
    }
    switch (a.mapScreen.update(in)) {
        case mvr::WorldMapScreen::Action::Play: {
            const int i = a.advPath.indexOf(a.mapScreen.course());
            if (i >= 0) a.playCourse(i);
            break;
        }
        case mvr::WorldMapScreen::Action::Warp:
            a.saveAdventure(false);
            a.fadeThrough([&] { a.openMap(); });
            break;
        case mvr::WorldMapScreen::Action::ToadHouse: {  // ours: a free 1UP, once
            mvr::adventure::Slot& s = a.saves.slot(a.advSlot);
            s.lives = std::min(99, s.lives + 1);
            mvr::worldmap::clearNode(a.worldMap, s.map.area, s.map.node, "Normal", s.map);
            a.saveAdventure(false);
            a.mapScreen.setHud({"MARIO", s.lives, s.coins, s.score});
            mvr::playSE("1UP");
            break;
        }
        case mvr::WorldMapScreen::Action::Save:
            a.saveAdventure(false);
            mvr::playSE(mvr::MenuSound::Confirm);
            break;
        case mvr::WorldMapScreen::Action::ShopChanged: {  // a purchase / a card picked: saved at once (the screen played its sound)
            a.saveAdventure(false);
            const mvr::adventure::Slot& s = a.saves.slot(a.advSlot);
            a.mapScreen.setHud({"MARIO", s.lives, s.coins, s.score});
            break;
        }
        case mvr::WorldMapScreen::Action::Quit:
            a.saveAdventure(false);
            a.openSlots();
            break;
        default: break;
    }
}

void Map::music() {
    a.audio.playBGM(mvr::LevelsHub::kBgm);
}

const MenuScreenBase* Map::menu() {
    return &a.mapScreen;
}

void Map::drawUi(SDL_Renderer* r, int uw, int uh) {
    mvr::kit::setStyle(a.viewer.styleName(), 0, mvr::kit::AntonCutRed);  // Adventure area red (design pass; kit::setArea later)  // D13: the map's kit overlay takes the accent
    a.mapScreen.drawSea(r, uw, uh, mvr::screenLayout().menuX, mvr::screenLayout().menuY);  // the sea on wide screens
    a.menuArea([&] { a.mapScreen.draw(r, a.skin); });
}

}  // namespace mvr::screens
