// LevelViewer: block tiles from B15 / B16. Donut Block 64 falls after Mario stands on it, Flip Block 152 bounces and
// spins when hit from below, Ice 120 gives low ground grip, Spike 66 hurts on contact (not for a Goomba's Shoe rider),
// Death Block 136 kills at once. Safe Block 138 kills enemies only (star dust puffs); Vertical Line 145 has no play code (solid and passable in
// TileCollision.cpp). Rules and evidence: game/objects/StageTiles.h and docs/object_index.md "B15 B16 block tiles".
#include <algorithm>
#include <cmath>
#include <SDL.h>
#include "engine/platform/Screen.h"
#include "game/objects/HitRules.h"
#include "game/objects/StageTiles.h"
#include "game/objects/Vehicles.h"
#include "game/states/LevelViewer.h"

namespace mvr {

static constexpr int T = Level::kTileSize;
static constexpr uint16_t kDonut = 64, kFlip = 152, kIce = 120, kSpike = 66, kDeath = 136, kSafe = 138;

void LevelViewer::resetBlockTiles() {
    donuts_.clear();
    flipBlocks_.clear();
    starDusts_.clear();
    fx_.clear();
    bigCoinFx_.clear();
    scoreFx_.clear();
    seQueue_.clear();
    flyingCostumes_.clear();
}

// Ice (120): the tile under Mario's feet decides the ground grip for the next walk tick.
bool LevelViewer::onIce() const {
    const int tx = static_cast<int>(std::floor(player_.x() / T));
    const int ty = static_cast<int>(std::floor((player_.y() + 1.0f) / T));
    return level_.tileAt(tx, ty) == kIce;
}

void LevelViewer::hitFlipBlock(int tx, int ty) {
    for (const FlipBlockState& f : flipBlocks_)
        if (f.tx == tx && f.ty == ty) return;
    FlipBlockState f;
    f.tx = tx;
    f.ty = ty;
    flipBlocks_.push_back(f);
    setTile(tx, ty, 0);  // passable while it bounces and spins [guess]; it returns to 152 in updateBlockTiles
}

void LevelViewer::updateBlockTiles() {
    if (!playing_ || dyingTicks_ > 0) return;
    for (StarDust& d : starDusts_) d.tick();
    starDusts_.erase(std::remove_if(starDusts_.begin(), starDusts_.end(), [](const StarDust& d) { return d.done(); }), starDusts_.end());
    const float left = player_.x() - player_.halfWidth(), right = player_.x() + player_.halfWidth();
    const float bottom = player_.y(), top = bottom - player_.height();

    // Donut: the tile under the feet starts its timer while Mario stands on the ground.
    const int ftx = static_cast<int>(std::floor(player_.x() / T));
    const int fty = static_cast<int>(std::floor((bottom + 1.0f) / T));
    if (player_.onGround() && level_.tileAt(ftx, fty) == kDonut) {
        const bool known = std::any_of(donuts_.begin(), donuts_.end(),
                                       [&](const DonutLiftState& d) { return d.tx == ftx && d.ty == fty; });
        if (!known) {
            DonutLiftState d;
            d.tx = ftx;
            d.ty = fty;
            donuts_.push_back(d);
        }
    }
    for (DonutLiftState& d : donuts_) {
        d.tick(player_.onGround() && d.tx == ftx && d.ty == fty);
        if (d.falling && level_.tileAt(d.tx, d.ty) == kDonut) setTile(d.tx, d.ty, 0);  // gone from the floor at once
    }
    donuts_.erase(std::remove_if(donuts_.begin(), donuts_.end(),
                                 [](const DonutLiftState& d) { return d.falling && d.fallTicks >= DonutLiftState::kFallTicks; }),
                   donuts_.end());

    // Flip Block: the spin runs out; the block returns to 152 only when Mario is not inside it.
    flipBlocks_.erase(std::remove_if(flipBlocks_.begin(), flipBlocks_.end(),
                                     [&](FlipBlockState& f) {
                                         const bool occupied = left < (f.tx + 1) * T && right > f.tx * T &&
                                                               top < (f.ty + 1) * T && bottom > f.ty * T;
                                         if (!f.tick(occupied)) return false;
                                         setTile(f.tx, f.ty, kFlip);
                                         return true;
                                     }),
                      flipBlocks_.end());

    // Death Block: instant death like lava (no star or power-up saves Mario, hurtPlayer(true)).
    const auto tileAt = [this](int tx, int ty) { return level_.tileAt(tx, ty); };
    if (boxTouchesTile(tileAt, left, right, top, bottom, kDeath, T)) {
        hurtPlayer(true);
        return;
    }
    // Spike Block: a hit like an enemy touch. A Goomba's Shoe rider is immune [guess] (GoombaShoe::spikeImmune).
    if (boxTouchesTile(tileAt, left, right, top, bottom, kSpike, T)) {
        const bool shoeImmune = b3_.shoeRider >= 0 && b3_.shoeRider < static_cast<int>(b3_.shoes.size()) &&
                                b3_.shoes[b3_.shoeRider].spikeImmune();
        if (!shoeImmune) hurtPlayer();
    }
    // Safe Block (138): enemy-only instant kill (player is safe; no coins spawn, confirmed from devlog).
    for (Enemy& e : enemies_) {
        if (e.state() == Enemy::State::Gone || e.state() == Enemy::State::KnockedAway || e.state() == Enemy::State::Squashed) continue;
        if (boxTouchesTile(tileAt, e.x() - e.halfWidth(), e.x() + e.halfWidth(), e.y() - e.height(), e.y(), kSafe, T)) {
            e.knockAway(e.x());
            // Effect 5012 EffectStarDust, two mirrored puffs at the enemy's middle (FUN_005a91a0, StarDust.h) [C]
            for (const int dir : {1, -1}) {
                StarDust d;
                d.x = e.x();
                d.y = e.y() - e.height() * 0.5f;
                d.dir = dir;
                starDusts_.push_back(d);
            }
        }
    }
    // Every other enemy list. Demo 2.1 [C]: each enemy class's slot 357 is ProcessHurtByStarBlock FUN_005aa3a0 (61 classes,
    // bosses included) -> star dust, state 0xaa "Dead": gone, no knock-back, no points. Each Safe Block near the camera hits
    // what touches it (the same 1 px reach as boxTouchesTile) with the Safe Block kind (HitRules SafeBlock) under safeKill_.
    // Lists drawn with a death ghost vanish; those with their own knocked-away picture (bumpDefeat, the Batch 3 walkers)
    // still show it [I]. One puff pair at the block per block that killed [I: 2.1 puffs at each enemy].
    const ScreenLayout& lay = screenLayout();
    const int tx0 = static_cast<int>(std::floor(camX_ / T)) - 4, tx1 = static_cast<int>(std::floor((camX_ + lay.worldW) / T)) + 4;
    const int ty0 = static_cast<int>(std::floor(camY_ / T)) - 4, ty1 = static_cast<int>(std::floor((camY_ + lay.worldH) / T)) + 4;
    safeKill_ = true;
    for (int ty = ty0; ty <= ty1; ++ty)
        for (int tx = tx0; tx <= tx1; ++tx) {
            if (tileAt(tx, ty) != kSafe) continue;
            const float l = static_cast<float>(tx * T) - 1.0f, r = static_cast<float>((tx + 1) * T) + 1.0f;
            const float t = static_cast<float>(ty * T) - 1.0f, b = static_cast<float>((ty + 1) * T);
            if (attackEnemies(l, t, r, b, hit::SafeBlock, (l + r) * 0.5f, AttackLists::NoMain) == 0) continue;
            for (const int dir : {1, -1}) {
                StarDust d;
                d.x = (l + r) * 0.5f;
                d.y = t - 8.0f;
                d.dir = dir;
                starDusts_.push_back(d);
            }
        }
    safeKill_ = false;
}

void LevelViewer::drawBlockTiles(int cx, int cy) {
    for (const StarDust& d : starDusts_) {
        const SpriteSheet* fx = nullptr;
        SDL_Texture* tex = nullptr;
        if (!sheetWithFrame("Effect", d.frame(), fx, tex)) continue;
        SDL_SetTextureAlphaMod(tex, static_cast<Uint8>(d.alpha()));
        drawFrame(fx, tex, d.frame(), d.x, d.y, cx, cy, d.dir < 0);
        SDL_SetTextureAlphaMod(tex, 255);
    }
    for (const DonutLiftState& d : donuts_) {
        if (!d.falling) continue;
        const float off = d.fallOffset();
        const int whole = static_cast<int>(off);
        // Smooth (Options > Pixel grid off): the drop at its exact sub-pixel depth, between its last two ticks (Interp.h),
        // through the shared world offset; Retro: whole pixels, as before.
        double sub = 0;
        if (worldFree()) {
            const float prev = d.fallTicks > 0 ? static_cast<float>((d.fallTicks - 1) * (d.fallTicks - 1)) * 0.125f : off;
            sub = (off - whole) + (prev - off) * (1.0 - std::clamp(alpha_, 0.0, 1.0));
        }
        const WorldLerpScope smooth(0, sub);
        drawTile(kDonut, d.tx * T - cx, d.ty * T - cy + whole);
    }
    for (const FlipBlockState& f : flipBlocks_)
        drawTile(static_cast<uint16_t>(FlipBlockState::frameFor(f.counter)), f.tx * T - cx,
                 f.ty * T - cy + FlipBlockState::bounceOffset(f.counter));
}

}  // namespace mvr
