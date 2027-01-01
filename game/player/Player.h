#pragma once
#include <algorithm>
#include <cmath>
#include <functional>
#include "game/physics/Physics.h"
#include "game/physics/TileCollision.h"

namespace mvr {

struct PlayerInput {
    bool left = false, right = false, up = false, run = false, jump = false, down = false;
    bool item = false;  // button 6: release the item box's item (card ItemBox 0x20); the physics never reads it
    bool spin = false;  // dedicated Spin button (S / R1 / L1): Spin Jump on ground, Air Spin in mid-air
};

// Small Mario: walking, running, skidding, jumping and swimming with the Demo 2.1 rules and constants, and
// collision against solid tiles. Position is the feet (bottom-centre), like the original sprites.
class Player {
public:
    // ThemeSettings "PhysicsMode" ("" / "SMB3" / "SMW"), Demo 2.1 FUN_005bcad0 -> ThemeSetting+0x154 = 0/1/2 (confirmed).
    // It changes only ground decel / skid (SMB3), air control (SMB3, SMW) and swimming.
    enum class PhysicsMode { Classic = 0, SMB3 = 1, SMW = 2 };
    void setPhysicsMode(PhysicsMode m) { mode_ = m; }
    PhysicsMode physicsMode() const { return mode_; }
    void setProperties(const PhysicalProperties& p) { props_ = p; }
    const PhysicalProperties& properties() const { return props_; }
    // Wall slide + wall jump: in the original it is ability card 0x40 (stage "AbilityFlag", v7.8 FUN_0068e9e0 checks the
    // bit) [C]; the slide / kick numbers here are still ours (not read from v7.8). LevelViewer::applyAbilities turns it
    // on from the bit (default for stages without the key: NSMB family + Odyssey). Option: GameConfig "WallJump".
    // Ability card HighJumpOutOfWater (stage AbilityFlag bit 0x10): the strong jump out of the water. Off = the
    // small v7.8 boost (WaterRules::exitBoostLow). See engine/assets/AbilityFlag.h.
    void setHighWaterJump(bool on) { highWaterJump_ = on; }
    bool highWaterJump() const { return highWaterJump_; }
    void setWallJump(bool on) { wallJump_ = on; }
    bool wallSliding() const { return wallSliding_; }
    bool wallKicked() const { return wallKicked_; }  // a wall kick started this tick (the viewer plays its jump sound)
    // One-shot read for the sound: the viewer skips tick() on vine / Sky ticks, so a plain read would replay it each tick.
    bool takeWallKick() { const bool k = wallKicked_; wallKicked_ = false; return k; }
    void setSlopeSlide(bool on) { slopeSlide_ = on; if (!on) slopeSliding_ = false; }
    bool slopeSliding() const { return slopeSliding_; }
    // A pounding landing supplies the impulse even if Down was released.
    // The ordinary Down-to-slide input still depends on the stage ability.
    bool beginPoundSlide() {
        if (!onGround_ || !slopeContact_ || !slopeDir_ || swimming_ || inWater_) return false;
        slopeSliding_ = true;
        facing_ = slopeDir_;
        skidState_ = false;
        vx_ = 1.5f * slopeDir_;
        return true;
    }
    // Wall slide fall cap 0.75 = Demo 2.1 (Anthony 2026-12-14: "Match 2.1"; phys_reference Wall.slideVy) [C]
    static constexpr float kWallSlideSpeed = 0.75f, kWallKickSpeed = 2.0f;
    static constexpr int kWallLockTicks = 8;

    // The "Classic pack": the level file sits in Resources/Map/Classic/ (stage+0x15c: +0x30 == 1 && +0x48 == 1, set by
    // the path parser @_global.c:236350). There the original keeps its older rules: run max MaxRunSpeedClassic 3.0,
    // air AccelOnAirClassic / MaxSpeedOnAirClassic, jump release only after 2 ticks, no swim sink cap. Confirmed.
    void setClassicPack(bool c) { classicPack_ = c; }
    bool classicPack() const { return classicPack_; }
    // Star: run max MaxRunSpeedInvincible outside the Classic pack (walk 005d80a0, obj+0x6c timer > 0). Confirmed.
    void setInvincible(bool s) { invincible_ = s; }

    // Power-up form abilities (game/player/PowerUp.h). Each is set by LevelViewer when the form changes.
    //   Frog: swim state horizontal max 1.75 and accel 0.1 instead of 1.0 / 0.05 (005de020; confirmed values in
    //         Physics.h WaterRules).
    void setSwimExpert(bool on) { swimExpert_ = on; }
    void setFrog(bool on) { frog_ = on; }
    //   Raccoon / Tanooki float: while the jump button is held and Mario falls, the fall speed is capped (ours: 1.0;
    //         the original's RaccoonFloat animation exists, its cap was not read) -> inferred.
    void setFloat(bool on) { float_ = on; }
    static constexpr float kFloatFallSpeed = 1.0f;
    //   Cloud / Bubble: one extra jump in the air (jumpPressed, then airTicks reset). Ours (NSMB rule) -> inferred.
    void setExtraJumps(int n) { extraJumps_ = extraJumpsMax_ = n; }
    //   Propeller: Up + Jump starts a spin that carries Mario up for kSpinTicks ticks (trigger [C] Demo 2.1 state 0x1f;
    //   rise numbers ours [I]). A plain jump is the normal jump.
    void setPropeller(bool on) {
        propeller_ = on;
        if (!on) spinTicks_ = 0;
    }
    static constexpr int kSpinTicks = 45;
    static constexpr float kSpinRiseSpeed = -2.25f;
    int propellerTicks() const { return spinTicks_; }
    bool spinning() const { return spinTicks_ > 0; }
    // Spin jump (card SpinJump 0x2, state 0x1b; LevelViewerAbilities.cpp): while set, air control caps at
    // MaxSpeedOnAirSpinJump instead of MaxSpeedOnAirNormalJump (FUN_005fe470 reads another field in 0x1b [C]; which one [I]).
    void setSpinJump(bool on) { spinJump_ = on; }
    bool spinJump() const { return spinJump_; }
    // Air spin (card AirSpin 0x400, state 0x11): entry vy -0.5 (FUN_005d2b50 case 0x11 [C]); then 13 ticks with no gravity,
    // gravity x0.25 up to tick 18, then the normal fall (FUN_005dc9b0 [C]). Air control stays as in the fall [I].
    static constexpr int kAirSpinTicks = 18, kAirSpinFloatTicks = 12;
    static constexpr float kAirSpinGravity = 0.25f, kAirSpinVy = -0.5f;
    void startAirSpin() { airSpinT_ = 0; floatT_ = -1; vy_ = kAirSpinVy; jumpState_ = false; weirdJump_ = false; holdTicks_ = -1; }
    bool airSpinning() const { return airSpinT_ >= 0; }
    // Out of a Cannon pipe (PipeType 6): entry speed FUN_005d2b50 case 0x2f [C]: up -7, left -6, right +6.
    static constexpr float kCannonUp = 7.0f, kCannonSide = 6.0f, kCannonGravity = 0.3f;
    static constexpr int kCannonFloatTicks = 60;
    void startCannon(float vx, float vy) { push(vx, vy); cannonT_ = 0; }
    bool cannonFlying() const { return cannonT_ >= 0; }
    // Peach's float (8.3.2 states 0x1c / 0x1d "MidAirFloat", 005cecf0 + 005df3b0 [C]): once a jump, with Jump held and not rising
    // faster than 1. No gravity: each tick vy = (vy + sin(t / 4) / 2) / 2; forward speeds up 0.1 a tick below 1.5; ends when Jump is
    // let go or after 40 ticks, then the fall state.
    static constexpr int kPeachFloatTicks = 40;
    static constexpr float kPeachFloatStart = -1.0f, kPeachFloatWave = 0.25f, kPeachFloatHalf = 0.5f;
    static constexpr float kPeachFloatAccel = 0.1f, kPeachFloatMax = 1.5f;
    bool peachFloating() const { return floatT_ >= 0; }
    //   Weird (2026 / 2103, power state 6): a jump enters jump state 0x1e instead of 7 (Demo 2.1 FUN_005d2b50 [C], entry
    //         sound "JumpWeird"). Its tick FUN_005df630 [C]: same start speed as a normal jump; while rising NO gravity, only
    //         +0.6 (DAT_00c325ec) at state ticks 5, 12, 21 and 28; after tick 33 gravity 0.2 / max fall 3.0; letting go of
    //         Jump while the hold counter runs sets vy -1.0 and the counter -27 (the schedule jumps ahead); falling: gravity
    //         0.5 / max fall 4.0 until landing. "JumpWeirdTop" plays the tick vy crosses -1.0 (DAT_00c329d0) upward.
    void setWeird(bool on) { weird_ = on; }
    bool weird() const { return weird_; }
    bool inWeirdJump() const { return weirdJump_; }  // in the Weird jump state 0x1e (tests)
    bool takeWeirdTop() { const bool t = weirdTop_; weirdTop_ = false; return t; }  // "JumpWeirdTop" this tick
    static constexpr float kWeirdKick = 0.6f, kWeirdCutVy = -1.0f, kWeirdLateGravity = 0.2f, kWeirdLateMax = 3.0f;
    static constexpr float kWeirdFallGravity = 0.5f, kWeirdFallMax = 4.0f;
    static constexpr int kWeirdCutCounter = -27, kWeirdLateTick = 33;
    //   Mega Mushroom: body doubles (the giant sheet is 2x); heights scale with it. Ours -> inferred.
    void setGiant(bool on);
    bool giant() const { return giant_; }
    //   Penguin slide / Blue Shell dash: set the ground speed directly (LevelViewer owns the timer and the animation).
    void slide(float vx) { vx_ = vx; }
    // True for the tick an extra (cloud) jump was used, so the caller can play its sound / animation.
    bool tookExtraJump() { const bool t = extraJumped_; extraJumped_ = false; return t; }

    // collisionAt(tx, ty): collision class of the tile at tile coordinates (level edges report Solid).
    using SolidFn = std::function<TileCollision(int tx, int ty)>;
    // waterAt(x, y): is this world point in water. Mario tests his body centre. Status: inferred point (the original
    // keeps an "in water" flag on the collider, +0x8a, read by vfunc+0x430).
    using WaterFn = std::function<bool(float x, float y)>;
    void setWater(WaterFn fn) { waterAt_ = std::move(fn); }

    void spawn(float feetX, float feetY);
    // A new play (level start, a lost life): nothing of the last one is left in him. Without it he kept facing the way he died, so
    // his first step to the right was a turn, and the clear check's replay could go another way than the clear it had recorded.
    void freshStart();
    // Bounce off an enemy. Holding jump gives the full bounce with a jump-hold window. Status: inferred.
    void bounce(bool jumpHeld);
    // Pushed by an object (6045 Bumper, ControllableObject::vf168): new speed, airborne. Status: confirmed speeds come
    // from the caller; leaving the ground and the fall state while rising are inferred.
    void push(float vx, float vy);
    // A stronger jump (double / triple / long / super jump cards): sets the speeds of a jump that has just started and keeps the
    // jump state, so letting go of the button still cuts it short.
    void boostJump(float vx, float vy) { vx_ = vx; vy_ = vy; }
    // Moving platforms (game/objects/Lift.h): carried by it / standing on a deck whose top is feetY. Status: inferred.
    void shift(float dx, float dy) { x_ += dx; y_ += dy; }
    void standOn(float feetY) { y_ = feetY; vy_ = 0; onGround_ = true; }
    // The head hit the underside of a solid object that is not a tile (a frozen enemy): stop rising there.
    void bumpHead(float bottomY) { y_ = bottomY + height(); if (vy_ < 0) vy_ = 0; holdTicks_ = 0; }
    void tick(const PlayerInput& in, const SolidFn& isSolid, float stageGravity);

    float x() const { return x_; }
    void setFeetX(float x) { x_ = x; }  // moved sideways by the caller (auto-scroll push); keeps speed and state
    float y() const { return y_; }
    float vx() const { return vx_; }
    float vy() const { return vy_; }
    bool onGround() const { return onGround_; }
    // Ice (tile 120): the ground walk uses kIceGrip for its accel and decel (B15). Set by LevelViewer before each tick.
    void setPenguinSlide(bool active) { penguinSlide_ = active; }
    void setSlippery(bool on) { slippery_ = on; }
    bool slippery() const { return slippery_; }
    static constexpr float kIceGrip = 0.2f;  // x0.2 surface friction on tile 0x78 (Player.cpp walk note) [C]
    int facing() const { return facing_; }
    void setFacing(int dir) { if (dir != 0) facing_ = dir > 0 ? 1 : -1; }  // vine grab turns him toward the vine
    // Run meter (P-meter), Demo 2.1 ControllableObject +0x13c [C]: +3 a tick in the walk state while run pushes him over
    // the run cap, -1 every tick, capped at 80. 70+ lets a flying form take off (LevelViewerPowerUps.cpp).
    static constexpr int kPMeterMax = 80, kPMeterFly = 70;
    int pMeter() const { return pMeter_; }
    void setPMeter(int m) { pMeter_ = std::max(0, m); }
    bool skidding() const { return skidding_; }
    bool inWater() const { return inWater_; }
    bool swimming() const { return swimming_; }

    // Size: small or big (Super Mushroom). Growing keeps the feet in place.
    bool big() const { return big_; }
    void setBig(bool b) { big_ = b; curH_ = standHeight(); }
    // The hitbox height right now: standing small / big / costume, or crouching. Every collision uses this.
    float height() const { return curH_; }
    // Per game style ("ControllableObjectBigHeight": SMB 32, SMB3 28, SMW 29; "ControllableObjectSmallHeight": 16 in
    // all 34 styles of the 2019 data - confirmed). The 2019 build's ControllableObject::vfunction232 @005fcd30 reads them
    // (width 12); the Demo has one 16 / 32 pair for every style (PlayableCharacterDefine). Every character and worn costume
    // uses the same box as Mario (Anthony): the box never follows a drawn sprite.
    void setBigHeight(float h) { bigHeight_ = h > 0 ? h : kBigHeight; curH_ = standHeight(); }
    void setSmallHeight(float h) { smallHeight_ = h > 0 ? h : kSmallHeight; curH_ = standHeight(); }
    // A worn costume / roadmap Wario or Yoshi (Anthony, final): the box depends on the costume sheet. `stand` is its measured
    // standing height (costume::boxFor, 16..32, replaces the style's big height while big) and `crouch` its measured duck
    // height (at most 16); 0 clears them. Normal Mario never uses these.
    // `width` is its measured body width (8..16); the box stays centred on his feet. 0 = the standard 12.
    void setCostume(float stand, float crouch, float width = 0) {
        costumeStand_ = stand; costumeCrouch_ = crouch;
        const float hw = width > 0 ? width * 0.5f : kHalfWidth;
        if (hw > halfW_) widenedBy_ = hw - halfW_;  // a wider box may now sit inside a wall: tick() pushes him out first
        halfW_ = hw;
        curH_ = standHeight();
    }
    // Riding a Yoshi: the moving body is Yoshi + rider, 12 x 28 (24 crouched) for every form (Demo FUN_0050bbd0 [C]).
    // Set every tick after setCostume; 0 clears it.
    void setRide(float stand, float crouch, float width) {
        rideStand_ = stand; rideCrouch_ = crouch;
        if (stand > 0 && width > 0) halfW_ = width * 0.5f;
        curH_ = crouching_ ? crouchHeight() : standHeight();
    }
    bool riding() const { return rideStand_ > 0; }
    // Half the box width: 6 for Mario, the costume's own when worn. Mega: twice as wide, like the height (the Demo scales the
    // whole box by the object's scale +0xf8, FUN_005e91f0 / FUN_0061c7d0 [C]); before Beta 6.5 only the height doubled, so the
    // 2x giant had a 12 px wide box (row 175).
    float halfWidth() const { return halfW_ * (giant_ ? 2.0f : 1.0f); }
    // Crouching (Down on the ground; also forced while a ceiling leaves no room to stand). The Demo's duck box is 12 x 14
    // for every form: FUN_0061c7d0 (0x530) returns obj[0x3d] * 12.0 x obj[0x3e] * 14.0 on the duck frame (FUN_0061bbd0), before
    // the 10 / 7 frame test [C; constants c32814 / c32820 read from the exe]. Never above one tile (16).
    bool crouching() const { return crouching_; }
    static constexpr float kCrouchHeight = 14.0f;
    // Crouch-slide friction a tick (Demo FUN_005d7be0: 0x3d4ccccd = 0.05, 0x3ccccccd = 0.025 on the other ground) [C].
    static constexpr float kCrouchFriction = 0.05f, kCrouchFrictionSlippery = 0.025f;
    // Stand-up rule (Demo FUN_005e7940 -> FUN_00561b80, [C]): he leaves the duck once 13 px are free above the duck box.
    // The original then stands with the full box and may overlap the ceiling by up to 5 px; ours clamps the box to the
    // free room instead (collision-safe, "walks out, never stuck"; ours, [I]).
    static constexpr float kStandRoom = 13.0f;

    // Block the head hit during the last tick (the one nearest Mario's centre), or false.
    // Head-bump corner rule (Demo FUN_00562a80 [C]): d = tile centre - x. The Demo's handler runs before the tick's move and
    // uses x + vx, i.e. the position after the move; ours runs after x_ already moved, so d uses x_ alone (vx counted once).
    // |d| < 12: a real bump (returns false); 12..16: slide 1 px away from the tile, no bump (true, slide = -1 / +1);
    // 16 or more: the contact was not under him, nothing happens (true, slide = 0).
    static bool headCorner(float tileCentre, float x, float& slide) {
        const float d = tileCentre - x;
        slide = 0;
        if (std::fabs(d) < 12.0f) return false;
        if (std::fabs(d) < 16.0f) slide = d <= 0.0f ? 1.0f : -1.0f;
        return true;
    }
    // Pops the next tile the head bump hit (nearest his centre first; every column under the box in non-Classic styles).
    bool takeHeadHit(int& tx, int& ty) {
        if (!headHit_ || headCount_ <= 0) { headHit_ = false; headCount_ = 0; return false; }
        tx = headTiles_[0]; ty = headTy_;
        for (int i = 1; i < headCount_; ++i) headTiles_[i - 1] = headTiles_[i];
        if (--headCount_ == 0) headHit_ = false;
        return true;
    }

    // Hitbox: 12 px wide; heights from the style (ControllableObjectSmallHeight / BigHeight), fallback 16 / 32 (Demo
    // PlayableCharacterDefine defaults, FUN_005b8470 [C]).
    static constexpr float kHalfWidth = 6.0f;
    static constexpr float kSmallHeight = 16.0f;  // confirmed: ControllableObjectSmallHeight
    static constexpr float kBigHeight = 30.0f;  // never 32 px: 30 px fits 2-tile gaps cleanly (Anthony)

private:
    void walk(const PlayerInput& in, bool water);
    void skid();
    // Crouch state on the ground (Demo FUN_005d7be0 [C]): Left / Right are not read; he only slows down.
    void crouchSlide();
    void airControl(const PlayerInput& in, bool water);
    void swimControl(const PlayerInput& in);
    void stroke(const PlayerInput& in, bool onBottom);
    void applyGravity(float scale, float max, float stageGravity, bool water);
    void moveX(const SolidFn& isSolid);
    void moveY(const SolidFn& isSolid);
    bool stepOntoFlat(const SolidFn& collisionAt, int tx, int ty, int top);
    bool slopeFloor(const SolidFn& collisionAt, float lo, float hi, float& surface, float minY, float maxY, int* dirOut = nullptr) const;

    PhysicalProperties props_;
    GroundRules ground_;
    AirRules air_;
    JumpRules jump_;
    WaterRules water_;
    WaterFn waterAt_;
    float x_ = 0, y_ = 0, vx_ = 0, vy_ = 0;
    bool onGround_ = false, skidding_ = false, prevJump_ = false, big_ = false;
    bool penguinSlide_ = false;
    bool slippery_ = false;
    bool headHit_ = false;
    bool slopeContact_ = false;  // stood on a slope surface last tick (lets moveX step onto the flat end of a slope)
    bool slopeSlide_ = false;    // ability card SlopeSlide (0x4000): off unless the stage ticks it (original levels unchanged)
    bool slopeSliding_ = false;  // actively sliding down a slope (bowls through enemies)
    int slopeDir_ = 0;           // +1 downhill right, -1 downhill left, 0 flat
    bool skidState_ = false;  // the skid state (005dbb70): runs until vx passes zero towards the facing side
    bool jumpState_ = false;  // the jump state (light gravity while rising); false in the air = fall state
    bool swimming_ = false;   // the swim state (005de020)
    bool inWater_ = false;
    bool classicPack_ = false, invincible_ = false;
    bool swimExpert_ = false;
    bool frog_ = false, float_ = false, propeller_ = false, giant_ = false, extraJumped_ = false, weird_ = false;
    bool weirdJump_ = false, weirdTop_ = false;  // in the Weird jump state 0x1e (until landing); its top sound is due
    int extraJumps_ = 0, extraJumpsMax_ = 0, spinTicks_ = 0;
    int airSpinT_ = -1;  // air spin state timer (-1 = not spinning)
    int cannonT_ = -1;   // Cannon pipe flight timer (-1 = not flying)
    int floatT_ = -1;    // Peach's float timer (-1 = not floating)
    bool floatUsed_ = false;  // one float a jump (+0x16e)
    float bigHeight_ = kBigHeight, smallHeight_ = kSmallHeight, curH_ = kSmallHeight;
    float costumeStand_ = 0, costumeCrouch_ = 0, halfW_ = kHalfWidth, widenedBy_ = 0;
    float rideStand_ = 0, rideCrouch_ = 0;  // Yoshi rider body (setRide)
    bool crouching_ = false;
    bool crouchByDown_ = false;  // the duck comes from holding Down (crouch state rules apply)
    float standHeight() const {
        if (rideStand_ > 0) return rideStand_;
        const float s = giant_ ? 2.0f : 1.0f;
        return (big_ ? (costumeStand_ > 0 ? costumeStand_ : bigHeight_) : smallHeight_) * s;
    }
    float crouchHeight() const {
        // The Demo scales the whole box by the object's scale (+0xf8, FUN_005e91f0 / FUN_0061c7d0 [C]): Giant ducks to 28.
        if (rideCrouch_ > 0) return rideCrouch_;
        const float base = costumeCrouch_ > 0 ? costumeCrouch_ : kCrouchHeight;
        return std::min(base, 16.0f) * (giant_ ? 2.0f : 1.0f);
    }
    bool headBlocked(const SolidFn& isSolid, float h) const;
    void fitHeight(const PlayerInput& in, const SolidFn& isSolid);
    PhysicsMode mode_ = PhysicsMode::Classic;
    static constexpr int kMaxHeadTiles = 4;
    int headTiles_[kMaxHeadTiles] = {0, 0, 0, 0}, headCount_ = 0, headTy_ = 0;
    int facing_ = 1;
    int pMeter_ = 0;
    bool spinJump_ = false;
    bool wallJump_ = false, wallSliding_ = false, wallKicked_ = false;
    bool highWaterJump_ = true;  // ability card HighJumpOutOfWater
    int wallLock_ = 0, wallLockDir_ = 0;  // ticks left / direction (-1 left, 1 right) steering is blocked after a kick
    int wallSide(const SolidFn& isSolid, const PlayerInput& in) const;
    int holdTicks_ = 0, airTicks_ = 0, swimTicks_ = 0;
};

}  // namespace mvr
