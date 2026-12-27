#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <functional>
#include <vector>
#include "game/objects/GroundBody.h"

namespace mvr {

// The 2019 / v7.8 Yoshi art: the style's Vehicle.sprite (no animation names) holds Yoshi as two parts, a body and a
// head drawn on top at an offset (v7.8 Yoshi::vfunction48 @005aaa90 draws FUN_005a7c50's body frame, then FUN_005a7f70's
// head frame at FUN_005a8220's offset) [C]. Frames of that sheet: 0 Lakitu's cloud, 1-2 the egg, 3-6 the hatchling,
// 7-13 bodies, 14-24 heads (every 2019 sheet and Demo 2.1's share this layout; checked 2026-12-02).
//   body   ridden: stand 8, walk 9 / 10 / 8 by the walk counter % 3, jump 12, fall 9, crouch 7; riderless stand 7,
//          walk 9 / 10 / 8 by (tick % 6) / 2
//   head   14; riderless idle blinks 14 / 16 every 12 ticks; walking riderless 15; in the air ridden 15; mouth full 18
//          (+0xf8 > 0); 19 in states 0x29 / 0x2b, used here for the tongue out [I]
//   offset from Yoshi's feet: (6, -16); body 7 / 13 -> -12 (-7 crouched), 9 -> -14, 10 -> -15, 11 -> (8, -8);
//          head 19 -> (7, -14); mirrored when he faces left
struct YoshiParts {
    int body = 8, head = 14;
    int hx = 6, hy = -16;
};
enum class YoshiPose { Idle, Walk, Jump, Fall, Crouch };
inline YoshiParts yoshiParts(YoshiPose pose, bool ridden, int tick, int walkStep, bool mouthFull, bool tongue) {
    YoshiParts p;
    static constexpr int kWalk[3] = {9, 10, 8};
    switch (pose) {
        case YoshiPose::Idle: p.body = ridden ? 8 : 7; break;
        case YoshiPose::Walk: p.body = kWalk[ridden ? walkStep % 3 : (tick % 6) / 2]; break;
        case YoshiPose::Jump: p.body = 12; break;
        case YoshiPose::Fall: p.body = 9; break;
        case YoshiPose::Crouch: p.body = 7; break;
    }
    if (pose == YoshiPose::Idle && !ridden) p.head = tick % 24 < 12 ? 14 : 16;
    else if (pose == YoshiPose::Walk) p.head = ridden ? 14 : 15;
    else if (pose == YoshiPose::Jump || pose == YoshiPose::Fall) p.head = ridden ? 15 : 14;
    if (mouthFull) p.head = 18;
    if (tongue) p.head = 19;
    switch (p.body) {
        case 7: case 13: p.hy = pose == YoshiPose::Crouch ? -7 : -12; break;
        case 9: p.hy = -14; break;
        case 10: p.hy = -15; break;
        case 11: p.hx = 8; p.hy = -8; break;
        default: break;
    }
    if (p.head == 19) { p.hx = 7; p.hy = -14; }
    return p;
}

// 8001 Yoshi / 8005 Red Yoshi / 8006 Yellow Yoshi / 8007 Blue Yoshi: mountable dinosaur companion.
// Original: class Yoshi, ctor FUN_005ace40 @ 0x005ace40 (v5.22), shared by 8001/8005/8006/8007 (vftable 0x007da3bc);
// YoshiTongue ctor @ 0x005b9780; YoshiFire is a separate class; YoshiEgg hatches 8001 via FUN_0048c4d0(x, y, 0x1f41, 0).
// (The old addresses 0x00668a00 / 0x00669420 / 0x00669b10 in this header do not exist in the decomp; docs/object_index.md
// "8001 Yoshi (vehicle)" has the real ones.)
// Rules from the Demo 2.1 decomp (MarioDemo21 _global.c = D:, spec with every address in the shared notes
// yoshi_decomp_spec.md, 2026-12-02); [C] unless marked:
//   Mount       ControllableObject::TryBoardVehicle FUN_00563290 (D:261972): Mario falling, feet in the UPPER half of
//               Yoshi's 16 x 16 box, x inside it; Yoshi hatched, adult, riderless. Sound "YoshiRide", Mario takes Yoshi's
//               facing. No button.
//   Riding      FUN_00506a40: rider x = Yoshi x -1 (facing right) / +1, rider y = Yoshi y - 13 (-8 crouching or tongue
//               out; -12 on walk / fall frames, not kept here). The collision body is Yoshi + rider: 12 x 28 (24
//               crouched) (FUN_0050bbd0; v7.8 Yoshi.c:303-331 agrees). Here Mario stays the moving body and takes that box.
//   Tongue      Run pressed (button 5), empty mouth, no tongue out: object 0xfa4 at x +-19, y - 10; +4 px a tick for 8
//               ticks (max 32), holds to tick 12, -4 a tick from 13, gone at tick 21 (FUN_004532f0). Attack pose 22 ticks.
//               Catches the first catchable thing (vtable +0x418: every enemy kind here; PiranhaPlant / JumpingPiranhaPlant
//               FUN_0046cd50 says yes for every plant but 0xbcc = 3020 Muncher; all items). The caught thing rides the tip
//               back (x +-(length + 4), y + 4) and is destroyed at tick 0x15 (FUN_004532f0).
//               At tick 21: Koopa / Red Koopa / Spiny / Buzzy (and Podoboo, Dry Bones, hostile fireballs) stay in the
//               mouth for 0x16a = 362 ticks, then are swallowed; anything else is swallowed at once ("YoshiSwallow",
//               20-tick cooldown) (FUN_005087a0, FUN_00508980, FUN_00506110). Tongue hit box: not found ([I] 4 px).
//   Spit        Run with a full mouth: the held thing comes out at x +-19, y - 10, state 0x69 (0x6a with Down held);
//               "YoshiSpit", pose 12 ticks (FUN_005091f0). What 0x69 / 0x6a do to an enemy: not found ([I] a kicked /
//               placed shell).
//   Fireball    Mario's fireball is gated off while riding Yoshi (FUN_005d5170: vehicle kind 0x37), so Run is the tongue.
//   Colours     8005-8007 share Yoshi's vtable; only the type id is tested. Sheets V_Yoshi / V_YoshiRed / V_YoshiYellow /
//               V_YoshiBlue, same animation names. Red: a held 3000-4999 thing is spat as YoshiFire 0xfa5, three of
//               them when the rider is Fire Mario. Yellow: landing while holding an enemy sends two shock waves 0x178b
//               (+-2 px a tick) and shakes the camera 24 ticks (FUN_00509e10). Blue: jumping while holding an enemy
//               flutters (state 0x58: vy + 1.5 clamped to -1.5, then 0.1 / max 4 for 12 ticks, 0.25 / max 2 after;
//               Jump again after 12 restarts it; ends when the mouth empties) (FUN_00505ca0 / FUN_005072e0).
//   Dismount    Up held + Jump pressed (controller option 1; option 0 is a button 8 we do not have): Mario jumps off
//               with Yoshi's speed, Yoshi stays and can be ridden again (FUN_005e0890 / FUN_005e8540).
//   Hurt        a hit while riding: Mario takes no damage, Yoshi drops him and runs off (state 4: at least 1 px a tick in
//               his facing), "YoshiDamaged", timer 60; he is not destroyed (FUN_005e5d30 / FUN_00506c70).
//   Knocked     msg 0x37: x-speed +-3.0, y-speed -2.0, plays "Kicked" (v5.22 Yoshi.c:515).
class YoshiVehicle {
public:
    enum class Color { Green = 8001, Red = 8005, Yellow = 8006, Blue = 8007 };

    static constexpr float kHalfWidth = 8.0f, kHeight = 16.0f;                       // 16 x 16 riderless [C]
    static constexpr float kRideHeight = 28.0f, kRideCrouch = 24.0f, kRideWidth = 12.0f;  // with a rider [C]
    static constexpr float kRiderLift = 13.0f, kRiderLiftLow = 8.0f;                 // rider y = Yoshi y - 13 / - 8 [C]
    static constexpr float kTongueSpeed = 4.0f, kTongueMax = 32.0f;                  // [C]
    static constexpr float kTongueX = 19.0f, kTongueY = 10.0f, kTongueReach = 4.0f;  // spawn [C]; catch box [I]
    static constexpr int kTongueOut = 8, kTongueBack = 13, kTongueEnd = 21;          // ticks [C]
    static constexpr int kMouthTicks = 0x16a, kSwallowCooldown = 20;                 // [C]
    static constexpr int kTonguePose = 22, kSpitPose = 12;                           // attack pose ticks [C]
    static constexpr float kKnockVx = 3.0f, kKnockVy = -2.0f;                        // msg 0x37 [C]
    static constexpr float kRunVx = 1.0f;                                            // state 4 riderless [C]
    static constexpr float kFlutterKick = 1.5f, kFlutterStart = -1.5f;               // state 0x58 entry [C]
    static constexpr int kFlutterEarly = 12;                                         // [C]
    static constexpr float kFlutterAccel1 = 0.1f, kFlutterMax1 = 4.0f, kFlutterAccel2 = 0.25f, kFlutterMax2 = 2.0f;  // [C]
    static constexpr float kShockSpeed = 2.0f;                                       // shock waves 0x178b [C]
    static constexpr int kShockShake = 24;                                           // camera shake ticks [C]
    static constexpr float kOutMargin = 64.0f;                                       // below the stage this far: gone [I]

    // Solid ground test in tile coordinates (null: only floorY stops the fall).
    using SolidFn = std::function<bool(int tx, int ty)>;

    YoshiVehicle(float x, float y, Color color = Color::Green)
        : x_(x), y_(y), color_(color) {}

    float x() const { return x_; }
    float y() const { return y_; }  // feet
    void setPosition(float x, float y) { x_ = x; y_ = y; }  // a crate lets it out (LevelViewer::releaseCrate)
    float vx() const { return vx_; }
    float vy() const { return vy_; }
    int facing() const { return facing_; }
    Color color() const { return color_; }
    bool mounted() const { return mounted_; }
    bool runaway() const { return runaway_; }
    bool gone() const { return gone_; }
    bool tongueOut() const { return tongueTick_ >= 0; }
    bool tongueCatching() const { return tongueTick_ >= 0 && caught_ == 0; }  // the tip can still catch
    float tongueLength() const { return tongueLen_; }
    float tongueTipX() const { return x_ + facing_ * (kTongueX + tongueLen_); }
    float tongueTipY() const { return y_ - kTongueY; }
    bool hasMouthItem() const { return mouthItem_ != 0; }
    int mouthItem() const { return mouthItem_; }
    int mouthKind() const { return mouthKind_; }
    int mouthTimer() const { return mouthTimer_; }
    bool attackPose() const { return attackPose_ > 0; }
    int attackPoseTicks() const { return attackPose_; }  // ticks left (22 tongue / 12 spit); the rider's RideCommand runs on 0x16 - this
    bool tongueHolding() const { return tongueTick_ >= 0 && caught_ != 0; }  // something rides the tip back
    // The tongue object's own point (spawned at x +-19, y - 10 and kept there, v7.8 YoshiTongue::vfunction44 [C]); the drawn
    // pieces and the caught thing hang off it.
    float tongueBaseX() const { return x_ + facing_ * kTongueX; }
    float tongueBaseY() const { return y_ - kTongueY; }
    // Animation-name suffix while something is in the mouth or was just swallowed (Demo FUN_0050aa70, D:192100-192345 [C]):
    // mouth timer > 0 -> "Swallow1" (flickering 1 / 3 with 72 ticks or fewer left); swallow cooldown (20 ticks) -> Swallow2..6;
    // the cooldown wins. "" = none ("Walk" + this = "WalkSwallow3" in V_Yoshi.sprite).
    const char* swallowSuffix() const {
        const char* s = "";
        if (mouthItem_ != 0 && mouthTimer_ > 0) s = mouthTimer_ < 0x48 ? ((mouthTimer_ & 15) > 7 ? "Swallow1" : "Swallow3") : "Swallow1";
        if (cooldown_ > 0) s = cooldown_ >= 13 ? "Swallow2" : cooldown_ >= 10 ? "Swallow3" : cooldown_ >= 7 ? "Swallow4" : cooldown_ >= 4 ? "Swallow5" : "Swallow6";
        return s;
    }
    bool fluttering() const { return flutterTick_ >= 0; }
    // Rider y = Yoshi y - this (FUN_00506a40): 8 while crouching or with the tongue out, else 13.
    float riderLift(bool crouching) const { return crouching || tongueOut() ? kRiderLiftLow : kRiderLift; }

    // Baby Yoshi ("IsBaby", Mario78 Yoshi.c property table [C]): cannot be ridden (Yoshi::vfunction194 returns false for a baby [C]),
    // drawn as ONE frame of the Vehicle sheet (Yoshi::vfunction238 [C]: 3 / 5 every 12 ticks, 5 eating), box 12 x 16 (vfunction248 [C]).
    // Its own walk (vfunction64: speeds up, stops at a limit) is not built: it stands / moves like a riderless Yoshi [guess].
    bool baby() const { return baby_; }
    void setBaby(bool b) { baby_ = b; }

    // "Hatched" (default false): a placed Yoshi starts as an egg and hatches once he is on screen (Demo 2.1 FUN_00506290 [C]). His
    // clock: 8 ticks a whole egg, to 28 a cracking one, then the shell flies off ("YoshiEggBreak") and he is a baby to 44, crouches
    // to 80 and can be ridden from there on; a Baby Yoshi is done at 36. Nobody can get on before.
    static constexpr int kCrackAt = 8, kShellAt = 28, kGrowAt = 44, kGrownAt = 80, kBabyGrownAt = 36;
    void startAsEgg() { hatch_ = 0; }
    bool hatching() const { return hatch_ >= 0; }
    int hatchTicks() const { return hatch_; }
    bool tickHatch() {  // true on the tick the shell breaks
        if (hatch_ < 0) return false;
        const bool shell = hatch_ == kShellAt;
        if (hatch_ >= (baby_ ? kBabyGrownAt : kGrownAt)) hatch_ = -1;
        else ++hatch_;
        return shell;
    }

    // TryBoardVehicle geometry: Mario (feet mx, my) falling, feet in the upper half of the box, x inside it.
    bool canMount(float mx, float my, float mvy) const {
        const float top = y_ - kHeight;
        return !baby_ && !hatching() && !mounted_ && !gone_ && remount_ == 0 && mvy > 0 && mx >= x_ - kHalfWidth && mx <= x_ + kHalfWidth &&
               my >= top && my - top < kHeight * 0.5f;
    }

    void mount() { mounted_ = true; runaway_ = false; vx_ = vy_ = 0; }
    // Up + Jump: Mario jumps off; Yoshi stays and can be ridden again. The short wait before a remount is ours [I].
    void dismount() {
        mounted_ = false;
        vx_ = vy_ = 0;
        flutterTick_ = -1;
        remount_ = 30;
    }

    // A hit while riding (FUN_00506c70): Mario is dropped unharmed, Yoshi runs off at state 4 in his facing.
    void hurtRunOff() {
        mounted_ = false;
        runaway_ = true;
        flutterTick_ = -1;
        vx_ = facing_ * kRunVx;
        vy_ = 0.0f;
        remount_ = 30;  // [I] as dismount
    }
    // msg 0x37 (kicked): flung with the confirmed knock numbers.
    void knock(bool faceLeft) {
        mounted_ = false;
        vx_ = faceLeft ? -kKnockVx : kKnockVx;
        vy_ = kKnockVy;
        facing_ = faceLeft ? -1 : 1;
    }

    // Run with an empty mouth: the tongue (none already out, not in the swallow cooldown).
    bool startTongue() {
        if (tongueTick_ >= 0 || mouthItem_ != 0 || cooldown_ > 0) return false;
        tongueTick_ = 0;
        tongueLen_ = 0.0f;
        caught_ = 0;
        attackPose_ = kTonguePose;
        return true;
    }
    // The tip caught something (`type` its id, `kind` the caller's own kind number). `hold`: it stays in the mouth.
    void catchWithTongue(int type, int kind, bool hold) {
        if (!tongueCatching()) return;
        caught_ = type ? type : -1;
        caughtKind_ = kind;
        caughtHold_ = hold;
    }
    // Run with a full mouth: what comes out (0 = nothing).
    int spit() {
        const int id = mouthItem_;
        if (id) { mouthItem_ = 0; mouthTimer_ = 0; attackPose_ = kSpitPose; flutterTick_ = -1; }
        return id;
    }
    // True once after something was swallowed (sound "YoshiSwallow").
    bool takeSwallow() { const bool s = swallowed_; swallowed_ = false; return s; }

    // Colours (type id tests in the Demo; same vtable).
    static bool isEnemyType(int t) { return t >= 3000 && t <= 3999; }
    static bool isFireType(int t) { return t == 0xbbc || t == 0xbbd || t == 0xbbf || t == 0xfa1 || t == 0xfa2; }
    // Spat as YoshiFire 0xfa5: Red with any 3000-4999 thing, every colour with a fire thing.
    bool spitsFire(int held) const { return isFireType(held) || (color_ == Color::Red && held >= 3000 && held <= 4999); }
    static int fireCount(bool riderIsFire) { return riderIsFire ? 3 : 1; }
    // Yellow: landing while holding an enemy sends the shock waves.
    bool shocksOnLanding() const { return color_ == Color::Yellow && isEnemyType(mouthItem_); }
    // Blue: jumping (or Jump again after 12 ticks) while holding an enemy flutters.
    bool canFlutter() const { return color_ == Color::Blue && isEnemyType(mouthItem_); }
    // State 0x58 entry: the vertical speed to take now.
    float startFlutter(float vy) {
        if (!canFlutter()) return vy;
        if (vy > -4.0f) vy += kFlutterKick;
        if (vy > 0.0f) vy = kFlutterStart;
        flutterTick_ = 0;
        flutterVy_ = vy;
        return vy;
    }
    bool flutterRestartable() const { return flutterTick_ >= kFlutterEarly; }
    // State 0x58 tick: the vertical speed for this tick; ends on the ground or when the mouth empties.
    float flutterStep(bool onGround) {
        if (onGround || !canFlutter()) { flutterTick_ = -1; return flutterVy_; }
        const bool early = flutterTick_ < kFlutterEarly;
        ++flutterTick_;
        flutterVy_ = std::min(flutterVy_ + (early ? kFlutterAccel1 : kFlutterAccel2), early ? kFlutterMax1 : kFlutterMax2);
        return flutterVy_;
    }

    void setMouthItem(int id, int kind = 0) { mouthItem_ = id; mouthKind_ = kind; mouthTimer_ = id ? kMouthTicks : 0; }

    void tick(float gravity, float floorY, const SolidFn& solid = nullptr) {
        if (cooldown_ > 0) --cooldown_;
        if (remount_ > 0) --remount_;
        if (attackPose_ > 0) --attackPose_;
        if (tongueTick_ >= 0) {  // FUN_004532f0
            const int t = tongueTick_++;
            if (t < kTongueOut && caught_ == 0) tongueLen_ = std::min(tongueLen_ + kTongueSpeed, kTongueMax);
            else if (t >= kTongueBack) tongueLen_ = std::max(0.0f, tongueLen_ - kTongueSpeed);
            if (tongueTick_ > kTongueEnd) {  // tick 21: eat what was caught
                if (caught_ != 0) {
                    if (caughtHold_) setMouthItem(caught_, caughtKind_);
                    else { swallowed_ = true; cooldown_ = kSwallowCooldown; }
                }
                caught_ = 0;
                tongueTick_ = -1;
                tongueLen_ = 0.0f;
            }
        }
        if (mouthItem_ != 0 && mouthTimer_ > 0 && --mouthTimer_ == 0) {  // held too long: swallowed (FUN_00506110)
            mouthItem_ = 0;
            swallowed_ = true;
            cooldown_ = kSwallowCooldown;
        }
        if (mounted_) return;
        if (gone_) return;
        if (runaway_) vx_ = facing_ * std::max(std::fabs(vx_), kRunVx);  // state 4 riderless [C]

        if (runaway_ && solid && vx_ != 0) {  // a wall turns the running Yoshi round [I]
            const float front = x_ + vx_ + (vx_ > 0 ? kHalfWidth : -kHalfWidth);
            if (solid(static_cast<int>(std::floor(front / 16.0f)), static_cast<int>(std::floor((y_ - 8.0f) / 16.0f)))) {
                facing_ = -facing_;
                vx_ = -vx_;
            }
        }
        x_ += vx_;
        if (vx_ != 0) facing_ = vx_ < 0 ? -1 : 1;
        const float prev = y_;
        vy_ = std::min(vy_ + gravity, 4.0f);
        y_ += vy_;
        if (solid && vy_ >= 0) {
            const int tx = static_cast<int>(std::floor(x_ / 16.0f)), ty = static_cast<int>(std::floor(y_ / 16.0f));
            if (solid(tx, ty) && prev <= ty * 16.0f + 1.0f) { y_ = ty * 16.0f; vy_ = 0.0f; }
        }
        // No floor at the stage's bottom edge (an invisible floor there made Yoshi walk on air over a pit): a riderless Yoshi
        // that falls out of the stage is gone, as an enemy is (Enemy::tick levelBottom + 64) [I: the original destroys objects
        // that leave the stage; the exact margin is not decoded].
        if (y_ > floorY + kOutMargin) gone_ = true;
    }

    // Ridden: Mario (feet rx, ry) is the moving body; Yoshi is 1 px ahead of him (rider x = Yoshi x -1 facing right,
    // FUN_00506a40 [C]), feet on Mario's feet (the 28-high body's bottom), facing Mario's way.
    void syncRider(float rx, float ry, int facing = 0) {
        if (!mounted_) return;
        if (facing) facing_ = facing < 0 ? -1 : 1;
        x_ = rx + static_cast<float>(facing_);
        y_ = ry;
    }

private:
    float x_ = 0;
    float y_ = 0;
    float vx_ = 0;
    float vy_ = 0;
    Color color_ = Color::Green;
    bool baby_ = false;
    bool mounted_ = false;
    bool runaway_ = false;
    bool gone_ = false;
    int facing_ = 1;
    int tongueTick_ = -1;        // ticks since the tongue came out, -1 = no tongue
    float tongueLen_ = 0.0f;
    int caught_ = 0, caughtKind_ = 0;
    bool caughtHold_ = false;
    int mouthItem_ = 0, mouthKind_ = 0, mouthTimer_ = 0;
    bool swallowed_ = false;
    int cooldown_ = 0;           // swallow cooldown (no new tongue)
    int remount_ = 0;
    int attackPose_ = 0;
    int flutterTick_ = -1;
    float flutterVy_ = 0.0f;
    int hatch_ = -1;             // ticks since the egg came on screen, -1 = grown (or never an egg)
};

// 8004 Shoe (Goomba's Shoe / Kuribo's Shoe): hopping boot vehicle immune to spikes and munchers.
// Original: GoombaShoe (v7.8 class name; Vehicle case 8004 / 0x1f44).
// ctor @ 0x00665120, hop @ 0x00665480.
// Riding rules are [guess] (the 2019 mount / hop code is not recovered; see docs/object_index.md "B7 wearables").
class GoombaShoe {
public:
    static constexpr float kHalfWidth = 8.0f;     // [guess]
    static constexpr float kHeight = 16.0f;       // [guess] foot line sits this far above the shoe's feet
    static constexpr int kHopInterval = 10;       // [confirmed] Demo 2.1 FUN_0050ea10: a hop when the walk's age % 10 == 9
    static constexpr float kHopVy = -2.5f;        // [confirmed] DAT_00c32a30
    static constexpr int kDismountCooldown = 30;  // [guess] so the hop does not land straight back in it

    // Level keys, v5.22 GoombaShoe::vfunction2 (GoombaShoe.c:107-114): "PowerUp" -> +0x60, "Winged" -> +0x61, "ShoeType" -> +0x180 [C].
    // ShoeType choices (editor table PTR 0x00877074): 0 "Goomba's Shoe", 1 "Stiletto" [C]. No reader of +0x180 was found in
    // v5.22 or v7.8 GoombaShoe / VehicleObjectBase, so the Stiletto is kept but rides like the Goomba's Shoe (not found).
    enum class Type { Goomba = 0, Stiletto = 1 };
    // Ridden tick, GoombaShoe::vfunction60 (GoombaShoe.c:945-962) [C]:
    //   Winged:  falling at vy >= 1.5 (DAT_00790e8c) with Jump held (key 4) -> state 0x46, whose entry sets vy = 1.0
    //            (DAT_00785d2c, GoombaShoe.c:804): held Jump turns the fall into a slow flutter [C numbers, meaning I].
    //   PowerUp: Down pressed (key 3) -> state 0xe, entry vx = 0, vy = -3.0 (DAT_007917dc, GoombaShoe.c:800) [C numbers];
    //            a straight-up leap [I]. Keys: 0 / 1 left / right (AutoWalk), 4 Jump (NoJump), 5 Run (AutoAccel) [C]; so 2 / 3 =
    //            Up / Down [I]. Run + Down still gets out of the shoe (ours).
    static constexpr float kFlutterFrom = 1.5f, kFlutterVy = 1.0f;
    static constexpr float kPowerLeapVy = -3.0f;

    GoombaShoe(float x, float y, Type type = Type::Goomba, bool winged = false, bool powerUp = false)
        : x_(x), y_(y), type_(type), winged_(winged), powerUp_(powerUp) {}

    float x() const { return x_; }
    float y() const { return y_; }
    // Falls to the floor when nothing is under it (GroundBody.h FallingFeet) [C].
    template <typename CollisionFn>
    void fall(const CollisionFn& at, const std::vector<SolidBox>* boxes, float gravity, float levelBottom) {
        if (carriable()) feet_.move(at, boxes, x_, y_, x_, 7.0f, 15.0f, gravity, levelBottom);
    }
    float halfWidth() const { return 7.0f; }
    bool carriable() const { return !mounted_ && !feet_.gone; }
    void carry(float dx, float feetY) { x_ += dx; y_ = feetY; feet_.carried(); }
    void setPosition(float x, float y) { x_ = x; y_ = y; }  // a crate lets it out (LevelViewer::releaseCrate)
    Type type() const { return type_; }
    bool winged() const { return winged_; }
    bool powerUp() const { return powerUp_; }
    // The flutter: the rider's new vertical speed, or vy unchanged.
    float flutter(float vy, bool onGround, bool jumpHeld) const {
        return mounted_ && winged_ && !onGround && jumpHeld && vy >= kFlutterFrom ? kFlutterVy : vy;
    }
    bool mounted() const { return mounted_; }
    bool spikeImmune() const { return mounted_; }  // [guess] spike blocks (tile 66) do not hurt a shoe rider

    // Mario (feet at mx, my, vertical speed mvy) lands on the shoe from above.
    bool canMount(float mx, float my, float mvy) const {
        return !mounted_ && cooldown_ == 0 && mvy > 0 &&
               std::fabs(mx - x_) < kHalfWidth + 6.0f && my > y_ - kHeight && my < y_ - kHeight + 10.0f;
    }

    void mount() { mounted_ = true; hopTicks_ = 0; }  // a hit only knocks the rider off, the shoe stays [C]: dismount()
    void dismount() { mounted_ = false; cooldown_ = kDismountCooldown; }

    void tick() { if (cooldown_ > 0) --cooldown_; }

    // True on the tick the rider should hop: every 10th tick of walking on the ground; standing still he does not hop [C].
    bool hopDue(bool onGround, bool walking) {
        if (!mounted_ || !onGround || !walking) { hopTicks_ = 0; return false; }
        if (++hopTicks_ < kHopInterval) return false;
        hopTicks_ = 0;
        return true;
    }

    void syncRider(float rx, float ry) {
        if (mounted_) { x_ = rx; y_ = ry; }
    }

private:
    float x_ = 0;
    float y_ = 0;
    Type type_ = Type::Goomba;
    bool winged_ = false, powerUp_ = false;
    bool mounted_ = false;
    int cooldown_ = 0;
    int hopTicks_ = 0;
    FallingFeet feet_;
};

// 8003 Clown Car (Junior Clown Car): aerial propeller vehicle.
// Original: ClownCar (v7.8 class name; Vehicle case 8003 / 0x1f43).
// ctor @ 0x00663d00, flight @ 0x00664110.
// Up is the original's key; Jump rises too (ours).
class ClownCar {
public:
    static constexpr float kHalfWidth = 16.0f;    // [confirmed] a 32 x 32 body
    static constexpr float kHeight = 32.0f;
    static constexpr float kSeat = 20.0f;         // [guess] foot line of a landing Mario sits this far above the car's feet
    // Where a rider's feet are, above the car's: 0.7 of its height for a small one (16 px or less), half for a big one, so his head
    // looks out over the rim (v7.8 FUN_005ad7e0 [C]).
    static constexpr float riderUp(float riderHeight) { return kHeight * (riderHeight < 17.0f ? 0.7f : 0.5f); }
    // Demo 2.1's flight [C]: Left / Right +0.1 a tick up to 1.5, let go -1/30 a tick; Up -0.2 a tick while over -1.5, Down +0.02
    // while under 1.5, neither 0.02 a tick toward 0; then gravity 0.3 x the stage's up to 1.0; never over 3 either way.
    static constexpr float kAccel = 0.1f, kSpeed = 1.5f, kSlow = 1.0f / 30.0f, kRise = 0.2f, kDrift = 0.02f;
    static constexpr float kGravity = 0.3f, kFallMax = 1.0f, kMaxSpeed = 3.0f;
    static constexpr float kBounce = 2.25f, kWallBounce = -1.2f, kTop = 36.0f;  // off floors, ceilings and walls [C]

    // "IsFireClownCar" [C] (Demo 2.1 _global.c l.193856 / FUN_0050d260, the same in v7.8): Run held charges, let go shoots: a small
    // fireball, or after 60 ticks a big one. At most 2 of a kind from one car are out; a Fire Mario rider shoots three (6 out).
    static constexpr int kCharge = 60, kShotsOut = 2;
    static constexpr float kShotSpeed = 4.0f, kShotX = 6.0f, kShotY = 10.0f;

    explicit ClownCar(float x, float y, bool fire = false) : x_(x), y_(y), fire_(fire) {}

    bool fire() const { return fire_; }
    int charge() const { return charge_; }
    int facing() const { return facing_; }
    void setFacing(int f) { if (f) facing_ = f < 0 ? -1 : 1; }
    // One tick of the Run button. 0 nothing, 1 a small shot, 2 a big one.
    int tickFire(bool run) {
        if (!fire_) return 0;
        if (run) { ++charge_; return 0; }
        const int shot = charge_ <= 0 ? 0 : charge_ >= kCharge ? 2 : 1;
        charge_ = 0;
        return shot;
    }
    // The face (v7.8 FUN_005ac080 [C]; the "..carried by a boss" faces 0x1b / 0x1c are not used here): it blinks for 9 of 80 ticks;
    // the fire car opens its mouth while it charges and glows once it is full.
    int bodyFrame(int t) const {
        const bool blink = t % 80 > 70;
        if (!fire_) return blink ? 0x1a : 0x19;
        if (!mounted_ && blink) return 0x25;
        if (charge_ >= kCharge) return charge_ % 4 < 2 ? 0x26 : 0x27;
        return charge_ > 0 && charge_ % 8 < 4 ? 0x24 : 0x23;
    }
    // The propeller under it, 4 px down, twice as fast on the way up (ClownCar::vfunction242 [C]).
    int rotorFrame(int t) const { return (fire_ ? 0x29 : 0x1d) + (vy_ >= 0.0f ? t % 12 / 4 : t % 6 / 2); }
    // Over-charged it grows (60 ticks more: 12 %) and shakes 1 px every other tick (vfunction240, vfunction48 [C]).
    float scale() const { return 1.0f + static_cast<float>(std::clamp(charge_ - kCharge, 0, 60)) / 500.0f; }
    float shakeX() const { return charge_ > kCharge && charge_ % 2 == 0 ? 1.0f : 0.0f; }

    float x() const { return x_; }
    float y() const { return y_; }
    void setPosition(float x, float y) { x_ = x; y_ = y; }  // a crate lets it out (LevelViewer::releaseCrate)
    float vx() const { return vx_; }
    float vy() const { return vy_; }
    bool mounted() const { return mounted_; }

    // Mario (feet at mx, my, vertical speed mvy) lands on the car from above.
    bool canMount(float mx, float my, float mvy) const {
        return !mounted_ && cooldown_ == 0 && mvy > 0 &&
               std::fabs(mx - x_) < 18.0f && my > y_ - kSeat && my < y_ - kSeat + 10.0f;
    }

    void mount() { mounted_ = true; vx_ = vy_ = 0.0f; }
    // Getting out, or a hit: that knocks the rider off, the car stays [C].
    void dismount() { mounted_ = false; vx_ = vy_ = 0.0f; cooldown_ = 30; charge_ = 0; }  // [guess] cooldown

    void tick() { if (cooldown_ > 0) --cooldown_; }

    // Mounted: inputX -1 / 0 / 1 (Left / none / Right), inputY -1 / 0 / 1 (Up or Jump / none / Down). Unmounted: hovers in place.
    void tickFlight(int inputX, int inputY, float stageGravity = 0.4f) {
        if (!mounted_) return;
        const auto toward0 = [](float v, float by) { return std::fabs(v) <= by ? 0.0f : v - std::copysign(by, v); };
        if (inputX == 0) vx_ = toward0(vx_, kSlow);
        else if (vx_ * inputX < kSpeed) vx_ += inputX * kAccel;
        if (inputY < 0) { if (vy_ > -kSpeed) vy_ -= kRise; }
        else if (inputY > 0) { if (vy_ < kSpeed) vy_ += kDrift; }
        else vy_ = toward0(vy_, kDrift);
        if (vy_ < kFallMax) vy_ = std::min(vy_ + kGravity * stageGravity, kFallMax);
        vx_ = std::clamp(vx_, -kMaxSpeed, kMaxSpeed);
        vy_ = std::clamp(vy_, -kMaxSpeed, kMaxSpeed);
        x_ += vx_;
        y_ += vy_;
        y_ = std::max(y_, kTop);
    }

    // Tiles: he bounces off floors, ceilings and walls [C]. Call after tickFlight() with where he was. True on a bounce ("HitBlock").
    template <typename CollisionFn>
    bool collide(const CollisionFn& at, float prevX, float prevY) {
        const auto tile = [](float v) { return static_cast<int>(std::floor(v / 16.0f)); };
        const float half = kHalfWidth - 1.0f;
        bool hit = false;
        if (x_ != prevX) {
            const float side = x_ > prevX ? 1.0f : -1.0f;
            const int tx = tile(x_ + side * half);
            for (int ty = tile(prevY - kHeight + 1.0f); ty <= tile(prevY - 1.0f); ++ty)
                if (at(tx, ty) == TileCollision::Solid && tx != tile(prevX + side * half)) {
                    x_ = side > 0 ? tx * 16.0f - half - 0.01f : (tx + 1) * 16.0f + half;
                    vx_ *= kWallBounce;
                    hit = true;
                    break;
                }
        }
        const int left = tile(x_ - half + 1.0f), right = tile(x_ + half - 1.0f);
        if (y_ > prevY) {
            const int ty = tile(y_);
            for (int tx = left; tx <= right; ++tx) {
                const TileCollision c = at(tx, ty);
                if ((c == TileCollision::Solid || c == TileCollision::SemiSolid) && prevY <= ty * 16.0f) {
                    y_ = ty * 16.0f;
                    vy_ = -kBounce;
                    return true;
                }
            }
        } else if (y_ < prevY) {
            const int ty = tile(y_ - kHeight);
            for (int tx = left; tx <= right; ++tx)
                if (at(tx, ty) == TileCollision::Solid && prevY - kHeight >= (ty + 1) * 16.0f) {
                    y_ = (ty + 1) * 16.0f + kHeight;
                    vy_ = kBounce;
                    return true;
                }
        }
        return hit;
    }

private:
    float x_ = 0;
    float y_ = 0;
    float vx_ = 0;
    float vy_ = 0;
    bool mounted_ = false;
    int cooldown_ = 0;
    bool fire_ = false;
    int charge_ = 0, facing_ = 1;
};

// 9001 BuzzyBeetle Shell Helmet, 9002 Spiny Shell Helmet, 9500 Pumpkin Head & 9501 Santa Helmet: wearable head protection.
// 9501 HelmetSanta: the demo factory case named "Santa", Helmet.sprite frames 12..15 (Anthony Dec 10: in for Christmas).
// Original: Helmet classes (case 9001 / 0x2329, case 9002 / 0x232a, HelmetPumpkin @005b2000 type 0x251c = 9500, Helmet.sprite frames 8..11).
class ShellHelmet {
public:
    enum class Kind { Buzzy = 9001, Spiny = 9002, Propeller = 9004, Pumpkin = 9500, Santa = 9501 };
    static bool supported(int id) {
        return id == 9001 || id == 9002 || id == 9004 || id == 9500 || id == 9501;
    }

    ShellHelmet(float x, float y, Kind kind = Kind::Buzzy)
        : x_(x), y_(y), kind_(kind) {}

    float x() const { return x_; }
    float y() const { return y_; }
    Kind kind() const { return kind_; }
    bool worn() const { return worn_; }

    bool broken() const { return broken_; }

    // Falls to the floor when nothing is under it (GroundBody.h FallingFeet) [C].
    template <typename CollisionFn>
    void fall(const CollisionFn& at, const std::vector<SolidBox>* boxes, float gravity, float levelBottom) {
        if (carriable()) feet_.move(at, boxes, x_, y_, x_, 7.0f, 15.0f, gravity, levelBottom);
    }
    float halfWidth() const { return 7.0f; }
    bool carriable() const { return !worn_ && !broken_ && !feet_.gone; }
    void carry(float dx, float feetY) { x_ += dx; y_ = feetY; feet_.carried(); }
    void equip() { worn_ = true; }
    // One hit absorbed: the helmet is used up [guess].
    void breakOff() { worn_ = false; broken_ = true; }

    bool protectsHead() const { return worn_; }
    // [guess] a worn Spiny helmet lets Mario stomp Spiny enemies (LevelViewer::updateEnemies).
    bool spikesOverhead() const { return worn_ && kind_ == Kind::Spiny; }

private:
    float x_ = 0;
    float y_ = 0;
    Kind kind_ = Kind::Buzzy;
    bool worn_ = false;
    bool broken_ = false;
    FallingFeet feet_;
};

}  // namespace mvr
