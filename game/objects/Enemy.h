#pragma once
#include <cstdint>
#include <algorithm>
#include <functional>
#include <vector>
#include "game/objects/GroundBody.h"
#include "game/physics/TileCollision.h"
#include "game/objects/SpikeTop.h"

namespace mvr {

// Walking / pipe / flying enemies.
// Original (v5.22), class names from RTTI, enemy factory FUN_0049fae0:
//   3001 Goomba, 3043 Galoomba, 3002/3009 Turtle, 3004/3005 RedTurtle, 3017 BuzzyBeetle, 3018 Spiny,
//   3003/3020/3026 PiranhaPlant, 3019 BulletBill.
//   walk speed ±0.5            Goomba::vfunction46 @ 0x0055ded0, Turtle::vfunction46 @ 0x00560f70     (confirmed)
//   starts facing left         constructors set direction flag +0xc0 = 1                                 (confirmed)
//   kicked shell ±3.3          Turtle::vfunction261 @ 0x00562750                                        (confirmed)
//   knocked away: vy = -3      vfunction45 "Kicked" (Goomba, Turtle, Spiny, PiranhaPlant)               (confirmed)
//   Bullet Bill ±1.5           BulletBill @ 0x0056fd10                                                  (confirmed)
//   Piranha cycle 180 ticks    timer switch points 0x5b (91) and 0xb4 (180) @ 0x004f35d0; moves 0.5     (confirmed)
//   Spiny/Piranha can't be stomped ("YoshiStompImmune" path; stomping hurts)                          (inferred)
//   Buzzy Beetles (walking or shell) ignore fireballs: Demo 2.1 can-be-hit FUN_00478690, no kind 2      (confirmed)
//   Bullet Bills / Spike Tops ignore fireballs                                                           (inferred)
//   gravity/hitboxes/timers    inferred until the movement base class (GameObjectBase) is rebuilt
class Enemy {
public:
    enum class Kind { Goomba, GreenKoopa, RedKoopa, Buzzy, Spiny, Piranha, BulletBill, SpikeTop };
    enum class State { Walk, Squashed, Shell, ShellSliding, KnockedAway, Gone };

    using CollisionFn = std::function<TileCollision(int tx, int ty)>;

    Enemy(Kind kind, float feetX, float feetY);

    // marioX lets Piranha Plants stay hidden when Mario stands next to the pipe; marioY (his feet) does the same for a
    // sideways plant, whose pipe is the wall beside it (Mario level with its row). boxes: solid boxes off the tile grid
    // (crates, TileCollision.h SolidBox): walkers stand on them, turn at their sides and see their tops as ground ahead.
    void tick(const CollisionFn& collisionAt, float stageGravity, float marioX = -1e9f, float marioY = -1e9f,
              const std::vector<SolidBox>* boxes = nullptr, const std::vector<OneWayFace>* faces = nullptr);

    // Winged (the level's "Winged" key; Demo 2.1 enemy base +0x7d, read by the Goomba / Koopa / RedKoopa key loaders [C]).
    //   Goomba (Paragoomba)  each time it is on the ground it hops (Goomba slot 0x110 FUN_00463de0 -> state 7; state 7 entry
    //                        FUN_00463ca0): vy -1.0 twice, then vy -3.0 and it turns to face Mario (+0xf0 = Mario x <= its
    //                        x), the counter +0x14c going 0, 1, 2 -> 0 [C]. The new facing takes effect on the next landing,
    //                        where state 4 sets vx +-0.5 from the facing flag (FUN_00463ca0 case 4) [C].
    //   Koopa / Buzzy / Spiny each time it is on the ground it hops vy -4.0 (shared slot 0x110 FUN_004672b0 -> state 7;
    //                        FUN_00466b40 case 7: +0x8c = 0xc0800000; Spiny's own state entry FUN_00477420 and Buzzy's pass
    //                        state 7 on to it) [C].
    //   Red Koopa            flies a patrol instead (spawn FUN_004696a0 / FUN_00469920: Winged -> state 0x55) [C]; the
    //                        velocity each tick is FUN_004697f0 [C]: A = MoveDistance (+0x154, default 0x68 = 104, ctor
    //                        FUN_004695f0) * 0.5, t = ticks in the state (+0xe8), d = A * (sin((t-89) deg) - sin((t-90) deg))
    //                        (the step 0xcb29bc = acos(-1) / 180 is set at start-up by FUN_00404110 [C]; FUN_00460970 is
    //                        sin: the Fire Bar FUN_0046e970 uses it with the other wrapper FUN_00465d30 as x = r cos - r
    //                        sin, y = r sin + r cos [I]). FlyMode (+0x158) 0 = Vertical: vy = d (vx left as it was, 0);
    //                        1 = Horizontal: vx = d, facing from its sign, vy = 8 * (sin(3(t-29) deg) - sin(3(t-30) deg))
    //                        (DAT_00c32800 = 8.0) [C]. So it starts at the placed spot, eases down (or right) MoveDistance
    //                        px and back in 360 ticks. No gravity while flying and no tile collision [I].
    //   Stomped              the wings come off and it walks: vy 0, state 4, slot 0x390 (FUN_00568880 clears +0x7d)
    //                        (Goomba FUN_00463930 / Koopa FUN_00466660 event 0x48, plain stomp) [C]. A Spiny still hurts.
    void setWinged(bool w) {
        // Galoomba: Demo 2.1 run with "Winged" (Beta 6 #121): two side wings and it hops. Spike Top (ours): as the Buzzy.
        winged_ = w && (kind_ == Kind::Goomba || kind_ == Kind::GreenKoopa || kind_ == Kind::RedKoopa || kind_ == Kind::Buzzy ||
                        kind_ == Kind::Spiny || kind_ == Kind::SpikeTop);
        flightTicks_ = 0;
        hopCount_ = 0;
    }
    static bool supportsPropeller(int id) {
        switch (id) {
            case 3001: case 3043: case 3002: case 3009: case 3004: case 3005: case 3017: case 3018: case 3062: case 3063: return true;
            default: return false;
        }
    }
    void setPropeller(bool on) {
        propeller_ = on && supportsPropeller(type_);
        if (propeller_) { winged_ = false; patrolY_ = y_; flightTicks_ = 0; }
    }
    bool propeller() const { return propeller_ && state_ == State::Walk; }
    bool winged() const { return winged_; }
    bool onGround() const { return onGround_; }  // wing flap speed (LevelViewer drawEnemies)
    // Red Koopa patrol keys: "MoveDistance" (px, default 104) and "FlyMode" (0 Vertical, 1 Horizontal) [C: RedKoopa key loader FUN_00469470
    // binds them to +0x154 / +0x158].
    static constexpr int kDefaultMoveDistance = 0x68;
    // The editor field runs -1024..1024 (descriptor min 0xfffffc00 / max 0x400 [C]); negative goes up (left) first.
    void setFlight(int moveDistance, int flyMode) { moveDistance_ = std::clamp(moveDistance, -1024, 1024); flyMode_ = flyMode == 1 ? 1 : 0; }
    bool flying() const { return winged_ && kind_ == Kind::RedKoopa && state_ == State::Walk; }
    static constexpr float kParagoombaHop = -1.0f, kParagoombaBigHop = -3.0f, kParakoopaHop = -4.0f;
    bool facingLeft() const { return faceLeft_; }

    // Mario landed on it. Returns true if Mario should bounce (false: it can't be stomped).
    bool stomp(float marioX);
    // Mario touched a resting shell from the side: kick it away from him.
    void kick(float marioX);
    // Carrying (ability card 0x1, LevelViewerAbilities.cpp). A resting Koopa / Buzzy shell can be picked up once it has rested
    // kCarryAfterStomp ticks (Turtle::vfunction181: a stomped shell, state 0x24, says no below timer 0x20 [C; 0x24 = stomped is I]).
    static constexpr int kCarryAfterStomp = 32;
    // A stunned Galoomba can be carried at once: 7.8 Galoomba::vfunction201 (the "can be carried" query, slot 0x320, the one
    // Turtle / PowBlock / PSwitch / Bobomb answer too) says yes while it is stunned (+0x88 == 0) or being stomped (state 0x38),
    // with no timer [C, 7.8 R6818 Galoomba.c @0048ee40].
    bool canBePickedUp() const {
        if (!hasShell() || state_ != State::Shell || held_ || frozen() || liquidSink_) return false;  // not while sinking (review)
        return galoomba() || shellAge_ >= kCarryAfterStomp;
    }
    bool held() const { return held_; }
    // Tests: a shelled enemy becomes a resting shell that may be carried at once.
    void testMakeShell() { if (hasShell()) { state_ = State::Shell; vx_ = 0; shellAge_ = kCarryAfterStomp; active_ = true; } }
    // "IsEmptyShell" (3002 / 3004 / 3017 / 3018; Demo 2.1 flag +0x151) [C]: the level starts it as a resting shell (state 0x38,
    // FUN_004696a0 / FUN_00468470) that nobody ever comes out of; it is kicked and carried like any other. Its resting picture is
    // the hollow shell: the first spin frame (Koopa 9 / 17, Buzzy 37, Spiny 23), "EmptyShellSpin" in the E_ sheets.
    void setEmptyShell() {
        emptyShell_ = true;
        if (!hasShell()) { emptyShell_ = false; return; }
        state_ = State::Shell; vx_ = 0; shellAge_ = kCarryAfterStomp;
    }
    bool emptyShell() const { return emptyShell_; }
    // Held: the viewer puts it at (x, feetY) every tick; it does not move or fall by itself.
    void hold(float x, float feetY) { held_ = true; thrown_ = false; state_ = State::Shell; x_ = x; y_ = feetY; vx_ = vy_ = 0; onGround_ = false; }
    // Release (GameObjectBase::vfunction46 messages [C]): 0x37 kick = slides at 3.3 with vy -2.0; 0x6b kick up = vy -8.0,
    // vx +-1.0; 0x6a place = set down where it is. A Galoomba stays stunned through all three; its 0x37 kick flies at +-3.5
    // with vy -2.0 (7.8 Galoomba::vfunction54 case 0x37: DAT_008ca4d4 / DAT_008ca69c, +0x74 = 0xc0000000 [C]).
    static constexpr float kGaloombaKickSpeed = 3.5f;
    void releaseKick(bool right);
    // A stunned Galoomba sent flying (thrown, or walked into while it still moves): Demo 2.1 state 0x47 [T]. It is a projectile on
    // the kicked-shell path (LevelViewer: knocks out each enemy it touches, then turns back), bouncing until it rests (Enemy::tick).
    void galoombaKick(bool right) {
        held_ = false; state_ = State::Shell; thrown_ = true;
        vx_ = right ? kGaloombaKickSpeed : -kGaloombaKickSpeed; vy_ = -2.0f; kickGrace_ = 16; onGround_ = false;
    }
    bool thrown() const { return thrown_; }
    bool kickGraceActive() const { return kickGrace_ > 0; }
    void turnBack() { vx_ = -vx_; }  // a thrown Galoomba after a hit: vx reversed (Demo 2.1, traced 1.97 -> -1.97)
    void releaseUp(bool right);
    void releasePlace(float x, float feetY);
    // Hit by a sliding shell, fireball, bumped block … knocks it away (flipped, falls off screen).
    void knockAway(float fromX);
    // Lava or poison (Demo 2.1 FUN_00564970 -> state 0x4e FallIntoLava, enter FUN_005aad60) [C]: vx 0, it sinks at vy +0.15 and
    // stops doing anything else; harmless meanwhile [I]. If its feet meet a solid tile under the liquid it is pushed out, which
    // 2.1 turns into 0x4b -> 0x4a "Burnt": flipped, vy -3.0, no sideways push (FUN_005ab5e0 with no attacker) [C].
    // A held, Gone, knocked-away or already sinking one is left alone [C: held / dead / state 0x4e skip].
    void sinkInLiquid() {
        if (liquidSink_ || held_ || state_ == State::Gone || state_ == State::KnockedAway) return;
        liquidSink_ = true;
        bubbled_ = false;
        if (state_ == State::ShellSliding) state_ = State::Shell;  // a kicked shell stops there: no longer a projectile
        vx_ = 0;
        vy_ = kLiquidSinkVy;
    }
    bool sinkingInLiquid() const { return liquidSink_; }
    static constexpr float kLiquidSinkVy = 0.15f;  // 0x3e19999a [C]
    // First activation: Bullet Bills fly toward Mario.
    void activate(float marioX = -1e9f);
    // Fired from a Bill Blaster: awake at once and moving at vx (Bullet Bill 2.0 straight; others walk off at their pace).
    void launch(float vx) { active_ = true; vx_ = vx; }
    // Thrown or shot out in the open (state 0x51: Lakitu, a launcher): it keeps vx until it lands, then walks on at its own pace.
    void toss(float vx, float vy, bool left) {
        active_ = true; vx_ = vx; vy_ = vy; faceLeft_ = left; onGround_ = false; tossed_ = kind_ != Kind::BulletBill;
    }
    bool tossed() const { return tossed_; }
    // "IsHomingMode" (3019, Demo 2.1 flag +0x160, FUN_004797f0) [C]: the red Bullet Bill turns at most 1.5 degrees a tick toward
    // Mario and flies 1.5 px a tick the way it points. It starts level, to the side it was going. Frame 199, "IdleRed" (E_ sheets).
    static constexpr float kHomingSpeed = 1.5f, kHomingTurn = 1.5f;
    static constexpr int kHomingFrame = 199;
    void setHoming(bool on) { homing_ = on && kind_ == Kind::BulletBill; heading_ = vx_ < 0 ? 180.0f : 0.0f; }
    bool homing() const { return homing_; }
    float heading() const { return heading_; }  // degrees, 0 = right, 90 = down
    // How far the picture is turned; it stays the right way up (mirrored when it points left, flipX).
    double homingAngle() const { return !homing_ || state_ != State::Walk ? 0.0 : faceLeft_ ? heading_ - 180.0 : heading_; }
    void remove() { state_ = State::Gone; }
    // Caught in a Bubble Flower bubble (Demo 2.1 Bubble, enemy state 0x8d [C]; LevelViewerBubbles.cpp): it stops moving,
    // cannot hurt Mario, and the bubble puts it at its centre every tick. Released (bubble popped early) it drops and walks
    // on (state 0x29: vx 0, falls. The Demo 2.1 state-0x29 entry is not decoded yet, so these are v7.8 EnemyObjectBase
    // numbers [C v7.8, I for Demo]; to be replaced by Demo 2.1's once traced. That it walks on after is I).
    void setBubbled(bool b) { bubbled_ = b; if (b) { vx_ = vy_ = 0; } else { vx_ = faceLeft_ ? -walkSpeed() : walkSpeed(); onGround_ = false; } }
    bool bubbled() const { return bubbled_; }
    void bubbleAt(float x, float feetY) { x_ = x; y_ = feetY; }
    // Standing on solid ground this tick, and a note-block bounce (vy < 0 = up) [I: NoteBlock.h].
    bool standing() const { return onGround_; }
    void bounce(float vy) { vy_ = vy; onGround_ = false; }

    // Frozen by an Ice Ball (Mario's ice form). Demo 2.1 makes a FrozenIce (event 6036) at the enemy and puts the enemy
    // inside it (FUN_005685c0 -> factory 0x1794 [C]); here the enemy itself carries the block:
    //   life       kIceLife = 600 ticks (FrozenIce ctor +0x56 = 600 [C]; that the enemy block starts from it [I])
    //   box        the enemy's size + kIceMargin (16) each way (FUN_004f5c00: size + [0x5a] = 0x10 [C]); the art is
    //              Effect.sprite frame 0x81, sparkle 0x82..0x84 while timer%120 > 101, every 6 ticks (FUN_004f5b50 [C]),
    //              scaled to the box (FUN_004f3c50: size * 1/32 [C])
    //   melt       the last 60 ticks it shakes (rand%200/100 - 1 px) and blinks (FUN_004f3fc0 / FUN_004f4110 [C]), then
    //              lets the enemy go (vfunc+0x2a0 [C]; it walks on as before [I])
    //   carry      it can be carried (states 0x47 / 0x94) and thrown (0x48 / 0x4a -> 0x97) (FUN_004f4280 [C]); a kicked
    //              block slides on the ground (7.8 vfunction131, state 0x37 keeps vx [C 7.8]) and breaks on the first enemy it
    //              hits, knocking it out (7.8 vfunction153/155 [C 7.8]); breaking on a wall is ours [I]
    //   break      "FrozenBlockBreak", the enemy inside is defeated (FUN_004f4280 case 0x4e: enemy state 0x4a [C])
    static constexpr int kIceLife = 600, kIceMeltTicks = 60;
    static constexpr float kIceMargin = 16.0f;
    void freeze(int ticks) {
        if (liquidSink_) return;  // sinking in lava / poison: past freezing (state 0x4e) [I]
        if (!frozen()) { thawVx_ = vx_; iceThrown_ = false; }
        frozenTicks_ = std::max(0, ticks);
    }
    bool frozen() const { return frozenTicks_ > 0; }
    int frozenTicks() const { return frozenTicks_; }
    float iceHalfWidth() const { return halfWidth() + kIceMargin * 0.5f; }
    float iceHeight() const { return height() + kIceMargin; }
    // The solid box Mario touches: the ice block while frozen, else the enemy's own box.
    float solidHalfWidth() const { return frozen() ? iceHalfWidth() : halfWidth(); }
    float solidHeight() const { return frozen() ? iceHeight() : height(); }
    // Melting (last kIceMeltTicks): the shake offset to draw with (rnd = the caller's rand()) and whether to draw this tick.
    bool iceMelting() const { return frozen() && frozenTicks_ < kIceMeltTicks; }
    bool iceVisible() const { return !iceMelting() || (frozenTicks_ & 3) < 2; }
    // Carry: picked up with Run like a shell; the viewer places it every tick. Thrown: slides (kick) or flies up (Up).
    // Not a Piranha (it lives in its pipe, as carriable() says) or a Spike Top (it crawls on walls and ceilings).
    bool canPickUpIce() const {
        return frozen() && !held_ && !iceThrown_ && kind_ != Kind::Piranha && kind_ != Kind::SpikeTop &&
               state_ != State::KnockedAway && state_ != State::Gone;
    }
    void holdIce(float x, float feetY) {
        held_ = true; iceThrown_ = false; x_ = x; y_ = feetY; vx_ = vy_ = 0; onGround_ = false; iceThawToward(thawVx_ >= 0, false);
    }
    void throwIce(bool right, bool up);
    // Set down (Down + let go) on side `right` of Mario, so it walks off away from him when it thaws. Let go in mid-air it
    // falls (a thrown block with vx 0) until it lands and rests (tick's land-and-rest rule).
    void placeIce(float x, float feetY, bool right = true) {
        held_ = false; x_ = x; y_ = feetY; vx_ = vy_ = 0; onGround_ = false; iceThrown_ = true; iceThawToward(right, false);
    }
    bool iceThrown() const { return iceThrown_ && frozen(); }
    // A moved ice block no longer thaws back into its pre-freeze motion [ours]: a sliding shell thaws as a resting shell
    // (vx 0), a walker walks off at its own speed toward `right`. turnNow: an enemy that has just thawed turns that way now.
    void iceThawToward(bool right, bool turnNow);
    // A thrown block that hit a wall this tick: true once (the viewer breaks it). iceBreakDir: the way it was flying (+1 / -1).
    bool takeIceBreak() { const bool b = iceBreak_; iceBreak_ = false; return b; }
    int iceBreakDir() const { return iceBreakDir_; }
    // Clock item (Beta 5.1): stops the enemy without turning it into an ice block (frozen() stays false).
    void stopForClock(int ticks) { stoppedTicks_ = std::max(0, ticks); }
    bool clockStopped() const { return stoppedTicks_ > 0; }
    // 6059 Magnet (Demo 2.1 FUN_00591a00 at stage start, StageGizmo::magnetHolds): state 0x8a "HeldByMagnet". Its update
    // (EnemyObjectBase vf 0x28c -> 0x264 -> 0x59c(1) @005ac0c0) only follows a carrier, and a held enemy has none, so it
    // hangs where it was placed: no walking, no gravity [C]. Any other state (stomped, kicked, knocked, killed) ends it.
    void holdByMagnet() { magnetHeld_ = true; magnetState_ = state_; }
    bool magnetHeld() const { return magnetHeld_ && state_ == magnetState_; }
    // Frozen in water: the ice block floats up (Demo 2.1 FrozenIce gravity FUN_004f4800 [C]): in water no gravity; above
    // -0.5 px/tick it gains -0.02 +-0.01 each tick (rand*rand & 0x80000001 / 100 - 0.02); sinking faster than 1 it brakes
    // by rand%50/100 - 0.5. Out of water it falls (gravity, cap 4) -- here only once water has moved it (vy != 0), so an
    // ice block frozen in mid-air still stands still as before [I]. Stops at solid tiles. rnd = the caller's rand().
    void floatFrozen(bool inWater, float gravity, const CollisionFn& c, uint32_t rnd);
    // The animation clock to draw with: while frozen, the tick it froze on (the sprite holds that frame until it thaws).
    uint64_t animTick(uint64_t tick) const {
        if (!frozen() && stoppedTicks_ <= 0) { heldTickSet_ = false; return tick; }
        if (!heldTickSet_) { heldTick_ = tick; heldTickSet_ = true; }
        return heldTick_;
    }

    // Spiny (v5.22 SpinySpike launcher, see SpinySpike.h): 0 nothing, 1 cardinal burst, 2 diagonal burst this tick.
    // A sliding shell that hit a wall / block side this tick: true once. The original plays "HitBlock" and the shell reverses and keeps
    // sliding; it never breaks a brick, opens a ? block or bumps a note block (Turtle::vfunction46 case 0x37; FUN_0048c560 is not called from
    // Turtle / RedTurtle / BuzzyBeetle / TurtleShell; confirmed v5.22).
    bool takeWallBump() { const bool b = wallBump_; wallBump_ = false; return b; }
    bool takeQuietBump() { const bool b = quietBump_; quietBump_ = false; return b; }  // hit a tile too soon after the last one for a sound: a brick breaks all the same
    // The tile a sliding shell last bounced off (set with the wall bump), for the shell-hits-block rule.
    // The turn already happened in moveX. Undo it only after the entire contact column broke.
    void plowThroughWall() { vx_ = -vx_; bumpQuiet_ = 0; }
    int wallTx() const { return wallTx_; }
    int wallTy() const { return wallTy_; }
    int takeSpikeBurst() { const int b = pendingBurst_; pendingBurst_ = 0; return b; }

    Kind kind() const { return kind_; }
    State state() const { return state_; }
    bool active() const { return active_; }
    void setLevelBottom(float y) { levelBottom_ = y; }
    // "Layer" (ours, the editor's Layer box): 0 default, 1 behind the ground, 2 in front of the ground, 3 over Mario.
    void setLayer(int l) { layer_ = l; }
    int layer() const { return layer_; }
    bool harmful() const;
    bool stompable() const { return kind_ != Kind::SpikeTop && kind_ != Kind::Spiny && kind_ != Kind::Piranha; }
    // Fireballs fizzle on these (a "HitBlock" pop, no kill). The one fire-immunity check for this class (row 172): swap for
    // hit::canBeHit(kind 2) once HitRules.h lands. Demo 2.1's "can be hit" vtable slot 254 has no case for hit kind 2 (sent by
    // FireBall) in Buzzy Beetle's FUN_00478690, in every state, walking too [C]; before, only its shell was safe. Spiny's
    // table takes kind 2, so fire kills it [C]. Dry Bones is its own class (DryBone::fireproof).
    bool fireproof() const { return kind_ == Kind::SpikeTop || kind_ == Kind::BulletBill || kind_ == Kind::Buzzy; }
    // World-map (roadmap) "tough enemy" filter for Yoshi's tongue and Wario's shoulder slide: the pre-row-172 rule (a walking
    // Buzzy is still eaten / knocked away there). Separate from fireproof() so the fire change doesn't leak into the map.
    bool roadmapTough() const { return kind_ == Kind::SpikeTop || kind_ == Kind::BulletBill || (kind_ == Kind::Buzzy && isShell()); }
    bool isShell() const { return state_ == State::Shell || state_ == State::ShellSliding; }
    // Piranha Plants (FUN_0046d530 [C]): 32, behind the tiles and pipes, while moving in or out (or hidden); 46, in front of the
    // tiles, once fully out (sink 0). Every direction.
    bool behindScenery() const { return kind_ == Kind::Piranha && !(state_ == State::Walk && shownSink() <= 0.0f); }

    // Piranha "Direction" (Demo 2.1 PiranhaPlant +0x160, editor cycle FUN_0046db30 0..3) [C]: 0 up, 1 right, 2 down (from a
    // ceiling), 3 left. Out / in speed per direction (event FUN_0046aac0 states 0x56 / 0x57): 0 / 2 move on y, 1 / 3 on x,
    // and coming out (0x56) 1 moves right, 3 left [C]; drawn turned by FUN_0046da80: 1 -> 90, 2 -> -180, 3 -> -90 degrees
    // (the sign swaps when mirrored) [C]. A sideways plant was drawn upright before and sank into the open air beside its
    // wall, so it stayed in sight under / beside the block it should hide in (Beta 6 #45, "Revamped Mario Land 2" Sub1).
    // Sideways placement (ours [I]): (X, Y) is the middle of the cell in front of the wall, so the mouth is the wall face
    // X -+ 8 and the plant's middle row is Y; fully out it reaches 24 px (its upright height) from the wall.
    float x() const {
        if (!sidePiranha()) return x_;
        const float out = kSidePiranhaReach * 0.5f - shownSink();  // middle of the plant, from the wall face
        return piranhaDir_ == 1 ? x_ - 8.0f + out : x_ + 8.0f - out;
    }
    // Direction 2 (ceiling): FUN_0046da80 turns the picture -180 inside the plant's own box, so the box is the upright one,
    // Y-24..Y fully out, and it goes in upwards (state 0x57 moves 2 on -y [C]): hidden it is Y-50..Y-26, wholly inside the
    // ceiling above (Beta 6 #45: it was 24 px too low and hung into the open air while "hidden").
    float y() const { return sidePiranha() ? y_ + 8.0f : ceilingPiranha() ? y_ - shownSink() : y_ + shownSink(); }
    // In play: is this plant on a pipe's mouth (LevelViewer::plantInPipe, each tick)? Off a pipe it stays out (PlantCycle [C]).
    void setInPipe(bool on) { inPipe_ = on; }
    void hideInPipe() { plant_.hide(); sink_ = plant_.down; }  // Mario comes out of its pipe
    float plantSpotX() const { return x_; }
    float plantSpotY() const { return y_; }
    // A Fire Piranha's fireball (FUN_0046c060 [C]): where it starts and its speed; it flies straight.
    struct Shot { float x = 0, y = 0, vx = 0, vy = 0; };
    bool takeShot(Shot& s) { const bool had = shotDue_; s = shot_; shotDue_ = false; return had; }
    // The editor view: a plant is drawn standing out of its pipe. It starts hidden inside, so the editor showed nothing there.
    void showOut(bool on) { shownOut_ = on; }
    float shownSink() const { return shownOut_ && kind_ == Kind::Piranha ? 0.0f : sink_; }
    // The plant's box as drawn (sideways: 24 wide, one row tall).
    struct Box { float l, t, r, b; bool empty() const { return r <= l || b <= t; } };
    Box box() const { return {x() - halfWidth(), y() - height(), x() + halfWidth(), y()}; }
    // A plant's mouth: the pipe top (0), the wall face (1 / 3) or the ceiling face (2) it comes out of. Only the part of
    // box() on the open side of it is out (piranhaOutBox, empty when hidden). Other enemies: the whole box.
    Box piranhaOutBox() const {
        Box b = box();
        if (kind_ != Kind::Piranha || state_ != State::Walk) return b;
        switch (piranhaDir_) {
            case 1: b.l = std::max(b.l, x_ - 8.0f); break;
            case 2: b.t = std::max(b.t, y_ - kSidePiranhaReach); break;
            case 3: b.r = std::min(b.r, x_ + 8.0f); break;
            default: b.b = std::min(b.b, y_); break;
        }
        return b;
    }
    // Degrees to turn the upright picture by (FUN_0046da80, unmirrored): 1 -> 90, 2 -> 180, 3 -> -90; 0 upright.
    double piranhaAngle() const {
        if (kind_ != Kind::Piranha || state_ != State::Walk) return 0.0;
        return piranhaDir_ == 1 ? 90.0 : piranhaDir_ == 2 ? 180.0 : piranhaDir_ == 3 ? -90.0 : 0.0;
    }
    void setPiranhaDirection(int direction) { piranhaDir_ = kind_ == Kind::Piranha && direction >= 0 && direction <= 3 ? direction : 0; }
    int piranhaDirection() const { return piranhaDir_; }
    bool ceilingPiranha() const { return piranhaDir_ == 2 && state_ == State::Walk; }
    bool sidePiranha() const { return (piranhaDir_ == 1 || piranhaDir_ == 3) && state_ == State::Walk; }
    // Degrees to turn the upright picture by (FUN_0046da80, unmirrored): 1 -> 90 (head right), 3 -> -90 (head left).
    double sideAngle() const { return piranhaDir_ == 1 ? 90.0 : piranhaDir_ == 3 ? -90.0 : 0.0; }
    static constexpr float kSidePiranhaReach = 24.0f;  // = kPiranhaHeight (Enemy.cpp), the upright plant's length
    float piranhaSink() const { return kind_ == Kind::Piranha ? sink_ : 0.0f; }  // how far a plant is down its pipe (0 = out)
    float vx() const { return vx_; }
    float vy() const { return vy_; }
    // Sideways plants lie along x: the drawn 24 x 16 (kSidePiranhaReach wide, height() one row), so the contact box matches.
    float halfWidth() const { return sidePiranha() ? kSidePiranhaReach * 0.5f : 7.0f * sizeScale(); }
    // Big (the level's "PowerUp" key, the enemy base's common property beside Winged; bug #75): Demo 2.1 draws a PowerUp
    // Galoomba twice as big, bottom on its feet (Pebble Path x 7984, run side by side 2026-12-09 [T]). The box grows with the
    // picture [I]. Walkers only; plants and Bullet Bills keep their size [I].
    void setBig(bool b) { big_ = b && kind_ != Kind::Piranha && kind_ != Kind::BulletBill; }
    bool big() const { return big_; }
    float sizeScale() const { return big_ ? 2.0f : 1.0f; }
    float height() const;
    // Can stand on a lift and be carried (Lift.h claimRiders): walking or a shell, not a plant / flying Bill / falling.
    bool carriable() const {
        return active_ && !held_ && (state_ == State::Walk || state_ == State::Shell || state_ == State::ShellSliding) &&
               (kind_ != Kind::Piranha || (!inPipe_ && piranhaDir_ == 0)) && kind_ != Kind::BulletBill;
    }
    // Lift carry: moved by the deck's dx, feet put on the deck's top (Lift.h carryRiders).
    void carry(float dx, float feetY) { x_ += dx; y_ = feetY - sink_; feet_.carried(); }
    // Moved as a whole, so x() / y() keep their offsets to this point (a crate's contents ride with it at the placed y).
    void shiftBy(float dx, float dy) { x_ += dx; y_ += dy; }
    // Walking height from the drawn sprite (ours, inferred): never below the default, so a taller enemy sheet (NSMB
    // Goomba 18 px) is hit where it is drawn. 0 = default.
    void setWalkHeight(float h) { walkH_ = h; }

    // The placed type id (3001 Goomba, 3043 Galoomba, 3020 Muncher, 3026 Fire Piranha, ...): picks frames within a Kind.
    void setType(int type) {
        type_ = type;
        if ((ownSheetOnly(type) || type == 3991) && state_ == State::Walk && vx_ != 0) vx_ = vx_ < 0 ? -walkSpeed() : walkSpeed();
    }
    // Super Mario World's blue (3062) and yellow (3063) Koopas walk half as fast again: its table says 12 against 8 sixteenths [C ROM].
    bool angryCrab() const { return type_ == 3991 && angryCrab_; }
    float walkSpeed() const {
        if (type_ == 3991) return angryCrab_ ? 1.65f : 0.85f;
        return ownSheetOnly(type_) ? 0.75f : 0.5f;
    }
    int type() const { return type_; }
    // Frame index in Enemy.sprite. Same numbers for EnemySpriteVersion 1 and 2 (the version doesn't remap them).
    int frame(uint64_t tick) const;
    // Named animation in an E_<Name>.sprite sheet (EnemySpriteVersion 2): name, and whether it plays or shows its first
    // frame only (a resting shell).
    const char* animation(bool& animated) const;
    // E_<Name> sheet key for a type id (Demo 2.1 custom-skin table FUN_0042c6d0, confirmed), or nullptr.
    static const char* sheetKey(int type);
    // The blue and yellow Koopas are only ever drawn from their own file, also in a style that keeps its enemies on one sheet (SMW).
    static bool ownSheetOnly(int type) { return type == 3062 || type == 3063; }
    // The sheet used when a style has no sheetKey() one of its own (the heavy brothers' Sledge Bro, the red fish's plain one), or null.
    static const char* spareSheetKey(int type);
    static constexpr int kRedBill = -3019;  // sheetKey() of a homing Bullet Bill: some styles ship E_RedBulletBill (8.3.2)
    int surfaceDirection() const { return crawler_.direction; }
    bool flipX() const;
    // Galoomba (3043): a stomp does not squash it. It lies stunned upside down (drawn flipped, the Goomba walk frames) for
    // kGaloombaStunTicks, then gets up and walks on. Played side by side in Demo 2.1 (b55-enemies, 2026-12-07): stomped at
    // t=1.1 s it stayed put, flipped, until about 6.4 s, then walked again [T]; 2019 Galoomba.c vfunction45 case 0x38 / vfunction152
    // (state 0x38 -> back to walking when the state timer reaches 0x50) [C]. The 320-tick length is measured (~5.3 s) [T].
    // 7.8 (Galoomba.c vfunction58 / vfunction162): stunned until its state timer passes 0xf5 (245), then a 0x50 (80) tick
    // wake-up, 325 in all [C], within a few ticks of the measured 320. While stunned it can be carried with Run
    // (canBePickedUp) and thrown; the stun clock pauses while it is held (ours [I]).
    static constexpr int kGaloombaStunTicks = 320;
    bool galoomba() const { return kind_ == Kind::Goomba && type_ == 3043; }
    bool flipY() const { return state_ == State::KnockedAway || (galoomba() && state_ == State::Shell); }
    // Placed flip (the level's "FlipH" / "FlipV", the keys the original gives Pixel Art; ours on enemies, Anthony: "a
    // setting to flip enemies upside down"): only the drawing is mirrored, around the enemy's box; the box never changes.
    void setArtFlip(bool h, bool v) { artFlipH_ = h; artFlipV_ = v; }
    bool artFlipH() const { return artFlipH_; }
    bool artFlipV() const { return artFlipV_; }

    // Walkers turn around on another enemy ahead (SMB1 / Mario Maker rule). v7.8 GameObjectBase::vfunction224 (Goomba /
    // Turtle / RedTurtle walk update: "if (vfunction224()) vfunction55()" = speed * -1, facing flipped) [C 7.8]: only for
    // type ids 3000..3999; it queries the enemy-category bodies (mask 8) touching this one and returns true if one passes
    // FUN_005b63c0: this feet y - its top >= 1.1 (DAT_008ca430, not standing on it) and it lies the way this one walks
    // (vx < 0: its x < ours; vx > 0: ours < its x; vx 0 never) [C 7.8 R6818].
    // Demo 2.1 (the reference) has the same rule [C 2.1]: GameObjectBase slot 0x498 = FUN_00568f30 (only ids 3000..3999)
    // collects the category-8 bodies touching this one (FUN_00572120) and scans them with FUN_0056c470, whose body Ghidra
    // dropped; read from the exe (disassembly 0x0056c4b0..0x0056c587): the other object's slot 0x454 must say yes, then
    // "this feet (+0x84) - its body top (+0x28) < 1.1 (DAT_00c3263c) -> no" and "this vx (+0x88) > 0 and its x > ours, or
    // vx < 0 and its x < ours -> yes" (vx 0 never). The other one's own direction does not matter: a walker that touches one
    // ahead of it turns even when both go the same way (the rear one turns, the front one walks on).
    // Who turns (walk-state handler slot 0x124 / 0x110 calls 0x498, then 0x11c = turn) [C]: Goomba and Galoomba (FUN_00463ee0),
    // Koopa, Red Koopa, Spiny, Buzzy Beetle, Dry Bones (FUN_00467300 / FUN_00469720), Goombrat and Goombud (FUN_00465290),
    // Rex (FUN_004ac240), Bob-omb (FUN_005abcc0), Wiggler, Monty Mole, Chargin' Chuck. A flying Red Koopa is in state 0x55,
    // not a walk state: it does not turn [I].
    // Before this a pair of Koopas walked into each other and showed as one merged sprite (Beta 6, "Revamped Mario Land 2").
    bool turnsOnEnemies() const {
        return active_ && state_ == State::Walk && !held_ && !bubbled_ && !frozen() && stoppedTicks_ <= 0 && !flying() &&
               (kind_ == Kind::Goomba || kind_ == Kind::GreenKoopa || kind_ == Kind::RedKoopa || kind_ == Kind::Buzzy ||
                kind_ == Kind::Spiny);
    }
    // Another enemy counts as a body to bump into: Demo 2.1 slot 0x454 says yes (FUN_0044e220) for almost every enemy; no
    // (FUN_0044e200) for Bullet Bill, Banzai Bill, Lakitu, Boo, Fire Bar, Roto-Disc, Ball 'n' Chain, Stretch, Boom Boom,
    // Boulder, Rugby Ball; the Piranha Plant classes say yes only for type 0xbcc = 3020, the Muncher (FUN_0046cde0) [C]. Ours
    // [I]: an enemy in a bubble, a thrown ice block, a squashed / knocked-out one are not bodies.
    bool bumpable() const {
        return active_ && !held_ && !bubbled_ && !iceThrown() && state_ != State::Gone && state_ != State::KnockedAway &&
               state_ != State::Squashed && (kind_ != Kind::Piranha || type_ == 3020) && kind_ != Kind::BulletBill;
    }
    // The 7.8 predicate for one other enemy whose box touches this one's.
    bool enemyAhead(const Enemy& o) const;
    void turnFromEnemy() { vx_ = -vx_; faceLeft_ = vx_ < 0; }
    friend void turnWalkersOnEnemies(std::vector<Enemy>& enemies);
    static constexpr float kEnemyBumpDepth = 1.1f;  // DAT_008ca430 (v7.8 R6818) = DAT_00c3263c (Demo 2.1) [C]

private:
    const std::vector<SolidBox>* boxes_ = nullptr;  // this tick's solid boxes (tick's argument; only read inside tick)
    const std::vector<OneWayFace>* faces_ = nullptr;  // this tick's One-Way Wall sides (the same)
    void wallTurn(int tx, int ty);                  // hit a wall (tile or box) this tick: turn / stand boxed in / bump sound
    bool winged_ = false;
    bool propeller_ = false;
    float patrolY_ = 0;
    bool big_ = false;         // "PowerUp": drawn and boxed at 2x (setBig)
    int hopCount_ = 0;        // Paragoomba hops since the last big one (+0x14c)
    int hopFace_ = 0;          // Paragoomba: -1 / +1 = the facing its big hop picked, applied at the next landing; 0 none
    int flightTicks_ = 0;      // flying Red Koopa: ticks in the flight (+0xe8)
    int moveDistance_ = kDefaultMoveDistance, flyMode_ = 0;
    // turnWalkersOnEnemies: decided for every walker first, then applied (so two that meet both turn); a flag, not a list,
    // so the per-tick pass allocates nothing.
    bool bumpTurn_ = false;
    bool artFlipH_ = false, artFlipV_ = false;
    void moveX(const CollisionFn& c);
    void moveY(const CollisionFn& c);
    bool groundAhead(const CollisionFn& c) const;
    bool slopeSurface(const CollisionFn& c, float& surface) const;  // slope top under the feet centre, near the feet (ours)
    bool onSlope(const CollisionFn& c) const;
    bool hasShell() const { return kind_ == Kind::GreenKoopa || kind_ == Kind::RedKoopa || kind_ == Kind::Buzzy || galoomba() || (kind_ == Kind::Spiny && emptyShell_); }
    bool emptyShell_ = false, tossed_ = false, homing_ = false;
    float heading_ = 0.0f;  // homing Bullet Bill

    SpikeTopCrawler crawler_;
    Kind kind_;
    State state_ = State::Walk;
    float x_, y_, vx_ = -0.5f, vy_ = 0;
    bool shownOut_ = false;
    float sink_ = 0;  // Piranha: how far below its out position (0 = fully out)
    bool liquidSink_ = false;  // in lava / poison (sinkInLiquid)
    float levelBottom_ = 4096;
    int layer_ = 0;
    bool onGround_ = false, active_ = false;
    int timer_ = 0, kickGrace_ = 0;
    PlantCycle plant_;       // Piranha: in and out of its pipe
    FallingFeet feet_;       // Piranha off a pipe: stands on the floor, falls without one
    bool inPipe_ = true;
    bool lookDown_ = true;   // Fire Piranha: +0x15d
    bool shotDue_ = false;
    Shot shot_;
    void aimAt(float marioX, float marioY);
    void spit(float marioX, float marioY);
    bool thrown_ = false;  // a stunned Galoomba in flight (galoombaKick)
    int frozenTicks_ = 0;
    float thawVx_ = 0;  // the speed it had when it froze: back on thaw (a carried / thrown block moved it)
    bool iceThrown_ = false, iceBreak_ = false;
    int iceBreakDir_ = 1;
    int stoppedTicks_ = 0;  // a stop (not ice; no item uses it: the Clock adds time): stands still, keeps its normal sprite and contact
    bool floated_ = false;  // floatFrozen: water has moved this ice block since it froze
    mutable uint64_t heldTick_ = 0;
    mutable bool heldTickSet_ = false;
    bool magnetHeld_ = false;        // holdByMagnet
    State magnetState_ = State::Walk;
    bool wallBump_ = false, quietBump_ = false;
    int wallTx_ = -1, wallTy_ = -1;
    int bumpQuiet_ = 0;  // ticks left before a wall hit makes the bump sound again (wedged shell)
    // Boxed in (a one-block-wide gap, ours): a walker that hits a wall again within kBoxedTurnTicks of its last wall turn stands
    // still (no more flips) and tries to walk on again every kBoxedRetryTicks. See Enemy::moveX.
    int sinceTurn_ = 1000, boxedTicks_ = 0;
    float boxedVx_ = 0;
    int age_ = 0, spikeCountdown_ = 0, pendingBurst_ = 0;
    bool held_ = false;
    bool bubbled_ = false;
    int shellAge_ = 0;  // ticks resting as a shell (carriable() gate)
    bool spikeDiagonal_ = false;
    int piranhaDir_ = 0;  // 0 up, 1 right, 2 down, 3 left (setPiranhaDirection)
    bool angryCrab_ = false;
    int type_ = 0;
    float walkH_ = 0;
    bool faceLeft_ = true;  // the original's facing flag (GameObjectBase +0xc0; enemies start facing left)
};

// One pass over the enemies after they moved: each walker that touches another enemy ahead turns (Enemy::enemyAhead). All
// tests use the positions from before any turn of this pass, so a meeting pair both turn and walk apart.
void turnWalkersOnEnemies(std::vector<Enemy>& enemies);

// The same rule across enemy classes (Enemy, Goombrat / Goombud, Rex, Chargin' Chuck, Pokey ... live in different lists):
// each one is a body; Demo 2.1 runs it on every enemy object, whatever its class (Enemy.h turnsOnEnemies) [C].
struct WalkerBody {
    float x = 0, feetY = 0, halfW = 8, height = 16, vx = 0;
    bool bumpable = true;  // other walkers turn on it (2.1 slot 0x454)
    bool turns = false;    // in a walk state: turns on a body ahead (2.1 slot 0x498 -> 0x11c)
    bool turn = false;     // out: decideWalkerTurns says it turns this tick
};
// w touches o and o lies the way w walks, and w is not standing on it (feet >= kEnemyBumpDepth into its box) [C 2.1 0x0056c470].
bool walkerBodyAhead(const WalkerBody& w, const WalkerBody& o);
// Sets `turn` for every body that turns, all from the same positions (a meeting pair both turn).
void decideWalkerTurns(std::vector<WalkerBody>& bodies);
void decideWalkerTurns(std::vector<WalkerBody>& bodies, std::vector<size_t>& order);

}  // namespace mvr
