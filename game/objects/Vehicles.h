#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <functional>

namespace mvr {

// 8001 Yoshi / 8005 Red Yoshi / 8006 Yellow Yoshi / 8007 Blue Yoshi: mountable dinosaur companion.
// Original: class Yoshi, ctor FUN_005ace40 @ 0x005ace40 (v5.22), shared by 8001/8005/8006/8007 (vftable 0x007da3bc);
// YoshiTongue ctor @ 0x005b9780; YoshiFire is a separate class; YoshiEgg hatches 8001 via FUN_0048c4d0(x, y, 0x1f41, 0).
// (The old addresses 0x00668a00 / 0x00669420 / 0x00669b10 in this header do not exist in the decomp; docs/object_index.md
// "8001 Yoshi (vehicle)" has the real ones.)
// Status per rule:
//   Tongue      +4 px per tick out, -4 per tick back (YoshiTongue.c:137-160)                     [confirmed]
//   Knocked     msg 0x37 while mounted: x-speed +-3.0, y-speed -2.0, plays "Kicked" (Yoshi.c:515) [confirmed]
//   Mount       Mario landing on Yoshi from above (falling) mounts; Mario keeps his own physics,
//               Yoshi follows him                                                                [guess] (trigger not recovered)
//   Dismount    Run + Down; Mario hops off                                                        [guess]
//   Hurt        a hit while mounted scares Yoshi away (flung like Knocked, then runs), Mario keeps his
//               power-up and gets brief invincibility                                             [guess] (rider-damage route not recovered)
//   Tongue max  48 px                                                                             [guess]
//   Edible      Goomba, Koopas, Buzzy; shells go in the mouth. Spiny/Piranha/Bullet Bill are not [guess]
//   Colours     8005 Red: 3 fireballs when spitting [guess]; 8006 Yellow: ground-pound quake [guess];
//               8007 Blue: flight while a shell is held [guess]. No colour branch exists in Yoshi.c; the colour likely
//               comes from the spawn parameter (not traced).
class YoshiVehicle {
public:
    enum class Color { Green = 8001, Red = 8005, Yellow = 8006, Blue = 8007 };

    static constexpr float kHalfWidth = 8.0f;       // [guess]
    static constexpr float kHeight = 20.0f;         // [guess]
    static constexpr float kTongueSpeed = 4.0f;     // [confirmed]
    static constexpr float kTongueMax = 48.0f;      // [guess]
    static constexpr float kKnockVx = 3.0f;         // [confirmed] msg 0x37
    static constexpr float kKnockVy = -2.0f;        // [confirmed] msg 0x37
    static constexpr int kRunawayTicks = 150;       // [guess]
    static constexpr int kFlightMax = 180;          // [guess]
    static constexpr float kFlightVy = -1.5f;       // [guess]
    static constexpr float kPoundVy = 6.0f;         // [guess]

    // Solid ground test in tile coordinates (null: only floorY stops the fall).
    using SolidFn = std::function<bool(int tx, int ty)>;

    YoshiVehicle(float x, float y, Color color = Color::Green)
        : x_(x), y_(y), color_(color) {}

    float x() const { return x_; }
    float y() const { return y_; }  // feet
    float vx() const { return vx_; }
    float vy() const { return vy_; }
    int facing() const { return facing_; }
    Color color() const { return color_; }
    bool mounted() const { return mounted_; }
    bool runaway() const { return runaway_; }
    bool gone() const { return gone_; }
    bool tongueOut() const { return tongueState_ != 0; }
    bool tongueExtending() const { return tongueState_ == 1; }
    float tongueLength() const { return tongueLen_; }
    float tongueTipX() const { return x_ + facing_ * (kHalfWidth + tongueLen_); }
    float tongueTipY() const { return y_ - kHeight * 0.55f; }
    bool hasMouthItem() const { return mouthItem_ != 0; }
    int mouthItem() const { return mouthItem_; }
    bool pounding() const { return pounding_; }

    // Mario (feet at mx, my, vertical speed mvy) lands on Yoshi from above.
    bool canMount(float mx, float my, float mvy) const {
        return !mounted_ && !runaway_ && !gone_ && cooldown_ == 0 && mvy > 0 &&
               std::fabs(mx - x_) < kHalfWidth + 6.0f && my > y_ - kHeight && my < y_ - kHeight + 10.0f;
    }

    void mount() { mounted_ = true; runaway_ = false; vx_ = vy_ = 0; pounding_ = false; }
    void dismount() {
        mounted_ = false;
        vx_ = vy_ = 0;
        tongueState_ = 0; tongueLen_ = 0;
        pounding_ = false;
        cooldown_ = 30;  // so the hop does not land straight back on him
    }

    // Hurt while riding: Yoshi is flung (Knocked numbers, confirmed) and then runs away (guess).
    void scareAway(bool faceLeft) {
        mounted_ = false;
        runaway_ = true;
        runawayTicks_ = 0;
        tongueState_ = 0; tongueLen_ = 0;
        pounding_ = false;
        vx_ = faceLeft ? -kKnockVx : kKnockVx;
        vy_ = kKnockVy;
        facing_ = faceLeft ? -1 : 1;
    }

    // Tongue out: +4 per tick until the maximum or until something is eaten, then -4 per tick back in.
    void startTongue() {
        if (tongueState_ == 0 && mouthItem_ == 0) { tongueState_ = 1; tongueLen_ = 0.0f; }
    }
    // Something was caught: the tongue pulls back.
    void retractTongue() { if (tongueState_ == 1) tongueState_ = 2; }
    // Eaten: held in the mouth (any non-zero id), the tongue pulls back.
    void eat(int id) { mouthItem_ = id ? id : -1; retractTongue(); }
    // Spit what is held; returns its id (0 = nothing).
    int spit() { const int id = mouthItem_; mouthItem_ = 0; return id; }

    bool canFly() const { return color_ == Color::Blue && mouthItem_ != 0; }
    bool spitsTripleFire() const { return color_ == Color::Red; }
    bool causesStompQuake() const { return color_ == Color::Yellow; }

    // Blue: true on a tick Mario should be lifted (jump held in the air with a shell, limited time).
    bool flightTick(bool jumpHeld, bool onGround) {
        if (onGround) { flightTicks_ = 0; return false; }
        if (!canFly() || !jumpHeld || flightTicks_ >= kFlightMax) return false;
        ++flightTicks_;
        return true;
    }

    // Yellow: Down in the air starts a ground-pound; landing returns true once (the quake).
    void startPound() { if (causesStompQuake() && mounted_) pounding_ = true; }
    bool landQuake(bool onGround) {
        if (pounding_ && onGround) { pounding_ = false; return true; }
        return false;
    }

    void setMouthItem(int id) { mouthItem_ = id; }

    void tick(float gravity, float floorY, const SolidFn& solid = nullptr) {
        if (cooldown_ > 0) --cooldown_;
        if (tongueState_ == 1) {
            tongueLen_ += kTongueSpeed;
            if (tongueLen_ >= kTongueMax) { tongueLen_ = kTongueMax; tongueState_ = 2; }
        } else if (tongueState_ == 2) {
            tongueLen_ -= kTongueSpeed;
            if (tongueLen_ <= 0) { tongueLen_ = 0; tongueState_ = 0; }
        }
        if (mounted_) return;
        if (runaway_ && ++runawayTicks_ > kRunawayTicks) gone_ = true;
        if (gone_) return;

        x_ += vx_;
        if (vx_ != 0) facing_ = vx_ < 0 ? -1 : 1;
        const float prev = y_;
        vy_ = std::min(vy_ + gravity, 4.0f);
        y_ += vy_;
        if (solid && vy_ >= 0) {
            const int tx = static_cast<int>(std::floor(x_ / 16.0f)), ty = static_cast<int>(std::floor(y_ / 16.0f));
            if (solid(tx, ty) && prev <= ty * 16.0f + 1.0f) { y_ = ty * 16.0f; vy_ = 0.0f; }
        }
        if (y_ >= floorY) { y_ = floorY; vy_ = 0.0f; }
    }

    // Mounted: Yoshi stands where Mario's feet are.
    void syncRider(float rx, float ry, int facing = 0) {
        if (mounted_) {
            x_ = rx;
            y_ = ry;
            if (facing) facing_ = facing < 0 ? -1 : 1;
        }
    }

private:
    float x_ = 0;
    float y_ = 0;
    float vx_ = 0;
    float vy_ = 0;
    Color color_ = Color::Green;
    bool mounted_ = false;
    bool runaway_ = false;
    bool gone_ = false;
    bool pounding_ = false;
    int facing_ = 1;
    int tongueState_ = 0;  // 0 in, 1 extending, 2 retracting
    int runawayTicks_ = 0;
    int flightTicks_ = 0;
    int cooldown_ = 0;
    float tongueLen_ = 0.0f;
    int mouthItem_ = 0;
};

// 8004 Shoe (Goomba's Shoe / Kuribo's Shoe): hopping boot vehicle immune to spikes and munchers.
// Original: GoombaShoe (v7.8 class name; Vehicle case 8004 / 0x1f44).
// ctor @ 0x00665120, hop @ 0x00665480.
// Riding rules are [guess] (the 2019 mount / hop code is not recovered; see docs/object_index.md "B7 wearables").
class GoombaShoe {
public:
    static constexpr float kHalfWidth = 8.0f;     // [guess]
    static constexpr float kHeight = 16.0f;       // [guess] foot line sits this far above the shoe's feet
    static constexpr int kHopInterval = 30;       // [guess] ticks between hops while ridden on the ground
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
    Type type() const { return type_; }
    bool winged() const { return winged_; }
    bool powerUp() const { return powerUp_; }
    // The flutter: the rider's new vertical speed, or vy unchanged.
    float flutter(float vy, bool onGround, bool jumpHeld) const {
        return mounted_ && winged_ && !onGround && jumpHeld && vy >= kFlutterFrom ? kFlutterVy : vy;
    }
    bool mounted() const { return mounted_; }
    bool broken() const { return broken_; }
    bool spikeImmune() const { return mounted_; }  // [guess] spike blocks (tile 66) do not hurt a shoe rider

    // Mario (feet at mx, my, vertical speed mvy) lands on the shoe from above.
    bool canMount(float mx, float my, float mvy) const {
        return !mounted_ && !broken_ && cooldown_ == 0 && mvy > 0 &&
               std::fabs(mx - x_) < kHalfWidth + 6.0f && my > y_ - kHeight && my < y_ - kHeight + 10.0f;
    }

    void mount() { mounted_ = true; hopTicks_ = 0; }
    void dismount() { mounted_ = false; cooldown_ = kDismountCooldown; }
    // One hit while ridden breaks the shoe [guess].
    void breakOff() { mounted_ = false; broken_ = true; }

    void tick() { if (cooldown_ > 0) --cooldown_; }

    // True on the tick the rider should hop: counted only while on the ground.
    bool hopDue(bool onGround) {
        if (!mounted_ || !onGround) return false;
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
    bool broken_ = false;
    int cooldown_ = 0;
    int hopTicks_ = 0;
};

// 8003 Clown Car (Junior Clown Car): aerial propeller vehicle.
// Original: ClownCar (v7.8 class name; Vehicle case 8003 / 0x1f43).
// ctor @ 0x00663d00, flight @ 0x00664110.
// Flight numbers are [guess]: Left/Right accelerate, Jump rises, with no Jump the car sinks slowly.
class ClownCar {
public:
    static constexpr float kHalfWidth = 12.0f;    // [guess]
    static constexpr float kHeight = 20.0f;       // [guess] foot line sits this far above the car's feet
    static constexpr float kAccel = 0.15f;        // [guess]
    static constexpr float kSink = 0.04f;         // [guess] per-tick pull down when Jump is not held
    static constexpr float kMaxSpeed = 2.5f;      // [guess]

    ClownCar(float x, float y) : x_(x), y_(y) {}

    float x() const { return x_; }
    float y() const { return y_; }
    float vx() const { return vx_; }
    float vy() const { return vy_; }
    bool mounted() const { return mounted_; }
    bool broken() const { return broken_; }

    // Mario (feet at mx, my, vertical speed mvy) lands on the car from above.
    bool canMount(float mx, float my, float mvy) const {
        return !mounted_ && !broken_ && cooldown_ == 0 && mvy > 0 &&
               std::fabs(mx - x_) < kHalfWidth + 6.0f && my > y_ - kHeight && my < y_ - kHeight + 10.0f;
    }

    void mount() { mounted_ = true; vx_ = vy_ = 0.0f; }
    void dismount() { mounted_ = false; vx_ = vy_ = 0.0f; cooldown_ = 30; }  // [guess] cooldown
    // One hit while ridden breaks the car [guess].
    void breakOff() { mounted_ = false; broken_ = true; }

    void tick() { if (cooldown_ > 0) --cooldown_; }

    // Mounted: inputX -1/0/1 (Left/none/Right), inputY -1 while Jump is held, else 0. Unmounted: hovers in place.
    void tickFlight(int inputX, int inputY) {
        if (mounted_) {
            vx_ = std::clamp(vx_ + inputX * kAccel, -kMaxSpeed, kMaxSpeed);
            if (inputX == 0) vx_ *= 0.95f;
            vy_ = std::clamp(vy_ + inputY * kAccel + kSink, -kMaxSpeed, kMaxSpeed);
        } else {
            vx_ *= 0.92f;
            vy_ *= 0.92f;
        }
        x_ += vx_;
        y_ += vy_;
    }

private:
    float x_ = 0;
    float y_ = 0;
    float vx_ = 0;
    float vy_ = 0;
    bool mounted_ = false;
    bool broken_ = false;
    int cooldown_ = 0;
};

// 9001 BuzzyBeetle Shell Helmet, 9002 Spiny Shell Helmet & 9500 Pumpkin Head Helmet: wearable head protection.
// Original: Helmet classes (case 9001 / 0x2329, case 9002 / 0x232a, HelmetPumpkin @005b2000 type 0x251c = 9500, Helmet.sprite frames 8..11).
class ShellHelmet {
public:
    enum class Kind { Buzzy = 9001, Spiny = 9002, Pumpkin = 9500 };

    ShellHelmet(float x, float y, Kind kind = Kind::Buzzy)
        : x_(x), y_(y), kind_(kind) {}

    float x() const { return x_; }
    float y() const { return y_; }
    Kind kind() const { return kind_; }
    bool worn() const { return worn_; }

    bool broken() const { return broken_; }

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
};

}  // namespace mvr
