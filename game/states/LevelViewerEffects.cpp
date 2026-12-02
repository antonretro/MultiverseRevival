// LevelViewer: the short sprite effects of game/objects/Effects.h (Dust, Twinkle, Hit, FireBoom). Our spawn points are [I];
// the original's call sites are named in Effects.h.
#include <SDL.h>
#include <algorithm>
#include "engine/audio/Audio.h"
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

// n Dust puffs spread round (x, y) [I]: the original spawns 4 at a power-down (FUN_00607a10) and 1 per smoke site.
void LevelViewer::dustPuff(float x, float y, int n) {
    static constexpr float kDx[4] = {-8.0f, 8.0f, 0.0f, 0.0f}, kDy[4] = {0.0f, 0.0f, -8.0f, 8.0f};
    for (int i = 0; i < n && i < 4; ++i) spawnEffect(FxKind::Dust, x + kDx[i], y + kDy[i], i);
}

// The worn costume's idle picture leaves Mario in an arc and spins off the screen (ours).
void LevelViewer::flingCostume() {
    const bool left = player_.facing() < 0;
    const int k = left && !costumeSheets_[1].sheet.frames.empty() ? 1 : 0;
    const SpriteSheet& sh = costumeSheets_[k].sheet;
    if (sh.frames.empty()) return;
    FlyingCostume c;
    c.x = player_.x();
    c.y = player_.y();
    c.vx = (left ? 1.4f : -1.4f);  // away from where Mario looks
    c.sheet = k;
    c.flip = left;
    int fi = poseFor(sh, "Idle", costume::animationFor("Idle")).frame;
    c.frame = (fi >= 0 && fi < static_cast<int>(sh.frames.size())) ? fi : 0;
    flyingCostumes_.push_back(c);
}

void LevelViewer::updateEffects() {
    if (!playing_) return;
    const float bottom = static_cast<float>(level_.heightTiles * 16);
    for (FlyingCostume& c : flyingCostumes_) c.tick();
    flyingCostumes_.erase(std::remove_if(flyingCostumes_.begin(), flyingCostumes_.end(), [bottom](const FlyingCostume& c) { return c.done(bottom); }), flyingCostumes_.end());
    for (Effect& e : fx_) e.tick();
    fx_.erase(std::remove_if(fx_.begin(), fx_.end(), [](const Effect& e) { return e.done(); }), fx_.end());
    // Sound effects queued for later ticks (the 3UP Moon's three "1UP"s).
    for (auto& q : seQueue_)
        if (--q.first == 0) playSE(q.second);
    seQueue_.erase(std::remove_if(seQueue_.begin(), seQueue_.end(), [](const std::pair<int, std::string>& q) { return q.first <= 0; }),
                   seQueue_.end());
}

void LevelViewer::drawEffects(int cx, int cy) {
    for (const FlyingCostume& c : flyingCostumes_) {
        const SpriteSheet& sh = costumeSheets_[c.sheet].sheet;
        SDL_Texture* tex = textures_->get(sh.image);
        if (tex) drawFrame(&sh, tex, c.frame, c.x, c.y, cx, cy, c.flip, c.angle);
    }
    for (const Effect& e : fx_) {
        const int fi = e.frame();
        if (fi < 0) continue;
        const SpriteSheet* fx = nullptr;
        SDL_Texture* tex = nullptr;
        if (!sheetWithFrame("Effect", fi, fx, tex)) continue;
        SDL_SetTextureAlphaMod(tex, static_cast<Uint8>(e.alpha()));
        drawFrame(fx, tex, fi, e.x, e.y - e.rise(), cx, cy, e.flipX(), 0, e.scale());
        SDL_SetTextureAlphaMod(tex, 255);
    }
}

}  // namespace mvr
