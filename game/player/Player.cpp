#include "game/player/Player.h"
#include <algorithm>
#include <cmath>

namespace mvr {

static constexpr int T = 16;

static float approach(float v, float target, float step) {
    return v < target ? std::min(v + step, target) : std::max(v - step, target);
}

void Player::spawn(float feetX, float feetY) {
    x_ = feetX;
    y_ = feetY;
    vx_ = vy_ = 0;
    onGround_ = false;
    holdTicks_ = airTicks_ = 0;
}

void Player::bounce(bool jumpHeld) {
    vy_ = jumpHeld ? props_.jumpSpeed : -3.0f;
    holdTicks_ = jumpHeld ? jump_.holdTicks : 0;
    airTicks_ = 0;
    jumpState_ = jumpHeld;
    onGround_ = false;
}

void Player::tick(const PlayerInput& in, const SolidFn& isSolid, float stageGravity) {
    const int dir = (in.right ? 1 : 0) - (in.left ? 1 : 0);
    const bool jumpPressed = in.jump && !prevJump_;
    prevJump_ = in.jump;
    skidding_ = false;

    if (onGround_) {
        // Ground movement. Status: inferred application of the confirmed constants.
        const float maxSpeed = in.run ? props_.maxRunSpeedClassic : props_.maxWalkSpeed;
        const float accel = in.run ? props_.accelRun : props_.accelWalk;
        // PhysicsMode (Demo 2.1 walk 005d80a0 / skid 005dbb70, confirmed): SMB3 slows down at DecelWalk x 0.725, skids at
        // AccelSkid x 0.6, and only skids above |vx| 2.0 (classic / SMW: 1.0). Below that a reversal just slows down.
        const bool smb3 = mode_ == PhysicsMode::SMB3;
        const float decel = props_.decelWalk * (smb3 ? 0.725f : 1.0f);
        if (dir != 0 && vx_ != 0 && (vx_ > 0) != (dir > 0)) {
            if (std::fabs(vx_) > (smb3 ? 2.0f : 1.0f) || skidTicks_) {
                vx_ = approach(vx_, 0.0f, props_.accelSkid * (smb3 ? 0.6f : 1.0f));  // skid ("AccelSkid")
                skidding_ = true;
                skidTicks_ = vx_ != 0;
            } else {
                vx_ = approach(vx_, 0.0f, decel);
            }
            facing_ = dir;
        } else if (dir != 0) {
            if (std::fabs(vx_) <= maxSpeed) vx_ = approach(vx_, dir * maxSpeed, accel);
            else vx_ = approach(vx_, dir * maxSpeed, props_.decelWalk);  // let go of run: slow back down
            facing_ = dir;
        } else {
            vx_ = approach(vx_, 0.0f, decel);
        }
        if (!skidding_) skidTicks_ = false;

        if (jumpPressed) {
            // Jump start: -4, minus 0.25 per speed tier (|vx| > 1, |vx| > 1.5). Status: confirmed (v5.22 @ 0x00601be0).
            const float speed = std::fabs(vx_);
            const int tier = (speed > 1.0f ? 1 : 0) + (speed > 1.5f ? 1 : 0);
            vy_ = props_.jumpSpeed - jump_.speedTierBonus * tier;
            holdTicks_ = jump_.holdTicks + tier;  // faster take-off: longer hold window too
            airTicks_ = 0;
            jumpState_ = true;
            takeoffSpeed_ = speed;
            onGround_ = false;
        }
    } else {
        // Air control. Status: inferred — accelerate with AccelOnAirClassic, never above the take-off speed
        // or MaxSpeedOnAirNormalJump, whichever is larger.
        // PhysicsMode (Demo 2.1 air 005e42d0, confirmed): SMB3 / SMW turn to the held direction mid-air and push back with
        // GoBackOnAirFactorFree; SMW also multiplies air max speed and accel by 1.5.
        const bool freeAir = mode_ != PhysicsMode::Classic;
        const float smw = mode_ == PhysicsMode::SMW ? 1.5f : 1.0f;
        const float airMax = std::max(takeoffSpeed_, props_.maxSpeedOnAirNormalJump * smw);
        if (dir != 0) {
            const bool back = vx_ != 0 && (vx_ > 0) != (dir > 0);
            const float factor = back ? (freeAir ? props_.goBackOnAirFactorFree : props_.goBackOnAirFactor) : 1.0f;
            vx_ = approach(vx_, dir * airMax, props_.accelOnAirClassic * smw * factor);
            if (freeAir || std::fabs(vx_) <= props_.maxWalkSpeed) facing_ = dir;
        }
    }

    // Move first, then gravity for the next tick: the original's per-frame update runs the collision move before the
    // state function that applies gravity (ControllableObject @ 0x0060b4xx, state switch after FUN_005f9850).
    // Status: inferred order; it lifts a standing jump's peak from 62.7 to about 66.8 px (clears 4 blocks).
    moveX(isSolid);
    moveY(isSolid);

    // Gravity + jump hold. Jump state (ControllableObject::vfunction57 @ 0x00608c00): while rising, gravity 0.375;
    // letting go inside the hold window halves the upward speed and ends the jump state; the state also ends after
    // 33 ticks. Fall state (vfunction60): gravity 1.0, even while still moving up. Status: confirmed.
    if (!onGround_) {
        ++airTicks_;
        if (jumpState_ && vy_ <= 0) {
            if (holdTicks_ > 0) {
                if (!in.jump && airTicks_ >= jump_.minTicksBeforeRelease) {
                    if (vy_ < 0) vy_ *= jump_.releaseFactor;  // short hop
                    holdTicks_ = 0;
                    jumpState_ = false;
                } else {
                    --holdTicks_;
                }
            }
            if (airTicks_ > jump_.maxJumpStateTicks) jumpState_ = false;
        }
        if (jumpState_ && vy_ <= 0) vy_ += jump_.riseGravityScale * stageGravity;
        else vy_ += jump_.fallGravityScale * stageGravity;
        vy_ = std::min(vy_, jump_.maxFallSpeed);
    } else {
        jumpState_ = false;
    }
}

// Axis-separated collision against the tile grid. Status: inferred (original uses Collider objects).
// Walls and ceilings: Solid only. Floors: Solid, or SemiSolid when the feet were at/above its top last tick.
void Player::moveX(const SolidFn& collisionAt) {
    auto isSolid = [&](int tx, int ty) { return collisionAt(tx, ty) == TileCollision::Solid; };
    x_ += vx_;
    const int top = static_cast<int>(std::floor((y_ - height()) / T));
    const int bottom = static_cast<int>(std::floor((y_ - 0.01f) / T));
    if (vx_ > 0) {
        const int tx = static_cast<int>(std::floor((x_ + kHalfWidth - 0.01f) / T));
        for (int ty = top; ty <= bottom; ++ty)
            if (isSolid(tx, ty)) { x_ = tx * T - kHalfWidth; vx_ = 0; break; }
    } else if (vx_ < 0) {
        const int tx = static_cast<int>(std::floor((x_ - kHalfWidth) / T));
        for (int ty = top; ty <= bottom; ++ty)
            if (isSolid(tx, ty)) { x_ = (tx + 1) * T + kHalfWidth; vx_ = 0; break; }
    }
}

void Player::moveY(const SolidFn& collisionAt) {
    auto isSolid = [&](int tx, int ty) { return collisionAt(tx, ty) == TileCollision::Solid; };
    const float prevY = y_;
    y_ += vy_;
    const int left = static_cast<int>(std::floor((x_ - kHalfWidth) / T));
    const int right = static_cast<int>(std::floor((x_ + kHalfWidth - 0.01f) / T));
    bool grounded = false;
    if (vy_ >= 0) {
        const int ty = static_cast<int>(std::floor(y_ / T));
        for (int tx = left; tx <= right; ++tx) {
            const TileCollision c = collisionAt(tx, ty);
            const bool lands = c == TileCollision::Solid || (c == TileCollision::SemiSolid && prevY <= ty * T + 0.01f);
            if (lands) { y_ = static_cast<float>(ty * T); vy_ = 0; grounded = true; break; }
        }
    } else {
        // Head bonk. Hidden blocks only count when the head was below them last tick.
        // The hit block is the one under Mario's centre, else the other one he touches. Status: inferred.
        const int ty = static_cast<int>(std::floor((y_ - height()) / T));
        const float prevHead = prevY - height();
        int hitTx = -1;
        for (int tx = left; tx <= right; ++tx) {
            const TileCollision c = collisionAt(tx, ty);
            const bool blocks = isSolid(tx, ty) || (c == TileCollision::Hidden && prevHead >= (ty + 1) * T - 0.01f);
            if (!blocks) continue;
            if (hitTx < 0 || std::fabs((tx * T + T / 2.0f) - x_) < std::fabs((hitTx * T + T / 2.0f) - x_)) hitTx = tx;
        }
        if (hitTx >= 0) {
            y_ = (ty + 1) * T + height();
            vy_ = 0;
            holdTicks_ = 0;
            jumpState_ = false;
            headHit_ = true;
            headTx_ = hitTx;
            headTy_ = ty;
        }
    }
    onGround_ = grounded;
}

}  // namespace mvr
