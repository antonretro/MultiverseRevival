// Ability cards: the stage's "AbilityFlag" bits (engine/assets/AbilityFlag.h) applied to Mario.
#include <cmath>
#include "engine/assets/AbilityFlag.h"
#include "engine/audio/Audio.h"
#include "game/states/LevelViewer.h"

namespace mvr {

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
    s.hold(player_.x() + player_.facing() * (player_.halfWidth() + s.halfWidth()), player_.y());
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
}

void LevelViewer::updateCarry() {
    if (kickPoseTicks_ > 0) --kickPoseTicks_;
    if (carryCooldown_ > 0) --carryCooldown_;
    if (heldEnemy_ < 0) return;
    if (heldEnemy_ >= static_cast<int>(enemies_.size()) || !enemies_[static_cast<size_t>(heldEnemy_)].held()) { heldEnemy_ = -1; return; }
    if (!canCarry()) { releaseCarry(); return; }
    Enemy& s = enemies_[static_cast<size_t>(heldEnemy_)];
    s.hold(player_.x() + player_.facing() * (player_.halfWidth() + s.halfWidth()), player_.y());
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

void LevelViewer::applyAbilities() {
    std::optional<int> f = ability::read(level_.raw);
    if (!f && stage_ != 0) f = ability::read(mainStage_.raw);  // a sub-stage without the key: the main stage's (ours) [I]
    abilityFlags_ = f.value_or(ability::defaultFlags(styleWallJump_));
    // Wall slide / jump: the bit, and a Mario sheet newer than the first generation (v7.8 FUN_0068e9e0 / FUN_0068e8e0:
    // FUN_00505250(0x40) && vfunc+0x4d4 (= ThemeSettings MarioSpriteVersion) > 1). Confirmed. The GameConfig
    // "WallJump" option (ours) can still turn it off.
    player_.setWallJump(wallJumpOption_ && hasAbility(ability::WallJump) && marioSpriteVersion_ > 1);
    player_.setHighWaterJump(hasAbility(ability::HighJumpOutOfWater));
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
