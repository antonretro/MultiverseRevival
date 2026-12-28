// On/Off switch (B11). Original (2019 decomp, FUN_0049c440 @ _global.c l.103155 [C]): tile 176 (0xB0) hit from below
// toggles the global flag and swaps 178 <-> 179 and 182 <-> 183 in the grid; presses are ignored for 15 ticks.
// Collision and art follow the tile id (TileCollision.cpp, tile sheet), so only the swap is needed here.
// On/Off Button 6062: the decomp has the class (OnOffButton, demo case 0x17ae) but no trigger code; stepping on it
// is a [guess] modelled on the P-Switch floor test in LevelViewerDoors.cpp.
#include "game/states/LevelViewer.h"
#include "engine/audio/Audio.h"
#include <cmath>

namespace mvr {

void LevelViewer::swapOnOffTiles() {
    const int w = level_.widthTiles;
    for (int ty = 0; ty < level_.heightTiles; ++ty)
        for (int tx = 0; tx < w; ++tx) {
            const uint16_t id = level_.tileAt(tx, ty);
            const uint16_t other = OnOffSystem::partner(id);
            if (other != id) setTile(tx, ty, other);
        }
}

bool LevelViewer::pressOnOff() {
    if (!b3_.onOff.press()) return false;
    swapOnOffTiles();
    playSE("OnOffSwitch");  // sound name from the 2019 preload list (Game.c l.919) [C]; call site [I]
    return true;
}

void LevelViewer::updateOnOff() {
    b3_.onOff.tick();
    if (!playing_ || dyingTicks_ > 0) return;
    // 6062 On/Off Button [guess]: landing on it presses the switch once per landing.
    constexpr float kButtonW = 16.0f;  // footprint of the placeholder frame [guess]
    const float ml = player_.x() - player_.halfWidth(), mr = player_.x() + player_.halfWidth();
    for (StageGizmo& g : b3_.gizmos) {
        if (g.type != 6062 || !g.active) continue;
        const bool onButton = player_.onGround() && ml < g.x + kButtonW && g.x < mr && std::fabs(player_.y() - g.y) < 2.0f;
        if (onButton && !g.stepped) pressOnOff();
        g.stepped = onButton;
    }
}

}  // namespace mvr
