#pragma once
// Demo 2.1 object gravity in water (Batch P6, 2026-12-14). Every rule below is read in the decomp [C]:
//  - vfunc 0x430 = "in water": the player's jump state FUN_005dbcb0 enters the swim state 0x15 when it is true.
//  - ApplyGravity (vfunc 0x138 = FUN_005663a0): vy += stageGravity * scale, capped at max. In water the scale is
//    multiplied by 0.25 (DAT_00c325b8) and the cap by 0.5 (DAT_00c325e4).
//  - The shared object fall FUN_005661b0 (Goomba / Buzzy Beetle / Spiny fall states, Bowser fire, hammers ...) and the
//    Galoomba / Goombud fall FUN_00492de0 pass a scale picked by the theme's PhysicsMode (ThemeSetting +0x154) in water:
//    SMW 0.35 (0x3eb33333), SMB3 0.45 (0x3ee66666), Classic 0.5 (1.0 when two level settings at +0x15c +0x30 / +0x48 are
//    both 1; what they are is not recovered [I], so Classic uses 0.5). Out of water the scale is 1.0.
// So in water an object falls with stageGravity * modeScale * 0.25 and at most half its normal cap.
namespace mvr {

struct ObjectWater {
    static constexpr float kApplyGravityScale = 0.25f;  // DAT_00c325b8
    static constexpr float kApplyGravityMax = 0.5f;     // DAT_00c325e4
    static constexpr float kClassic = 0.5f, kSMB3 = 0.45f, kSMW = 0.35f;
    // physicsMode: 0 Classic, 1 SMB3, 2 SMW (the ThemeSetting +0x154 int, Player::PhysicsMode).
    static constexpr float modeScale(int physicsMode) {
        return physicsMode == 2 ? kSMW : physicsMode == 1 ? kSMB3 : kClassic;
    }
    // Gravity added this tick by the shared object fall (normal: stageGravity * 1.0).
    static constexpr float fallGravity(float stageGravity, bool inWater, int physicsMode) {
        return inWater ? stageGravity * modeScale(physicsMode) * kApplyGravityScale : stageGravity;
    }
    static constexpr float fallMax(float max, bool inWater) { return inWater ? max * kApplyGravityMax : max; }
};

}  // namespace mvr
