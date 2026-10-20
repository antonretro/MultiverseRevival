#pragma once

namespace mvr {

// Player movement constants. Units: pixels per tick (60 ticks/s) and pixels per tick².
//
// Original (v5.22): PhysicalProperties::PhysicalProperties @ 0x00638210 — named, tunable properties
// ("AccelWalk", "MaxWalkSpeed", …) registered in vfunction2 @ 0x00638370. Values read from the exe.
// Status: confirmed (values); how each one is applied is partly inferred — see Player.cpp.
struct PhysicalProperties {
    float accelWalk = 0.05f;                // @0x007a6718
    float accelRun = 0.075f;                // @0x007df1c4
    float maxWalkSpeed = 1.5f;              // @0x00790e8c
    float maxRunSpeedClassic = 3.0f;        // @0x00790278
    float maxRunSpeedNonClassic = 3.125f;   // @0x007c9a04
    float maxRunSpeedInvincible = 3.5f;     // @0x007a09a4
    float decelWalk = 0.05f;                // @0x007a6718
    float accelSkid = 0.13f;                // @0x007f12ec
    float jumpSpeed = -4.0f;                // @0x007917e0 (unnamed field +0x28; used as the jump start speed)
    float accelOnAirClassic = 0.05f;        // @0x007a6718
    float maxSpeedOnAirClassic = 1.0f;      // @0x00785d2c
    float maxSpeedOnAirSpinJump = 1.1f;     // @0x007a22e8
    float maxSpeedOnAirNormalJump = 1.25f;  // @0x007a6720
    float maxAccelOnAir = 0.08f;            // @0x007c58ec
    float goBackOnAirFactor = 1.0f;         // @0x00785d2c
    float goBackOnAirFactorFree = 1.25f;    // @0x007a6720
};

// Jump details from the jump states (v5.22 ControllableObject @ 0x00601be0, 0x00608c00, 0x00609290).
struct JumpRules {
    float speedTierBonus = 0.25f;   // jump start -= 0.25 per tier; tiers: |vx| > 1, |vx| > 1.5   (confirmed)
    int holdTicks = 12;             // jump-hold window: 12 + 1 per speed tier (0x00601be0 case 7/8) (confirmed)
    float releaseFactor = 0.5f;     // letting go while rising halves the upward speed and switches  (confirmed)
                                    // to the fall state (full gravity) at once (vfunction57 @ 0x00608c00)
    int minTicksBeforeRelease = 3;  // release only counts once the state timer is > 2              (confirmed)
    int maxJumpStateTicks = 33;     // the jump state ends after 0x21 ticks -> fall state           (confirmed)
    float riseGravityScale = 0.375f;  // ApplyGravity(0.375, 4) while rising                        (confirmed call)
    float fallGravityScale = 1.0f;    // ApplyGravity(1, 4) while falling                           (confirmed call)
    float maxFallSpeed = 4.0f;        //                                                             (confirmed)
    // confirmed: ApplyGravity (GameObjectBase::vfunction62 @ 0x004d1990) adds scale * Stage "Gravity" (Stage+0x2bc,
    // default 0.33 = DAT_00793568) to the vertical speed, then caps it at the max.
    float defaultStageGravity = 0.33f;
};

}  // namespace mvr
