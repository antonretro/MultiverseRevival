// LevelViewer: block tiles from B15 / B16. Donut Block 64 falls when stood on and grows back, Flip Block 152 bounces and
// spins when hit from below, Ice 120 gives low ground grip, Spike 66 hurts on contact (not for a Goomba's Shoe rider),
// Death Block 136 kills at once. Safe Block 138 kills enemies only (star dust puffs); Vertical Line 145 has no play code (solid and passable in
// TileCollision.cpp). Rules and evidence: game/objects/StageTiles.h and docs/object_index.md "B15 B16 block tiles".
#include <algorithm>
#include <cmath>
#include <SDL.h>
#include "game/objects/StageTiles.h"
#include "game/objects/Vehicles.h"
#include "engine/platform/Screen.h"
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

// Donut Blocks (rules in StageTiles.h).
void LevelViewer::updateDonuts() {
    std::vector<std::pair<int, int>> stood;
    const auto weigh = [&](float l, float r, float feet) {  // every donut under the box carries it
        const int ty = static_cast<int>(std::floor((feet + 1.0f) / T));
        for (int tx = static_cast<int>(std::floor(l / T)); tx <= static_cast<int>(std::floor((r - 0.01f) / T)); ++tx)
            if (level_.tileAt(tx, ty) == kDonut) stood.push_back({tx, ty});
    };
    if (player_.onGround()) weigh(player_.x() - player_.halfWidth(), player_.x() + player_.halfWidth(), player_.y());
    for (const LightBlock& lb : b3_.lightBlocks)
        if (!lb.isCarried() && !lb.big() && lb.onGround()) weigh(lb.left(), lb.right(), lb.bottom());
    for (const auto& [tx, ty] : stood)
        if (std::none_of(donuts_.begin(), donuts_.end(), [&, tx = tx, ty = ty](const DonutLiftState& d) { return d.tx == tx && d.ty == ty; })) {
            DonutLiftState d;
            d.tx = tx;
            d.ty = ty;
            donuts_.push_back(d);
            display_[static_cast<size_t>(ty) * level_.widthTiles + tx] = 0;  // drawn by drawBlockTiles from now on (it shakes)
        }
    const float camB = static_cast<float>(camY_) + screenLayout().worldH;
    donuts_.erase(std::remove_if(donuts_.begin(), donuts_.end(),
                                 [&](DonutLiftState& d) {
                                     const float home = static_cast<float>(d.ty * T);
                                     const bool on = std::find(stood.begin(), stood.end(), std::pair{d.tx, d.ty}) != stood.end();
                                     const bool over = d.tick(on, home + d.drop >= camB + 128.0f || home + d.drop >= level_.heightTiles * T + 128.0f);
                                     if (d.falling() && level_.tileAt(d.tx, d.ty) == kDonut) setTile(d.tx, d.ty, 0);
                                     if (over) setTile(d.tx, d.ty, kDonut);
                                     return over;
                                 }),
                  donuts_.end());
    // What stands on a falling donut rides down with it, as far as the ground (the donut itself falls through); Mario can jump off.
    const auto rideTo = [&](float l, float r, float from, float to) {
        for (int ty = static_cast<int>(std::ceil((from - 0.5f) / T)); ty * T <= to; ++ty)
            for (int tx = static_cast<int>(std::floor(l / T)); tx <= static_cast<int>(std::floor((r - 0.01f) / T)); ++tx) {
                const TileCollision c = collisionAt(tx, ty);
                if (c == TileCollision::Solid || c == TileCollision::SemiSolid) return static_cast<float>(ty * T);
            }
        return to;
    };
    for (const DonutLiftState& d : donuts_) {
        if (!d.falling()) continue;
        const float l = static_cast<float>(d.tx * T), top = d.ty * T + d.drop, before = d.ty * T + d.prevDrop;
        if (player_.vy() >= 0.0f && player_.x() + player_.halfWidth() > l && player_.x() - player_.halfWidth() < l + T &&
            player_.y() >= before - 0.5f && player_.y() - player_.vy() <= top + 0.5f)
            player_.standOn(rideTo(player_.x() - player_.halfWidth(), player_.x() + player_.halfWidth(), before, top));
        for (LightBlock& lb : b3_.lightBlocks)
            if (!lb.isCarried() && !lb.big() && lb.right() > l + 0.01f && lb.left() < l + T - 0.01f && lb.bottom() >= before - 0.5f && lb.bottom() - 4.0f <= top + 0.5f)
                lb.restOn(rideTo(lb.left(), lb.right(), before, top));
    }
}

void LevelViewer::updateBlockTiles() {
    if (!playing_ || dyingTicks_ > 0) return;
    for (StarDust& d : starDusts_) d.tick();
    starDusts_.erase(std::remove_if(starDusts_.begin(), starDusts_.end(), [](const StarDust& d) { return d.done(); }), starDusts_.end());
    const float left = player_.x() - player_.halfWidth(), right = player_.x() + player_.halfWidth();
    const float bottom = player_.y(), top = bottom - player_.height();

    updateDonuts();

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
        if (d.phase == DonutLiftState::Phase::Stood) {
            drawTile(kDonut, d.tx * T - cx + d.shake(), d.ty * T - cy);
            continue;
        }
        if (d.phase == DonutLiftState::Phase::Growing) {  // from nothing to full size round its middle
            const float k = d.growScale();
            if (k < 0.05f) continue;
            float sx = 1.0f, sy = 1.0f;
            SDL_RenderGetScale(renderer_, &sx, &sy);
            SDL_RenderSetScale(renderer_, sx * k, sy * k);
            drawTile(kDonut, static_cast<int>(std::lround((d.tx * T - cx + 8 - 8 * k) / k)), static_cast<int>(std::lround((d.ty * T - cy + 8 - 8 * k) / k)));
            SDL_RenderSetScale(renderer_, sx, sy);
            continue;
        }
        const float off = d.drop;
        const int whole = static_cast<int>(off);
        // Smooth (Options > Pixel grid off): the drop at its exact sub-pixel depth, between its last two ticks (Interp.h),
        // through the shared world offset; Retro: whole pixels, as before.
        double sub = 0;
        if (worldFree()) {
            const float prev = d.prevDrop;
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
