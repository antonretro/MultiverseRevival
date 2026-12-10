// Show hitboxes (ours; Anthony's request): Options > Show hitboxes, F3 in a stage, or MVR_SHOW_HITBOX=1 (as before, now together
// with the rest). Drawn in world pixels at the same whole-pixel camera as the sprites.
//   Mario       magenta box (the box every collision uses: Player::height(), kHalfWidth 6), drawn by drawPlayer
//   Enemies     red, Enemy::halfWidth() x Enemy::height()
//   Items       yellow, 16 x 16 (Item::halfWidth(); items have no height accessor, the grid cell is used)
//   Head bump   white outline on the tile columns above Mario's head while he rises
//   Hit flash   the block a head bump just hit flashes white for 12 ticks
// Gizmos / map objects have no common box accessor: they draw nothing here (listed in the commit message, not guessed).
#include "game/states/LevelViewer.h"
#include "game/player/HurtBox.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <SDL.h>

namespace mvr {

namespace {
constexpr int T = 16;
}

bool LevelViewer::showHitboxes() const {
    static const bool env = std::getenv("MVR_SHOW_HITBOX") != nullptr;
    return showHitboxes_ || env;
}

void LevelViewer::hurtBox(float& l, float& t, float& r) const {
    const float px = player_.x(), py = player_.y(), h = player_.height();
    const float hw = player_.halfWidth();  // the terrain half width (6, or a worn costume's own)
    if (player_.giant()) { l = px - hw; r = px + hw; t = py - h; return; }
    const hurtbox::Family fam = hurtbox::familyFor(styleName(), static_cast<int>(player_.physicsMode()));
    const hurtbox::Box b = hurtbox::forPlayer(fam, player_.big(), player_.crouching(), h);
    // Use the real per-style symmetric hurt box from HurtBox.h (SMB1/SMB3/SMW disassemblies + clean Default inset),
    // clamped inside the terrain box — symmetric on left/right facing instead of asymmetric PNG pixel measuring.
    const float halfW = std::min(b.halfWidth, hw);
    const float topH = std::clamp(b.top, std::min(8.0f, h), h);
    l = px - halfW;
    r = px + halfW;
    t = py - topH;
}

void LevelViewer::drawHitboxes(int cx, int cy) {
    if (!renderer_ || !playing_) return;
    SDL_BlendMode old = SDL_BLENDMODE_NONE;
    SDL_GetRenderDrawBlendMode(renderer_, &old);
    SDL_SetRenderDrawBlendMode(renderer_, SDL_BLENDMODE_BLEND);
    // Each box is placed like its sprite (drawWorldRect): the same draw interpolation between the last two ticks
    // (lerpScope / Mario's prevPX_) and, in Smooth, the same sub-pixel position, so at 120 / 144 Hz a box never steps
    // or lags behind its sprite. Drawing only: the boxes themselves are the 60 Hz tick's.
    auto box = [&](double l, double t, double w, double h, Uint8 r, Uint8 g, Uint8 b, Uint8 a) {
        SDL_SetRenderDrawColor(renderer_, r, g, b, a);
        drawWorldRect(renderer_, l, t, w, h, cx, cy);
    };
    for (const Enemy& e : enemies_) { const auto lerpHere = lerpScope(enemies_, e);
        box(e.x() - e.halfWidth(), e.y() - e.height(), e.halfWidth() * 2, e.height(), 255, 40, 40, 255);
    }
    {  // Mario's hurt box (enemy contact), cyan; the magenta terrain box is drawn by drawPlayer
        double ox = 0, oy = 0;
        interpOffset(prevPX_, prevPY_, player_.x(), player_.y(), alpha_, ox, oy);  // drawPlayerSprite's rule
        const WorldLerpScope marioHere(ox, oy);
        float hl, ht, hr;
        hurtBox(hl, ht, hr);
        box(hl, ht, hr - hl, player_.y() - ht, 40, 230, 255, 255);
    }
    for (const Item& it : items_) { const auto lerpHere = lerpScope(items_, it);
        box(it.x() - it.halfWidth(), it.y() - T, it.halfWidth() * 2, T, 255, 220, 40, 255);
    }
    // Head-bump columns: the tile columns under the box width, in the row just above the head, while he rises.
    if (player_.vy() < 0) {
        const int l = static_cast<int>(std::floor((player_.x() - player_.halfWidth()) / T));
        const int r = static_cast<int>(std::floor((player_.x() + player_.halfWidth()) / T));
        const int row = static_cast<int>(std::floor((player_.y() - player_.height() - 1.0f) / T));
        for (int tx = l; tx <= r; ++tx) box(tx * T, row * T, T, T, 255, 255, 255, 150);
    }
    if (hitFlashTicks_ > 0) {
        SDL_SetRenderDrawColor(renderer_, 255, 255, 255, static_cast<Uint8>(std::min(200, hitFlashTicks_ * 18)));
        drawWorldRect(renderer_, hitFlashTx_ * T, hitFlashTy_ * T, T, T, cx, cy, true);
    }
    SDL_SetRenderDrawBlendMode(renderer_, old);
}

}  // namespace mvr
