// LevelViewer: the short sprite effects of game/objects/Effects.h (Dust, Twinkle, Hit, FireBoom). Our spawn points are [I];
// the original's call sites are named in Effects.h.
#include <SDL.h>
#include <algorithm>
#include "game/states/LevelViewer.h"

namespace mvr {

void LevelViewer::spawnEffect(FxKind kind, float x, float y, int delay) {
    Effect e;
    e.kind = kind;
    e.x = x;
    e.y = y;
    e.age = -std::max(0, delay);
    fx_.push_back(e);
}

void LevelViewer::updateEffects() {
    if (!playing_) return;
    for (Effect& e : fx_) e.tick();
    fx_.erase(std::remove_if(fx_.begin(), fx_.end(), [](const Effect& e) { return e.done(); }), fx_.end());
}

void LevelViewer::drawEffects(int cx, int cy) {
    for (const Effect& e : fx_) {
        const int fi = e.frame();
        if (fi < 0) continue;
        const SpriteSheet* fx = nullptr;
        SDL_Texture* tex = nullptr;
        if (!sheetWithFrame("Effect", fi, fx, tex)) continue;
        SDL_SetTextureAlphaMod(tex, static_cast<Uint8>(e.alpha()));
        drawFrame(fx, tex, fi, e.x, e.y, cx, cy, e.flipX(), 0, e.scale());
        SDL_SetTextureAlphaMod(tex, 255);
    }
}

}  // namespace mvr
