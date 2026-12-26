// LevelViewer: the short sprite effects of game/objects/Effects.h (Dust, Twinkle, Hit, FireBoom). Our spawn points are [I];
// the original's call sites are named in Effects.h.
#include <SDL.h>
#include <algorithm>
#include <cmath>
#include "engine/audio/Audio.h"
#include "engine/platform/Screen.h"
#include "engine/render/TextureCache.h"
#include "game/states/LevelViewer.h"

namespace mvr {

static constexpr int T = Level::kTileSize;

void LevelViewer::spawnEffect(FxKind kind, float x, float y, int delay) {
    if (kind == FxKind::Dust && !dustEffects_) return;  // Options > Dust effects: Off (ours)
    Effect e;
    e.kind = kind;
    e.x = x;
    e.y = y;
    e.age = -std::max(0, delay);
    fx_.push_back(e);
}

void LevelViewer::spawnPiece(FxKind kind, float x, float y, float vx, float vy, int variant) {
    Effect e;
    e.kind = kind;
    e.x = x;
    e.y = y;
    e.vx = vx;
    e.vy = vy;
    e.variant = variant;
    e.classic = player_.classicPack();
    fx_.push_back(e);
}

// Dry Bones (FUN_00483340) and the Fish Bone (FUN_0048fb10) come apart in three: skull, body, bone [C].
void LevelViewer::scatterBones(float x, float y, bool faceRight, bool fish) {
    const float d = faceRight ? -1.0f : 1.0f;
    const int first = fish ? 3 : 0;
    spawnPiece(FxKind::Bones, x + d * 4.0f, y - 6.0f, d * 0.7f, -2.0f, first);
    spawnPiece(FxKind::Bones, x, y - 2.0f, d * -0.4f, -3.0f, first + 1);
    spawnPiece(FxKind::Bones, x + d, y, d * 0.2f, -2.0f, first + 2);
}

// Yoshi's egg opens (FUN_00506290): two pieces up and out, two below them [C].
void LevelViewer::scatterEggshell(float x, float y) {
    const bool classic = player_.classicPack();
    const float side = classic ? 0.5f : 1.0f, low = classic ? -2.0f : 1.0f;
    spawnPiece(FxKind::EggShell, x, y, -side, -3.0f, 0);
    spawnPiece(FxKind::EggShell, x, y, side, -3.0f, 1);
    spawnPiece(FxKind::EggShell, x, y, -side, low, 2);
    spawnPiece(FxKind::EggShell, x, y, side, low, 3);
}

// FUN_005d1a10 [C]: on every 70th stage tick a player under water lets a bubble out, 8 px below the top of the box.
void LevelViewer::updateAirBubbles() {
    if (!player_.inWater() || dyingTicks_ > 0 || stageTick_ % 70 != 0) return;
    spawnPiece(FxKind::AirBubble, std::trunc(player_.x()), std::trunc(player_.y() - player_.height() + 8.0f), 0, 0);
}

// FUN_005d1b70 state 0xe [C]: a ring at the start, a row of five stars every 15 ticks, each row higher up the body. The original
// grows for 80 ticks; ours is big at once, so the show plays over the first 80 ticks of being big [I].
void LevelViewer::updateMegaSparkle() {
    if (form_ != powerup::Form::Giant || giantTicks_ <= 0) return;
    const int t = kMegaTicks - giantTicks_;
    if (t < 0 || t >= 80) return;
    if (t == 0) spawnPiece(FxKind::MegaRing, player_.x(), player_.y() - 16.0f, 0, -1.75f);
    if (t % 15 != 0) return;
    const float left = player_.x() - player_.halfWidth() - 16.0f, right = player_.x() + player_.halfWidth() + 16.0f;
    const float y = player_.y() - player_.height() * (static_cast<float>(t / 15) * 0.2f + 0.1f);
    for (int i = 0; i <= 4; ++i) {
        const float x = left + (right - left) * 0.25f * static_cast<float>(i);
        spawnPiece(FxKind::MegaStar, x, y, (x - player_.x()) / 20.0f, -1.0f);
    }
}

bool LevelViewer::lavaAt(float x, float y) const {
    const int tx = static_cast<int>(std::floor(x / T)), ty = static_cast<int>(std::floor(y / T));
    if (tx >= 0 && ty >= 0 && tx < level_.widthTiles && ty < level_.heightTiles) {
        const uint16_t id = level_.tileAt(tx, ty);
        if (id == 83 || id == 99) return true;
    }
    if (level_.raw.value("LiquidLayer", 0) != 4) return false;
    return y >= static_cast<float>((level_.heightTiles - std::max(1, level_.raw.value("LiquidLayerHeight", 1))) * T - 8);
}

// n Dust puffs spread round (x, y) [I]: the original spawns 4 at a power-down (FUN_00607a10) and 1 per smoke site.
void LevelViewer::dustPuff(float x, float y, int n) {
    static constexpr float kDx[4] = {-8.0f, 8.0f, 0.0f, 0.0f}, kDy[4] = {0.0f, 0.0f, -8.0f, 8.0f};
    for (int i = 0; i < n && i < 4; ++i) spawnEffect(FxKind::Dust, x + kDx[i], y + kDy[i], i);
}

// FUN_004f1ef0 [C]: Force leaves a tick (under 1: one every 1 / Force ticks), half from beyond the side the wind comes from, half from
// above the screen; vx 4..6 x Force, vy 0.5..2. Kind 2 lets one rise in its middle every 7 ticks. Seen only while the Wind is near the
// screen [ours]; our own dice, so the stage's are untouched.
void LevelViewer::updateWindLeaves() {
    const auto roll = [this](int n) {
        leafRng_ = leafRng_ * 1664525u + 1013904223u;
        return static_cast<float>((leafRng_ >> 16) % static_cast<uint32_t>(std::max(1, n)));
    };
    const float l = static_cast<float>(camX_), t = static_cast<float>(camY_);
    const float w = static_cast<float>(screenLayout().worldW), h = static_cast<float>(screenLayout().worldH), r = l + w, b = t + h;
    for (const WeatherEffect::WindArea& a : b3_.weather.windAreas) {
        if (a.box[2] < l || a.box[0] > r || a.box[3] < t || a.box[1] > b) continue;
        const bool up = a.subType == 2;
        int n = 0;
        if (up) n = stageTick_ % 7 == 0 ? 1 : 0;
        else if (a.force >= 1.0f) n = static_cast<int>(a.force);
        else n = stageTick_ % static_cast<uint64_t>(std::max(1, static_cast<int>(1.0f / a.force))) == 0 ? 1 : 0;
        for (int i = 0; i < n && fx_.size() < 400; ++i) {
            float x = 0, y = 0, vx = 0, vy = 0;
            if (up) {
                x = (a.box[0] + a.box[2]) * 0.5f + roll(1600) / 100.0f - 8.0f;
                y = a.box[3] - roll(2400) / 100.0f + 8.0f;
                vy = roll(50) / 100.0f - 1.0f;
            } else {
                const float side = a.subType == 1 ? 1.0f : -1.0f;
                if (roll(2) == 0) {
                    x = side < 0 ? r + 16.0f + roll(3200) / 100.0f : l - 16.0f - roll(3200) / 100.0f;
                    y = t - 48.0f + roll(static_cast<int>(h));
                } else {
                    x = l + roll(static_cast<int>(w));
                    y = t - 48.0f + roll(3200) / 100.0f;
                }
                vx = side * a.force * (4.0f + roll(200) / 100.0f);
                vy = 0.5f + roll(150) / 100.0f;
            }
            spawnPiece(FxKind::Leaf, x, y, vx, vy);
            if (!fx_.empty()) fx_.back().size = 1.0f + roll(2);
        }
    }
}

// FUN_0045d0f0 [C]: three pieces from the block's own spot; vx -1.5..1.5 (the third -2..2), vy -3..-2 (the third -4..-3), turning
// -5..5 degrees a tick. The rolls are our own, so a replay stays the same.
void LevelViewer::iceBreaks(float x, float y) {
    playSE("FrozenBlockBreak");
    uint32_t h = static_cast<uint32_t>(tick_) * 2654435761u ^ static_cast<uint32_t>(static_cast<int>(x)) * 40503u;
    const auto roll = [&h](int n) { h = h * 1664525u + 1013904223u; return static_cast<float>((h >> 16) % static_cast<uint32_t>(n)) / 100.0f; };
    for (int i = 0; i < 3; ++i) {
        const float vx = i == 2 ? roll(400) - 2.0f : roll(300) - 1.5f, vy = roll(100) - (i == 2 ? 4.0f : 3.0f);
        spawnPiece(FxKind::IceDebris, std::trunc(x), std::trunc(y), vx, vy, i);
        if (!fx_.empty()) fx_.back().turn = roll(1000) - 5.0f;
    }
}

// FUN_004b1790 [C]: beside the enemy, 6 px out, halfway up.
void LevelViewer::paralyzeSparks(float x, float y, float halfWidth, float height) {
    spawnPiece(FxKind::Paralyze, std::trunc(x - halfWidth - 6.0f), std::trunc(y - height * 0.5f), 0, 0, 1);
    spawnPiece(FxKind::Paralyze, std::trunc(x + halfWidth + 6.0f), std::trunc(y - height * 0.5f), 0, 0, 0);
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
    updateAirBubbles();
    updateWindLeaves();
    for (Effect& e : fx_) e.tick();
    fx_.erase(std::remove_if(fx_.begin(), fx_.end(),
                             [&](const Effect& e) {
                                 if (e.done() || (e.falls() && e.y > bottom + 32.0f)) return true;
                                 if (e.kind == FxKind::Leaf)
                                     return e.x < camX_ - 128 || e.x > camX_ + screenLayout().worldW + 128 || e.y < camY_ - 128 ||
                                            e.y > camY_ + screenLayout().worldH + 128;
                                 return e.kind == FxKind::AirBubble && !objectInWater(e.x, e.y);
                             }),
              fx_.end());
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
        if ((e.kind == FxKind::Dust || e.kind == FxKind::EggShell || e.kind == FxKind::FireSplash) && s != 1.0f && !(hdTextures_ && TextureCache::hasHdPartner(tex))) {
            // Pixel art (no @2x partner drawn): whole source pixels wide and tall, the anchor on a whole pixel too (ours), so a
            // growing puff steps a pixel at a time and is never drawn at a fractional size.
            const SpriteFrame& f = fx->frames[static_cast<size_t>(fi)];
            const float sx = Effect::pixelScale(s, f.w), sy = Effect::pixelScale(s, f.h);
            const float ax = (e.flipX() ? f.w - f.ox : f.ox) * sx, ay = f.oy * sy;
            drawFrame(fx, tex, fi, e.x - std::round(ax) + ax, e.y - e.rise() - std::round(ay) + ay, cx, cy, e.flipX(), 0, sx, sy);
        } else {
            drawFrame(fx, tex, fi, e.x, e.y - e.rise(), cx, cy, e.flipX(), e.angle(), s);
        }
        const int over = e.overFrame();
        const SpriteSheet* fx2 = nullptr;
        SDL_Texture* tex2 = nullptr;
        if (over >= 0 && sheetWithFrame("Effect", over, fx2, tex2)) drawFrame(fx2, tex2, over, e.x, e.y, cx, cy);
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
