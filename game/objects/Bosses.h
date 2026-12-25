#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <functional>
#include "game/physics/TileCollision.h"

namespace mvr {

// Shared boss helpers.
// Mario-vs-boss box test, the Wiggler rule: (bx, by) is the feet of a box halfW wide and h tall; (mx, my) is Mario's feet,
// mw wide and mh tall. A falling Mario whose feet are within 6 px of the box top stomps it [guess: the 6 px is the Wiggler's].
inline bool bossTouch(float bx, float by, float halfW, float h, float mx, float my, float mw, float mh, bool isFalling, bool& stomp) {
    stomp = false;
    if (!(mx + mw * 0.5f > bx - halfW && mx - mw * 0.5f < bx + halfW && my > by - h && my - mh < by)) return false;
    stomp = isFalling && my <= by - h + 6.0f;
    return true;
}

// Death fall, Bowser's rule: vy starts at -3.0 (DAT_007917dc, confirmed), gravity up to a 4.0 cap, gone 64 px under the
// level bottom. Returns true once the body has left the level.
inline bool bossFall(float& y, float& vy, float stageGravity, float levelBottom) {
    vy = std::min(vy + stageGravity, 4.0f);
    y += vy;
    return y > levelBottom + 64.0f;
}

// One tick of a boss's body against the stage: side walls, one-tile steps, falling and landing (Bowser Jr., Boom Boom). The
// rules are written up at BowserJr::collide. x is already moved by the walk; prevX is where he was before it.
struct BossBody {
    float x = 0, y = 0, vy = 0;
    bool onGround = false;
    bool wall = false;  // a wall stopped him this tick

    template <typename CollisionFn>
    void move(const CollisionFn& at, float gravity, float fallMax, float prevX, float halfW, float height) {
        constexpr int T = 16;
        const auto tileOf = [](float v) { return static_cast<int>(std::floor(v / 16.0f)); };
        const auto solid = [&](int tx, int ty) { return at(tx, ty) == TileCollision::Solid; };
        if (x != prevX) {
            const bool right = x > prevX;
            const int tx = tileOf(right ? x + halfW - 0.01f : x - halfW);
            const int top = tileOf(y - height + 1.0f), foot = tileOf(y - 1.0f);
            bool blocked = false, footOnly = true;
            for (int ty = top; ty <= foot; ++ty)
                if (solid(tx, ty)) { blocked = true; footOnly = footOnly && ty == foot; }
            if (blocked) {
                bool room = onGround && footOnly;  // step up: nothing solid where his body would be one tile higher
                for (int ty = tileOf(y - T - height + 1.0f); room && ty < foot; ++ty)
                    for (int cx = tileOf(x - halfW); room && cx <= tileOf(x + halfW - 0.01f); ++cx) room = !solid(cx, ty);
                if (room) {  // standing on the step now: no fall this tick
                    y = static_cast<float>(foot * T);
                    vy = 0;
                    onGround = true;
                    return;
                } else {
                    x = right ? tx * T - halfW : (tx + 1) * T + halfW;
                    wall = true;
                }
            }
        }
        vy = std::min(vy + gravity, fallMax);
        // Down to here this tick; a walker already on the ground also follows a slope or a step down of up to 8 px.
        const float ny = y + vy + (onGround ? 8.0f : 0.0f);
        float land = 1e9f;
        if (vy >= 0) {
            const int cx = tileOf(x);
            for (int row = tileOf(y - T); row <= tileOf(ny); ++row) {  // slopes: the surface under his centre
                const TileCollision c = at(cx, row);
                if (!isSlope(c)) continue;
                const float s = slopeSurfaceY(c, cx, row, x);
                if (s >= y - T && s <= ny + 0.001f) land = std::min(land, s);
            }
            const int l = tileOf(x - halfW + 1.0f), r = tileOf(x + halfW - 1.0f);
            for (int row = tileOf(y - 0.001f) + 1; row * T <= ny + 0.001f && row * T < land; ++row)
                for (int tx = l; tx <= r; ++tx) {
                    const TileCollision c = at(tx, row);
                    if (c == TileCollision::Solid || c == TileCollision::SemiSolid) land = std::min(land, static_cast<float>(row * T));
                }
        }
        if (land < 1e8f) {
            y = land;
            vy = 0;
            onGround = true;
            return;
        }
        onGround = false;
        if (vy < 0) {  // rising: his head stops under a full Solid tile
            const int row = tileOf(y + vy - height);
            for (int tx = tileOf(x - halfW + 1.0f); tx <= tileOf(x + halfW - 1.0f); ++tx)
                if (solid(tx, row) && (row + 1) * T <= y - height + 0.001f) {
                    y = (row + 1) * T + height;
                    vy = 0;
                    return;
                }
        }
        y += vy;
    }
};

// 3032 Bowser Jr.: walks his fortress, charges in a spinning shell now and then; a stomp knocks him into the shell.
// Original: BowserJunior (2019 class; EnemyFactory case 0xbd8, ctor @ 0x0057bd50). Properties PowerUp, Winged, CanFire,
// CanThrowHammer (vf2 @ 0x0057be60). Hit / death vf161 @ 0x0057cba0: flash 16 ticks (+0x8 = 0x10); "HitBlock" while alive,
// "Kicked" and 5000 points to the attacker when he dies. E1 pass (Haiku): the hit amount is the EnemyObjectBase default.
//   HP           5000 (ctor +0x0; "BowserJunior(%ls)'s HP = %d/5000")                                       [confirmed] ctor 0x0057bd50
//   hit damage   1700 for a stomp AND a fireball: vf161 always asks vf247(this, 0), which is EnemyObjectBase::vfunction247
//                @ 0x005d6080 and returns 0x6a4 (1700), halved when the +0x60 flag is set. The stomp (0x38) calls vf161 too.
//                3 hits kill (5000 -> 3300 -> 1600 -> -100)                                                       [confirmed]
//   flash        16 ticks after a hit (vf161 +0x8 = 0x10); during it a stomp bounces Mario but does not count     [confirmed] 0x0057cba0
//   walk         toward Mario, +0.1 a tick (DAT_0078f89c) up to 1.8 (DAT_007cbbc8 / 7cbbcc) (vf107 l.933-952)              [confirmed]
//                (#8 parity, 2026-12-02; was 0.75 flat [guess]). The 0.05 slow-down is not ported.
//   stomp        ignored while in states 0x34 / 0x35 / 0x38 (vf45 l.188-203): no counted stomp during ShellSpin       [C; mapping I]
//   fireball     0xfa1 aimed at Mario at 1.0 when the 120-tick timer reaches 60 (l.998-1012) and 0xfa3 every 20 ticks
//                in 20..120 (vf52 l.1076): NOT built yet (needs the projectile's art); the charge below stands in
//   hop          Decomp: vf46 event 7 cycles a 4-phase hop: vx -1.0 / +1.0 (DAT_00790eb0 /
//                DAT_00785d2c), vy -3.0 (DAT_007917dc) on phases 0-2 and vy -5.0 (DAT_007b463c) on phase 3, timing not recovered
//   charge       after 120 walk ticks he charges for 60 ticks at 2.5 px/tick [guess]; the 120 reload is the decomp timer
//                (0x78, or 0x50 outside classic) at vf36 / vf57 [confirmed value, meaning inferred]
//   shell        a stomp does NOT put him in the shell: the decomp stomp (0x38) sets no shell state [C] (kShellTicks unused now)
//   death        vy -3.0 (DAT_007917dc) and vx -1.0 / +1.0 away from Mario (DAT_00790eb0 / DAT_00785d2c, sign from the
//                facing flag +0xc0) [confirmed values, direction convention inferred]; "Kicked", 5000 points [confirmed]
class BowserJr {
public:
    enum class State { Patrol, ShellSpin, Defeated };
    // kStompDamage 1700, kFireDamage 800: Demo 2.1 wins over the 2019 decomp's one 1700 (see above): 2.1's BowserJunior has HP
    // 50 and takes FUN_005acda0's 17 from Mario, 8 from a FireBall (HitRules.h bossDamage) [C]; x100 on Revival's scale.
    static constexpr int kHp = 5000, kStompDamage = 1700, kFireDamage = 800, kFlash = 16, kCycle = 120, kChargeTicks = 60,
                         kShellTicks = 90, kDeathPoints = 5000;
    static constexpr float kHalfWidth = 12.0f, kHeight = 24.0f, kWalkAccel = 0.1f, kWalkMax = 1.8f, kCharge = 2.5f;
    static constexpr float kDeathVy = -3.0f, kDeathVx = 1.0f;  // [confirmed] DAT_007917dc, DAT_00785d2c

    BowserJr(float x, float y) : x_(x), y_(y) {}

    float x() const { return x_; }
    float y() const { return y_; }
    void setPosition(float x, float y) { x_ = x; y_ = y; }  // a crate lets it out (LevelViewer::releaseCrate)
    int hp() const { return hp_; }
    int flash() const { return flash_; }
    State state() const { return state_; }
    bool defeated() const { return state_ == State::Defeated; }
    bool gone() const { return gone_; }
    bool flipY() const { return defeated(); }

    // Mario lands on him. Returns true if the stomp counted (not during the flash). Mario bounces either way.
    bool stomp() {
        if (defeated() || flash_ > 0 || state_ == State::ShellSpin) return false;  // shell states ignore stomps [C]
        hurt(kStompDamage);  // the decomp stomp (0x38) only takes HP and flashes: no shell state [C] (was: 90 ticks in the shell [guess])
        return true;
    }

    // Giant Mario's touch: message 0x4a kind 0x10 sets HP (+0x128) to 0 before the damage call FUN_00486180, so he falls
    // whatever his HP or flash (FUN_00485140) [C]. Returns false if he was already down.
    bool knockOut() {
        if (defeated()) return false;
        hp_ = 0;
        flash_ = 0;
        return hurt(0);
    }

    // A fireball or other hit. Returns true if it was the killing blow.
    bool hurt(int damage = kFireDamage) {
        if (defeated() || flash_ > 0) return false;
        hp_ -= powerUp_ ? damage / 2 : damage;  // FUN_005acda0 halves it with PowerUp (+0x7c) [C]
        flash_ = kFlash;
        if (hp_ > 0) return false;
        state_ = State::Defeated;
        vy_ = kDeathVy;
        vx_ = (lastMarioX_ > x_) ? -kDeathVx : kDeathVx;  // flung away from Mario [direction inferred]
        return true;
    }

    void tick(float marioX, float stageGravity, float levelBottom) {
        lastMarioX_ = marioX;
        levelBottom_ = levelBottom;
        if (flash_ > 0) --flash_;
        if (defeated()) {
            x_ += vx_;
            gone_ = gone_ || bossFall(y_, vy_, stageGravity, levelBottom);
            return;
        }
        const float dir = (marioX < x_) ? -1.0f : 1.0f;
        if (state_ == State::ShellSpin) {
            x_ += dir * kCharge;
            if (--spinTimer_ <= 0) {
                state_ = State::Patrol;
                cycle_ = 0;
            }
            return;
        }
        walkVx_ = std::clamp(walkVx_ + dir * kWalkAccel, -kWalkMax, kWalkMax);
        x_ += walkVx_;
        // Fireball (vf57 l.998-1012 [C]): with CanFire the timer reloads to 120 (80 with PowerUp) at 0, counts down, and throws
        // at 60. The old "charge every 120 ticks" guess is gone: the 120 timer is this.
        if (canFire_ && fireTimer_ == 0) fireTimer_ = powerUp_ ? kFireReloadPowerUp : kCycle;
        if (fireTimer_ > 0 && --fireTimer_ == kFireAt) fireNow_ = true;
        // Hammers (vf52 l.1076-1081 [C]): with CanThrowHammer, one 0xfa3 ThrowingHammer each 20th tick of 20..120 in a 160-tick
        // attack phase; the phase follows his walk back to back here [I: the hop states 5 / 6 it lives in are not modelled].
        if (canHammer_) {
            hammerAge_ = (hammerAge_ + 1) % kHammerPhase;
            if (hammerAge_ > 20 && hammerAge_ < 120 && hammerAge_ % 20 == 0) hammerNow_ = true;
        }
    }

    // Ground (b6-smb1fix: he floated where he was placed and walked through walls; Anthony's shot 8, "Bowser's Secret Base").
    // 2019 BowserJunior walk (BowserJunior.c ~l.795 [C]): off the ground vf62(1.0, 4.0) = stage gravity x 1.0, falling at most
    // 4.0; on the ground he is snapped onto it (vf28 / vf16). Demo 2.1 has the same EnemyObjectBase walk [I]. A solid tile at his
    // side stops the walk (EnemyObjectBase wall test [I]); only full Solid tiles are walls. A one-tile step with room above it
    // is climbed instead of pinning him [I: the original's step / hop handling is not traced]. He lands on Solid tiles,
    // semi-solid tops and our slopes (0x300-0x305, their surface line). A fall past the stage bottom (+64) removes him like a
    // defeated boss (bossFall), so a "defeat Bowser Jr." clear condition still completes. Moving lifts carry him (Lift.h
    // claimRiders / carryRiders, as every enemy). Call after tick().
    using CollisionFn = std::function<TileCollision(int tx, int ty)>;
    static constexpr float kFallGravity = 1.0f, kFallMax = 4.0f;
    void collide(const CollisionFn& at, float stageGravity, float prevX) {
        if (defeated() || gone_ || !at) return;
        BossBody b{x_, y_, vy_, onGround_};
        b.move(at, stageGravity * kFallGravity, kFallMax, prevX, kHalfWidth, kHeight);
        x_ = b.x; y_ = b.y; vy_ = b.vy; onGround_ = b.onGround;
        if (b.wall) walkVx_ = 0;
        if (!onGround_ && y_ > levelBottom_ + 64.0f) gone_ = true;  // fell into a pit: gone, as bossFall does for a defeated boss
    }
    bool onGround() const { return onGround_; }
    // Lift riding (Lift.h claimRiders / carryRiders).
    float halfWidth() const { return kHalfWidth; }
    bool carriable() const { return !defeated() && !gone_ && vy_ >= 0; }
    void carry(float dx, float feetY) { x_ += dx; y_ = feetY; vy_ = 0; onGround_ = true; }

    // Level keys (BowserJunior vf2 [C]): CanFire (default on, ctor +0x14 = 1), CanThrowHammer (default off), PowerUp.
    void setAttacks(bool canFire, bool canHammer, bool powerUp) { canFire_ = canFire; canHammer_ = canHammer; powerUp_ = powerUp; }
    // True once on the tick he throws (the viewer spawns the projectile, LevelViewerBatch3.cpp).
    bool takeFireball() { const bool f = fireNow_; fireNow_ = false; return f; }
    bool takeHammer() { const bool h = hammerNow_; hammerNow_ = false; return h; }
    static constexpr int kFireAt = 60, kFireReloadPowerUp = 80, kHammerPhase = 160;

private:
    bool canFire_ = true, canHammer_ = false, powerUp_ = false, fireNow_ = false, hammerNow_ = false;
    int fireTimer_ = 0, hammerAge_ = 0;
    float x_ = 0;
    float y_ = 0;
    float vx_ = 0;
    float vy_ = 0;
    float lastMarioX_ = 0;
    float walkVx_ = 0;
    int hp_ = kHp;
    int flash_ = 0;
    int spinTimer_ = 0;
    int cycle_ = 0;
    State state_ = State::Patrol;
    bool gone_ = false;
    bool onGround_ = false;
    float levelBottom_ = 4096.0f;
};

// 3042 Boom Boom: flailing fortress boss. Demo 2.1 (wins over the 2019 notes below) [C]: HP 75 (factory FUN_00461130 case
// 0xbe2); a stomp (FUN_00490260 case 0x48) takes 25, 12 with PowerUp (+0x7c), the whole HP for landing kind 6; an attack (0x4a)
// or a block bump (0x33) goes to his damage call FUN_00491550, which takes FUN_005acda0's amount (17 Mario / hammer, 8 fireball,
// half with PowerUp; HitRules.h bossDamage) and defeats him below 1 HP (vy -3.0, 2000 points). So three stomps, seven with
// PowerUp; Winged (+0x7d) adds no HP in 2.1 (the 2019 limit doubled it). The 2019 notes:
// Three stomps (six when Winged) finish him; between stomps he hides in a spiked
// shell, which hurts Mario on a stomp. Original: BoomBoom (2019 class; EnemyFactory case 0xbe2, ctor @ 0x00580930).
// Stomp vf45 event 0x38 @ 0x00580a70: hit counter +3, "Pressed", 100 points. Event 0x3a: counter +1 and flash 16 ("HitBlock")
// until the limit, then "Kicked" and 2000 points. E1 pass (Haiku), with the decomp addresses below.
//   stomp        vf45 event 0x38 @ 0x00580a70: counter +3, 100 points (vf248), vx = vy = 0; no kill in that path        [confirmed]
//                Revival also sets the 16 tick flash on a stomp (the decomp stomp path does not)                         [guess]
//   hit          vf45 event 0x3a: counter +1 and flash 16 (+0x4 = 0x10) while below the limit                              [confirmed]
//   kill         vf45 event 0x3a at or above the limit: vx -1.0 / +1.0 away from Mario, vy -3.0, 2000 points, "Kicked"   [confirmed values]
//   limit        9 (18 Winged, +0x60). The decomp compares the counter with a local that Ghidra dropped (uninitialised in
//                the output), so the value is not recovered                                                             [guess]
//   stomp kill   the decomp stomp never kills; the stomp that reaches the limit kills here (Revival rule)                 [guess]
//   shell        60 ticks hidden between stomps (vf57 charge gate: timer > 0x3c = 60) comes out with a 16 tick flash     [guess]
//   spikes       stomping the spiked shell hurts Mario (spiked-shell draw vf93 @ 0x00581770 runs at timer 80 / 160)       [guess]
//   winged       jumps like phase 2: vy -6.0 after 60+ ticks on the ground (vf115 l.448 [C]; was 20 px every 90 ticks [guess])
//   walk         accel 0.1 per tick (DAT_0078f89c) and turn decel 0.04 (DAT_007ccde8) toward Mario, vf52 @ 0x00581d00;
//                the cap is not read (DAT_00790e8c = 1.5 is the only value in that function)                             [I]
//   charge       vx 3.0 px/tick (DAT_00790278) toward Mario and vy -6.0 jump (DAT_007a2300) when grounded after 60 ticks,
//                gravity 0.15 (DAT_007c39c0), fall cap 4.0 (DAT_00790e90), vf57 @ 0x00581490                              [confirmed values]
//                Revival does not run this charge yet, it keeps the walk below                                            [guess]
class BoomBoom {
public:
    enum class State { Charge, SpikedShell, Defeated };
    static constexpr int kHp = 75, kStompDamage = 25, kFlash = 16, kShellTicks = 60, kJumpAfter = 60, kStompPoints = 100,
                         kKillPoints = 2000;  // HP / stomp: Demo 2.1 [C]
    // Walk speed by phase (vf52 l.697-705 [C]): 1.5 (DAT_00790e8c), 2.0 (DAT_007899f8), 2.5 (DAT_007b8d90); each stomp he survives
    // moves him to the next phase.
    float walkSpeed() const { return phase_ == 0 ? 1.5f : phase_ == 1 ? 2.0f : 2.5f; }
    int phase() const { return phase_; }
    static constexpr float kHalfWidth = 12.0f, kHeight = 24.0f;
    static constexpr float kChargeSpeed = 3.0f, kChargeVy = -6.0f, kGravity = 0.15f, kDeathVy = -3.0f;  // [confirmed]

    BoomBoom(float x, float y, bool winged = false, bool powerUp = false) : x_(x), y_(y), winged_(winged), powerUp_(powerUp) {}

    float x() const { return x_; }
    float y() const { return y_; }
    void setPosition(float x, float y) { x_ = x; y_ = y; }  // a crate lets it out (LevelViewer::releaseCrate)
    int hp() const { return hp_; }
    bool powerUp() const { return powerUp_; }
    int flash() const { return flash_; }
    bool winged() const { return winged_; }
    State state() const { return state_; }
    bool defeated() const { return state_ == State::Defeated; }
    bool spiked() const { return state_ == State::SpikedShell; }
    bool gone() const { return gone_; }
    bool flipY() const { return defeated(); }

    // Mario stomps him (not on the spiked shell, which hurts Mario instead). Returns true if the stomp counted.
    bool stomp() {
        if (state_ != State::Charge || flash_ > 0) return false;
        hp_ -= powerUp_ ? kStompDamage / 2 : kStompDamage;  // 25, or 12 [C]
        flash_ = kFlash;
        if (hp_ < 1) {  // [I] 2.1's stomp path does not check the HP itself; the stomp that empties it defeats him here
            defeat();
            return true;
        }
        state_ = State::SpikedShell;
        shellTimer_ = kShellTicks;
        return true;
    }

    // An attack (tail, hammer, fireball, Skewer: message 0x4a) through his damage call FUN_00491550: HP -= damage (half with
    // PowerUp), defeated below 1 HP [C]. Not during the flash (one hit each flash, as the bosses in LevelViewerAttack). Returns
    // true when it defeated him.
    bool hurt(int damage) {
        // The spiked shell turns attacks away too: 2.1's rule FUN_00491690 refuses every kind in his state 3 [C]; that state 3 is
        // the shell [I].
        if (defeated() || flash_ > 0 || spiked()) return false;
        hp_ -= powerUp_ ? damage / 2 : damage;
        flash_ = kFlash;
        if (hp_ >= 1) return false;
        defeat();
        return true;
    }

    // Giant Mario's touch: message 0x4a kind 0x10 zeroes his HP, then the damage call FUN_00491550 defeats him: vy -3.0, vx 1.0
    // by his facing, 2000 points (FUN_00490260) [C; the vx here is away from Mario, as stomp() does]. False if already down.
    bool knockOut() {
        if (defeated()) return false;
        hp_ = 0;
        defeat();
        flash_ = 0;
        return true;
    }

    void tick(float marioX, float stageGravity, float levelBottom) {
        lastMarioX_ = marioX;
        if (flash_ > 0) --flash_;
        if (defeated()) {
            x_ += vx_;
            gone_ = gone_ || bossFall(y_, vy_, stageGravity, levelBottom);
            return;
        }
        if (state_ == State::SpikedShell) {
            if (--shellTimer_ <= 0) {
                state_ = State::Charge;
                flash_ = kFlash;
                phase_ = std::min(phase_ + 1, 2);  // out of the shell after a stomp: the next phase (vf93 l.538 [C])
            }
            return;
        }
        // Demo 2.1 walk state 4 (FUN_00490890 [C]): on the ground he looks at Mario every 16th tick and speeds up by 0.1 a tick
        // (DAT_00c32590) toward that side up to the phase's speed, 0.04 a tick (DAT_00c32570) while still sliding the other way.
        if (onGround_) {
            if (walkTimer_++ % 16 == 0) dir_ = marioX < x_ ? -1.0f : 1.0f;
            const float along = vx_ * dir_;
            if (along < walkSpeed()) vx_ += dir_ * (along >= 0 ? kAccel : kTurn);
        }
        x_ += vx_;
        // Jump (vf115 l.448-451 [C]): in phase 2, or Winged, after 60+ ticks on the ground: vy -6.0 (DAT_007a2300), gravity 0.15.
        // [I]: the 60 ticks count from each landing (the decomp counts the state's age and also wants him standing still).
        if (phase_ >= 2 || winged_) {
            if (onGround_ && ++leapTimer_ > kJumpAfter) {
                leapTimer_ = 0;
                vy_ = kChargeVy;
                onGround_ = false;
                leaping_ = true;
            }
        }
    }

    // Ground: he hung in the air at the height he was placed and followed Mario through walls and over pits (LeviByrdGaming's "my
    // first level", 2026-12-25). Demo 2.1's walk FUN_00490890 / FUN_004907c0 [C]: event 0x138(1.0, 4.0) off the ground = stage
    // gravity, falling at most 4.0; he stands on what is under him and a wall stops him. A leap falls by his own 0.15. Call after
    // tick(), with where he was before it.
    using CollisionFn = std::function<TileCollision(int tx, int ty)>;
    void collide(const CollisionFn& at, float stageGravity, float prevX, float levelBottom) {
        if (defeated() || gone_ || !at) return;
        BossBody b{x_, y_, vy_, onGround_};
        b.move(at, leaping_ ? kGravity : stageGravity, 4.0f, prevX, kHalfWidth, kHeight);
        x_ = b.x; y_ = b.y; vy_ = b.vy; onGround_ = b.onGround;
        if (b.wall) vx_ = 0;
        if (onGround_) leaping_ = false;
        else if (y_ > levelBottom + 64.0f) gone_ = true;  // fell into a pit
    }
    bool onGround() const { return onGround_; }
    // Lift riding (Lift.h claimRiders / carryRiders), as Bowser Jr.
    float halfWidth() const { return kHalfWidth; }
    bool carriable() const { return !defeated() && !gone_ && vy_ >= 0; }
    void carry(float dx, float feetY) { x_ += dx; y_ = feetY; vy_ = 0; onGround_ = true; leaping_ = false; }
    // He wakes when the view first comes near him and stays awake (Demo 2.1's object window FUN_00588d40, as every enemy) [C].
    bool awake() const { return awake_; }
    void wake() { awake_ = true; }
    static constexpr float kAccel = 0.1f, kTurn = 0.04f;

private:
    float x_ = 0;
    float y_ = 0;
    float vx_ = 0;
    float vy_ = 0;
    float lastMarioX_ = 0;
    int hp_ = kHp;
    void defeat() {
        state_ = State::Defeated;
        vy_ = kDeathVy;
        vx_ = (lastMarioX_ > x_) ? -1.0f : 1.0f;  // flung away from Mario [direction inferred]
    }
    int flash_ = 0;
    int shellTimer_ = 0;
    int leapTimer_ = 0;
    int walkTimer_ = 0;
    float dir_ = -1.0f;
    bool onGround_ = false, leaping_ = false, awake_ = false;
    int phase_ = 0;
    bool winged_ = false;
    bool powerUp_ = false;  // the PowerUp key (+0x7c): halves every hit [C]
    bool gone_ = false;
    State state_ = State::Charge;
};

// 3082 Dry Bowser (E4). Demo 2.1 HAS the class: enemy factory FUN_00461130 case 0xc0a (`_global.c` l.67550) builds
// `DryBowser` (size 0x184) on the Bowser base ctor FUN_00470620 (type 0xbc0 set first, then 0xc0a) [C].
// Bullets: +0x58 = 0xfb1, +0x59 = 0xfb2 [C]; the demo also has `DryBowserFire` and `DryBowserBone` classes (`_global.c`
// l.50143, l.50155) [C], which ids map to which is not checked yet [guess]. Event 0x4a (`FUN_00472aa0` -> `FUN_00472c50`,
// "BreakBlock" sound) is the collapse path into bones [C]. Vtable 00bba104 differs from Bowser in 6 slots (ctor, 5, 6, 62 =
// event handler, 254, 319 = frame) [C].
// Still [guess]: the bone and fire attack timings, the bone count, and whether a stomp damages him. The 2019 Bowser HP is
// 10000 (ctor +0x0) [C]; the demo base ctor writes 100 to +0x4a, a different scale, not reconciled.
// Revival runs him as the Bowser class (Bowser.h) with bones (hammers) and fire breath; the Bowser class is used directly
// (see LevelViewerBatch3.cpp), so there is no DryBowser class. Fireballs hurt him with Bowser's 1700 [guess for Dry Bowser].

}  // namespace mvr
