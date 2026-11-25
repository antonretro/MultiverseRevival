// Power-up forms for Mario (game/player/PowerUp.h): the sheet, the item that gives it, and what the run / jump buttons
// do in that form. Everything below is ours unless it names an original address or a sound name.
//
// Evidence labels:
//   confirmed   item ids, item frames, sheet names and the animation names are all read from the builds' data/classes
//               (PowerUp.h has the addresses; the sheets are Resources/Sprite/Mario<Form>.sprite with NamedAnimations).
//   inferred    the ability rules the original code applies (float cap, extra cloud jump, slide speed, giant time,
//               freeze length) are not decoded; each is marked where it is used.
#include "game/states/LevelViewer.h"
#include <algorithm>
#include <cmath>
#include <SDL.h>
#include "engine/audio/Audio.h"
#include "engine/platform/Screen.h"
#include "game/objects/HammerBro.h"

namespace mvr {

namespace {
constexpr int T = 16;
}

// Test / screenshot hook (ours): the same path an item takes (setForm), without a block.
void LevelViewer::giveForm(powerup::Form form) {
    setForm(form);
}

void LevelViewer::setPowerState(bool big, int form) {
    player_.setBig(big || form != 0);
    if (form > 0 && form < static_cast<int>(formSheets_.size())) setForm(static_cast<powerup::Form>(form));
    else clearForm();
}

const SpriteSheet* LevelViewer::formSheet() const {
    if (form_ == powerup::Form::None) return nullptr;
    const SpriteSheet& s = formSheets_[static_cast<size_t>(form_)];
    return s.frames.empty() ? nullptr : &s;
}

const SpriteSheet& LevelViewer::marioLook() const {
    if (const SpriteSheet* s = formSheet()) return *s;
    return (player_.big() && !marioBig_.frames.empty()) ? marioBig_ : mario_;
}

// The box follows the drawn sprite (Anthony's rule, reference measured from SMB big Mario [I], see costume::kBoxBelowSprite):
// the big box top is 2 px below the sprite's top opaque pixel (tallest of Idle / Walk / Jump; the anchor is the feet),
// at most 32 so big still fits a two-tile gap, and a crouch matches the crouch frame. Heights from the style's
// ThemeSettings (ControllableObjectSmall/BigHeight) stay as the fallback when a sheet cannot be measured.
void LevelViewer::fitBoxToSprites() {
    auto head = [this](const SpriteSheet& s, const char* anim) { return s.frames.empty() ? 0.0f : costume::headHeight(s, anim, spriteDirs_); };
    const auto& tj = themeSettings_.raw();
    const SpriteSheet* bigSheet = formSheet();
    if (!bigSheet || form_ == powerup::Form::Giant) bigSheet = &marioBig_;
    // Small stays the style's ControllableObjectSmallHeight (16 in every style, confirmed) so a small character always
    // fits a one-tile gap without crouching (Anthony's call); only the big box follows the drawn head.
    const float small = static_cast<float>(tj.value("ControllableObjectSmallHeight", 16)), big = costume::bigBoxHeight(*bigSheet, spriteDirs_);
    player_.setSmallHeight(small);
    player_.setBigHeight(big >= 8 ? big : static_cast<float>(tj.value("ControllableObjectBigHeight", 28)));
    // Crouch: the Crouch frame's head, never taller than the stand, and small never above one tile (so he still fits a gap).
    const float cs = head(mario_, "Crouch"), cb = head(*bigSheet, "Crouch");
    player_.setCrouchHeights(cs >= 6 && cs < small ? std::min(cs, 16.0f) : 0.0f, cb >= 6 && cb < big ? cb : 0.0f);
}

// Applies a form to the player and the form's movement flags. Clearing a form never changes Mario's size (the callers
// shrink him first: a hit, a life lost, the timer running out).
void LevelViewer::setForm(powerup::Form f) {
    form_ = f;
    const bool giant = f == powerup::Form::Giant;
    if (f != powerup::Form::None) player_.setBig(true);  // every suit is a big form
    player_.setFrog(f == powerup::Form::Frog);
    player_.setFloat(f == powerup::Form::Raccoon || f == powerup::Form::Tanooki);
    player_.setExtraJumps(f == powerup::Form::Cloud || f == powerup::Form::Bubble ? 1 : 0);
    player_.setPropeller(f == powerup::Form::Propeller);
    player_.setWeird(f == powerup::Form::Weird);  // high jump, floaty gravity ([guess] numbers in Player.h)
    player_.setGiant(giant);
    fitBoxToSprites();
    giantTicks_ = giant ? 900 : 0;  // Mega Mushroom: 15 s (ours)
    if (!giant) tailTicks_ = dashTicks_ = 0;
}

// The Clock item: every enemy on the stage stands still. In the original the Clock is a class of its own (frame 0x24)
// and the enemies stop for a while; the length is ours (10 s).
void LevelViewer::freezeEnemies(int ticks) {
    clockTicks_ = ticks;
    for (Enemy& e : enemies_) e.freeze(ticks);
}

// Run / jump button abilities for the current form, and the form's projectiles.
void LevelViewer::updateFormAbilities(bool runPressed) {
    if (dyingTicks_ > 0) return;
    if (tailTicks_ > 0) --tailTicks_;
    if (dashTicks_ > 0) --dashTicks_;
    if (clockTicks_ > 0) --clockTicks_;
    if (giantTicks_ > 0 && --giantTicks_ == 0 && form_ == powerup::Form::Giant) clearForm();  // Mega wears off (ours)

    const int dir = player_.facing();
    const float front = player_.x() + dir * 8.0f;
    const float hand = player_.y() - player_.height() * 0.6f;

    if (frozenTicks_ == 0) {
        switch (form_) {
            case powerup::Form::Penguin:
            case powerup::Form::Ice:
                if (runPressed && throwTicks_ == 0) {
                    marioIceBalls_.emplace_back(front, player_.y() - 4.0f, dir);
                    throwTicks_ = 8;
                    playSE("ThrowIceBall");  // name confirmed (Resources/Sound)
                }
                break;
            case powerup::Form::Hammer:
                if (runPressed && throwTicks_ == 0) {
                    marioHammers_.emplace_back(front, hand, dir);
                    throwTicks_ = 8;
                    playSE("ThrowFireball");  // no hammer sound in the data; the throw sound is ours
                }
                break;
            case powerup::Form::Raccoon:
            case powerup::Form::Tanooki:
                if (runPressed && tailTicks_ <= 0) {
                    tailTicks_ = 20;
                    playSE("TailAttack");  // name confirmed (Resources/Sound)
                }
                break;
            case powerup::Form::Shell:
                if (runPressed && player_.onGround() && dashTicks_ <= 0) {
                    dashTicks_ = 60;
                    playSE("JumpSpinOnce");  // ours
                }
                break;
            default: break;
        }
    }
    // Penguin slide: crouch + run on the ground starts it too (the sheet's PenguinSlide).
    if (form_ == powerup::Form::Penguin && player_.crouching() && input_.run && player_.onGround() && dashTicks_ <= 0)
        dashTicks_ = 45;    if (dashTicks_ > 0 && (form_ == powerup::Form::Shell || form_ == powerup::Form::Penguin))
        player_.slide(3.3f * static_cast<float>(dir));  // original's kicked-shell speed; the slide itself is ours

    // Tail attack: every enemy close to Mario is knocked away (RaccoonAttack window).
    if (tailTicks_ > 0) {
        const float px = player_.x(), py = player_.y(), ph = player_.height();
        for (Enemy& e : enemies_) {
            if (e.state() == Enemy::State::Gone || e.state() == Enemy::State::KnockedAway ||
                e.state() == Enemy::State::Squashed) continue;
            if (std::fabs(e.x() - px) < 24.0f && py > e.y() - e.height() - 4 && py - ph < e.y() + 4) {
                e.knockAway(px);
                score_ += 200;
                playSE("Kicked");
            }
        }
    }

    updateFormProjectiles();
}

void LevelViewer::updateFormProjectiles() {
    auto collide = [this](int tx, int ty) { return collisionAt(tx, ty); };
    const float right = camX_ + screenLayout().worldW, bottom = level_.heightTiles * static_cast<float>(T);

    // Ice balls (IceBall, the Ice Bro's own class): freeze the first enemy they touch instead of hurting it.
    for (IceBall& b : marioIceBalls_) {
        b.tick(collide);
        if (b.x() < camX_ - T || b.x() > right + T || b.y() > bottom) b.pop();
        if (!b.alive()) continue;
        for (Enemy& e : enemies_) {
            if (e.state() == Enemy::State::Gone || e.state() == Enemy::State::KnockedAway ||
                e.state() == Enemy::State::Squashed) continue;
            if (std::fabs(e.x() - b.x()) < e.halfWidth() + 4 &&
                b.y() > e.y() - e.height() - 8 && b.y() - 8 < e.y()) {
                e.freeze(360);  // 6 s (ours)
                score_ += 100;
                playSE("Freeze");  // name confirmed (Resources/Sound)
                b.pop();
                break;
            }
        }
    }
    marioIceBalls_.erase(std::remove_if(marioIceBalls_.begin(), marioIceBalls_.end(),
                                        [](const IceBall& b) { return !b.alive(); }),
                         marioIceBalls_.end());

    // Hammer Suit: the Hammer Bro's own thrown hammer (ThrownHammer).
    for (ThrownHammer& h : marioHammers_) {
        h.tick(stageGravity_);
        if (h.x() < camX_ - T || h.x() > right + T || h.y() > bottom) h.pop();
        if (!h.alive()) continue;
        for (Enemy& e : enemies_) {
            if (e.state() == Enemy::State::Gone || e.state() == Enemy::State::KnockedAway ||
                e.state() == Enemy::State::Squashed) continue;
            if (std::fabs(e.x() - h.x()) < e.halfWidth() + ThrownHammer::kHalfWidth &&
                h.y() + ThrownHammer::kHalfHeight > e.y() - e.height() && h.y() - ThrownHammer::kHalfHeight < e.y()) {
                e.knockAway(h.x());
                score_ += 200;
                playSE("Kicked");
                h.pop();
                break;
            }
        }
    }
    marioHammers_.erase(std::remove_if(marioHammers_.begin(), marioHammers_.end(),
                                       [](const ThrownHammer& h) { return !h.alive(); }),
                        marioHammers_.end());
}

// Ice balls and hammers use Bullet.sprite frames (IceBall::kFrame 0x24 confirmed; ThrownHammer 6-9, as the Hammer Bro
// draws them).
void LevelViewer::drawFormProjectiles(int cx, int cy) {
    const SpriteSheet* sheet = objectSheet("Bullet");
    if (!sheet) return;
    SDL_Texture* tex = textures_->get(sheet->image);
    if (!tex) return;
    auto blit = [&](int fi, float x, float y) {
        if (fi < 0 || fi >= static_cast<int>(sheet->frames.size())) return;
        const SpriteFrame& f = sheet->frames[fi];
        SDL_Rect src{f.x, f.y, f.w, f.h};
        drawTexture(renderer_, tex, &src, worldDst(x - f.w / 2.0f, y - f.h / 2.0f, f.w, f.h, cx, cy));
    };
    for (const IceBall& b : marioIceBalls_) { const auto lerpHere = lerpScope(marioIceBalls_, b); blit(IceBall::kFrame, b.x(), b.y() - 4.0f); }
    for (const ThrownHammer& h : marioHammers_) { const auto lerpHere = lerpScope(marioHammers_, h); blit(h.frame(), h.x(), h.y()); }
}

}  // namespace mvr
