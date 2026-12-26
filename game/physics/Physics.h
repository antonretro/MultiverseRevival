#pragma once
#include <string>

namespace mvr {

// Player movement constants. Units: pixels per tick (60 ticks/s) and pixels per tick².
//
// Base engine: Demo 2.1. ControllableObject ctor (@005ce840) sets the PhysicalProperties defaults
// (named registry @00641840, object +0x178); the Mario factory (FUN_0055d800, type 7001 @0055db0f) then overrides
// DecelWalk, AccelSkid and the jump fields for Mario. Values below are Mario's. Status: confirmed (read from the code).
// (v5.22's PhysicalProperties @ 0x00638210 has the same defaults; the rebuild used those before. The Demo's Mario
// override of DecelWalk 0.05 -> 0.075 and AccelSkid 0.13 -> 0.2 was missed then.)
struct PhysicalProperties {
    float accelWalk = 0.05f;                // 0x3d4ccccd                                       (confirmed)
    float accelRun = 0.075f;                // 0x3d99999a                                       (confirmed)
    float maxWalkSpeed = 1.5f;              //                                                  (confirmed)
    float maxRunSpeedClassic = 3.0f;        // Classic pack only                                (confirmed)
    float maxRunSpeedNonClassic = 3.125f;   // every other level                                (confirmed)
    float maxRunSpeedInvincible = 3.5f;     // with a star, outside the Classic pack            (confirmed)
    float decelWalk = 0.075f;               // Mario override (base 0.05)                       (confirmed)
    float accelSkid = 0.2f;                 // Mario override (base 0.13)                       (confirmed)
    float jumpSpeed = -4.0f;                // +0x2c = -4.0 (Demo jump start reads a per-form table at +0x3c;
                                            // -4 taken from this field and v5.22)              (inferred)
    int jumpHoldTicks = 27;                 // +0x30 = 0x1b: jump-hold window, +1 per speed tier (confirmed)
    float accelOnAirClassic = 0.05f;        // Classic pack only                                (confirmed)
    float maxSpeedOnAirClassic = 1.0f;      // Classic pack only                                (confirmed)
    float maxSpeedOnAirSpinJump = 1.1f;     //                                                  (confirmed)
    float maxSpeedOnAirNormalJump = 1.25f;  //                                                  (confirmed)
    float maxAccelOnAir = 0.08f;            //                                                  (confirmed)
    float goBackOnAirFactor = 1.0f;         //                                                  (confirmed)
    float goBackOnAirFactorFree = 1.25f;    //                                                  (confirmed)
    bool midAirFloat = false;               // Peach: hold Jump near the top of a jump to float (8.3.2 "useMidAirFloat")

    // Character overrides from v5.22 / v7.8 / Demo 2.1 decomps (docs/parity_beta5.md section 1, all confirmed):
    //   Luigi: decelWalk 0.025 (3x slide), accelSkid 0.15, jumpSpeed -4.5 (~16 px higher jump).
    //   Toad:  maxWalk 1.75, maxRun 3.0 / 3.15 / 3.75, accelSkid 0.25, jumpSpeed -3.5 (-4.0 when ToadJumpsSameHeightAsMario).
    static PhysicalProperties forCharacter(const std::string& name, bool toadSameJumpAsMario = false) {
        PhysicalProperties p;
        if (name == "Luigi" || name == "NyleLuigi") {
            p.decelWalk = 0.025f;
            p.accelSkid = 0.15f;
            p.jumpSpeed = -4.5f;
        } else if (name == "Toad") {
            p.maxWalkSpeed = 1.75f;
            p.maxRunSpeedClassic = 3.0f;
            p.maxRunSpeedNonClassic = 3.15f;
            p.maxRunSpeedInvincible = 3.75f;
            p.accelSkid = 0.25f;
            p.jumpSpeed = toadSameJumpAsMario ? -4.0f : -3.5f;
        } else if (name == "Peach") {
            // Demo 2.1 gives her Mario's numbers; these are 8.3.2's PeachCharacterDefine (Mario.exe 005c0dad..005c0dd7 [C]).
            p.accelWalk = 0.04f;
            p.accelRun = 0.07f;
            p.maxWalkSpeed = 1.4f;
            p.maxRunSpeedNonClassic = 3.0f;
            p.maxRunSpeedInvincible = 3.3f;
            p.jumpSpeed = -3.9f;
            p.midAirFloat = true;
        }
        return p;
    }
};

// Ground rules from the Demo walk state (005d80a0) and skid state (005dbb70). Status: confirmed.
struct GroundRules {
    float turnAround = 0.2f;        // forward held while still moving backwards: +0.2 a tick (0x3e4ccccd)
    float curveCap = 3.0f;          // accel x (1 - (1 - min(|vx|, 3) * 0.5) / 7.5)
    float curveHalf = 0.5f;
    float curveDiv = 7.5f;
    float easeSmallExcess = 0.5f;   // above max: excess <= 0.5 -> slow by accel * 0.2, else by half the excess
    float easeAccelFactor = 0.2f;
    float stopBelow = 0.1f;         // drifting backwards slower than this: stop
    float driftExtra = 0.6f;        // drifting backwards (up to driftSkid): extra decel x 0.6
    float driftSkid = 1.25f;        // drifting backwards faster: skid      (SMB3: 2.5)
    float turnSkid = 1.0f;          // pressing back faster than this: skid (SMB3: 2.0)
    float smb3Decel = 0.725f;       // SMB3: DecelWalk x 0.725
    float smb3Skid = 0.6f;          // SMB3: AccelSkid x 0.6
    float smb3DriftSkid = 2.5f;
    float smb3TurnSkid = 2.0f;
    int pMeterStep = 3;             // run held above max: P-meter +3 (obj+0x13c)
};

// Air control (005e42d0). Status: confirmed.
struct AirRules {
    float accelPerSpeed = 100.0f;   // accel = MaxAccelOnAir - |vx| / 100
    float smwFactor = 1.5f;         // SMW: air max and accel x 1.5
    float runBlend = 0.5f;          // run held (not in water): max = (max + MaxRunSpeedNonClassic) * 0.5
};

// Jump details. Jump enter: 005d2b50 case 7/8/0x1e; jump state 005dbcb0; fall state 005ddbc0 (Demo).
struct JumpRules {
    float speedTierBonus = 0.25f;   // jump start -= 0.25 per tier; tiers: |vx| > 1, |vx| > 1.5     (confirmed)
    float releaseFactor = 0.5f;     // letting go while rising halves the upward speed and switches  (confirmed)
                                    // to the fall state
    int minTicksBeforeRelease = 3;  // Classic pack only: release counts once the state timer > 2   (confirmed)
    int maxJumpStateTicks = 33;     // the jump state ends after 0x21 ticks -> fall state           (confirmed)
    float riseGravityScale = 0.375f;  // ApplyGravity(0.375, 4) in the jump state                   (confirmed)
    float fallGravityScale = 1.0f;    // ApplyGravity(1, 4) in the fall state                       (confirmed)
    float maxFallSpeed = 4.0f;        //                                                             (confirmed)
    // confirmed: ApplyGravity (vfunc +0x138 = 005663a0) adds scale * Stage "Gravity" (Stage+0x2a8, default 0.33) to
    // the vertical speed and caps it at the max. In water scale x 0.25 and max x 0.5.
    float defaultStageGravity = 0.33f;
};

// Water (Demo 2.1). Status: confirmed unless noted.
struct WaterRules {
    // Walk state in water (005d80a0, not for the frog form): MaxWalkSpeed / 1.5 (Classic), x 0.5 (SMB3), / 2.5 (SMW).
    // Run is off in water.
    float walkDivClassic = 1.5f, walkMulSMB3 = 0.5f, walkDivSMW = 2.5f;
    // ApplyGravity in water (005663a0): scale x 0.25, max x 0.5.
    float gravityScale = 0.25f, maxScale = 0.5f;
    // Swim state (005de020): horizontal max 1.0 (frog 1.75; +0.75 carrying), accel 0.05 (frog 0.1).
    float swimMax = 1.0f, swimAccel = 0.05f;
    float turnFromRight = 0.2f;     // facing right, press left: vx -= accel x 0.2 that tick (the original's asymmetry)
    float turnFromLeft = 2.0f;      // facing left, press right: vx += accel x 2 that tick
    float overMaxDrag = 0.5f;       // above max: slow by accel x 0.5
    float riseCap = -3.0f;          // vy < -3: vy += accel / 3
    float riseCapDiv = 3.0f;
    float sinkCap = 2.0f;           // not Classic pack: vy > 2 -> vy -= 0.1
    float sinkCapStep = 0.1f;
    // Sink gravity per PhysicsMode: ApplyGravity(0.75, 4) / (0.4, 4) / (0.35, max) — SMW's max is not visible in the
    // decompile (inferred 4, like the others).
    float sinkClassic = 0.75f, sinkSMB3 = 0.4f, sinkSMW = 0.35f, sinkMax = 4.0f;
    // Stroke (state 0x16 enter, 005d2b50): Classic always -2.0. SMB3 / SMW: in the water -> vy <= 0.5: up -1.6,
    // down -0.75, else -1.43; vy > 0.5: vy - 1.75. Standing on the bottom (vfunc+0x50(3), inferred "touching
    // ground"): up -2.5, else -1.43.
    float strokeClassic = -2.0f;
    float strokeUp = -1.6f, strokeDown = -0.75f, strokeNeutral = -1.43f;
    float strokeFastSink = 0.5f, strokeFastSub = 1.75f;
    float strokeGroundUp = -2.5f;
    // Leaving the water (005de560): rising within 12 ticks of the last stroke -> vy -= 4.5 (no faster than -5.5).
    int exitBoostTicks = 12;
    float exitBoost = 4.5f, exitBoostMax = -5.5f;
    // The same with the stage's AbilityFlag bit 0x10 (HighJumpOutOfWater) clear: v7.8 ControllableObject vfunction71
    // @00686e00 / FUN_0067f790 subtract 1.0 (DAT_008ca428) without the bit, 3.0 (DAT_008ca4c4) with it, never faster
    // than -4.0 (DAT_008ca6a0). Confirmed. Demo 2.1 has no bit test there and always gives the 4.5 above, so with the
    // bit set we keep the Demo's numbers and only the "off" case uses v7.8's (mixing builds: inferred).
    float exitBoostLow = 1.0f, exitBoostLowMax = -4.0f;
};

}  // namespace mvr
