// LevelViewer: the short sprite effects of game/objects/Effects.h (Dust, Twinkle, Hit, FireBoom). Our spawn points are [I];
// the original's call sites are named in Effects.h.
#include <SDL.h>
#include <algorithm>
#include <cmath>
#include "engine/audio/Audio.h"
#include "engine/render/TextureCache.h"
#include "game/states/LevelViewer.h"

namespace mvr {

void LevelViewer::spawnEffect(FxKind kind, float x, float y, int delay) {
    if (kind == FxKind::Dust && !dustEffects_) return;  // Options > Dust effects: Off (ours)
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
    // The 10 / 30 / 50 Coin effect: at age 30 its score sign appears and adds the points (EffectScore age 0) [C].
    for (BigCoinFx& b : bigCoinFx_) {
        b.tick();
        if (b.done()) {
            ScoreFx s;
            s.x = b.x;
            s.y = b.y;
            s.points = b.points();
            scoreFx_.push_back(s);
            score_ += s.points;
        }
    }
    bigCoinFx_.erase(std::remove_if(bigCoinFx_.begin(), bigCoinFx_.end(), [](const BigCoinFx& b) { return b.done(); }), bigCoinFx_.end());
    for (ScoreFx& s : scoreFx_) s.tick();
    scoreFx_.erase(std::remove_if(scoreFx_.begin(), scoreFx_.end(), [](const ScoreFx& s) { return s.done(); }), scoreFx_.end());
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
        const float s = e.scale();
        if (e.kind == FxKind::Dust && s != 1.0f && !(hdTextures_ && TextureCache::hasHdPartner(tex))) {
            // Pixel art (no @2x partner drawn): whole source pixels wide and tall, the anchor on a whole pixel too (ours), so a
            // growing puff steps a pixel at a time and is never drawn at a fractional size.
            const SpriteFrame& f = fx->frames[static_cast<size_t>(fi)];
            const float sx = Effect::pixelScale(s, f.w), sy = Effect::pixelScale(s, f.h);
            const float ax = (e.flipX() ? f.w - f.ox : f.ox) * sx, ay = f.oy * sy;
            drawFrame(fx, tex, fi, e.x - std::round(ax) + ax, e.y - e.rise() - std::round(ay) + ay, cx, cy, e.flipX(), 0, sx, sy);
        } else {
            drawFrame(fx, tex, fi, e.x, e.y - e.rise(), cx, cy, e.flipX(), 0, s);
        }
        SDL_SetTextureAlphaMod(tex, 255);
    }
    for (const BigCoinFx& b : bigCoinFx_) {
        const SpriteSheet* s = nullptr;
        SDL_Texture* t = nullptr;
        if (sheetWithFrame("Item", b.frame(), s, t)) drawFrame(s, t, b.frame(), b.x, b.y, cx, cy);
    }
    for (const ScoreFx& sc : scoreFx_) {
        // Leading digit, then its zeros (FUN_0043e7b0: under 1000 three digits, under 10000 four) [C].
        // 10000 (the goal's last combo step, FUN_005ca270) has five digits [I]: the old rule drew a lone "0" for it.
        const int lead = sc.points < 1000 ? sc.points / 100 : sc.points < 10000 ? sc.points / 1000 : sc.points / 10000;
        const int zeros = sc.points < 1000 ? 2 : sc.points < 10000 ? 3 : 4;
        const float top = sc.y - (sc.points < 1000 ? 6.0f : 8.0f);
        float dx = 0;
        for (int i = 0; i <= zeros; ++i) {
            const int fi = ScoreFx::digitFrame(i == 0 ? lead : 0);
            const SpriteSheet* s = nullptr;
            SDL_Texture* t = nullptr;
            if (!sheetWithFrame("Effect", fi, s, t)) break;
            drawFrame(s, t, fi, sc.x + dx, top, cx, cy);
            dx += static_cast<float>(s->frames[static_cast<size_t>(fi)].w);
        }
    }
}

}  // namespace mvr
