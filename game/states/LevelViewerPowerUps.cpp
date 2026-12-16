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
#include "game/player/Character.h"
#include "game/objects/HammerBro.h"
#include "game/objects/HitRules.h"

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
    const size_t fi = static_cast<size_t>(form_);
    if (!(formLoaded_ >> fi & 1u)) {  // first time this form is worn since the style / character changed
        formLoaded_ |= 1u << fi;
        formSheets_[fi] = const_cast<LevelViewer*>(this)->loadCharacterSheet(powerup::sheetName(form_));
    }
    const SpriteSheet& s = formSheets_[fi];
    return s.frames.empty() ? nullptr : &s;
}

const SpriteSheet& LevelViewer::marioLook() const {
    if (const SpriteSheet* s = formSheet()) return *s;
    return (player_.big() && !marioBig_.frames.empty()) ? marioBig_ : mario_;
}

// The box is the style's, not the drawn sprite's (Anthony: "Same as Mario" for every form, character and costume): small =
// ControllableObjectSmallHeight (16 in all 34 styles), big = ControllableObjectBigHeight (SMB 32, SMB3 28, SMW 29), fallbacks
// 16 / 32. The 2019 box function ControllableObject::vfunction232 @005fcd30 reads exactly these two numbers [C]; the Demo has
// 16 / 32 in PlayableCharacterDefine (FUN_005b8470 [C]). Crouch is the fixed 14 px duck box (Player::kCrouchHeight). A head
// that pokes out of the box is fixed with the sprite's draw offset, never the box.
void LevelViewer::fitBoxToSprites() {
    // rawValue: a style with no folder here (Beta 7: a pack not installed) has no ThemeSettings; raw().value() threw and
    // failed the whole set-up ("the file is damaged") before the missing-pack prompt could ask.
    float small = static_cast<float>(themeSettings_.rawValue("ControllableObjectSmallHeight", 16));
    // Toad's big hitbox is 24 px; every other tall character is capped at 30 px (never 32 px, so 2-tile tunnels never snag).
    const float styleBig = std::min(30.0f, static_cast<float>(themeSettings_.rawValue("ControllableObjectBigHeight", 30)));
    float big = character::baseName(character_) == "Toad" ? 24.0f : styleBig;
    // Beta 5.5 (Anthony, hitbox per sprite): each form's box is its own sprite measured, not a style number: small = the small
    // Idle sprite's height (at most one tile), big / suit = the worn form's Idle sprite height minus 2 px (SMB1 32 -> 30, at most
    // 30 so two-tile gaps stay open), never below the small box. The style numbers above stay as the fallback when a sheet
    // can't be read. [ours]
    const float sIdle = mario_.frames.empty() ? 0.0f : costume::headHeight(mario_, "Idle", spriteDirs_);
    if (sIdle > 0) small = std::clamp(sIdle, 8.0f, 16.0f);
    const SpriteSheet* bigSheet = formSheet();
    if (!bigSheet && !marioBig_.frames.empty()) bigSheet = &marioBig_;
    const float bIdle = bigSheet ? costume::headHeight(*bigSheet, "Idle", spriteDirs_) : 0.0f;
    // Toad's 24 px is the decomp's own (Toad::vfunction232 @005c1610): it stays, whatever his sprite measures.
    if (bIdle > 0 && character::baseName(character_) != "Toad") big = std::clamp(bIdle - costume::kBoxBelowSprite, small, 30.0f);
    // ...unless his big / suit form draws his SMALL sheet (NSMBU, NSMBWii, NSMB, NSMBR, NSMB DS, City and CandyArcade ship only
    // ToadSmall): then the box follows the sprite actually drawn (hitbox per sprite): the small form's box, never a 24 px box
    // around a small Toad.
    else if (bigSheet && !mario_.frames.empty() && bigSheet->image == mario_.image)
        big = small;
    player_.setSmallHeight(small);
    player_.setBigHeight(big);
}

// Applies a form to the player and the form's movement flags. Clearing a form never changes Mario's size (the callers
// shrink him first: a hit, a life lost, the timer running out).
void LevelViewer::setForm(powerup::Form f) {
    form_ = f;
    const bool giant = f == powerup::Form::Giant;
    if (f != powerup::Form::None) player_.setBig(true);  // every suit is a big form
    player_.setFrog(f == powerup::Form::Frog);
    player_.setFloat(f == powerup::Form::Raccoon || f == powerup::Form::Tanooki);
    // Cloud: one extra jump (ours). Bubble Flower: none. Its only move is the bubble shot on Run (Demo 2.1 FUN_005d68a0,
    // LevelViewerBubbles.cpp); the Demo's air-move check FUN_005e7c80 lets power state 0x11 (Cloud) through, never 0x17
    // (Bubble). [C] The extra jump it had here was ours and played as a double jump (Anthony, Beta 6).
    player_.setExtraJumps(f == powerup::Form::Cloud ? 1 : 0);
    player_.setPropeller(f == powerup::Form::Propeller);
    player_.setWeird(f == powerup::Form::Weird);  // high jump, floaty gravity ([guess] numbers in Player.h)
    player_.setGiant(giant);
    fitBoxToSprites();
    giantTicks_ = giant ? 900 : 0;  // Mega Mushroom: 15 s (ours)
    if (!giant) tailTicks_ = dashTicks_ = 0;
}

// GameStateShapeChange (v5.22 class, game state 0x17). Pushed by every size / suit change: the Mushroom and the Fire Flower
// (ControllableObject::vfunction158 @005ff250 cases 0x7d2 / 0x7d4: vfunction38(new shape) then FUN_004405a0(0x17)), the other suits
// (vfunction38 with 6..0x11), and damage (power-down @00605190 / @00605277: shape 3 or 1, then 0x17, "PowerDown"). [C]
// While it runs only Mario's shape tick runs (GameStateShapeChange::vfunction4 calls the player alone): enemies, items, timer and
// camera stand still [C]. The player's shape tick applies the new shape at tick 0x3c = 60 (vfunction39 at param 0x3c, then the
// shape field goes back to -1 and the state ends) [C]. Draw (MarioBase draw @00617xxx): growing (shape 3) shows one pose for
// the first 8 ticks, then switches every 4 ticks (t % 8 < 4 / >= 4) [C]; which pose is old / new is [I]: old first. Shrinking
// (shape 1) is drawn only on even ticks [C], with the same switching [I]. Suit changes switch the same way [I] and puff smoke at
// tick 0 (FUN_00547ee0 for shapes 7..10, 0xd) [C]. No style branch in the state [C]: the same in every style.
void LevelViewer::beginShapeChange(bool toBig, powerup::Form toForm) {
    shapeFrom_ = {player_.big(), form_};
    shapeTo_ = {toBig || toForm != powerup::Form::None, toForm};
    shapeTick_ = 0;
    shapeActive_ = true;
}

void LevelViewer::showShape(const Shape& s) {
    if (s.form != form_) setForm(s.form);
    if (player_.big() != s.big) { player_.setBig(s.big); fitBoxToSprites(); }
}

bool LevelViewer::stepShapeChange() {
    if (!shapeActive_) return false;
    const int t = shapeTick_++;
    if (t >= 60) {  // vfunction39 at 0x3c: the new shape for good
        showShape(shapeTo_);
        shapeActive_ = false;
        return false;
    }
    const bool newPose = t >= 8 && t % 8 >= 4;
    showShape(newPose ? shapeTo_ : shapeFrom_);
    return true;
}

// The Clock item: every enemy on the stage stands still. In the original the Clock is a class of its own (frame 0x24)
// and the enemies stop for a while; the length is ours (10 s).
void LevelViewer::freezeEnemies(int ticks) {
    clockTicks_ = ticks;
    for (Enemy& e : enemies_) e.stopForClock(ticks);  // a stop, not the Ice Ball freeze (Beta 5.1)
}

// Flight with a full run meter (Demo 2.1 [C] unless marked):
//  - take-off: the jump state switch (case 7, _global.c l.348516) turns a jump into state 0x58 when the form can fly
//    (vtable 0x394; Raccoon / Tanooki here [I]) and the meter is 70+; its entry sets vy = -3.0 (l.349468).
//  - flight tick (FUN_005dd420): the first 13 ticks the meter is topped up each tick; after that, while not falling, on 2 of
//    every 3 ticks (meter < 61) or 5 of 6 (61+), so with the -1 a tick it runs down; at 0 he drops (state 9). From tick 13 the
//    fall is capped at 2.0 while the meter lasts (vfunc 0x138(0.25, 2.0)). The state's own gravity: 0.1 a tick (fall cap 4.0)
//    for the first 12 ticks, then 0.25 (cap 2.0) (FUN_005072e0, the same state 0x58 tick read for Yoshi's flutter [C]); here
//    it replaces the normal gravity Player::tick used, through flyVy_.
//  - a fresh Jump in flight flaps (case 0x58 again, l.349473): vy -1.5 unless already rising at 4.0+, never down after a
//    flap (-1.5), "TailAttack". The decomp prints the step as vy - (-1.5); read as an upward flap [I].
//  - no faster "P-speed" run: the walk state's run cap never reads the meter [C].
void LevelViewer::updateFlight() {
    const bool canFly = form_ == powerup::Form::Raccoon || form_ == powerup::Form::Tanooki;
    const bool press = input_.jump && !flyJumpHeld_;
    flyJumpHeld_ = input_.jump;
    const bool grounded = player_.onGround();
    const bool wasGround = flyWasGround_;
    flyWasGround_ = grounded;
    if (!canFly || player_.swimming() || b1_.vine >= 0 || frozenTicks_ > 0) { flying_ = false; return; }
    if (!flying_) {
        if (wasGround && !grounded && player_.vy() < 0 && input_.jump && player_.pMeter() >= Player::kPMeterFly) {
            flying_ = true;
            flyTicks_ = 0;
            flyVy_ = -3.0f;
            player_.push(player_.vx(), flyVy_);
        }
        return;
    }
    if (grounded) { flying_ = false; return; }
    ++flyTicks_;
    int m = player_.pMeter();
    if (flyTicks_ < 13) ++m;
    else if (flyVy_ <= 0.0f && flyTicks_ % (m < 61 ? 3 : 6) != 0) ++m;
    player_.setPMeter(m);
    if (m <= 0) { flying_ = false; return; }
    if (player_.vy() == 0.0f && flyVy_ < 0.0f) flyVy_ = 0.0f;  // a ceiling stopped the rise
    const bool early = flyTicks_ <= 12;
    float vy = std::min(flyVy_ + (early ? 0.1f : 0.25f), early ? 4.0f : 2.0f);
    if (press) {
        if (vy > -4.0f) vy -= 1.5f;
        if (vy > 0.0f) vy = -1.5f;
        playSE("TailAttack");
    }
    if (flyTicks_ >= 13 && vy > 2.0f) vy = 2.0f;
    flyVy_ = vy;
    if (vy != player_.vy()) player_.push(player_.vx(), vy);
}

// Run / jump button abilities for the current form, and the form's projectiles.
void LevelViewer::updateFormAbilities(bool runPressed) {
    if (dyingTicks_ > 0) return;
    updateFlight();
    if (tailTicks_ > 0) --tailTicks_;
    if (dashTicks_ > 0) --dashTicks_;
    if (clockTicks_ > 0) --clockTicks_;
    if (giantTicks_ > 0 && --giantTicks_ == 0 && form_ == powerup::Form::Giant) {  // Mega wears off (ours)
        // #65b: shrink back with the NSMB flash between the giant and the big body + the power-down sound (the world holds
        // for the shape change, like any size change) [guess, verify vs 2.1]
        beginShapeChange(true, powerup::Form::None);
        playSE("PowerDown");
    }

    const int dir = player_.facing();
    const float front = player_.x() + dir * 8.0f;
    const float hand = player_.y() - player_.height() * 0.6f;

    if (frozenTicks_ == 0 && !yoshiMounted()) {  // on Yoshi, Run is the tongue (FUN_005d5170, Demo 2.1 [C])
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

    // Crates (Demo 2.1, Crate vf61 @005019e0):
    //   Blue Shell slide: ControllableObject vf130 / vf143 (@005d8fe0 / @005db230, form 0xc) send attack kind 5 to the events
    //   list objects their box meets, skipping a POW / crate they stand on (bottom overlap 0..2 px) [C]: class 0xb, 3 damage, not
    //   Metal (Mario's +0x7c "big" byte taken as 0 [I]). The Penguin slide is ours, not that state: no crate hit.
    //   Tail: RaccoonTail 0xfa? (vf40 @00458360 -> @004584b0) sends kind 1 to the events list too [C]: class 3, 3 damage, not
    //   Metal. Its box is our tail window's (24 px each side) [I]; it hits every tick of the window, the crate's own 2-tick wait
    //   (+0x148) spacing the hits [I: whether the tail object skips what it already hit is not read].
    {
        const float px = player_.x(), py = player_.y(), ph = player_.height(), hw = player_.halfWidth();
        if (dashTicks_ > 0 && form_ == powerup::Form::Shell) attackCrates(px - hw, py - ph, px + hw, py - 3.0f, 5);
        if (tailTicks_ > 0) attackCrates(px - 24.0f, py - ph - 4.0f, px + 24.0f, py + 4.0f, 1);
    }

    // Tail attack (RaccoonAttack window): attack kind 1 to every enemy list near Mario (FUN_004584b0 collects the enemy, item and
    // map object lists and asks each canBeHit(1) [C]). Only enemies_ used to be hit; Bros, Rex, Chuck, Dry Bones ... were
    // immune, and a Muncher (which refuses it) was knocked away. docs/interaction_matrix.md.
    if (tailTicks_ > 0) {
        const float px = player_.x(), py = player_.y(), ph = player_.height();
        attackEnemies(px - 24.0f, py - ph - 4.0f, px + 24.0f, py + 4.0f, hit::Tail, px);
    }
    // Giant Mario's touch: message 0x4a kind 0x10 to every object he overlaps (FUN_00590150 asks canBeHit(0x10)) [C]; nearly
    // every class takes it and is knocked away. Run before the enemy contact (updateEnemies), so what he touches is gone before
    // it can hurt him; it used to shrink him instead. His box grown 1 px, as for crates.
    if (form_ == powerup::Form::Giant && player_.giant())
        attackEnemies(player_.x() - player_.halfWidth() - 1.0f, player_.y() - player_.height() - 1.0f,
                      player_.x() + player_.halfWidth() + 1.0f, player_.y() + 1.0f, hit::Giant, player_.x());

    updateFormProjectiles();
}

// Mega Mushroom (Beta 6.5 row 175, Anthony: "Mega Mario must reliably smash through bricks and blocks"): every block his
// box touches on the sides and above (grown 1 px, as the crate rule in LevelViewerBatch3.cpp) is hit as a shell hits it:
// a brick / ? block with contents gives them, an empty brick and a Weak custom brick break, and what is left after that
// (a used block, a Flip block) is smashed too, so he walks straight through. Ground, pipes and hard blocks stay (the NSMB
// rule). The floor under his feet is never smashed (he would sink). Demo 2.1 sends attack 0x10 to the objects he touches
// (FUN_005cfa00 [C]); the tile side is ours [I]. Returns the number of tiles hit (tests).
int LevelViewer::megaSmash(float aheadX, float aheadY) {
    if (form_ != powerup::Form::Giant || !player_.giant() || dyingTicks_ > 0) return 0;
    const float hw = player_.halfWidth(), px = player_.x(), py = player_.y();
    // aheadX / aheadY: this tick's move, so the blocks in his way break before the move (he plows on without stopping at
    // each column); 0 after the move (what he touches now).
    const float top = py - player_.height();
    // Rows his body overlaps reach 1 px past his sides (+ this tick's move); the row above his head only reaches across his
    // own width (a block diagonally above him is not touched, review fix).
    const int bodyY0 = static_cast<int>(std::floor(top / T)), y1 = static_cast<int>(std::floor((py - 1.0f) / T));
    const int y0 = static_cast<int>(std::floor((top - 1.0f + std::min(aheadY, 0.0f)) / T));
    // A used block that an item / enemy is still rising out of stays until it is out (else the item rises out of air).
    const auto emptying = [&](int tx, int ty) {
        for (const Item& it : items_)
            if (it.state() == Item::State::Emerging && it.blockTy() == ty && static_cast<int>(std::floor(it.x() / T)) == tx) return true;
        for (const EmergingEnemy& em : emergingEnemies_)
            if (static_cast<int>(std::floor(em.enemy.x() / T)) == tx && static_cast<int>(std::floor((em.topY + 1.0f) / T)) == ty) return true;
        return false;
    };
    int hit = 0;
    for (int ty = y0; ty <= y1; ++ty) {
        const float side = ty >= bodyY0 ? 1.0f : -0.01f;
        const int x0 = static_cast<int>(std::floor((px - hw - side + std::min(aheadX, 0.0f)) / T));
        const int x1 = static_cast<int>(std::floor((px + hw + side + std::max(aheadX, 0.0f)) / T));
        for (int tx = x0; tx <= x1; ++tx) {
            if (tx < 0 || ty < 0 || tx >= level_.widthTiles || ty >= level_.heightTiles || solidCovers(tx, ty)) continue;
            const uint16_t id = level_.tileAt(tx, ty);
            const CustomBlockDef* cb = custom_.def(id);
            if (id == 1 || id == 2 || (cb && cb->strength == 1)) {
                hitBlock(tx, ty, true);  // contents out / the brick breaks (byShell: at any size)
                ++hit;
            }
            const uint16_t now = level_.tileAt(tx, ty);
            if ((now == 5 || now == 152) && !emptying(tx, ty)) {  // used block / Flip block: smashed like a brick
                setTile(tx, ty, 0);
                playSE("BreakBlock");
                for (int k = 0; k < 4; ++k)
                    debris_.push_back({tx * T + (k % 2 ? 12.0f : 4.0f), ty * T + (k < 2 ? 4.0f : 12.0f), k % 2 ? 1.0f : -1.0f, k < 2 ? -6.0f : -4.0f});
                knockEnemiesOnBlock(tx, ty);
                collectCoinsOnBlock(tx, ty);
                ++hit;
            }
        }
    }
    return hit;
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
                e.freeze(Enemy::kIceLife);  // 600 ticks, the FrozenIce block's life (Enemy.h freeze)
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
        // Crates: ThrownHammer vf359 (@00452b10) sends attack kind 7 to the events list objects it meets [C]: class 2, 2 damage,
        // not Metal; the hammer flies on [I].
        attackCrates(h.x() - ThrownHammer::kHalfWidth, h.y() - ThrownHammer::kHalfHeight, h.x() + ThrownHammer::kHalfWidth,
                     h.y() + ThrownHammer::kHalfHeight, 7);
        // Every enemy list: kind 7 is taken by almost every class, Thwomp, Boo and Banzai Bill too; a Muncher refuses it and
        // the hammer flies on (HitRules.h) [C].
        if (attackEnemies(h.x() - ThrownHammer::kHalfWidth, h.y() - ThrownHammer::kHalfHeight, h.x() + ThrownHammer::kHalfWidth,
                          h.y() + ThrownHammer::kHalfHeight, hit::Hammer, h.x()) > 0)
            h.pop();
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
