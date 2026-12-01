// Ability cards: the stage's "AbilityFlag" bits (engine/assets/AbilityFlag.h) applied to Mario.
#include "engine/assets/AbilityFlag.h"
#include "game/states/LevelViewer.h"

namespace mvr {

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
