#pragma once
#include <functional>
#include "game/physics/Physics.h"
#include "game/physics/TileCollision.h"

namespace mvr {

struct PlayerInput {
    bool left = false, right = false, run = false, jump = false, down = false;
};

// Small Mario: walking, running, skidding, jumping with the original constants, and
// collision against solid tiles. Position is the feet (bottom-centre), like the original sprites.
class Player {
public:
    // ThemeSettings "PhysicsMode" ("" / "SMB3" / "SMW"), Demo 2.1 FUN_005bcad0 -> ThemeSetting+0x154 = 0/1/2 (confirmed).
    // It changes only ground decel / skid (SMB3), air control (SMB3, SMW) and swimming (not built yet).
    enum class PhysicsMode { Classic = 0, SMB3 = 1, SMW = 2 };
    void setPhysicsMode(PhysicsMode m) { mode_ = m; }
    PhysicsMode physicsMode() const { return mode_; }

    // collisionAt(tx, ty): collision class of the tile at tile coordinates (level edges report Solid).
    using SolidFn = std::function<TileCollision(int tx, int ty)>;

    void spawn(float feetX, float feetY);
    // Bounce off an enemy. Holding jump gives the full bounce with a jump-hold window. Status: inferred.
    void bounce(bool jumpHeld);
    void tick(const PlayerInput& in, const SolidFn& isSolid, float stageGravity);

    float x() const { return x_; }
    float y() const { return y_; }
    float vx() const { return vx_; }
    float vy() const { return vy_; }
    bool onGround() const { return onGround_; }
    int facing() const { return facing_; }
    bool skidding() const { return skidding_; }

    // Size: small or big (Super Mushroom). Growing keeps the feet in place.
    bool big() const { return big_; }
    void setBig(bool b) { big_ = b; }
    float height() const { return big_ ? bigHeight_ : kSmallHeight; }
    // Per game style ("ControllableObjectBigHeight": SMB 32, SMB3 28, SMW 29).
    void setBigHeight(float h) { bigHeight_ = h > 0 ? h : kBigHeight; }

    // Block the head hit during the last tick (the one nearest Mario's centre), or false.
    bool takeHeadHit(int& tx, int& ty) {
        if (!headHit_) return false;
        tx = headTx_; ty = headTy_; headHit_ = false;
        return true;
    }

    // Hitbox. Status: inferred — 12 px wide matches the idle frame; heights 14 / 28 (SMB3 theme's
    // "ControllableObjectBigHeight" = 28; small taken as half).
    static constexpr float kHalfWidth = 6.0f;
    static constexpr float kSmallHeight = 14.0f;
    static constexpr float kBigHeight = 28.0f;

private:
    void moveX(const SolidFn& isSolid);
    void moveY(const SolidFn& isSolid);

    PhysicalProperties props_;
    JumpRules jump_;
    float x_ = 0, y_ = 0, vx_ = 0, vy_ = 0;
    bool onGround_ = false, skidding_ = false, prevJump_ = false, big_ = false;
    bool headHit_ = false;
    bool skidTicks_ = false;  // a skid, once started, runs until Mario stops (skid state 005dbb70)
    bool jumpState_ = false;  // the original's jump state (light gravity while rising); false = fall state
    float bigHeight_ = kBigHeight;
    PhysicsMode mode_ = PhysicsMode::Classic;
    int headTx_ = 0, headTy_ = 0;
    int facing_ = 1;
    int holdTicks_ = 0, airTicks_ = 0;
    float takeoffSpeed_ = 0;
};

}  // namespace mvr
