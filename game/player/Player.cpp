#include "game/player/Player.h"
#include <algorithm>
#include <cmath>

namespace mvr {

static constexpr int T = 16;

void Player::setGiant(bool on) {
    if (on && !giant_) widenedBy_ = halfW_;  // the box just doubled in width: tick() pushes him out of a wall he now overlaps
    giant_ = on;
    curH_ = standHeight();
}

void Player::spawn(float feetX, float feetY) {
    x_ = feetX;
    y_ = feetY;
    vx_ = vy_ = 0;
    onGround_ = false;
    skidState_ = jumpState_ = swimming_ = false;
    holdTicks_ = airTicks_ = swimTicks_ = 0;
    spinTicks_ = 0;
    airSpinT_ = cannonT_ = floatT_ = -1;
    floatUsed_ = false;
    weirdJump_ = weirdTop_ = false;  // a new stage / respawn starts out of the Weird jump state
    headHit_ = false;  // a bump from the same tick as a pipe / door / death must not hit blocks of the next stage
    headCount_ = 0;
}

void Player::freshStart() {
    facing_ = 1;
    pMeter_ = 0;
    prevJump_ = skidding_ = spinJump_ = false;
    crouching_ = crouchByDown_ = penguinSlide_ = false;
    slopeContact_ = slopeSliding_ = false;
    slopeDir_ = 0;
    inWater_ = false;  // slippery_ belongs to the stage, not to him
    extraJumped_ = false;
    extraJumps_ = 0;
    wallSliding_ = wallKicked_ = false;  // wallJump_ belongs to the stage (applyAbilities, once per load), not to him
    wallLock_ = wallLockDir_ = 0;
}

void Player::bounce(bool jumpHeld) {
    // The held bounce is the jump itself (state 7), speed tiers included: 69 px at |vx| ~1 in TheLBcats' video of Honeycomb Hustle &
    // Buzzle (8.3, 60 fps), which is tier 1; without the tier it is 62.
    const float speed = std::fabs(vx_);
    const int tier = jumpHeld ? (speed > 1.0f ? 1 : 0) + (speed > 1.5f ? 1 : 0) : 0;
    vy_ = jumpHeld ? props_.jumpSpeed - jump_.speedTierBonus * tier : -3.0f;
    if (jumpHeld && tier == 0 && !weird_ && props_.jumpSpeed == -4.0f) vy_ -= 0.1f;  // as a jump from the ground (below)
    holdTicks_ = jumpHeld ? props_.jumpHoldTicks + tier : 0;
    airTicks_ = 0;
    jumpState_ = jumpHeld;
    // Weird: 2.1's state change turns every jump state 7 into 0x1e while the form is Weird (FUN_005d2b50 case 7 [C]). The held
    // bounce is that jump state here, so it is the Weird jump; the short hop is the fall state and is not. Whether 2.1's stomp
    // itself enters state 7 is [I] (its caller was not found). Never left over from how he got airborne.
    weirdJump_ = weird_ && jumpHeld;
    swimming_ = false;
    onGround_ = false;
    floatT_ = -1;
    floatUsed_ = false;
    airSpinT_ = cannonT_ = -1;  // a stomp bounce ends the air spin (another state)
}

void Player::push(float vx, float vy) {
    vx_ = vx;
    vy_ = vy;
    holdTicks_ = 0;
    airTicks_ = 0;
    jumpState_ = false;
    weirdJump_ = false;  // a spring / launcher / spin-jump push is its own state, never the Weird jump (review)
    onGround_ = false;
    floatT_ = -1;
    floatUsed_ = false;
    airSpinT_ = cannonT_ = -1;  // a spring / launcher push ends the air spin
}

// Walk state (Demo 2.1 005d80a0). Status: confirmed, except the surface friction hook (vfunc+0x4d0, 00569930: x0.2
// on tile 0x78 / slippery stages, x0.5 on some stages). Ice (B15): the x0.2 is applied to accel and decel on ground
// only [guess: which quantity the hook scales]; the x0.5 stages are not modelled.
// Crouch state on the ground, Demo 2.1 FUN_005d7be0 [C]: the state never reads Left / Right (no crouch-walk, not even a
// turn), in every PhysicsMode and for every size. A moving crouch slides: the speed drops by 0.05 a tick (0.025 on the
// other ground the state probes, vfunc +0x60; taken here as ice [I]) and stops at 0 without reversing. Releasing Down
// goes back to stand (speed 0) or walk. (The Penguin / Shell belly slides leave this state for their own; LevelViewer.)
void Player::crouchSlide() {
    if (vx_ == 0.0f) return;
    const float friction = slippery_ ? kCrouchFrictionSlippery : kCrouchFriction;
    if (vx_ > 0.0f) vx_ = std::max(0.0f, vx_ - friction);
    else vx_ = std::min(0.0f, vx_ + friction);
}

void Player::walk(const PlayerInput& in, bool water) {
    const bool smb3 = mode_ == PhysicsMode::SMB3;
    const bool run = !water && in.run;
    const int f = facing_;
    const bool fwd = f > 0 ? in.right : in.left;
    const bool back = f > 0 ? in.left : in.right;
    const float grip = (slippery_ && !water) ? kIceGrip : 1.0f;

    float accel = props_.accelWalk * grip;
    float max = props_.maxWalkSpeed;
    if (water) {
        max = mode_ == PhysicsMode::SMW ? max / water_.walkDivSMW
            : smb3                     ? max * water_.walkMulSMB3
                                       : max / water_.walkDivClassic;
    }
    if (run) {
        accel = props_.accelRun * grip;
        max = classicPack_ ? props_.maxRunSpeedClassic
            : invincible_  ? props_.maxRunSpeedInvincible
                           : props_.maxRunSpeedNonClassic;
    }

    if (!fwd || back) {
        // Slow down: DecelWalk (x2 above MaxWalkSpeed) against the motion.
        const float decel = props_.decelWalk * (smb3 ? ground_.smb3Decel : 1.0f) * grip;
        const float driftSkid = smb3 ? ground_.smb3DriftSkid : ground_.driftSkid;
        const float s = (vx_ * f < 0) ? (vx_ > 0 ? -1.0f : 1.0f) : static_cast<float>(-f);
        vx_ += s * decel * (std::fabs(vx_) <= props_.maxWalkSpeed ? 1.0f : 2.0f);
        if (vx_ * f < 0) {  // now moving against the facing side
            if (std::fabs(vx_) < ground_.stopBelow) vx_ = 0;
            else if (std::fabs(vx_) <= driftSkid) vx_ += s * decel * ground_.driftExtra;
            else skidState_ = true;
        }
        if (back && !fwd) {
            facing_ = -f;
            if (std::fabs(vx_) > (smb3 ? ground_.smb3TurnSkid : ground_.turnSkid)) skidState_ = true;
        }
        return;
    }
    // Forward only (same in every mode).
    if (vx_ * f < max) {
        if (vx_ * f < 0) {
            vx_ += ground_.turnAround * f;
        } else {
            const float v = std::min(std::fabs(vx_), ground_.curveCap);
            vx_ += (1.0f - (1.0f - v * ground_.curveHalf) / ground_.curveDiv) * accel * f;
        }
    }
    if (max < vx_ * f) {
        // Above the cap with run in effect (Run / AutoAccel, not NoAccel, not in water): the run meter +3 (walk state
        // 005d80a0, l.352174 [C]). Running flat out keeps poking over the cap, so the meter climbs while he runs.
        if (run) pMeter_ += ground_.pMeterStep;
        const float excess = vx_ * f - max;
        vx_ -= (excess <= ground_.easeSmallExcess ? accel * ground_.easeAccelFactor : excess * 0.5f) * f;
    }
}

// Skid state (005dbb70): push towards the facing side by AccelSkid (SMB3 x0.6) until vx passes zero. Confirmed.
void Player::skid() {
    const int f = facing_;
    vx_ += props_.accelSkid * (mode_ == PhysicsMode::SMB3 ? ground_.smb3Skid : 1.0f) * f;
    if (vx_ * f > 0) skidState_ = false;
    skidding_ = true;
}

// Air control (005e42d0), every air state. Confirmed. (Input flag 0x800, which also turns run off, is not modelled.)
void Player::airControl(const PlayerInput& in, bool water) {
    float accel = props_.accelOnAirClassic;
    float max = props_.maxSpeedOnAirClassic;
    if (!classicPack_) {
        accel = props_.maxAccelOnAir - std::fabs(vx_) / air_.accelPerSpeed;
        max = spinJump_ ? props_.maxSpeedOnAirSpinJump : props_.maxSpeedOnAirNormalJump;  // spin jump = state 0x1b
        if (mode_ == PhysicsMode::SMW) { max *= air_.smwFactor; accel *= air_.smwFactor; }
        if (!water && in.run) max = (max + props_.maxRunSpeedNonClassic) * air_.runBlend;
    }
    float backFactor = props_.goBackOnAirFactor;
    if (mode_ != PhysicsMode::Classic) {  // SMB3 / SMW: Mario turns to the held direction mid-air
        if (in.left) facing_ = -1;
        if (in.right) facing_ = 1;
        backFactor = props_.goBackOnAirFactorFree;
    }
    if (facing_ > 0) {
        if (in.right) { if (vx_ < max) vx_ += accel; }
        else if (in.left && -max < vx_) vx_ -= backFactor * accel;
    } else {
        if (in.left) { if (-max < vx_) vx_ -= accel; }
        else if (in.right && vx_ < max) vx_ += backFactor * accel;
    }
}

// Swim state, horizontal part and speed caps (005de020). Confirmed (frog: max 1.75 / accel 0.1, the original's frog
// values named in Physics.h WaterRules; the frog form is set by LevelViewer).
void Player::swimControl(const PlayerInput& in) {
    const float max = swimExpert_ ? 2.25f : frog_ ? 1.75f : water_.swimMax;
    const float a = swimExpert_ ? 0.16f : frog_ ? 0.1f : water_.swimAccel;
    if (swimExpert_ && in.up != in.down) {
        const float target = in.up ? -2.0f : 2.0f;
        vy_ += std::clamp(target - vy_, -0.22f, 0.22f);
    }
    if (facing_ < 0) {
        if (in.left) { if (vx_ > -max) vx_ -= a; }
        else if (in.right) { facing_ = 1; if (vx_ < max) vx_ += a * water_.turnFromLeft; }
    } else {
        if (in.right) { if (vx_ < max) vx_ += a; }
        else if (in.left) { facing_ = -1; if (vx_ > -max) vx_ -= a * water_.turnFromRight; }
    }
    if (facing_ < 0) { if (vx_ < -max) vx_ += a * water_.overMaxDrag; }
    else if (vx_ > max) vx_ -= a * water_.overMaxDrag;
    if (vy_ < water_.riseCap) vy_ += a / water_.riseCapDiv;
    if (!classicPack_ && vy_ > water_.sinkCap) vy_ -= water_.sinkCapStep;
}

// Swim stroke (state 0x16 enter in 005d2b50). Confirmed values; onBottom = vfunc+0x50(3), inferred "touching ground".
void Player::stroke(const PlayerInput& in, bool onBottom) {
    if (mode_ == PhysicsMode::Classic) vy_ = water_.strokeClassic;
    else if (onBottom) vy_ = in.up ? water_.strokeGroundUp : water_.strokeNeutral;
    else if (vy_ <= water_.strokeFastSink) vy_ = in.up ? water_.strokeUp : in.down ? water_.strokeDown : water_.strokeNeutral;
    else vy_ -= water_.strokeFastSub;
    swimming_ = true;
    jumpState_ = false;
    weirdJump_ = false;  // swim state, not the Weird jump
    onGround_ = false;
    swimTicks_ = 0;
}

// ApplyGravity (vfunc+0x138 = 005663a0). Confirmed.
void Player::applyGravity(float scale, float max, float stageGravity, bool water) {
    if (water) { scale *= water_.gravityScale; max *= water_.maxScale; }
    vy_ += scale * stageGravity;
    if (max < vy_ && 0 < max) vy_ = max;
}

// Is any solid ceiling tile blocking height h above the 1-tile feet row (so slope fill blocks beside the feet never force a duck).
bool Player::headBlocked(const SolidFn& isSolid, float h) const {
    const int l = static_cast<int>(std::floor((x_ - halfWidth()) / T));
    const int r = static_cast<int>(std::floor((x_ + halfWidth() - 0.01f) / T));
    const int top = static_cast<int>(std::floor((y_ - h + 0.01f) / T));
    const int bottom = static_cast<int>(std::floor((y_ - std::max(crouchHeight(), static_cast<float>(T)) - 0.01f) / T));
    for (int ty = top; ty <= bottom; ++ty)
        for (int tx = l; tx <= r; ++tx)
            if (isSolid(tx, ty) == TileCollision::Solid) return true;
    return false;
}

// Box height for this tick: crouch on Down while standing on the ground; stand (or grow) only when the ceiling leaves
// room, otherwise stay crouched. Status: crouch sizes confirmed (Demo vfunction232), the rules around them ours.
void Player::fitHeight(const PlayerInput& in, const SolidFn& isSolid) {
    const float duck = crouchHeight(), stand = standHeight();
    const bool want = penguinSlide_ || (in.down && onGround_ && !swimming_);
    float target = want ? duck : stand;
    if (!want && stand > duck && headBlocked(isSolid, stand)) {
        if (big_ && stand > 16.0f) {
            // Demo FUN_005e7940 [C]: with the stand box blocked he may leave the duck once 13 px are free above the 14 px duck
            // box (FUN_00561b80 steps the box up pixel by pixel). The original then stands full height and may overlap the
            // ceiling by up to 5 px; ours stands as tall as the free room allows so the box never sits inside a tile [I].
            float room = 0;
            while (room < stand - duck && !headBlocked(isSolid, duck + room + 1.0f)) room += 1.0f;
            target = room >= kStandRoom ? duck + room : duck;
        } else {
            target = duck;  // 005e7940 lets small forms and a box of 16 or less stand anywhere; ours stays ducked while the box would sit in a tile
        }
    }
    crouching_ = target <= duck && stand > duck;
    crouchByDown_ = crouching_ && want;  // ducked by holding Down (not only held down by a ceiling)
    curH_ = target;
}

// -1 / 1 when pressing into a solid wall on that side in the air (mid body), else 0. Ours.
int Player::wallSide(const SolidFn& isSolid, const PlayerInput& in) const {
    const int dir = in.right && !in.left ? 1 : in.left && !in.right ? -1 : 0;
    if (!dir) return 0;
    const int tx = static_cast<int>(std::floor((x_ + dir * (halfWidth() + 1.0f)) / T));
    const int ty = static_cast<int>(std::floor((y_ - height() * 0.5f) / T));
    return isSolid(tx, ty) == TileCollision::Solid ? dir : 0;
}

void Player::tick(const PlayerInput& in0, const SolidFn& isSolid, float stageGravity) {
    PlayerInput in = in0;
    // Run meter (Demo 2.1 +0x13c, every tick, _global.c l.348140 [C]): capped at 80, then down 1. The walk state adds 3 (below).
    if (pMeter_ > 0) pMeter_ = std::min(pMeter_, kPMeterMax) - 1;
    fitHeight(in, isSolid);
    if (widenedBy_ > 0) {
        // A costume change just widened the box: if a side now sits inside a wall, push him out at once (not 2 px inside).
        widenedBy_ = 0;
        const int top = static_cast<int>(std::floor((y_ - height()) / T));
        const int bottom = static_cast<int>(std::floor((y_ - 0.01f) / T));
        const int rightTx = static_cast<int>(std::floor((x_ + halfWidth() - 0.01f) / T));
        const int leftTx = static_cast<int>(std::floor((x_ - halfWidth()) / T));
        const int centreTx = static_cast<int>(std::floor(x_ / T));
        for (int ty = top; ty <= bottom; ++ty) {
            if (rightTx != centreTx && isSolid(rightTx, ty) == TileCollision::Solid) { x_ = rightTx * T - halfWidth(); break; }
            if (leftTx != centreTx && isSolid(leftTx, ty) == TileCollision::Solid) { x_ = (leftTx + 1) * T + halfWidth(); break; }
        }
    }
    // Propeller spin (ours): while it lasts the rise speed is held, whatever the jump state would do.
    if (spinTicks_ > 0 && !swimming_) {
        --spinTicks_;
        vy_ = kSpinRiseSpeed;
    }
    // Wall slide / kick: falling in the air against a wall you press into. The kick pushes away and blocks steering back.
    wallSliding_ = false;
    int wall = 0;
    if (wallJump_ && !onGround_ && !swimming_ && vy_ > 0 && !(waterAt_ && waterAt_(x_, y_ - height() * 0.5f))) wall = wallSide(isSolid, in);
    if (wallLock_ > 0) {
        --wallLock_;
        if (wallLockDir_ > 0) in.right = false; else in.left = false;
    }
    const bool kick = wall && in.jump && !prevJump_;
    wallKicked_ = kick;
    bool takeoff = kick;  // a jump starts this tick (wall kick, ground jump, extra jump): see the move below
    if (kick) {
        vx_ = -wall * kWallKickSpeed;
        vy_ = props_.jumpSpeed;
        airSpinT_ = cannonT_ = floatT_ = -1;
        floatUsed_ = false;
        holdTicks_ = props_.jumpHoldTicks;
        jumpState_ = true;
        airTicks_ = 0;
        facing_ = -wall;
        wallLock_ = kWallLockTicks;
        wallLockDir_ = wall;
        in.right = in.left = false;
        wall = 0;
    }
    if (wall) wallSliding_ = true;
    const bool jumpPressed = in.jump && !prevJump_;
    prevJump_ = in.jump;
    skidding_ = false;
    const bool water = waterAt_ && waterAt_(x_, y_ - height() * 0.5f);
    // Down selects the streamlined pose, not a weak downward stroke.
    if (water && penguinSlide_ && in.jump) in.down = false;
    inWater_ = water;
    bool stroked = false;

    if (onGround_) {
        swimming_ = false;
        if (slopeSlide_ && !water && slopeDir_ != 0 && in.down) slopeSliding_ = true;
        if (slopeSliding_) {
            if (water || (!in.down && slopeDir_ == 0)) {
                slopeSliding_ = false;
            } else if (slopeDir_ != 0) {
                vx_ = std::clamp(vx_ + 0.15f * static_cast<float>(slopeDir_), -3.5f, 3.5f);
                facing_ = slopeDir_;
                skidState_ = false;
            } else {
                crouchSlide();
                if (std::fabs(vx_) < 0.2f) slopeSliding_ = false;
            }
        }
        // No crouch-walk while Down is held (Demo crouch state [C]). A duck forced only by a low ceiling (or a ramp's fill
        // block beside the body) keeps walking: ours, so a big Mario under a 1-tile gap is never stuck [I].
        if (!slopeSliding_) {
            if (crouchByDown_ && !water) { skidState_ = false; crouchSlide(); }
            else if (skidState_) skid();
            else walk(in, water);
        }
        if (skidState_) skidding_ = true;

        if (jumpPressed) {
            slopeSliding_ = false;
            airTicks_ = 0;
            if (water) {
                stroke(in, true);  // jump in water -> swim stroke (005d2b50 case 7 -> 0x16)
                stroked = true;
            } else {
                // Jump start: -4, minus 0.25 per speed tier (|vx| > 1, |vx| > 1.5); hold window 27 + tiers. Confirmed.
                const float speed = std::fabs(vx_);
                const int tier = (speed > 1.0f ? 1 : 0) + (speed > 1.5f ? 1 : 0);
                vy_ = props_.jumpSpeed - jump_.speedTierBonus * tier;
                // Revival: a held, low-speed Mario jump should clear a four-tile
                // step (64 px). The Demo's -4.0 peaks just below it. Keep the
                // faster tiers, special jumps and custom gravity unchanged.
                if (tier == 0 && !weird_ && props_.jumpSpeed == -4.0f && stageGravity == 0.33f)
                    vy_ -= 0.1f;
                holdTicks_ = props_.jumpHoldTicks + tier;
                jumpState_ = true;
                weirdJump_ = weird_;  // Weird: jump state 0x1e (see Player.h)
                onGround_ = false;
                takeoff = true;
                // Propeller: only Up + Jump starts the propeller jump (Demo 2.1: form 0xf, Up held (vfunc+0x90(2)), Jump
                // pressed (+0x94(4)), hands empty -> state 0x1f [C]). A plain jump stays the normal jump (state 7 has no
                // propeller case [C]). The rise itself (kSpinTicks / kSpinRiseSpeed) is still ours [I].
                if (propeller_ && in.up) spinTicks_ = kSpinTicks;
            }
            skidState_ = false;
        }
    } else if (swimming_ && !water) {
        // Leaving the water (005de560): a recent stroke gives the jump out, then the fall state. Confirmed values;
        // running the fall state's air control in the same tick is inferred.
        if (vy_ < 0 && swimTicks_ < water_.exitBoostTicks) {
            if (highWaterJump_) vy_ = std::max(vy_ - water_.exitBoost, water_.exitBoostMax);
            else vy_ = std::max(vy_ - water_.exitBoostLow, water_.exitBoostLowMax);  // AbilityFlag 0x10 clear
        }
        swimming_ = false;
        jumpState_ = false;
        airControl(in, false);
    } else if (water) {
        // Jump / fall state in water -> swim state (005dbcb0, 005ddbc0 -> state 0x15). Confirmed.
        if (!swimming_) swimTicks_ = 0;
        spinTicks_ = 0;
        swimming_ = true;
        jumpState_ = false;
        weirdJump_ = false;  // the swim state ends the Weird jump: leaving the water is a fall, not a float (review)
        swimControl(in);
    } else {
        if (floatT_ < 0) airControl(in, false);  // the float state steers by itself (below)
        // Cloud / Bubble extra jump (ours): a jump press in the air spends one and restarts the jump state.
        if (jumpPressed && extraJumps_ > 0) {
            vy_ = props_.jumpSpeed;
            holdTicks_ = props_.jumpHoldTicks;
            jumpState_ = true;
            weirdJump_ = weird_;
            --extraJumps_;
            extraJumped_ = true;
            airSpinT_ = cannonT_ = -1;
            takeoff = true;
        }
    }

    // Jump state step (005dbcb0): rising gravity 0.375, then the hold window: letting go halves the upward speed and ends
    // the jump state (Classic pack: only once the state timer is > 2); the state also ends after 33 ticks.
    // Weird jump state 0x1e (Demo 2.1 FUN_005df630 [C], numbers in Player.h): it lasts until landing, rising or falling.
    const auto weirdStep = [&]() {
        if (vy_ > 0.0f) {  // falling
            applyGravity(kWeirdFallGravity, kWeirdFallMax, stageGravity, water);
            return;
        }
        if (holdTicks_ > 0) {
            if (!in.jump) { vy_ = kWeirdCutVy; holdTicks_ = kWeirdCutCounter; }
            else --holdTicks_;
        }
        const float before = vy_;
        const int t = holdTicks_ < 0 ? airTicks_ - holdTicks_ : airTicks_;
        if (t == 5 || t == 12 || t == 21 || t == 28) vy_ += kWeirdKick;
        if (t > kWeirdLateTick) applyGravity(kWeirdLateGravity, kWeirdLateMax, stageGravity, water);
        if (before < kWeirdCutVy && vy_ >= kWeirdCutVy) weirdTop_ = true;
    };
    const auto riseStep = [&]() {
        if (weirdJump_) { weirdStep(); return; }
        applyGravity(jump_.riseGravityScale, jump_.maxFallSpeed, stageGravity, water);
        if (holdTicks_ > 0) {
            if (!in.jump && (!classicPack_ || airTicks_ >= jump_.minTicksBeforeRelease)) {
                if (vy_ < 0) vy_ *= jump_.releaseFactor;  // short hop
                holdTicks_ = -1;
                jumpState_ = false;
            } else {
                --holdTicks_;
            }
        }
        const int stateTicks = holdTicks_ < 0 ? airTicks_ - holdTicks_ : airTicks_;
        if (stateTicks > jump_.maxJumpStateTicks) jumpState_ = false;
    };
    // Order per frame (Demo 2.1 [C]): the stage loop runs every object's state function (gravity) in FUN_005b12a0, THEN
    // the move (pos += vel, FUN_00564d80) in FUN_005b14b0, and a new state is committed at the end of the frame
    // (FUN_00564de0). So a jump's first move is already v0 + gravity: on the take-off tick run one jump-state step before
    // the move, then the usual step after it (every later tick: move, then step = the same sequence v0+g, v0+2g, ...).
    // 2.1's one-frame input delay (the jump state is entered on the frame after the press) is left out on purpose.
    if (takeoff && jumpState_ && !swimming_ && vy_ <= 0) riseStep();
    // Stay low and keep the launch speed through short hops and low ice tunnels.
    if (penguinSlide_) {
        // Underwater, Down + Run holds a level glide. Keep normal swim
        // steering instead of forcing land speed through the water.
        if (!water) vx_ = 3.3f * facing_;
        else if (!in.jump) vy_ = 0;  // stroke while streamlined to clear the waterline
    }
    moveX(isSolid);
    moveY(isSolid);

    if (onGround_) {
        jumpState_ = false;
        weirdJump_ = false;
        swimming_ = false;
        extraJumps_ = extraJumpsMax_;  // cloud / bubble jumps refill on landing
        spinTicks_ = 0;
        airSpinT_ = cannonT_ = floatT_ = -1;
        floatUsed_ = false;
        return;
    }
    skidState_ = false;
    ++airTicks_;
    if (swimming_ || water) floatT_ = -1;
    if (swimming_) airSpinT_ = cannonT_ = -1;
    // Peach's float (Player.h). Not from the Weird jump, the air spin or a cannon: those states never ask for it [C].
    if (props_.midAirFloat && !floatUsed_ && floatT_ < 0 && !swimming_ && !water && !weirdJump_ && airSpinT_ < 0 && cannonT_ < 0 &&
        in.jump && vy_ >= kPeachFloatStart) {
        floatT_ = 0;
        floatUsed_ = true;
    }
    if (floatT_ >= 0) {
        jumpState_ = false;
        holdTicks_ = 0;
        if (in.left != in.right) {
            facing_ = in.left ? -1 : 1;
            if (vx_ * facing_ < kPeachFloatMax) vx_ += kPeachFloatAccel * facing_;
        }
        if (in.jump && floatT_ < kPeachFloatTicks) {
            vy_ = (vy_ + std::sin(floatT_ * kPeachFloatWave) * kPeachFloatHalf) * kPeachFloatHalf;
            ++floatT_;
            return;
        }
        floatT_ = -1;
    }
    if (airSpinT_ >= 0) {
        // Air spin (state 0x11, Demo 2.1 FUN_005dc9b0 [C]): no gravity for the first 13 ticks (the -0.5 from the entry
        // holds), then gravity x0.25 (cap 4); at tick 18 the fall state. No button is read: holding Spin changes nothing.
        if (airSpinT_ > kAirSpinFloatTicks) applyGravity(kAirSpinGravity, jump_.maxFallSpeed, stageGravity, water);
        if (++airSpinT_ >= kAirSpinTicks) airSpinT_ = -1;
        jumpState_ = false;
        return;
    }
    if (cannonT_ >= 0) {
        // Shot out of a Cannon pipe (state 0x2f, Demo 2.1 FUN_005e0de0 [C]): no gravity for 60 ticks, then x0.3 (cap 4); after 8
        // ticks the fall state, once he no longer rises. Air control stays as in the fall [I].
        if (cannonT_ >= kCannonFloatTicks) applyGravity(kCannonGravity, jump_.maxFallSpeed, stageGravity, water);
        if (++cannonT_ > 8 && vy_ >= 0) cannonT_ = -1;
        jumpState_ = false;
        return;
    }
    if (swimming_) {
        // Swim state after the move: stroke on a jump press, else sink (005de020). Confirmed. (The stroke state 0x16
        // itself lasts one tick, 005de540, then swims again; the tick after a stroke sinks as usual here — inferred.)
        if (stroked) return;
        ++swimTicks_;
        if (jumpPressed) { stroke(in, false); return; }
        const float scale = mode_ == PhysicsMode::SMW ? water_.sinkSMW : mode_ == PhysicsMode::SMB3 ? water_.sinkSMB3
                                                                                                   : water_.sinkClassic;
        applyGravity(scale, water_.sinkMax, stageGravity, water);
        return;
    }
    // Jump state (005dbcb0): rising gravity 0.375, then the hold window: letting go halves the upward speed and ends
    // the jump state (Classic pack: only once the state timer is > 2); the state also ends after 33 ticks.
    // Fall state (005ddbc0): gravity 1. Confirmed. (Jump state with 0 < vy <= 1.5 calls vfunc+0x130, not decoded;
    // treated as the fall state — inferred.)
    if (weirdJump_ && weird_ && !swimming_ && airSpinT_ < 0) {
        weirdStep();  // the Weird jump state runs until landing (its own fall gravity)
    } else if (jumpState_ && vy_ <= 0) {
        weirdJump_ = false;
        riseStep();
    } else {
        weirdJump_ = false;
        jumpState_ = false;
        applyGravity(jump_.fallGravityScale, jump_.maxFallSpeed, stageGravity, water);
        // Raccoon / Tanooki float (ours): holding jump while falling caps the fall speed.
        if (float_ && in.jump && vy_ > kFloatFallSpeed) vy_ = kFloatFallSpeed;
    }
    if (wallSliding_ && vy_ > kWallSlideSpeed) vy_ = kWallSlideSpeed;  // wall slide cap 0.75 (Demo 2.1)
}

// Axis-separated collision against the tile grid. Status: inferred (original uses Collider objects).
// Walls and ceilings: Solid only. Floors: Solid, or SemiSolid when the feet were at/above its top last tick.
// Slopes (our own, Inferred): at the flat end of a slope the body's front edge is already inside the ground block beside
// it while the feet centre is still on the slope line. Let it pass (no wall, no pop): the feet keep following the line
// and meet the flat top exactly when the centre gets there.
bool Player::stepOntoFlat(const SolidFn& collisionAt, int tx, int ty, int top) {
    // The slope has to be under the feet centre (also while jumping off it); a plain wall elsewhere stays a wall.
    const int cx = static_cast<int>(std::floor(x_ / T));
    if (cx == tx) {  // the feet centre has crossed onto the flat block: meet its top (the line ends exactly there, so at most a pixel or two)
        if (y_ - ty * T > std::fabs(vx_) + 2.0f) return false;
        for (int yy = top; yy < ty; ++yy)
            if (collisionAt(tx, yy) == TileCollision::Solid) return false;
        y_ = static_cast<float>(ty * T);
        return true;
    }
    if (!isSlope(collisionAt(cx, ty)) && !isSlope(collisionAt(cx, ty - 1))) return false;
    if (y_ - ty * T > halfWidth() + std::fabs(vx_) + 2.0f) return false;
    for (int yy = top; yy < ty; ++yy)
        if (collisionAt(tx, yy) == TileCollision::Solid) return false;
    return true;
}

// Slopes (our own, Inferred): the highest slope surface under the feet centre between two heights, or false.
bool Player::slopeFloor(const SolidFn& collisionAt, float lo, float hi, float& surface, float minY, float maxY, int* dirOut) const {
    const int tx = static_cast<int>(std::floor(x_ / T));
    bool found = false;
    int bestDir = 0;
    for (int ty = static_cast<int>(std::floor(lo / T)); ty <= static_cast<int>(std::floor(hi / T)); ++ty) {
        const TileCollision c = collisionAt(tx, ty);
        if (!isSlope(c)) continue;
        int l = 0, r = 0;
        slopeHeights(c, l, r);
        const float lx = x_ - tx * T;
        const float s = ty * T + l + (r - l) * (lx / T);
        if (s < minY || s > maxY) continue;
        if (!found || s < surface) { surface = s; found = true; bestDir = r > l ? 1 : (l > r ? -1 : 0); }
    }
    if (dirOut) *dirOut = found ? bestDir : 0;
    return found;
}

void Player::moveX(const SolidFn& collisionAt) {
    auto isSolid = [&](int tx, int ty) { return collisionAt(tx, ty) == TileCollision::Solid; };
    x_ += vx_;
    const int top = static_cast<int>(std::floor((y_ - height()) / T));
    const int bottom = static_cast<int>(std::floor((y_ - 0.01f) / T));
    if (vx_ > 0) {
        const int tx = static_cast<int>(std::floor((x_ + halfWidth() - 0.01f) / T));
        for (int ty = top; ty <= bottom; ++ty)
            if (isSolid(tx, ty)) {
                if (stepOntoFlat(collisionAt, tx, ty, top)) continue;
                x_ = tx * T - halfWidth(); vx_ = 0; break;
            }
    } else if (vx_ < 0) {
        const int tx = static_cast<int>(std::floor((x_ - halfWidth()) / T));
        for (int ty = top; ty <= bottom; ++ty)
            if (isSolid(tx, ty)) {
                if (stepOntoFlat(collisionAt, tx, ty, top)) continue;
                x_ = (tx + 1) * T + halfWidth(); vx_ = 0; break;
            }
    }
}

void Player::moveY(const SolidFn& collisionAt) {
    auto isSolid = [&](int tx, int ty) { return collisionAt(tx, ty) == TileCollision::Solid; };
    const float prevY = y_;
    y_ += vy_;
    const int left = static_cast<int>(std::floor((x_ - halfWidth()) / T));
    const int right = static_cast<int>(std::floor((x_ + halfWidth() - 0.01f) / T));
    bool grounded = false;
    if (vy_ >= 0) {
        // Slopes (ours): standing/walking sticks to the surface (up or down); falling lands when the feet cross it.
        const float tol = std::fabs(vx_) + 2.0f;
        float s = 0;
        const bool stuck = onGround_ && vy_ < 0.01f;
        const float minY = stuck ? y_ - tol : prevY - tol;
        const float maxY = stuck ? y_ + tol : y_;
        int sDir = 0;
        const bool onSlope = slopeFloor(collisionAt, std::min(prevY, y_) - tol, y_ + tol, s, minY, maxY, &sDir);
        // Just left a slope onto flat ground: the floor beside its foot may be a pixel or two below, stay on it.
        const float probe = !onSlope && slopeContact_ && onGround_ ? tol : 0.0f;
        const int ty = static_cast<int>(std::floor((y_ + probe) / T));
        const int centreTx = static_cast<int>(std::floor(x_ / T));
        for (int tx = left; tx <= right; ++tx) {
            // On a slope, or falling onto one, only the tile under the feet centre is the floor: the body's edge may
            // already be over the fill block beside the ramp, whose top is higher than the line under the centre.
            if ((onSlope || isSlope(collisionAt(centreTx, ty))) && tx != centreTx) continue;
            const TileCollision c = collisionAt(tx, ty);
            const bool lands = c == TileCollision::Solid || (c == TileCollision::SemiSolid && prevY <= ty * T + 0.01f);
            if (lands) { y_ = static_cast<float>(ty * T); vy_ = 0; grounded = true; break; }
        }
        if (onSlope && (!grounded || s < y_)) {
            y_ = s; vy_ = 0; grounded = true; slopeContact_ = true; slopeDir_ = sDir;
        } else {
            slopeContact_ = false; slopeDir_ = 0;
        }
    } else {
        // Slopes (ours): rising slower than the ramp climbs (the jump's top, running up the ramp): the line would pass
        // through the feet. Push them out along it; the rise goes on from the line.
        const float tolUp = std::fabs(vx_) + 2.0f;
        float sUp = 0;
        if (slopeFloor(collisionAt, y_ - tolUp - 1.0f, y_, sUp, y_ - tolUp, y_ - 0.001f)) y_ = sUp;
        // Head bump, Demo FUN_00562a80 [C] (the head contact is vfunc +0x50(1); side 1 = top, side 3 = the floor):
        //  1. A corner nudge: when the tile straight above Mario's centre is free and the touched tile's centre is 12..16 px
        //     away (the box overlaps it by 2 px or less), he slides 1 px away from it, keeps rising and nothing is hit.
        //  2. Otherwise vy = 0 and his head meets the block's bottom.
        //  3. The blocks hit: Classic pack = the contact tile only; every other style = EVERY tile column across the box
        //     width, left to right, skipping a column whose cell below the block row is solid.
        // The contact tile ties (two touched) are not read in the decomp [not found]; ours picks the one nearest his centre.
        // Hidden blocks only count when the head was below them last tick (ours, inferred).
        const int ty = static_cast<int>(std::floor((y_ - height()) / T));
        const float prevHead = prevY - height();
        auto blocksAt = [&](int tx) {
            const TileCollision c = collisionAt(tx, ty);
            return isSolid(tx, ty) || (c == TileCollision::Hidden && prevHead >= (ty + 1) * T - 0.01f);
        };
        int contactTx = -1;
        for (int tx = left; tx <= right; ++tx) {
            if (!blocksAt(tx)) continue;
            if (contactTx < 0 || std::fabs((tx * T + T / 2.0f) - x_) < std::fabs((contactTx * T + T / 2.0f) - x_)) contactTx = tx;
        }
        bool nudged = false;
        if (contactTx >= 0) {
            const int centreTx = static_cast<int>(std::floor(x_ / T));
            float slide = 0;
            if (!blocksAt(centreTx) && headCorner(contactTx * T + T / 2.0f, x_, slide)) {
                nudged = true;  // 16 or more: the contact was not really under him; 12..16: slide past the corner
                x_ += slide;
            }
        }
        if (contactTx >= 0 && !nudged) {
            y_ = (ty + 1) * T + height();
            vy_ = 0;
            holdTicks_ = 0;
            jumpState_ = false;
            headCount_ = 0;
            headTy_ = ty;
            headHit_ = true;
            spinTicks_ = 0;  // don't drive into the same ceiling on every tick of the boost
            if (classicPack_) {
                headTiles_[headCount_++] = contactTx;
            } else {
                headTiles_[headCount_++] = contactTx;  // the nearest to his centre first
                const int l = static_cast<int>(std::floor((x_ - halfWidth()) / T));
                const int r = static_cast<int>(std::floor((x_ + halfWidth() - 0.01f) / T));
                for (int tx = l; tx <= r && headCount_ < kMaxHeadTiles; ++tx)
                    if (tx != contactTx && blocksAt(tx) && !isSolid(tx, ty + 1)) headTiles_[headCount_++] = tx;
            }
        }
    }
    if (!grounded) { slopeContact_ = false; slopeDir_ = 0; slopeSliding_ = false; }
    onGround_ = grounded;
}

}  // namespace mvr
