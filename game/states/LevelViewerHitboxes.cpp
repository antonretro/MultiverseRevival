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
    // Anthony 2026-12-03: the box comes from the sprite actually drawn (this style x character x form), never one box for
    // every Mario. The sheet is picked exactly as drawPlayerSprite picks it; its opaque pixels (narrowest Idle frame for the
    // width, tallest Idle / Walk frame or the Crouch frame for the top) minus a kHurtMargin inset on each side and the top.
    // In SMB1 / SMB3 / SMW styles the real game's box (HurtBox.h) is the upper limit: the box is the smaller of the two.
    constexpr float kHurtMargin = 2.0f;
    const costume::Sheet* worn = nullptr;
    if (roadmapCharacter_ && !characterSheets_[0].sheet.frames.empty()) worn = &characterSheets_[0];
    else if (costume_ >= 0 && player_.big() && !hasForm() && !costumeSheets_[0].sheet.frames.empty()) worn = &costumeSheets_[0];
    const SpriteSheet& look = worn ? worn->sheet : marioLook();
    auto name = [&](const char* a) { return worn ? costume::animationFor(a) : std::string(a); };
    const costume::OpaqueBox ob = player_.crouching()
        ? costume::opaqueBox(look, name("Crouch"), {}, worn ? std::vector<std::string>{} : styleSpriteDirs_)
        : costume::opaqueBox(look, name("Idle"), {name("Walk")}, worn ? std::vector<std::string>{} : styleSpriteDirs_);
    float sl = -b.halfWidth, sr = b.halfWidth, st = b.top;  // fallback: the family box (sheet unreadable)
    if (ob.ok && ob.right - ob.left > 2 * kHurtMargin + 4 && ob.top > kHurtMargin + 4) {
        // the sheet is drawn mirrored when facing left: mirror the measured columns too
        const float ml = player_.facing() < 0 ? -ob.right : ob.left, mr = player_.facing() < 0 ? -ob.left : ob.right;
        sl = ml + kHurtMargin; sr = mr - kHurtMargin; st = ob.top - kHurtMargin;
        if (fam != hurtbox::Family::Default) {  // never bigger than the real game's box
            sl = std::max(sl, -b.halfWidth); sr = std::min(sr, b.halfWidth); st = std::min(st, b.top);
        }
    }
    st = std::clamp(st, std::min(8.0f, h), h);  // never taller than the terrain box
    l = px + std::max(sl, -hw); r = px + std::min(sr, hw); t = py - st;  // never wider than the terrain box
}

void LevelViewer::drawHitboxes(int cx, int cy) {
    if (!renderer_ || !playing_) return;
    SDL_BlendMode old = SDL_BLENDMODE_NONE;
    SDL_GetRenderDrawBlendMode(renderer_, &old);
    SDL_SetRenderDrawBlendMode(renderer_, SDL_BLENDMODE_BLEND);
    auto box = [&](double l, double t, double w, double h, Uint8 r, Uint8 g, Uint8 b, Uint8 a) {
        SDL_SetRenderDrawColor(renderer_, r, g, b, a);
        const SDL_Rect rc{static_cast<int>(std::lround(l)) - cx, static_cast<int>(std::lround(t)) - cy,
                          std::max(1, static_cast<int>(std::lround(w))), std::max(1, static_cast<int>(std::lround(h)))};
        SDL_RenderDrawRect(renderer_, &rc);
    };
    for (const Enemy& e : enemies_) box(e.x() - e.halfWidth(), e.y() - e.height(), e.halfWidth() * 2, e.height(), 255, 40, 40, 255);
    {  // Mario's hurt box (enemy contact), cyan; the magenta terrain box is drawn by drawPlayer
        float hl, ht, hr;
        hurtBox(hl, ht, hr);
        box(hl, ht, hr - hl, player_.y() - ht, 40, 230, 255, 255);
    }
    for (const Item& it : items_) box(it.x() - it.halfWidth(), it.y() - T, it.halfWidth() * 2, T, 255, 220, 40, 255);
    // Head-bump columns: the tile columns under the box width, in the row just above the head, while he rises.
    if (player_.vy() < 0) {
        const int l = static_cast<int>(std::floor((player_.x() - player_.halfWidth()) / T));
        const int r = static_cast<int>(std::floor((player_.x() + player_.halfWidth()) / T));
        const int row = static_cast<int>(std::floor((player_.y() - player_.height() - 1.0f) / T));
        for (int tx = l; tx <= r; ++tx) box(tx * T, row * T, T, T, 255, 255, 255, 150);
    }
    if (hitFlashTicks_ > 0) {
        SDL_SetRenderDrawColor(renderer_, 255, 255, 255, static_cast<Uint8>(std::min(200, hitFlashTicks_ * 18)));
        const SDL_Rect rc{hitFlashTx_ * T - cx, hitFlashTy_ * T - cy, T, T};
        SDL_RenderFillRect(renderer_, &rc);
    }
    SDL_SetRenderDrawBlendMode(renderer_, old);
}

}  // namespace mvr
