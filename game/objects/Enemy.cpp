#include "game/objects/Enemy.h"
#include <algorithm>
#include <cmath>

namespace mvr {

static constexpr int T = 16;
static constexpr float kShellSpeed = 3.3f;      // confirmed
static constexpr float kBulletSpeed = 1.5f;     // confirmed
static constexpr float kKnockUp = -3.0f;        // confirmed
static constexpr float kMaxFall = 4.0f;         // same cap as the player (inferred)
static constexpr int kSquashTicks = 30;         // inferred: how long the flat Goomba stays
static constexpr int kKickGraceTicks = 10;      // inferred: a freshly kicked shell can't hurt the kicker
static constexpr float kPiranhaHeight = 24.0f;  // inferred from the 16x24 frames
static constexpr int kBoxedTurnTicks = 12;      // ours [I]: a 2nd wall hit this soon after a turn = boxed in (<= 6 px of room at 0.5 px/tick)
static constexpr int kBoxedRetryTicks = 120;    // ours [I]: a boxed-in walker tries again after this long

Enemy::Enemy(Kind kind, float feetX, float feetY) : kind_(kind), x_(feetX), y_(feetY) {
    crawler_.x=feetX; crawler_.y=feetY;
    if (kind_ == Kind::Piranha) vx_ = 0;  // starts out, on its spot (state 2 [C])
    if (kind_ == Kind::BulletBill) vx_ = -kBulletSpeed;
}

void Enemy::activate(float marioX) {
    if (active_) return;
    active_ = true;
    if (kind_ == Kind::BulletBill && marioX > -1e8f) vx_ = (marioX > x_) ? kBulletSpeed : -kBulletSpeed;
    if (homing_) heading_ = vx_ < 0 ? 180.0f : 0.0f;
    if (vx_ != 0) faceLeft_ = vx_ < 0;
}

// Fire Piranha: which way it looks (FUN_0046be70 [C]): faceLeft_ = the art's side, lookDown_ = +0x15d.
void Enemy::aimAt(float mx, float my) {
    const float mMid = my - 8.0f, pMid = piranhaDir_ == 2 ? y_ - 12.0f : y_;
    switch (piranhaDir_) {
        case 1: lookDown_ = mx < x_; faceLeft_ = mMid < pMid; break;
        case 2: lookDown_ = mMid < pMid; faceLeft_ = mx < x_; break;
        case 3: lookDown_ = mx > x_; faceLeft_ = mMid < pMid; break;
        default: lookDown_ = y_ - 16.0f < my; faceLeft_ = mx < x_; break;
    }
}

// Its fireball (FUN_0046c060 [C]): 1 px a tick both ways when Mario is within 48 px, else 1.25 along and 0.75 across.
// Start: 12 px over the feet; hanging 4; sideways 4 px out. The PowerUp plant's double-size ball is not done.
void Enemy::spit(float mx, float my) {
    const bool side = piranhaDir_ == 1 || piranhaDir_ == 3;
    const bool farOff = side ? std::fabs(my - 8.0f - y_) > 48.0f : std::fabs(mx - x_) > 48.0f;
    const float vx = !farOff ? 1.0f : side ? 0.75f : 1.25f, vy = !farOff ? 1.0f : side ? 1.25f : 0.75f;
    switch (piranhaDir_) {
        case 1: shot_ = {x_ + 4.0f, y_, lookDown_ ? -vx : vx, faceLeft_ ? -vy : vy}; break;
        case 2: shot_ = {x_, y_ - 4.0f, faceLeft_ ? -vx : vx, lookDown_ ? -vy : vy}; break;
        case 3: shot_ = {x_ - 4.0f, y_, lookDown_ ? vx : -vx, faceLeft_ ? -vy : vy}; break;
        default: shot_ = {x_, y_ - 12.0f, faceLeft_ ? -vx : vx, lookDown_ ? vy : -vy}; break;
    }
    shotDue_ = true;
}

void Enemy::floatFrozen(bool inWater, float gravity, const CollisionFn& c, uint32_t rnd) {
    if (!frozen() || held_ || iceThrown_) { floated_ = false; return; }
    if (inWater) {
        floated_ = true;
        if (vy_ > 1.0f) vy_ += static_cast<float>(rnd % 50u) / 100.0f - 0.5f;
        else if (vy_ > -0.5f) vy_ += static_cast<float>(static_cast<int>(rnd % 3u) - 1) / 100.0f - 0.02f;
    } else if (floated_) {
        vy_ = std::min(vy_ + gravity, 4.0f);
    } else {
        return;
    }
    const float l = x_ - halfWidth() + 1.0f, r = x_ + halfWidth() - 1.0f;
    const int c0 = static_cast<int>(std::floor(l / 16.0f)), c1 = static_cast<int>(std::floor(r / 16.0f));
    const float ny = y_ + vy_;
    if (vy_ < 0) {  // head into a solid tile: stop under it
        const float top = ny - height();
        const int row = static_cast<int>(std::floor(top / 16.0f));
        for (int col = c0; col <= c1; ++col)
            if (c(col, row) == TileCollision::Solid) { y_ = (row + 1) * 16.0f + height(); vy_ = 0; return; }
    } else {  // feet onto solid / semisolid ground: rest there
        const int row = static_cast<int>(std::floor(ny / 16.0f));
        for (int col = c0; col <= c1; ++col) {
            const TileCollision t = c(col, row);
            if (t == TileCollision::Solid || t == TileCollision::SemiSolid) { y_ = row * 16.0f; vy_ = 0; floated_ = inWater; return; }
        }
    }
    y_ = ny;
}

float Enemy::height() const {
    if (kind_ == Kind::Piranha) return sidePiranha() ? 16.0f : kPiranhaHeight;  // sideways: one row tall (Enemy.h x())
    if (kind_ == Kind::GreenKoopa || kind_ == Kind::RedKoopa)
        return 16.0f * sizeScale();  // #59c: walking Koopa = body from the feet, head not counted, and the shell, both 16 tall (Anthony; was 24+ walking / 14 shell) [guess, verify vs 2.1]
    if (state_ == State::Walk && walkH_ > 14.0f) return walkH_ * sizeScale();
    return 14.0f * sizeScale();  // "PowerUp" big enemy: 2x (Enemy.h setBig)
}

bool Enemy::harmful() const {
    if (frozen() || bubbled_ || liquidSink_) return false;
    switch (state_) {
        case State::Walk: return kind_ != Kind::Piranha || sink_ < kPiranhaHeight - 4;  // hidden piranha is harmless
        case State::ShellSliding: return kickGrace_ == 0;
        default: return false;
    }
}

// Every enemy sheet is drawn facing RIGHT and mirrored while the object faces left: the draw call passes the facing flag
// (GameObjectBase +0xc0, 1 = left, the enemies' start value; 0 moves right with +speed) straight to the renderer as
// "flip horizontally", for every class and every style (EnemyObjectBase draw @005d8960 -> FUN_00473a20; Turtle, Spiny,
// Buzzy, Bullet Bill set their speed from the same flag; confirmed, 2019 build). The Enemy.sprite and the NSMB E_ sheets
// all have their art facing right. The flag keeps its last value while standing still. The Fire Piranha turns to
// Mario (FUN_0046be70 [C]); the other plants are never mirrored (inferred).
bool Enemy::flipX() const {
    return (kind_ != Kind::Piranha || (type_ == 3026 && piranhaDir_ == 0)) && faceLeft_;
}

// Original frame functions (Demo 2.1 / v5.22, confirmed): Goomba FUN_00464e90 / Goomba::vfunction223 @0055db10,
// Galoomba FUN_004943c0, Koopa FUN_00468ef0 / Turtle @00560240, RedKoopa FUN_00469f00, Buzzy FUN_00478710,
// Spiny FUN_00477cf0, Piranha / Muncher / Fire Piranha FUN_0046d050, Bullet Bill FUN_00479dc0 (= 0x55).
// Walk frames change every 16 ticks (Goomba) or 8 (the rest); kicked shells cycle base + (t % 12) / 3. The original's
// timer is the object's state timer; the global tick is used here (inferred: same rate, different phase).
int Enemy::frame(uint64_t tick) const {
    const int t = static_cast<int>(tick);
    const int step8 = (t >> 3) & 1, spin = (t % 12) / 3;
    switch (kind_) {
        case Kind::Goomba:
            // Galoomba walk 168,169; stunned (on its back, still): 170,171 by its timer % 60 / 30 (Demo 2.1 FUN_004943c0 [C];
            // that the vf 0x430 test there is "stunned" is [I]), drawn upside down (flipY). Before: the walk frames upside down.
            if (type_ == 3043) return state_ == State::Shell ? 170 + (shellAge_ % 60) / 30 : 168 + ((t & 31) >> 4);
            if (state_ == State::KnockedAway) return 0;
            return state_ == State::Squashed ? 2 : (t >> 4) & 1;           // 0,1 walk; 2 flat
        case Kind::GreenKoopa:
            if (state_ == State::Walk) return 5 + step8;                   // 5,6
            return state_ == State::ShellSliding ? 9 + spin : emptyShell_ ? 9 : 7;           // 7 shell; 9-12 kicked
        case Kind::RedKoopa:
            if (state_ == State::Walk) return 13 + step8;                  // 13,14
            return state_ == State::ShellSliding ? 17 + spin : emptyShell_ ? 17 : 15;         // 15 shell; 17-20 kicked
        case Kind::Buzzy:
            if (state_ == State::Walk) return 34 + step8;                  // 34,35
            return state_ == State::ShellSliding ? 37 + spin : 37;         // 37 shell; 37-40 kicked
        case Kind::Spiny:
            if (isShell()) return state_ == State::ShellSliding ? 23 + spin : 23;  // an empty Spiny shell, FUN_00477cf0 [C]
            if (tossed_) return 32 + (t % 12) / 6;                         // curled up while thrown (state 0x51) [C]
            return 21 + step8;                                             // 21,22
        case Kind::Piranha:
            if (type_ == 3020) return 51 + step8;                          // Muncher 51,52
            if (type_ == 3026) {                                           // Fire Piranha: 47,48 looking down, 49,50 up [C]
                const int base = lookDown_ ? 47 : 49;
                if (plant_.phase == PlantCycle::Phase::Stand && plant_.t >= 60 && plant_.t < 120) return base + (plant_.t < 90 ? 1 : 0);
                return base + step8;
            }
            return 45 + step8;                                             // 45,46
        case Kind::BulletBill:
            return homing_ ? kHomingFrame : 85;
    }
    return 0;
}

// Names the frame functions ask for in mode 2 (E_ sheets), confirmed from the same functions.
const char* Enemy::animation(bool& animated) const {
    animated = true;
    if (state_ == State::KnockedAway) return "Die";
    switch (kind_) {
        case Kind::Goomba: return state_ == State::Squashed ? "Stomped" : "Walk";
        case Kind::GreenKoopa: case Kind::RedKoopa: case Kind::Buzzy:
            if (state_ == State::Walk) return "Walk";
            animated = state_ == State::ShellSliding;  // resting shell: the animation's first frame only
            return "ShellSpin";
        case Kind::Spiny:
            if (!isShell()) return "Walk";
            animated = state_ == State::ShellSliding;
            return "ShellSpin";
        case Kind::Piranha:
            if (type_ != 3026) return "Idle";
            animated = !(plant_.phase == PlantCycle::Phase::Stand && plant_.t >= 60 && plant_.t < 120);  // holds still to spit [C ticks]
            return lookDown_ ? "LookDown" : "LookUp";
        case Kind::BulletBill: return homing_ ? "IdleRed" : "Idle";
    }
    return "Walk";
}

const char* Enemy::sheetKey(int type) {
    switch (type) {
        case 3001: return "E_Goomba";
        case 3043: return "E_Galoomba";
        case 3002: return "E_Koopa";
        case 3004: return "E_RedKoopa";
        case 3062: return "E_BlueKoopa";    // ours: numbers the original names and never draws (tools/packs/rom_creatures.py)
        case 3063: return "E_YellowKoopa";
        case 3017: return "E_BuzzyBeetle";
        case 3018: return "E_Spiny";
        // The rest of Demo 2.1's own table (type number -> sheet name, read beside 0xbd1 -> E_DryBone) [C]. A style without one of
        // these uses spareSheetKey().
        case 3003: return "E_PiranhaPlant";
        case 3051: return "E_AggressivePiranhaPlant";
        case 3084: return "E_JumpingPiranhaPlant";
        case 3060: return "E_Goombrat";
        case 3074: return "E_Goombud";
        case 3069: return "E_BanzaiBill";
        case 3080: return "E_Pokey";
        case 3083: return "E_Rex";
        case 3085: return "E_Eerie";
        case 3077: return "E_HeavyBoomerangBros";
        case 3078: return "E_HeavyFireBros";
        case 3079: return "E_HeavyIceBros";
        case kRedBill: return "E_RedBulletBill";
        case 3026: return "E_FirePiranhaPlant";
        case 3020: return "E_Muncher";
        case 3019: return "E_BulletBill";
        case 3054: return "E_IceBros";     // v7.8 classes (game/objects/IceBrothers, BallNChain, RotoDisc, Grinder)
        case 3056: return "E_BallNChain";
        case 3064: return "E_RotoDisc";
        case 3048: return "E_Grinder";
        case 3007: return "E_Podoboo";
        case 3008: return "E_Bowser";
        case 3082: return "E_DryBowser";
        case 3010: return "E_Blooper";
        case 3011: return "E_CheepCheep";
        case 3012: case 3014: return "E_RedCheepCheep";
        case 3015: return "E_HammerBros";
        case 3016: return "E_Lakitu";
        case 3021: return "E_ChainChomp";
        case 3022: return "E_Bobomb";
        case 3023: return "E_SledgeBros";
        case 3024: return "E_Thwomp";
        case 3025: return "E_DryBone";  // Demo 2.1 table: 0xbd1 -> L"E_DryBone" [C]; the style files are E_DryBone.sprite
        case 3029: return "E_BoomerangBros";
        case 3030: return "E_FireBros";
        case 3031: case 3076: return "E_CharginChuck";
        case 3032: return "E_BowserJunior";
        case 3033: return "E_Boo";
        case 3034: return "E_FishBone";
        case 3035: return "E_MontyMole";
        case 3036: return "E_RockyWrench";
        case 3039: return "E_Wiggler";
        case 3041: return "E_MagiKoopa";
        case 3042: return "E_BoomBoom";
        case 3044: return "E_Stretch";
        case 6024: return "E_Cannon";
        default: return nullptr;  // aliases 3005 / 3009 are not in the table: always Enemy.sprite
    }
}

const char* Enemy::spareSheetKey(int type) {
    switch (type) {
        case 3051: case 3084: return "E_PiranhaPlant";
        case 3012: case 3014: return "E_CheepCheep";
        case 3077: case 3078: case 3079: return "E_SledgeBros";
        default: return nullptr;
    }
}

bool Enemy::stomp(float marioX) {
    if (!stompable()) return false;
    magnetHeld_ = false;  // a stomp ends HeldByMagnet (2.1: the stomp sets a new state), wings-only stomps too
    switch (state_) {
        case State::Walk:
            if (propeller_ || winged_) {  // the wings come off; it walks on at +-0.5 from its facing, vy 0 (Enemy.h setWinged) [C]
                propeller_ = false;
                winged_ = false;
                vy_ = 0;
                vx_ = faceLeft_ ? -walkSpeed() : walkSpeed();
                hopFace_ = 0;
                return true;
            }
            if (type_ == 3991 && !angryCrab_) {
                angryCrab_ = true;
                faceLeft_ = !faceLeft_;
                vx_ = faceLeft_ ? -walkSpeed() : walkSpeed();
                return true;
            }
            if (galoomba()) { state_ = State::Shell; vx_ = 0; shellAge_ = 0; }
            else if (kind_ == Kind::Goomba) { state_ = State::Squashed; timer_ = kSquashTicks; vx_ = 0; stoppedTicks_ = 0; }
            else if (hasShell()) { state_ = State::Shell; vx_ = 0; }
            else knockAway(marioX);  // Bullet Bill drops away
            return true;
        case State::ShellSliding:
            state_ = State::Shell;
            vx_ = 0;
            return true;
        case State::Shell:
            if (galoomba()) return true;  // landing on a stunned Galoomba again: Mario bounces, it stays stunned (not checked in the original)
            kick(marioX);
            return true;
        default:
            return false;
    }
}

void Enemy::kick(float marioX) {
    state_ = State::ShellSliding;
    vx_ = (x_ >= marioX) ? kShellSpeed : -kShellSpeed;
    kickGrace_ = kKickGraceTicks;
}

void Enemy::releaseKick(bool right) {
    held_ = false;
    if (galoomba()) {  // still stunned: thrown at +-3.5, vy -2.0 (7.8 Galoomba::vfunction54 case 0x37 [C]; Demo 2.1 state 0x47 [T])
        galoombaKick(right);
        return;
    }
    state_ = State::ShellSliding;
    vx_ = right ? kShellSpeed : -kShellSpeed;  // 3.3 (DAT_007a22f0) [C]
    vy_ = -2.0f;                               // DAT_00790eb4 [C]
    kickGrace_ = 16;                           // the carrier's no-touch window +0xc = 0x10 [C value, role I]
}

void Enemy::iceThawToward(bool right, bool turnNow) {
    if (state_ == State::ShellSliding || state_ == State::Shell) {  // a moved shell thaws at rest (as releasePlace leaves it)
        if (state_ == State::ShellSliding && !galoomba()) shellAge_ = kCarryAfterStomp;
        state_ = State::Shell;
        thawVx_ = 0;
        if (turnNow) vx_ = 0;
        return;
    }
    float speed = std::fabs(turnNow ? vx_ : thawVx_);
    if (speed == 0 && state_ == State::Walk) speed = walkSpeed();
    thawVx_ = right ? speed : -speed;
    if (turnNow) {
        vx_ = thawVx_;
        faceLeft_ = !right;
    }
}

void Enemy::throwIce(bool right, bool up) {
    held_ = false;
    iceThrown_ = true;
    onGround_ = false;
    iceThawToward(right, false);
    if (up) {  // the shell's toss-up numbers (releaseUp) [I for the block]
        vx_ = right ? 1.0f : -1.0f;
        vy_ = -8.0f;
    } else {   // the shell's kick numbers (releaseKick) [I for the block]
        vx_ = right ? kShellSpeed : -kShellSpeed;
        vy_ = -2.0f;
    }
}

void Enemy::releaseUp(bool right) {
    held_ = false;
    state_ = State::Shell;
    vx_ = right ? 1.0f : -1.0f;  // DAT_00785d2c / DAT_00790eb0 [C]
    vy_ = -8.0f;                 // DAT_007a2304 [C]
    if (!galoomba()) shellAge_ = kCarryAfterStomp;  // can be caught again (ours); a Galoomba's stun clock goes on
}

void Enemy::releasePlace(float x, float feetY) {
    held_ = false;
    state_ = State::Shell;
    x_ = x;
    y_ = feetY;
    vx_ = vy_ = 0;
    if (!galoomba()) shellAge_ = kCarryAfterStomp;
}

void Enemy::knockAway(float fromX) {
    held_ = false;
    bubbled_ = false;  // a knocked-away enemy is out of any bubble (it would otherwise skip its tick and hang in the air)
    x_ = x();  // a sideways / ceiling plant pops from where it is drawn (x() / y() still read its direction here)
    y_ = y();
    state_ = State::KnockedAway;
    sink_ = 0;
    vy_ = kKnockUp;
    vx_ = (x_ >= fromX) ? 2.0f : -2.0f;  // kick-away speed 2.0 away from the source (DAT_007899f8 / DAT_00790eb4, confirmed)
    frozenTicks_ = 0;  // a frozen enemy that is kicked breaks free and falls away
    stoppedTicks_ = 0;  // so does one the Clock stopped (its death is never held)
}

void Enemy::tick(const CollisionFn& c, float stageGravity, float marioX, float marioY, const std::vector<SolidBox>* boxes,
                 const std::vector<OneWayFace>* faces) {
    boxes_ = boxes && !boxes->empty() ? boxes : nullptr;
    faces_ = faces && !faces->empty() ? faces : nullptr;
    if (state_ == State::Gone || !active_) return;
    if (frozenTicks_ > 0) {  // frozen: an ice block (Enemy.h freeze); it stands still unless thrown
        if (--frozenTicks_ == 0) {  // thaw: let go of the carrier, resume the original state (including resting/sliding shells)
            held_ = false;
            iceThrown_ = false;
            vx_ = thawVx_;
            vy_ = 0;
            return;
        }
        if (!iceThrown_ || held_) return;
        vy_ = std::min(vy_ + stageGravity, kMaxFall);
        const float before = vx_;
        moveX(c);
        wallBump_ = quietBump_ = false;
        if (vx_ != before) { iceBreak_ = true; iceBreakDir_ = before >= 0 ? 1 : -1; vx_ = 0; return; }  // hit a wall: the viewer breaks it [I]
        moveY(c);
        wallBump_ = quietBump_ = false;  // moveY's ceiling check is the shell's (its own height); the block's is below
        if (vy_ < 0) {      // flying up: the ice block's top stops at a solid ceiling (every state, the block's height)
            const float top = y_ - iceHeight();
            const int ty = static_cast<int>(std::floor(top / T));
            const int left = static_cast<int>(std::floor((x_ - iceHalfWidth()) / T));
            const int right = static_cast<int>(std::floor((x_ + iceHalfWidth() - 0.01f) / T));
            for (int tx = left; tx <= right; ++tx) {
                if (c(tx, ty) != TileCollision::Solid) continue;
                y_ = static_cast<float>((ty + 1) * T) + iceHeight();
                vy_ = 0;
                break;
            }
        }
        if (onGround_ && std::fabs(vx_) < kShellSpeed * 0.5f) { iceThrown_ = false; vx_ = 0; }  // a toss up lands and rests [I]
        if (y_ > levelBottom_ + 64) state_ = State::Gone;
        return;
    }
    // Clock item: a living enemy stands still (not an ice block). A dying one (squashed / knocked away) is never held:
    // it plays its death at once (Anthony's bug: killed enemies hung in place for the whole stop). Covers every kill path.
    if (state_ == State::Squashed || state_ == State::KnockedAway) stoppedTicks_ = 0;
    if (stoppedTicks_ > 0) { --stoppedTicks_; return; }
    if (magnetHeld_) {  // Magnet 6059 (Enemy.h holdByMagnet): hangs in place until its state changes
        if (state_ == magnetState_ && !held_) return;
        magnetHeld_ = false;
    }
    if (held_ || bubbled_) return;  // carried / in a bubble: the viewer places it every tick
    shellAge_ = state_ == State::Shell ? shellAge_ + 1 : 0;
    if (vx_ != 0) faceLeft_ = vx_ < 0;
    if (kickGrace_ > 0) --kickGrace_;
    if (galoomba() && state_ == State::Shell && shellAge_ >= kGaloombaStunTicks) {  // the stun is over: up and walking again
        state_ = State::Walk;
        vx_ = faceLeft_ ? -walkSpeed() : walkSpeed();
    }

    if (state_ == State::Squashed) {
        if (--timer_ <= 0) state_ = State::Gone;
        return;
    }
    if (liquidSink_ && state_ != State::KnockedAway) {  // sinking in lava / poison (sinkInLiquid)
        y_ += kLiquidSinkVy;
        if (c(static_cast<int>(std::floor(x_ / 16.0f)), static_cast<int>(std::floor((y_ - 1.0f) / 16.0f))) == TileCollision::Solid) {
            liquidSink_ = false;
            knockAway(x_);  // "Burnt" [C]: flipped, vy -3.0
            vx_ = 0;        // no attacker: no sideways push [C]
            return;
        }
        // Sunk out of the stage: counted as knocked away (a defeat for the clear conditions, as a burnt one is), then Gone.
        if (y_ > levelBottom_ + 64) { liquidSink_ = false; state_ = State::KnockedAway; vx_ = 0; vy_ = 0; }
        return;
    }
    if (state_ == State::KnockedAway) {  // falls through everything
        vy_ = std::min(vy_ + stageGravity, kMaxFall);
        x_ += vx_;
        y_ += vy_;
        if (y_ > levelBottom_ + 64) state_ = State::Gone;
        return;
    }

    if (kind_ == Kind::SpikeTop && state_ == State::Walk) {
        crawler_.tick(c); x_=crawler_.centerX(); y_=crawler_.feetY(); return;
    }
    if (kind_ == Kind::Piranha) {
        // GroundBody.h PlantCycle [C]. Mario's side gap counts for an upright plant only (FUN_0046c950).
        if (type_ == 3026) aimAt(marioX, marioY);
        const bool clear = piranhaDir_ != 0 || std::fabs(marioX - x_) > 25.0f;
        if (plant_.tick(type_ == 3026, inPipe_, clear)) spit(marioX, marioY);
        sink_ = plant_.down;
        if (!inPipe_ && piranhaDir_ == 0) {  // on the floor, or falling to it (state 9). One set into solid ground stays put.
            const auto k = c(static_cast<int>(std::floor(x_ / T)), static_cast<int>(std::floor((y_ - 1.0f) / T)));
            if (k != TileCollision::Solid) {
                feet_.move(c, boxes, x_, y_, x_, 7.0f, 16.0f, stageGravity, levelBottom_);
                if (feet_.gone) state_ = State::Gone;
            }
        }
        return;
    }
    if (homing_ && state_ == State::Walk) {  // FUN_004797f0 [C] (Enemy.h setHoming)
        if (marioX > -1e8f) {
            float diff = std::atan2(marioY - y_, marioX - x_) * 57.29578f - heading_;
            while (diff > 180.0f) diff -= 360.0f;
            while (diff <= -180.0f) diff += 360.0f;
            heading_ += std::clamp(diff, -kHomingTurn, kHomingTurn);
        }
        while (heading_ > 180.0f) heading_ -= 360.0f;   // kept in -180..180; atan2 and the picture both take that
        while (heading_ <= -180.0f) heading_ += 360.0f;
        vx_ = std::cos(heading_ * 0.01745329f) * kHomingSpeed;
        vy_ = std::sin(heading_ * 0.01745329f) * kHomingSpeed;
        if (std::fabs(vx_) > 0.01f) faceLeft_ = vx_ < 0;
        x_ += vx_;
        y_ += vy_;
        return;
    }
    if (kind_ == Kind::BulletBill && state_ == State::Walk) {  // straight flight, no gravity
        x_ += vx_;
        if (x_ < -64 || x_ > 1e6f) state_ = State::Gone;
        return;
    }

    if (kind_ == Kind::Spiny && state_ == State::Walk) {  // v5.22 Spiny: a spike burst every 160 ticks [C], SpinySpike.h
        if (spikeCountdown_ > 0) {
            if (--spikeCountdown_ == 30) { pendingBurst_ = spikeDiagonal_ ? 2 : 1; spikeDiagonal_ = !spikeDiagonal_; }
        } else if (age_ % 160 == 80) {
            spikeCountdown_ = 80;
        }
        ++age_;
    }
    if (tossed_ && (onGround_ || state_ != State::Walk)) {  // landed after a throw (Enemy.h toss)
        tossed_ = false;
        if (state_ == State::Walk) vx_ = faceLeft_ ? -walkSpeed() : walkSpeed();
    }
    if (state_ == State::Walk) {
        if (sinceTurn_ < 1000) ++sinceTurn_;
        if (boxedTicks_ > 0 && --boxedTicks_ == 0 && vx_ == 0) { vx_ = boxedVx_; sinceTurn_ = 0; }  // try the other way again
    }
    // Revival propeller patrol: two tiles above the placement point and
    // back in 144 ticks. Use the normal wall/floor response and check the
    // whole head for ceilings (walker moveY only checks rising shells).
    if (propeller()) {
        flightTicks_ = (flightTicks_ + 1) % 144;
        const float target = patrolY_ - T * (1.0f - std::cos(flightTicks_ * 0.0436332313f));
        vy_ = std::clamp(target - y_, -1.0f, 1.0f);
        moveX(c);
        if (vy_ < 0) {
            const int row = static_cast<int>(std::floor((y_ + vy_ - height()) / T));
            const int first = static_cast<int>(std::floor((x_ - halfWidth()) / T));
            for (int col = first; col * T < x_ + halfWidth(); ++col)
                if (c(col, row) == TileCollision::Solid) { vy_ = 0; break; }
        }
        moveY(c);
        if (vx_ != 0) faceLeft_ = vx_ < 0;
        return;
    }
    if (flying()) {  // winged Red Koopa: the patrol flight, velocity from the state clock (Enemy.h setWinged) [C FUN_004697f0]
        constexpr double kDeg = 3.14159265358979323846 / 180.0;  // 0xcb29bc = acos(-1) / 180
        const int t = flightTicks_;
        flightTicks_ = (flightTicks_ + 1) % 360;  // every term repeats each 360 ticks
        const auto s = [kDeg](int deg) { return static_cast<float>(std::sin(deg * kDeg)); };
        const float d = static_cast<float>(moveDistance_) * 0.5f * (s(t - 89) - s(t - 90));
        if (flyMode_ == 1) {
            vx_ = d;
            vy_ = 8.0f * (s(3 * (t - 29)) - s(3 * (t - 30)));  // DAT_00c32800 = 8.0
        } else {
            vx_ = 0;  // Vertical: vx is never set (the RedKoopa ctor leaves it 0; state 4 never ran) [C]
            vy_ = d;
        }
        x_ += vx_;
        y_ += vy_;
        onGround_ = false;
        if (y_ > levelBottom_ + 64) state_ = State::Gone;
        return;
    }
    if (winged_ && state_ == State::Walk && onGround_) {  // Paragoomba / Parakoopa / winged Buzzy, Spiny: a hop on each landing [C]
        if (hopFace_ != 0) {  // the big hop's facing, set at this landing (state 4 entry: vx +-0.5 from the facing flag) [C]
            vx_ = static_cast<float>(hopFace_) * walkSpeed();
            faceLeft_ = hopFace_ < 0;
            hopFace_ = 0;
        }
        if (kind_ == Kind::Goomba) {
            if (hopCount_ > 1) {
                vy_ = kParagoombaBigHop;
                hopCount_ = 0;
                hopFace_ = marioX <= x_ ? -1 : 1;  // +0xf0 = Mario x <= its x (1 = facing left) [C FUN_00463ca0]
            } else {
                vy_ = kParagoombaHop;
                ++hopCount_;
            }
        } else {
            vy_ = kParakoopaHop;
        }
        onGround_ = false;
    }
    if (state_ == State::Walk && onGround_ && kind_ == Kind::RedKoopa && !groundAhead(c)) vx_ = -vx_;  // red Koopas turn at ledges

    if (thrown_ && (state_ != State::Shell || !galoomba())) thrown_ = false;
    // A thrown Galoomba (Demo 2.1 state 0x47, traced): gravity x0.75 while |vx| > 1.0, falling at most 4.0.
    vy_ = std::min(vy_ + stageGravity * (thrown_ && std::fabs(vx_) > 1.0f ? 0.75f : 1.0f), kMaxFall);
    const float fallVy = vy_;
    moveX(c);
    moveY(c);
    if (thrown_ && onGround_) {
        // Its landing (Demo 2.1 Galoomba FUN_004938d0 [C]): while |vy| + |vx| > 0.25 it bounces, vy x -0.85, vx x 0.75 (traced vx
        // 3.5 -> 2.62 -> 1.97 -> 1.48 ...); then it rests, still stunned. Before, ours stopped it dead on the first touch down.
        if (std::fabs(fallVy) + std::fabs(vx_) > 0.25f) {
            vy_ = -0.85f * fallVy;
            vx_ *= 0.75f;
            onGround_ = vy_ >= 0.0f;
        } else {
            vy_ = 0;
            vx_ = 0;
            thrown_ = false;
        }
    }
    if (state_ == State::Shell && onGround_ && !thrown_) vx_ = 0;  // a shell thrown up stops where it lands (ours)
    if (y_ > levelBottom_ + 64) state_ = State::Gone;
}

bool Enemy::groundAhead(const CollisionFn& c) const {
    // Probe 4 px ahead of the centre: played side by side in Demo 2.1 (b55-enemies, 2026-12-07) a red Koopa walking right to a
    // pit edge turned with its sprite's right edge 276 (centre ~268.5, edge at 272), ours turned at 271 with the old 8 px probe [T].
    const float aheadX = x_ + (vx_ > 0 ? 4.0f : -4.0f);
    const int tx = static_cast<int>(std::floor(aheadX / T));
    const int ty = static_cast<int>(std::floor((y_ + 1) / T));
    if (c(tx, ty) != TileCollision::None) return true;
    if (boxes_)  // a crate's top under the probe is ground too (a red Koopa walks to a crate's edge and turns there)
        for (const SolidBox& b : *boxes_)
            if (aheadX >= b.l && aheadX < b.r && y_ + 1 > b.t && y_ + 1 < b.b) return true;
    return false;
}

bool walkerBodyAhead(const WalkerBody& w, const WalkerBody& o) {
    if (&w == &o || !o.bumpable) return false;
    const float top = w.feetY - w.height, oTop = o.feetY - o.height;
    const bool touching = std::fabs(o.x - w.x) < w.halfW + o.halfW && top < o.feetY && oTop < w.feetY;
    if (!touching || w.feetY - oTop < Enemy::kEnemyBumpDepth) return false;  // standing on it is not a bump [C 2.1 / 7.8]
    return w.vx < 0 ? o.x < w.x : w.vx > 0 ? w.x < o.x : false;
}

// Keep the direct scan for small groups. For crowded stages, skip inactive
// bodies and scan only neighbours close enough to overlap horizontally.
void decideWalkerTurns(std::vector<WalkerBody>& bodies, std::vector<size_t>& order) {
    if (bodies.size() < 32) {
        decideWalkerTurns(bodies);
        return;
    }
    order.clear();
    float widest = 0;
    for (size_t i = 0; i < bodies.size(); ++i) {
        WalkerBody& w = bodies[i];
        w.turn = false;
        if (!w.bumpable && !w.turns) continue;
        widest = std::max(widest, w.halfW);
        order.push_back(i);
    }
    std::sort(order.begin(), order.end(), [&](size_t a, size_t b) { return bodies[a].x < bodies[b].x; });
    for (size_t i = 0; i < order.size(); ++i) {
        WalkerBody& left = bodies[order[i]];
        for (size_t j = i + 1; j < order.size(); ++j) {
            WalkerBody& right = bodies[order[j]];
            if (right.x - left.x >= left.halfW + widest) break;
            if (left.turns && !left.turn && walkerBodyAhead(left, right)) left.turn = true;
            if (right.turns && !right.turn && walkerBodyAhead(right, left)) right.turn = true;
        }
    }
}

void decideWalkerTurns(std::vector<WalkerBody>& bodies) {
    for (WalkerBody& w : bodies) {
        w.turn = false;
        if (!w.turns) continue;
        for (const WalkerBody& o : bodies)
            if (walkerBodyAhead(w, o)) { w.turn = true; break; }
    }
}

bool Enemy::enemyAhead(const Enemy& o) const {
    if (&o == this || !o.bumpable()) return false;
    const WalkerBody w{x(), y(), halfWidth(), height(), vx_, true, true, false};
    const WalkerBody b{o.x(), o.y(), o.halfWidth(), o.height(), o.vx_, true, false, false};
    return walkerBodyAhead(w, b);
}

void turnWalkersOnEnemies(std::vector<Enemy>& enemies) {
    for (Enemy& e : enemies) {
        e.bumpTurn_ = false;
        if (!e.turnsOnEnemies()) continue;
        for (const Enemy& o : enemies)
            if (e.enemyAhead(o)) { e.bumpTurn_ = true; break; }
    }
    for (Enemy& e : enemies)
        if (e.bumpTurn_) { e.turnFromEnemy(); e.bumpTurn_ = false; }
}

void Enemy::moveX(const CollisionFn& c) {
    if (bumpQuiet_ > 0) --bumpQuiet_;
    x_ += vx_;
    const int top = static_cast<int>(std::floor((y_ - height()) / T));
    const int bottom = static_cast<int>(std::floor((y_ - 0.01f) / T));
    const float edge = vx_ > 0 ? x_ + halfWidth() - 0.01f : x_ - halfWidth();
    const int tx = static_cast<int>(std::floor(edge / T));
    for (int ty = top; ty <= bottom; ++ty)
        if (vx_ != 0 && c(tx, ty) == TileCollision::Solid) {
            // On a slope, the flat block at its top is a step, not a wall: walk onto it (as Player::stepOntoFlat; slopes are ours).
            if (ty == bottom && onSlope(c) && y_ - ty * T <= halfWidth() + std::fabs(vx_) + 2.0f && c(tx, ty - 1) != TileCollision::Solid) continue;
            x_ = vx_ > 0 ? tx * T - halfWidth() : (tx + 1) * T + halfWidth();
            wallTurn(tx, ty);
            return;
        }
    if (faces_ && vx_ != 0)  // a One-Way Wall met from its solid side; from the other side he goes through
        for (const OneWayFace& f : *faces_) {
            if (y_ <= f.t || y_ - height() >= f.b || f.stopsLeftward != (vx_ < 0)) continue;
            const float side = vx_ < 0 ? x_ - halfWidth() : x_ + halfWidth(), was = side - vx_;
            if (vx_ < 0 ? (was < f.x || side >= f.x) : (was > f.x || side <= f.x)) continue;
            x_ = vx_ < 0 ? f.x + halfWidth() : f.x - halfWidth();
            wallTurn(-1, -1);
            return;
        }
    // A crate's side is a wall too (TileCollision.h SolidBox) [C 2.1 crate FUN_00503db0]. Feet within kSolidBoxStep of its top:
    // moveY stands it on top instead. Pushed out on the side its centre is on; it turns only if it was walking into the crate
    // (a crate pushed against its back just shoves it along).
    if (!boxes_ || vx_ == 0) return;
    const float headY = y_ - height();
    for (const SolidBox& b : *boxes_) {
        if (y_ <= b.t + kSolidBoxStep || headY >= b.b) continue;
        if (x_ + halfWidth() <= b.l || x_ - halfWidth() >= b.r) continue;
        const bool fromLeft = x_ < (b.l + b.r) * 0.5f;
        x_ = fromLeft ? b.l - halfWidth() : b.r + halfWidth();
        if ((vx_ > 0) == fromLeft) wallTurn(-1, -1);  // no tile: a shell's bump plays "HitBlock" only (LevelViewer)
        return;
    }
}

void Enemy::wallTurn(int tx, int ty) {
    // Walkers and shells bounce off walls. The original turns on EVERY wall contact with no cool-down [C: 2019
    // EnemyObjectBase::vfunction54 @ 0x005d7e30 / vfunction55 @ 0x005d7d90 flip the speed and the facing flag; GameObjectBase::
    // vfunction23 / vfunction54 @ 0x004d0..., the latter pushes out to the wall edge +-6 px (13 px wide, int(13/2)): ~1-2 px of
    // slack in a 16 px gap]. So a walker in a one-block gap flips every 2-6 ticks there too. Ours (Anthony: "glitching like crazy"): the
    // second wall hit within kBoxedTurnTicks of the last turn means it is boxed in; it stands still facing the wall
    // instead of flipping its sprite every few ticks, and retries after kBoxedRetryTicks [I].
    if (state_ == State::Walk) {
        if (sinceTurn_ < kBoxedTurnTicks) { boxedVx_ = -vx_; vx_ = 0; boxedTicks_ = kBoxedRetryTicks; }
        else vx_ = -vx_;
        sinceTurn_ = 0;
    } else {
        vx_ = -vx_;
    }
    // One "HitBlock" per contact: a shell wedged in a narrow gap hits a wall every tick or two; it stays quiet
    // until 8 ticks pass with no hit (Revival rule).
    if (state_ == State::ShellSliding) {
        if (bumpQuiet_ == 0 || tx >= 0) { (bumpQuiet_ == 0 ? wallBump_ : quietBump_) = true; wallTx_ = tx; wallTy_ = ty; }
        bumpQuiet_ = 8;
    }
}

// Slopes (ours, no original build has them): the slope surface under the feet centre within 8 px of the feet.
bool Enemy::slopeSurface(const CollisionFn& c, float& surface) const {
    const int tx = static_cast<int>(std::floor(x_ / T));
    bool found = false;
    for (int ty = static_cast<int>(std::floor((y_ - 8) / T)); ty <= static_cast<int>(std::floor((y_ + 8) / T)); ++ty) {
        const TileCollision k = c(tx, ty);
        if (!isSlope(k)) continue;
        int l = 0, r = 0;
        slopeHeights(k, l, r);
        const float s = ty * T + l + (r - l) * ((x_ - tx * T) / T);
        if (std::fabs(s - y_) > 8.0f) continue;
        if (!found || s < surface) { surface = s; found = true; }
    }
    return found;
}

bool Enemy::onSlope(const CollisionFn& c) const {
    float s = 0;
    return slopeSurface(c, s);
}

void Enemy::moveY(const CollisionFn& c) {
    const float prevY = y_;
    const bool wasGround = onGround_;
    y_ += vy_;
    onGround_ = false;
    if (vy_ < 0) {
        if (state_ == State::Shell || state_ == State::ShellSliding) {
            const int tx = static_cast<int>(std::floor(x_ / T));
            const int ty = static_cast<int>(std::floor((y_ - height()) / T));
            if (c(tx, ty) == TileCollision::Solid) {
                y_ = static_cast<float>((ty + 1) * T) + height();
                vy_ = 0;
                wallBump_ = true;
                wallTx_ = tx;
                wallTy_ = ty;
            }
        }
        if (boxes_)  // rising into a crate's underside (a hopping Paragoomba): the head stops there
            for (const SolidBox& b : *boxes_)
                if (x_ + halfWidth() > b.l && x_ - halfWidth() < b.r && prevY - height() >= b.b - 0.01f && y_ - height() < b.b) {
                    y_ = b.b + height();
                    vy_ = 0;
                    break;
                }
        return;
    }
    // Standing on / landing on a crate (TileCollision.h SolidBox): feet that were no more than kSolidBoxStep below its top a
    // tick ago and are at or under it now (the crate may have risen in water or fallen under the walker this tick).
    if (boxes_)
        for (const SolidBox& b : *boxes_)
            if (x_ + halfWidth() > b.l && x_ - halfWidth() < b.r && prevY <= b.t + kSolidBoxStep && y_ >= b.t) {
                y_ = b.t;
                vy_ = 0;
                onGround_ = true;
                return;
            }
    // Walkers follow a slope's surface instead of walking through it or sinking into it (ours; before, slope tiles were
    // air to enemies, so a Koopa walked straight through a rising slope).
    float s = 0;
    if (slopeSurface(c, s) && (wasGround || y_ >= s) && y_ >= s - 8.0f) {
        y_ = s;
        vy_ = 0;
        onGround_ = true;
        return;
    }
    const int left = static_cast<int>(std::floor((x_ - halfWidth()) / T));
    const int right = static_cast<int>(std::floor((x_ + halfWidth() - 0.01f) / T));
    const int ty = static_cast<int>(std::floor(y_ / T));
    for (int tx = left; tx <= right; ++tx) {
        const TileCollision k = c(tx, ty);
        if (k == TileCollision::Solid || (k == TileCollision::SemiSolid && prevY <= ty * T + 0.01f)) {
            y_ = static_cast<float>(ty * T);
            vy_ = 0;
            onGround_ = true;
            return;
        }
    }
}

}  // namespace mvr
