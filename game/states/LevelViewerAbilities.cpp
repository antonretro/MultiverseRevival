// Ability cards: the stage's "AbilityFlag" bits (engine/assets/AbilityFlag.h) applied to Mario.
#include <algorithm>
#include <cmath>
#include "engine/assets/AbilityFlag.h"
#include "engine/audio/Audio.h"
#include "engine/platform/Screen.h"
#include "game/states/LevelViewer.h"

namespace mvr {

static constexpr int T = Level::kTileSize;

// ---- Item box (card ItemBox 0x20) ----
// Demo 2.1 [C]: getting one of these items with the card on calls FUN_005b5e60 (pickup switch l.359262):
//   Mushroom 2002, Fire Flower 2004, the suits 2021 2022 2026 2027 2029-2033 2042 2044 2045 2052, Cloud 2034.
// FUN_005b5e60: a Mushroom goes in only when the box is empty and Mario is already big; any other item puts what Mario had
// (his form's item; a plain big Mario counts as a Mushroom) in the box, but a Mushroom never replaces a stored item.
// "ItemStackStore". Button 6 pressed (FUN_005b5f10 via l.345714) drops the stored item from the top of the view, centred
// on the camera, and empties the box; "ItemStackRelease" [C]. The item falls like a placed item (ours).
static int itemForForm(powerup::Form f) {
    if (f == powerup::Form::Fire) return 2004;
    for (const int id : {2021, 2022, 2026, 2027, 2029, 2030, 2031, 2032, 2033, 2034, 2042, 2052})
        if (powerup::formForItem(id) == f) return id;
    return -1;
}

void LevelViewer::stashForItemBox(int newType) {
    if (!hasAbility(ability::ItemBox)) return;
    static constexpr int kBoxItems[] = {2002, 2004, 2021, 2022, 2026, 2027, 2029, 2030, 2031, 2032, 2033, 2034, 2042, 2044, 2045, 2052};
    if (std::find(std::begin(kBoxItems), std::end(kBoxItems), newType) == std::end(kBoxItems)) return;
    int stored = -1;
    if (newType == 2002) {
        if (player_.big() && reserveItem_ < 0) stored = 2002;
    } else {
        const int had = form_ != powerup::Form::None ? itemForForm(form_) : (player_.big() ? 2002 : -1);
        if (had >= 0 && !(had == 2002 && reserveItem_ >= 0)) stored = had;
    }
    if (stored < 0) return;
    reserveItem_ = stored;
    playSE("ItemStackStore");
}

void LevelViewer::useItemBox() {
    if (reserveItem_ < 0 || !playing_ || dyingTicks_ > 0) return;
    const int tx = static_cast<int>((camX_ + screenLayout().worldW * 0.5) / T);
    const int ty = std::max(0, static_cast<int>(camY_ / T));
    items_.push_back(Item::placed(itemKindFor(reserveItem_), tx, ty, reserveItem_));
    reserveItem_ = -1;
    playSE("ItemStackRelease");
}

void LevelViewer::updateItemBox() {
    const bool press = input_.item && !itemHeld_;
    itemHeld_ = input_.item;
    if (press && hasAbility(ability::ItemBox)) useItemBox();
}

// ---- Ground pound (card GroundPound 0x200) ----
// Start [C]: in the air, Down newly pressed, and the gate FUN_005e7c20 (Demo): card 0x200, hands empty (+0x110), no re-pound
// timer (+0x14c < 1), not in form 0xe -> state 0xe. Entry (v5.22 ControllableObject.c:3656 [C]): vx 0, vy -0.5.
// Fall (Demo FUN_005dbfa0; that it is the pound's state is [I]): gravity 0.5 a tick for the first 8 ticks, then 2.5, falling at
// most 5.0; after 12 ticks Up cancels it (vy -1.0, no re-pound for 16 ticks) [C]. Landing: dust (effect 0x1391) to both
// sides [C]. What a pound does to the blocks / enemies under him was not found: a pound onto an enemy is the normal stomp.
void LevelViewer::updateGroundPound(bool wasOnGround) {
    const bool downEdge = input_.down && !poundDownHeld_;
    poundDownHeld_ = input_.down;
    if (poundCooldown_ > 0) --poundCooldown_;
    if (pounding_) {
        if (player_.onGround() || player_.swimming() || player_.inWater() || b1_.vine >= 0) {
            if (player_.onGround()) {
                spawnEffect(FxKind::Dust, player_.x() - 8.0f, player_.y() - 4.0f);
                spawnEffect(FxKind::Dust, player_.x() + 8.0f, player_.y() - 4.0f);
            }
            pounding_ = false;
            return;
        }
        ++poundTicks_;
        if (poundTicks_ > 12 && input_.up) {  // cancel
            pounding_ = false;
            poundCooldown_ = 16;
            player_.push(player_.vx(), -1.0f);
            return;
        }
        poundVy_ = std::min(poundVy_ + (poundTicks_ < 8 ? 0.5f : 2.5f), 5.0f);
        player_.push(0.0f, poundVy_);
        return;
    }
    if (!downEdge || wasOnGround || player_.onGround() || !hasAbility(ability::GroundPound) || holding() || poundCooldown_ > 0) return;
    if (player_.swimming() || player_.inWater() || b1_.vine >= 0 || flying_ || form_ == powerup::Form::Propeller) return;
    pounding_ = true;
    poundTicks_ = 0;
    poundVy_ = -0.5f;
    player_.setSpinJump(false);
    player_.push(0.0f, poundVy_);
}

// ---- Carrying (card CarryObject 0x1) ----
// v5.22 [C]: on touch, FUN_004cc650 asks the object "can you be carried" (vfunction185) and Mario "can you carry"
// (ControllableObject::vfunction186); both yes and his held slot (+0xd8) empty -> he takes it (vfunction162, no sound),
// otherwise the touch goes on as a stomp / kick. vfunction186: ability bit 0x1 (FUN_00441350(1)) and button 5 (Run,
// the button AutoAccel forces [C]) held, and Mario not in one of a list of states (0xe..0x34, not decoded) [C].
// Each tick (vfunction247) he keeps it while Run is held and he still may carry; else vfunction164 lets go [C]:
// button 3 held -> 0x6a place, button 2 held -> 0x6b kick up, neither -> 0x37 kick, each with "Kicked" [C]; buttons 2 / 3 =
// Up / Down [I: 0 / 1 are left / right (AutoWalk), 4 jump (NoJump), 5 run]. Then no pickup for 16 ticks (+0xc = 0x10) [C].
// Not recovered [guess]: where the shell sits in his hands (an anchor from vtable slot 13), the list of states that cannot
// carry (here: climbing, in a pipe, riding Yoshi / the shoe / the clown car), and what a held shell does to an enemy
// (here the SMW rule: both are knocked out).
bool LevelViewer::canCarry() const {
    return hasAbility(ability::CarryObject) && input_.run && dyingTicks_ == 0 && b1_.vine < 0 && pipeEnterTicks_ == 0 &&
           pipeExitTicks_ == 0 && b3_.yoshiRider < 0 && b3_.shoeRider < 0 && b3_.clownRider < 0;
}

void LevelViewer::pickUp(int index) {
    heldEnemy_ = index;
    Enemy& s = enemies_[static_cast<size_t>(index)];
    const float holdY = player_.y() - (player_.big() && !player_.crouching() ? 6.0f : 2.0f);
    s.hold(player_.x() + player_.facing() * (player_.halfWidth() + s.halfWidth() - 2.0f), holdY);
}

void LevelViewer::releaseCarry() {
    if (heldEnemy_ < 0 || heldEnemy_ >= static_cast<int>(enemies_.size())) { heldEnemy_ = -1; return; }
    Enemy& s = enemies_[static_cast<size_t>(heldEnemy_)];
    const bool right = player_.facing() > 0;
    if (input_.down) s.releasePlace(player_.x() + player_.facing() * (player_.halfWidth() + s.halfWidth()), player_.y());  // 0x6a
    else if (input_.up) s.releaseUp(right);  // 0x6b
    else { s.releaseKick(right); kickPoseTicks_ = 8; }  // 0x37; the Kick frame's length is ours
    playSE("Kicked");
    releasedEnemy_ = heldEnemy_;
    heldEnemy_ = -1;
    carryCooldown_ = 16;
}

void LevelViewer::dropCarry() {
    if (heldEnemy_ >= 0 && heldEnemy_ < static_cast<int>(enemies_.size()) && enemies_[static_cast<size_t>(heldEnemy_)].held()) {
        Enemy& s = enemies_[static_cast<size_t>(heldEnemy_)];
        s.releasePlace(s.x(), s.y());
    }
    heldEnemy_ = -1;
    if (heldBobomb_ >= 0 && heldBobomb_ < static_cast<int>(b3_.bobombs.size())) b3_.bobombs[static_cast<size_t>(heldBobomb_)].throwBomb(0, 0);
    heldBobomb_ = -1;
    if (heldPow_ >= 0 && heldPow_ < static_cast<int>(b3_.powBlocks.size())) b3_.powBlocks[static_cast<size_t>(heldPow_)].throwBlock(0, 0, false);  // dropped: no slam (PowBlock.h)
    heldPow_ = -1;
    if (heldPSwitch_ >= 0 && heldPSwitch_ < static_cast<int>(pSwitches_.size())) pSwitches_[static_cast<size_t>(heldPSwitch_)].release(0, 0);
    heldPSwitch_ = -1;
}

void LevelViewer::updateCarry() {
    if (kickPoseTicks_ > 0) --kickPoseTicks_;
    if (carryCooldown_ > 0) --carryCooldown_;
    if (heldEnemy_ < 0) return;
    if (heldEnemy_ >= static_cast<int>(enemies_.size()) || !enemies_[static_cast<size_t>(heldEnemy_)].held()) { heldEnemy_ = -1; return; }
    if (!canCarry()) { releaseCarry(); return; }
    Enemy& s = enemies_[static_cast<size_t>(heldEnemy_)];
    const float holdY = player_.y() - (player_.big() && !player_.crouching() ? 6.0f : 2.0f);
    s.hold(player_.x() + player_.facing() * (player_.halfWidth() + s.halfWidth() - 2.0f), holdY);
    for (Enemy& e : enemies_) {  // a held shell knocks out an enemy it touches and breaks too [guess: SMW rule]
        if (&e == &s || e.state() == Enemy::State::Gone || e.state() == Enemy::State::KnockedAway || e.state() == Enemy::State::Squashed) continue;
        if (std::fabs(e.x() - s.x()) < e.halfWidth() + s.halfWidth() && e.y() > s.y() - s.height() && e.y() - e.height() < s.y()) {
            e.knockAway(s.x());
            s.knockAway(e.x());
            heldEnemy_ = -1;
            awardKill(100);
            playSE("Kicked");
            break;
        }
    }
}

bool LevelViewer::abilitiesRestricted() const {
    std::optional<int> f = ability::read(mainStage_.raw);
    if (!f) f = ability::read(level_.raw);
    // A level saved by us now carries the key (documentForSave): its old default value is not a restriction either.
    return f && *f != ability::defaultFlags(styleWallJump_) && *f != ability::defaultFlags(!styleWallJump_) &&
           *f != ability::legacyDefaultFlags(styleWallJump_) && *f != ability::legacyDefaultFlags(!styleWallJump_);
}

// What a stage without the key plays with: 0 for an original level, the pre-Beta 6 default for ours (AbilityFlag.h).
int LevelViewer::stageDefaultFlags() const {
    const Level& main = stage_ != 0 ? mainStage_ : level_;
    return main.legacyAbilityDefault ? ability::legacyDefaultFlags(styleWallJump_) : ability::defaultFlags(styleWallJump_);
}

void LevelViewer::applyAbilities() {
    std::optional<int> f = ability::read(level_.raw);
    if (!f && stage_ != 0) f = ability::read(mainStage_.raw);  // a sub-stage without the key: the main stage's (ours) [I]
    abilityFlags_ = f.value_or(stageDefaultFlags()) | bonusAbility_;  // + a Shop card (ours)
    // Wall slide / jump: the bit, and a Mario sheet newer than the first generation (v7.8 FUN_0068e9e0 / FUN_0068e8e0:
    // FUN_00505250(0x40) && vfunc+0x4d4 (= ThemeSettings MarioSpriteVersion) > 1). Confirmed. The GameConfig
    // "WallJump" option (ours) can still turn it off.
    player_.setWallJump(wallJumpOption_ && hasAbility(ability::WallJump) && marioSpriteVersion_ > 1);
    player_.setHighWaterJump(hasAbility(ability::HighJumpOutOfWater));
    player_.setSlopeSlide(hasAbility(ability::SlopeSlide));
}

PlayerInput LevelViewer::abilityInput(PlayerInput in) const {
    // AutoWalk: the forward button reads pressed and the back one released (Player::vfunction5; forward = right, the
    // controller's mirrored flag +0x128 is not modelled [I]). The original skips it in states 0x2a / 0x2b / 0x32
    // (not decoded); here it only runs in normal play, never in the goal walk or a freeze.
    if (hasAbility(ability::AutoWalk)) { in.right = true; in.left = false; }
    if (hasAbility(ability::NoJump)) in.jump = false;  // buttons 4 and 8 read 0 [C]; that this includes swim strokes [I]
    if (hasAbility(ability::AutoAccel)) in.run = true;
    if (hasAbility(ability::NoAccel)) in.run = false;  // checked after AutoAccel, so it wins [C]
    return in;
}

}  // namespace mvr
