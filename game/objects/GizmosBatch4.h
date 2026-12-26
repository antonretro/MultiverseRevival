#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <functional>
#include <string>
#include <array>
#include <vector>
#include "game/physics/TileCollision.h"

namespace mvr {

// 1022 Message Block: SMW speaker block that displays a message popup when hit from below.
// Original: MapObjectMessageBlock (v7.8 class name; MapObject case 1022 / 0x3fe).
// ctor @ 0x006a3800, hit @ 0x006a3b10, state @ 0x005ffc10 (GameStateMessageBlock).
class MessageBlock {
public:
    MessageBlock(int tx, int ty, std::string message = "")
        : tx_(tx), ty_(ty), message_(std::move(message)) {}

    int tileX() const { return tx_; }
    int tileY() const { return ty_; }
    const std::string& message() const { return message_; }
    int effect() const { return effect_; }  // TextEffect ("MVRTextEffect", ours)
    void setEffect(int e) { effect_ = e; }
    bool activePopup() const { return popup_; }

    // The block hops first (8 ticks, the generic block bump) and the message opens when the hop is over, so the bounce is
    // seen and the game pause of an open message does not freeze it [I; the decomp has no block-specific bump].
    static constexpr int kPopupDelay = 8;
    void bonkFromBelow() {
        if (!popup_ && delay_ == 0) delay_ = kPopupDelay;
    }
    void tick() {
        if (delay_ > 0 && --delay_ == 0) popup_ = true;
    }
    bool opening() const { return delay_ > 0; }

    void closePopup() {
        popup_ = false;
    }

private:
    int tx_ = 0;
    int ty_ = 0;
    std::string message_;
    int effect_ = 0;
    bool popup_ = false;
    int delay_ = 0;
};

// 6033 Burner: directional airship flame jet cycling between idle and active fire stream.
// Original: Burner (v7.8 class name; EventObjectFactory case 0x1791).
class BurnerHazard {
public:
    // `action` is the Action key: 0 starts in the flame state (state 0x47), anything else in the idle state (0x28) and
    // lights up when the age reaches 180 (Burner::vf57 / vf124 / vf122, Mario78) [C for the two states; reading the
    // idle start as "first 180 ticks without flame" is [I]]. `bullet` is the Bullet key (a picture key, [C] a draw lookup).
    //
    // Direction [C] (2019 Burner ctor @ 0x005a56e0: Direction defaults to 1; FUN_005a5920 places the flame by it): 0 = left, 1 = UP
    // (the default), 2 = right, 3 = down. The 16x16 burner sprite (MapObject frame 0x71) points up and is drawn rotated
    // (Direction - 1) * 90 degrees (DAT_007a54fc = 90.0, Burner::vfunction40 @ 0x005a5d10). Ours had 0 = right, 1 = down, 2 = left,
    // 3 = up with a rotation of Direction * 90 and a default of 0, so every burner pointed 90 degrees off its flame.
    // The burner stands on its feet (x centre, y bottom), 16x16 [I: the 0x10 size at ctor +0x40].
    static constexpr int kDefaultDirection = 1;
    // Flame box [C] (BurnerFlame::vfunction230 @ 0x005bebf0 with the 48x16 / 16x48 flame size of FUN_005a5aa0): 8 px shorter at the
    // tip, 2 px thinner on each side. Written as the box left / top / right / bottom relative to the burner's (x, y).
    struct FlameBox { float l, t, r, b; };
    static FlameBox flameBox(float x, float y, int dir) {
        switch (dir) {
            case 0: return {x - 49.0f, y - 13.0f, x - 10.0f, y - 2.0f};   // left: flame centre x - 33, feet y
            case 2: return {x + 9.0f, y - 13.0f, x + 48.0f, y - 2.0f};    // right: flame centre x + 33
            case 3: return {x - 6.0f, y + 1.0f, x + 5.0f, y + 40.0f};     // down: feet y + 48
            default: return {x - 6.0f, y - 56.0f, x + 5.0f, y - 17.0f};   // up: feet y - 17
        }
    }
    // Where the flame sprite (Bullet frame 0x23, origin 8,49, drawn rotated about its centre) is placed [C, FUN_005a5920 and the
    // y + 16 shift for the horizontal flames in Burner::vfunction40].
    static void flameSpot(float x, float y, int dir, float& fx, float& fy) {
        switch (dir) {
            case 0: fx = x - 33.0f; fy = y + 16.0f; break;
            case 2: fx = x + 33.0f; fy = y + 16.0f; break;
            case 3: fx = x; fy = y + 48.0f; break;
            default: fx = x; fy = y - 17.0f; break;
        }
    }
    static double spriteAngle(int dir) { return (dir - 1) * 90.0; }

    BurnerHazard(float x, float y, int direction = kDefaultDirection, int period = 180, int action = 0, int bullet = 0)
        : x_(x), y_(y), dir_(std::clamp(direction, 0, 3)), period_(std::max(60, period)), action_(action), bullet_(bullet) {}
    int action() const { return action_; }
    int bullet() const { return bullet_; }

    float x() const { return x_; }
    float y() const { return y_; }
    int direction() const { return dir_; }
    bool flaming() const { return (action_ == 0 || tick_ >= 180) && (tick_ % period_) >= (period_ / 2); }
    // Ticks since the flame came on (valid while flaming()).
    int flameAge() const { return (tick_ % period_) - period_ / 2; }
    int flameLength() const { return period_ - period_ / 2; }
    // The flame's Bullet frame [C] (2019 BurnerFlame::vfunction223 @ 0x005bee80, step 2 from its ctor): 0x1d/0x1e for 4 ticks,
    // 0x1f/0x20 for 4, then 0x21/0x22 every 4 ticks at full size, 0x1f/0x20 then 0x1d/0x1e as it dies down. Frame 0x23 is not
    // the flame: Burner draws it only as a see-through preview.
    static int flameFrame(int age, int length) {
        constexpr int s = 2;
        if (age < s * 2) return 0x1d + (age % (s * 2)) / s;
        if (age < s * 4) return 0x1f + (age % (s * 2)) / s;
        if (age < length - s) {
            if (age < length - s * 2) return 0x21 + (age % (s * 4)) / (s * 2);
            return 0x1f + (age % (s * 2)) / s;
        }
        return 0x1d + (age % (s * 2)) / s;
    }

    void tick() { ++tick_; }

    bool hurtsMario(float mx, float my, float mw, float mh) const {
        if (!flaming()) return false;
        const FlameBox box = flameBox(x_, y_, dir_);
        const float fl = box.l, ft = box.t, fr = box.r, fb = box.b;
        const float mx1 = mx - mw * 0.5f, mx2 = mx + mw * 0.5f;
        const float my1 = my - mh, my2 = my;
        return (mx2 > fl && mx1 < fr && my2 > ft && my1 < fb);
    }

private:
    float x_ = 0, y_ = 0;
    int dir_ = 0;
    int period_ = 180;
    int action_ = 0, bullet_ = 0;
    uint64_t tick_ = 0;
};

// 6054 Banzai Bill Blaster & 3069 Banzai Bill: giant artillery and projectile (B13).
// Original [C]: demo event factory case 0x17a6 (= 6054) builds BanzaiBillBlaster (MarioDemo21 _global.c l.149421) and
// stores 0xbfd (= 3069) as the fired id; enemy factory case 0xbfd (l.67333) builds BanzaiBill (ctor FUN_00478f60, l.67340).
// The Banzai Bill's sprite key is E_BanzaiBill (l.28660). Behaviour bodies are not named in the export, so speed, size,
// stomp, fire interval and despawn are [guess]; the Bullet Bill speed 2.0 is borrowed. See docs/object_index.md B13.
//
// Banzai Bill: flies straight across the stage. A side touch hurts Mario. A falling stomp bounces Mario and the bill
// falls out of the stage (no more contact). Feet at (x, y), 64 px wide and 64 px tall [guess].
class BanzaiBill {
public:
    static constexpr float kHalfWidth = 32.0f;  // [guess]
    static constexpr float kHeight = 64.0f;     // [guess]
    static constexpr float kSpeed = 2.0f;       // [guess] Bullet Bill speed (BillBlaster.h kBillSpeed)
    static constexpr float kFallGravity = 0.25f;  // [guess] fall after a stomp

    BanzaiBill(float x, float y, bool faceLeft = true)
        : x_(x), y_(y), vx_(faceLeft ? -kSpeed : kSpeed) {}
    float vx() const { return vx_; }

    float x() const { return x_; }
    float y() const { return y_; }
    void setPosition(float x, float y) { x_ = x; y_ = y; }  // a crate lets it out (LevelViewer::releaseCrate)
    bool stomped() const { return stomped_; }

    // Mario's box (mx centre, my feet, mw wide, mh tall). Returns true on contact. stompOut: a falling touch from above
    // (bounce, the bill is knocked out). hurtOut: any other touch.
    bool checkMario(float mx, float my, float mw, float mh, bool isFalling, bool& stompOut, bool& hurtOut) {
        stompOut = false;
        hurtOut = false;
        if (stomped_) return false;
        const float bx1 = x_ - kHalfWidth, bx2 = x_ + kHalfWidth, by1 = y_ - kHeight, by2 = y_;
        const float mx1 = mx - mw * 0.5f, mx2 = mx + mw * 0.5f, my1 = my - mh, my2 = my;
        if (!(mx2 > bx1 && mx1 < bx2 && my2 > by1 && my1 < by2)) return false;
        if (isFalling && my <= by1 + 8.0f) {
            stompOut = true;
            stomped_ = true;
            vy_ = 0.0f;
            return true;
        }
        hurtOut = true;
        return true;
    }

    // Flying: moves sideways. After a stomp: falls with gravity (stageGravity, [guess] value).
    void tick(float stageGravity = kFallGravity) {
        if (stomped_) {
            vy_ += stageGravity;
            y_ += vy_;
        } else {
            x_ += vx_;
        }
    }

    // Gone: a stomped bill below the stage, or a flying one that has left the stage sideways.
    bool gone(float stageW, float stageH) const {
        if (stomped_) return y_ > stageH + kHeight;
        return x_ < -2.0f * kHalfWidth || x_ > stageW + 2.0f * kHalfWidth;
    }

private:
    float x_ = 0, y_ = 0, vx_ = -kSpeed, vy_ = 0;
    bool stomped_ = false;
};

// 6054 Banzai Bill Blaster: fires a Banzai Bill toward Mario every Interval seconds while it is on screen.
// Interval: the object's "Interval" key in seconds, default 5 [guess] (no level uses 6054, so the key name is unconfirmed).
// Muzzle: the blaster's centre, feet at the blaster's bottom edge, toward the side Mario is on [guess].
class BanzaiBillBlaster {
public:
    static constexpr int kTicksPerSecond = 60;
    static constexpr int kDefaultIntervalSeconds = 5;  // [guess]

    BanzaiBillBlaster(float x, float y, int intervalSeconds = kDefaultIntervalSeconds)
        : x_(x), y_(y), period_(std::max(1, intervalSeconds) * kTicksPerSecond), timer_(period_) {}

    float x() const { return x_; }
    float y() const { return y_; }
    void setPosition(float x, float y) { x_ = x; y_ = y; }  // a crate lets it out (LevelViewer::releaseCrate)
    int period() const { return period_; }

    // onScreen: the blaster is in the camera range. Returns true on the tick a bill should be fired.
    bool tick(bool onScreen) {
        if (!onScreen) return false;
        if (--timer_ > 0) return false;
        timer_ = period_;
        return true;
    }

    // The bill fired now, aimed at Mario's x.
    BanzaiBill fire(float marioX) const {
        const bool left = marioX < x_;
        return BanzaiBill(x_ + (left ? -BanzaiBill::kHalfWidth : BanzaiBill::kHalfWidth), y_, left);
    }

private:
    float x_ = 0, y_ = 0;
    int period_ = 300;
    int timer_ = 300;
};

// 2050 Magic Orb: SMB3 fortress boss clear orb.
// Original: MagicOrb (Item case 2050 / 0x802).
class MagicOrb {
public:
    MagicOrb(float x, float y) : x_(x), y_(y) {}
    float x() const { return x_; }
    float y() const { return y_; }
    bool collected() const { return collected_; }

    bool checkCollect(float mx, float my, float mw, float mh) {
        if (collected_) return false;
        if (std::fabs(mx - x_) < (mw * 0.5f + 8.0f) && std::fabs((my - mh * 0.5f) - (y_ - 8.0f)) < (mh * 0.5f + 8.0f)) {
            collected_ = true;
            return true;
        }
        return false;
    }

private:
    float x_ = 0, y_ = 0;
    bool collected_ = false;
};

// 6038 Wind & 6039 Rain: environmental stage weather effects.
// Original: Wind (case 6038 / 0x1796), Rain (case 6039 / 0x1797).
// 6039 Rain is an AREA (Mario78 decomp Rain.c [C]): properties Width, Height, WithDarkSky, IsSoftRain; the editor rectangle is
// (X - Width * 8, Y - Height * 16) .. (X + Width * 8, Y), X the centre and Y the bottom. While Mario is inside, a counter rises by 1 every 20 ticks up to
// 10 (and falls back by 1 every 20 ticks outside); with WithDarkSky (written to files only when false: the default is true, 321 of 355 archive
// Rains) the sky colour is blended toward 0x303030 by counter * 10 percent (Demo 2.1 sky function FUN_00587f00 [C]; the link counter -> percent is [I]).
// A Width or Height of 0 / absent is treated as unlimited [guess: Nether's Rain has no Height and rains at its start].
struct RainArea {
    float x = 0, y = 0;
    int w = 0, h = 0;
    bool darkSky = true, soft = false;
    int level = 0;  // 0..10
};
// The falling drops and ground splashes (v7.8 Rain spawner @0045db80, EffectRainDrop.c @00443460.. [C]):
//   each tick, while the fullest area's counter is above 0, `counter` drops are made (half that with IsSoftRain);
//   x random in camera left .. right + width, y random in camera top - 0x30 .. top - 0x10 [C: the ranges; which rect
//   field is which is I]; velocity vx random in [-3, -2], vy in [6, 8] (soft: vx [-2, -1], vy [4, 6]) [C], constant.
//   So the rain falls DOWN-LEFT, the way its Effect.sprite frames lean (0x7a small drop 4 x 8, 0x7b long drop 8 x 16,
//   both drawn top-right to bottom-left [C]). Soft rain is always the small drop (effect 0x13b8); normal rain is a
//   coin flip between the small and the long one (0x13b9) [C]. A drop is removed once it leaves the camera rect grown
//   by 0x80 on every side [C].
//   Every (11 - counter) ticks, up to 49 random camera tiles are tried; the first solid tile whose tile above is open
//   gets one splash (effect 0x13ba) on its top: frame 0x7c for ages 0..3, 0x7d after, removed at age 9 [C]. The
//   spot inside the tile is [I].
struct RainDrop {
    float x = 0, y = 0, vx = 0, vy = 0;
    int age = 0;
    bool splash = false, longDrop = false;
    int frame() const { return splash ? (age > 3 ? 0x7d : 0x7c) : (longDrop ? 0x7b : 0x7a); }
};
struct WeatherEffect {
    bool windActive = false;
    // One 6038 Wind. Box: left, top, right, bottom in px (Wind.c vf50: Width * 16 centred on x, Height * 16 up from y).
    // Defaults Width 10, Height 16, Force 0.5, SubType 0 (Demo 2.1 factory FUN_004cdfc0 case 0x1796, fields 0x4c..0x51 [C]).
    // Force is clamped to 0.01..3 at stage start (7.8 Wind vfunction38 [C]).
    struct WindArea {
        std::array<float, 4> box{};
        float force = 0.5f;
        int subType = 0;  // 0 blows left, 1 right, 2 toward the box's centre line (7.8 FUN_0044b450 [C])
    };
    std::vector<WindArea> windAreas;
    // The push (7.8 FUN_0044b450, called from ControllableObject::OnApplyEvent case 0x1796 [C]): Mario's X moves by Force
    // toward the wind's side unless a wall is there; his speed and state are never touched. Returns the X step (0 = none).
    // Ours keeps SubType 2 simple: Force toward the centre line [I: the original also scales it near the edges].
    static float windStep(const WindArea& w, float px) {
        if (w.subType == 0) return -w.force;
        if (w.subType == 1) return w.force;
        if (w.subType == 2) {
            const float mid = (w.box[0] + w.box[2]) * 0.5f;
            return px < mid ? w.force : px > mid ? -w.force : 0.0f;
        }
        return 0.0f;
    }
    bool rainActive = false;
    std::vector<RainArea> rains;
    std::vector<RainDrop> drops;
    uint32_t rng = 20261207u;  // the original calls rand(); ours is seeded, deterministic
};

// 6044 Animated Pixel Art, 6063 Pixel Art Wall, 6059 Magnet, 6065 Crate, 6053 Camera Boundary,
// 6061 Music Block Tuner, 6062 On/Off Button (the last two are still placeholders).
//
// 6044 Animated Pixel Art: REAL. Original class PixelArtAnimation (Mario78 decomp, loader @00462c10). Property names
//   PixelArtID / IsFront / Opacity / Scale / FlipH / FlipV / Behavior / Delay / AnimationBase are [C]; PixelArtID is a comma
//   list of the level's pixel-art pictures = the frames [C]. One frame every Delay ticks (v7.8 PixelArtAttachable vf8 @
//   0x006e0c60: (tick % (n * delay)) / delay [C]); Delay default 16 (Demo 2.1 property lists of 6044 and 6063, _global.c
//   l.14636 / l.16911, 0x10 [C]); Behavior (2 or 4 in levels) has no known meaning [unknown] -> always loops; AnimationBase is
//   used as a frame offset [guess]; Scale is used as stored, minimum 1 (the attachable clamps 1..16 [C]).
//   6063 animates through its whole list too: 2.1 PixelArtWall sets the attachable's list mode [0xf] = 1 (every ID), where
//   6040 has 0 (first ID only) [C, factory case 0x17af].
// 6063 Pixel Art Wall: a real Demo 2.1 class, PixelArtWall (EventObjectBase; factory FUN_004cdfc0 case 0x17af, 0x18c bytes;
//   destructor @00500cc0) [C]. It tiles Width x Height (LevelViewerBatch2.cpp), anchored bottom-centre (left() / top()).
//   It is NOT solid: its property list (@0041b2f0) has only PixelArt / Visual / Behavior / PixelArt Wall / Animation keys and
//   no collision key, and its Behavior options are all visibility rules (0 Fade if near, 1 Fade if near & able to troll,
//   2 Disappear with smoke if near, 3 Blinking forever, 4 Do nothing, 5 Appear if near, 7 Forever On, table 00c9cfcc) [C]:
//   a picture layer the player walks through (Splunkin Groveyard's trees, clouds and ground strips) [I].
// 6059 Magnet: a real Demo 2.1 class, see magnetHolds below (it holds objects in place at stage start, then goes away).
// 6065 Crate, 6053 Camera Boundary: in no level file and with no decomp class, so everything about them is
//   [guess] (see each function). They are kept small and safe on purpose.
struct StageGizmo {
    int type = 0;
    float x = 0, y = 0;  // in pixels: top-left corner, except 6063 (bottom-centre of its block, see left() / top())
    bool active = true;

    // 6044 / 6063 picture
    std::vector<std::string> ids;  // PixelArtID split at commas
    bool front = true;
    int layer = 0;  // "Layer" (ours): 0 = by IsFront, 1 behind the ground, 2 in front of the ground, 3 over Mario
    int opacity = 100;
    int scale = 1;
    bool flipH = false, flipV = false;
    int behavior = 0;
    int delay = 16;
    int animBase = 0;
    // size in tiles (6053 area, 6063 when no picture is found, [guess]) and in pixels (6063: filled in from the picture)
    int wTiles = 1, hTiles = 1;
    float wPx = 0, hPx = 0;
    // 6065 Crate: SubType 0 Wooden, 1 Pumpkin, 2 Metal, 3 Ice, 4 Crystal; DamageState 0 none, 1 less, 2 more (Demo 2.1 Mario.exe option
    // tables [C]; only Ice and Crystal have damaged pictures)
    int crateKind = 0, crateDamage = 0;
    // 6065 Crate HP: +0x12c, 6 from the factory (case 0x17b1 [C]); DamageState None / Less / More starts it at 6 / 4 / 2. At HP < 1
    // the crate breaks (state 0x97, vf189 @005021f0) and lets its contents out (FUN_005037c0) [C].
    int crateHp = 6;
    bool magnetHeld = false;  // 6065 held by a 6059 Magnet at stage start (magnetHolds); let go when hit (HP below magnetHp)
    int magnetHp = 0;
    int crateHitAge = -1;  // age of the last damage: one hit a tick (FUN_00502d60 checks and sets byte +0x15c) [C; cleared each tick: I]
    // A hit on the crate: damage FUN_00502b60(c) for the crate's SubType (+0x168) [C, the switch's fall-throughs traced by hand].
    // c is the crate's own hit class (vf61 @005019e0 maps the attack kind to it). 0 = no damage.
    static int crateHitDamage(int c, int subType) {
        const int s = subType < 0 ? 0 : subType > 4 ? 4 : subType;
        const bool metal = s == 2, hard = s >= 3;  // 3 Ice, 4 Crystal
        switch (c) {
            case 1: return s == 3 ? 2 : 0;
            case 2: case 3: case 0xb: case 0xf: return metal ? 0 : (c == 2 ? 2 : 3);
            case 4: return hard ? 2 : 1;
            case 5: return hard ? 3 : 1;
            case 6: return hard ? 6 : 1;
            case 7: case 8: return metal ? 0 : hard ? 2 : 1;
            case 9: return metal ? 0 : hard ? 3 : 1;
            case 10: return metal ? 0 : hard ? 6 : 1;
            case 0xc: case 0x10: return metal ? 0 : 6;
            case 0x11: return 6;
            case 0xd: case 0xe: return metal ? 0 : s == 3 ? 6 : 3;
            default: return 0;
        }
    }
    // Message 0x33: the block under the crate was hit (sent by the stage's block hit FUN_0058a210 to the objects on that block).
    // The damage skips FUN_00502b60: Wooden / Pumpkin 1, Metal 0, Ice / Crystal 3 (vf61 @005019e0 case 0x33) [C].
    static int crateBumpDamage(int subType) {
        const int s = subType < 0 ? 0 : subType > 4 ? 4 : subType;
        return s <= 1 ? 1 : s == 2 ? 0 : 3;
    }
    // Hit cooldowns, both counted down once a tick [C values; the count-down point is I]:
    //   crateAttackWait  +0x148: after an attack (message 0x4a) that did not break it, 0x4a is ignored for 2 ticks;
    //   crateLandWait    +0x138: after a landing hit (0x48, FUN_00502e00) 4 ticks with no landing hit and no block bump (0x33).
    int crateAttackWait = 0, crateLandWait = 0;
    // Can attack kind k hurt it (vf254 @00503ce0) [C]: not while breaking; kinds 1, 5, 6, 7, 0xc, 0xd, 0xf, 0x10, 0x11, 0x12;
    // kind 2 (fireball) only for SubType 3 (Ice; the 5 and 6 it also lets through are no crate kinds).
    static bool crateCanBeHit(int kind, int subType) {
        switch (kind) {
            case 1: case 5: case 6: case 7: case 0xc: case 0xd: case 0xf: case 0x10: case 0x11: case 0x12: return true;
            case 2: return subType == 3;
            default: return false;
        }
    }
    // Attack kind -> the crate's hit class (vf61 @005019e0 case 0x4a) [C]. big = the attacker's byte +0x7c (a giant enemy /
    // shell), form = Mario's form +0xb0 (0xe = Giant), shoe = the attacker is a Goomba's Shoe (type 0x1f44). -1 = no damage.
    // Kind 0xf, and 0x10 from Giant Mario, use class 0x11 straight away (the same damage, 6).
    static int crateAttackClass(int kind, bool big, int form, bool shoe) {
        switch (kind) {
            case 1: return 3;                       // Raccoon tail
            case 2: return 1;                       // fireball
            case 5: return big ? 0xc : 0xb;         // kicked shell, Blue Shell slide
            case 7: return 2;                       // hammer
            case 0xc: return 0xd;                   // Bob-omb explosion
            case 0xd: return big ? 0x10 : 0xf;      // Skewer
            case 0xf: return 0x11;                  // Banzai Bill
            case 0x10: return form == 0xe ? 0x11 : -1;  // Giant Mario's touch
            case 0x11: return 0xe;
            case 0x12: return shoe && big ? 6 : -1; // the Goomba's Shoe ground pound
            default: return -1;                     // kinds 6 and others: no damage
        }
    }
    // Landing hit (message 0x48 from a ground pound, FUN_00502e00) [C]: class 6 when the attacker is in state 0x23 or is a
    // Goomba's Shoe, 4 for small Mario (+0xb0 == 1), else 5.
    static int crateLandClass(bool small, bool shoe) { return shoe ? 6 : small ? 4 : 5; }
    // Ice / Crystal pictures follow the HP (FUN_00503e80: + 4 at HP 3-4, + 8 at HP <= 2) [C].
    void crateTakeDamage(int dmg) {
        if (dmg <= 0 || crateHp < 1 || crateHitAge == age) return;
        crateHitAge = age;
        crateHp -= dmg;
        crateDamage = crateHp >= 5 ? 0 : crateHp >= 3 ? 1 : 2;
    }
    // The point a crate's contents are kept relative to: X centre, Y bottom (the Crate's position +0x80 / +0x84) [C].
    float originX() const { return x + wTiles * 8.0f; }
    float originY() const { return y + hTiles * 16.0f; }
    // 6065 Crate state
    float vx = 0, vy = 0;
    bool onGround = false;
    int age = 0;
    // 6062 On/Off Button: Mario was on it last tick (press on landing only) [guess]
    bool stepped = false;

    void tick() { ++age; }

    // 6063 Pixel Art Wall Behavior, Demo 2.1 tick vf40 @004f6720 (shared with PixelArt) [C]. d = Mario's distance (@00569cc0:
    // 0 when the boxes overlap, else centre distance - (wallW + wallH) / 4 - (marioW + marioH) / 4). Returns the share of Opacity
    // to draw (0..1). Sets `vanish` for 2 (the caller puffs smoke and removes the wall). trollable: Behavior 1 fades only when
    // some tile under the wall is empty (@004f6bd0) [C; the tile kinds 0x42 / 0xb0.. it also accepts are not mapped, [I]].
    float wallAlpha = 1.0f;
    bool vanish = false;
    bool trollChecked = false, trollable = false;
    void tickWallBehavior(float d, bool canTroll) {
        auto clamp01 = [](float v) { return v < 0 ? 0.0f : v > 1 ? 1.0f : v; };
        auto fade = [&] { wallAlpha = d >= 150.0f ? 1.0f : clamp01(((d - 50.0f) * 0.5f + 50.0f) / 100.0f); };
        switch (behavior) {
            case 1:  // Fade if near & able to troll
                if (!canTroll) { wallAlpha = 1.0f; break; }
                fade();
                break;
            case 2:  // Disappear with smoke if near
                if (d < 32.0f) vanish = true;
                wallAlpha = 1.0f;
                break;
            case 3:  // Blinking forever: 16 ticks hidden, 16 shown, hidden first
                wallAlpha = age % 32 < 16 ? 0.0f : 1.0f;
                break;
            case 5:  // Appear if near: full under 20, fading out to nothing at 70
                wallAlpha = d < 20.0f ? 1.0f : d >= 70.0f ? 0.0f : 1.0f - clamp01(2.0f * (d - 20.0f) / 100.0f);
                break;
            case 4:  // Do nothing
                wallAlpha = 1.0f;
                break;
            default:  // 0 Fade if near (FUN_004f6da0): 25% at d 0, full from 150. Unknown values land here too, as in 2.1's switch [C]
                fade();
                break;
        }
    }

    // 6044 / 6063: which frame is shown. One frame every Delay ticks (Delay < 1 counts as 1, attachable vf8 [C]), then
    // AnimationBase added [guess].
    // 64-bit with Delay clamped to 1..0x7fff: level numbers can be anything (an internet level must not crash or overflow).
    int animFrame() const {
        const std::int64_t n = static_cast<std::int64_t>(ids.size());
        if (n <= 0) return -1;
        const std::int64_t d = delay < 1 ? 1 : delay > 0x7fff ? 0x7fff : delay;
        const std::int64_t a = age < 0 ? 0 : age;
        return static_cast<int>(((a / d + animBase) % n + n) % n);
    }
    const std::string& currentId() const {
        static const std::string none;
        const int f = animFrame();
        return f < 0 ? none : ids[static_cast<size_t>(f)];
    }

    // Rectangle in pixels: Wall / Crate / Camera Boundary.
    // 6063 Pixel Art Wall: X is the centre of the whole Width x Height block and Y its bottom, like the Crate (measured in Demo
    // 2.1 captures, "Splunkin Groveyard": a 64x64 tree at (320,176) draws x 289-351 bottom 175; a 29-wide ground strip at
    // X 232 draws 0..464) [C, measured]. The block is Width x Height copies of the picture (largest frame) times Scale.
    float left() const { return type == 6063 ? x - width() * 0.5f : x; }
    float top() const { return type == 6063 ? y - height() : y; }
    float width() const {
        if (type == 6065) return wTiles * 16.0f;  // Crate: Width x Height tiles (Demo 2.1 box FUN_00503f80 [C], default 3 x 3)
        if (type == 6063) return (wPx > 0 ? wPx : 16.0f) * wTiles;
        return wPx > 0 ? wPx : wTiles * 16.0f;
    }
    float height() const {
        if (type == 6065) return hTiles * 16.0f;
        if (type == 6063) return (hPx > 0 ? hPx : 16.0f) * hTiles;
        return hPx > 0 ? hPx : hTiles * 16.0f;
    }
    float right() const { return left() + width(); }
    float bottom() const { return top() + height(); }

    // 6053 Camera Boundary: Demo 2.1 class CameraBoundary [C] (factory case 0x17a5; keys Width / Height / Direction /
    // UnlockCondition, Width and Height default 1). Direction options "Right ->", "Left <-", "Bottom", UnlockCondition options
    // "Destroy any attached block", "Destroy all attached block", "Touch boundary" [C: Mario.exe strings; the index order is
    // inferred from the option tables]. Its methods are not in the export, so the lock rule below is [guess]: until it unlocks,
    // the view may not scroll past the boundary in its Direction. (It used to be a rectangle the view was pinned inside: a
    // 1 x 3 boundary centred the view on a 16 px strip whenever Mario crossed it - the "camera froze" in Thwomp Caves.)
    int camDir = 0;      // 0 Right, 1 Left, 2 Bottom
    int unlockCond = 0;  // 0 any attached block destroyed, 1 all destroyed, 2 Mario touches it
    bool unlocked = false;
    bool blocksScanned = false;
    std::vector<std::pair<int, int>> blocks;  // the solid tiles inside it when the level started ("attached blocks", [guess])

    bool contains(float px, float py) const { return px >= left() && px < right() && py >= top() && py < bottom(); }
    bool touches(float l, float t, float r, float b) const { return l < right() && r > left() && t < bottom() && b > top(); }
    // Mario's centre is beyond it in its Direction (walked under / over it without touching): that opens it too (ours), so
    // the view never stays held back and then has to catch up a whole screen.
    bool passedBy(float marioX, float marioY) const {
        return camDir == 2 ? marioY > bottom() : camDir == 1 ? marioX < left() : marioX > right();
    }

    // While locked: keep the view on Mario's side of the boundary. Only while the boundary's span overlaps the view across
    // its direction, and only from the side Mario is on (he may already be past it, e.g. after a pipe). [guess]
    // Once open, the held view catches up at most kCatchStep px a tick past the camera's own easing (ours: no whoosh across
    // a screen); `held` is where the view was held, `catching` until the view's own follow is slower than that.
    static constexpr double kCatchStep = 8.0;
    bool catching = false;
    double held = 0;
    void lockCamera(double& camX, double& camY, int viewW, int viewH, float marioX, float marioY) {
        if (unlocked) {
            if (!catching) return;
            double& v = camDir == 2 ? camY : camX;
            const double sign = camDir == 1 ? -1.0 : 1.0;  // Left catches up leftwards
            if ((v - held) * sign > kCatchStep) {
                v = held + sign * kCatchStep;
                held = v;
            } else {
                catching = false;
            }
            return;
        }
        if (camDir == 2) {  // Bottom: the view's bottom edge stays at or above the boundary's bottom
            if (marioY > bottom() || camX + viewW <= left() || camX >= right()) return;
            camY = std::min(camY, static_cast<double>(bottom()) - viewH);
            held = camY;
            catching = true;
            return;
        }
        if (camY + viewH <= top() || camY >= bottom()) return;
        if (camDir == 1) {  // Left: the view's left edge stays at or right of the boundary's left edge
            if (marioX < left()) return;
            camX = std::max(camX, static_cast<double>(left()));
        } else {  // Right: the view's right edge stays at or left of the boundary's right edge
            if (marioX > right()) return;
            camX = std::min(camX, static_cast<double>(right()) - viewW);
        }
        held = camX;
        catching = true;
    }

    // 6059 Magnet: a real Demo 2.1 class, Magnet (EventObjectBase; event factory FUN_004cdfc0 case 0x17ab, 300 bytes) [C]. It
    // does nothing while playing: once, at stage start (FUN_00591a00, called from the stage setup FUN_0057ec40 [C]), every
    // object of the enemy / item / event / ... lists that is not a Magnet and whose vf 0x468 says yes (0044e220 = always yes
    // for enemies, items, crates, events [C, RTTI vtables of bin/demo2.1 Mario.exe]) and whose box touches the magnet's box
    // grown 16 px up and shrunk 4 px at the bottom gets state 0x8a "HeldByMagnet"; then every Magnet is taken out of the
    // stage. So a magnet is INVISIBLE in play and holds what sits on it (authors put it one tile under an enemy in the air
    // and a pixel-art marker on it "to show you where all magnets are": BeginnerBrothers 3, Peach Lava Cave). Mario is
    // not in those lists: magnets never pull or hold him.
    //   Magnet box: 16 x 16 (vf 0x530 @004df600), placed like every event object: x - 8 .. x + 7, y - 15 .. y (@00483ed0).
    //   Held test: obj.l <= x + 7, x - 8 <= obj.r, obj.t <= y - 4, y - 31 <= obj.b (inclusive, whole pixels) [C].
    //   (l, t, r, b) is the object's box the same way: l = x - w / 2, r = x + w / 2 - 1, t = y - h + 1, b = y.
    static bool magnetHolds(float mx, float my, float l, float t, float r, float b) {
        const float ml = mx - 8.0f, mr = mx + 7.0f, mt = my - 15.0f - 16.0f, mb = my - 4.0f;
        return l <= mr && ml <= r && t <= mb && mt <= b;
    }

    // 6065 Crate: falls with gravity (cap 4 px/tick) against tile collision; solid(tx, ty) says whether a tile blocks. [guess]
    using SolidFn = std::function<bool(int, int)>;
    static constexpr float kCrateMaxFall = 4.0f;
    // Try to move sideways by dx; returns how far it really moved (0 if a wall is in the way).
    float pushX(float dx, const SolidFn& solid) {
        if (dx == 0) return 0;
        const int r0 = static_cast<int>(std::floor(y / 16.0f)), r1 = static_cast<int>(std::floor((y + height() - 0.01f) / 16.0f));
        const float from = dx > 0 ? x + width() - 0.001f : x, to = dx > 0 ? x + width() + dx - 0.001f : x + dx;
        const int c0 = static_cast<int>(std::floor(from / 16.0f)), c1 = static_cast<int>(std::floor(to / 16.0f));
        for (int col = c0 + (dx > 0 ? 1 : -1); dx > 0 ? col <= c1 : col >= c1; col += dx > 0 ? 1 : -1)
            for (int ty = r0; ty <= r1; ++ty)
                if (solid(col, ty)) {  // stop flush against the first blocking tile
                    const float flush = dx > 0 ? col * 16.0f - width() : (col + 1) * 16.0f;
                    const float moved = flush - x;
                    if ((dx > 0 && moved <= 0) || (dx < 0 && moved >= 0)) return 0;
                    x = flush;
                    return moved;
                }
        x += dx;
        return dx;
    }
    // Water (Beta 5.1): Demo 2.1 crate gravity FUN_00503a20 [C] (in the Crate method block 00501000-00504400): out of
    // water gravity x1, cap 4 (vf 0x138(1, 4)); in water, rising faster than 0.5 -> gravity x1, cap 2 (vf 0x138(1, 2));
    // otherwise vy += gravity x 0.25 / 3 + a random lift in [-0.17, -0.02] ((rand*rand % 16) / 100 - 0.17), capped at
    // 1/3 down. The /3 is the branch for object kind 0x14, which the Demo maps the Crate (0x17b1) to [I]; the lift's
    // base takes a field (+0xc0 of the body) as 0 [I]. rnd = the caller's rand(). The water test point is the caller's.
    void tickCrate(float gravity, float stageH, const SolidFn& solid, bool inWater = false, uint32_t rnd = 0) {
        if (!inWater) vy = std::min(vy + gravity, kCrateMaxFall);
        else if (vy <= -0.5f) vy = std::min(vy + gravity, 2.0f);
        else vy = std::min(vy + gravity * 0.25f / 3.0f + static_cast<float>(rnd % 16u) / 100.0f - 0.17f, 1.0f / 3.0f);
        const int c0 = static_cast<int>(std::floor(x / 16.0f)), c1 = static_cast<int>(std::floor((x + width() - 0.01f) / 16.0f));
        if (vy < 0) {  // floating up: stop under a solid tile
            const int row = static_cast<int>(std::floor((y + vy) / 16.0f));
            for (int c = c0; c <= c1; ++c)
                if (solid(c, row)) {
                    y = (row + 1) * 16.0f;
                    vy = 0;
                    onGround = false;
                    return;
                }
            y += vy;
            onGround = false;
            return;
        }
        const float nb = y + height() + vy;
        const int row = static_cast<int>(std::floor(nb / 16.0f));
        onGround = false;
        if (vy > 0) {
            for (int c = c0; c <= c1; ++c)
                if (solid(c, row)) {
                    y = row * 16.0f - height();
                    vy = 0;
                    onGround = true;
                    break;
                }
        }
        if (!onGround) y += vy;
        if (y > stageH + 64.0f) { active = false; }  // fell out of the stage
    }

    // Crates are solid to each other: Demo 2.1 moves a crate through the same object sweep as everything else (slot 0x60,
    // FUN_00561b80) and the Crate's "solid on this side" answer (FUN_00503db0) is yes for any mover [C]. So a pushed (or
    // magnet-pulled) crate stops against the next crate, and a crate never sinks into, or floats up into, another one.
    // Before, only a crate falling from above onto another's top was stopped: a crate floating up in water rose into the one
    // stacked on it, and a pushed crate slid into its neighbour (Beta 6, crates overlapping in water levels).
    static bool isCrate(const StageGizmo& g) { return g.active && g.type == 6065; }
    // How much of a sideways move dx is free before this crate's side meets another crate it is level with.
    float crateRoomX(float dx, const std::vector<StageGizmo>& all) const {
        for (const StageGizmo& d : all) {
            if (&d == this || !isCrate(d) || !(top() < d.bottom() - 0.01f && bottom() > d.top() + 0.01f)) continue;
            if (dx > 0 && d.left() >= right() - 0.01f) dx = std::min(dx, std::max(0.0f, d.left() - right()));
            if (dx < 0 && d.right() <= left() + 0.01f) dx = std::max(dx, std::min(0.0f, d.right() - left()));
        }
        return dx;
    }
    // After this crate moved: out of any crate it now overlaps. Its middle above the other's: it sits on that crate's top
    // (stops falling). Below it while rising (floating): its top stops at that crate's bottom.
    // `prevY` = this crate's y before this tick's move. A crate it already overlapped there (placed overlapping in the editor)
    // is left alone: Demo 2.1's sweep only stops a move INTO a solid, so two crates placed 8 px into each other both stay on
    // the floor (Pumpkin_Patch_Panic x 296: draw-queue dump, both bottoms at 208) [T]. Before, the second one was lifted
    // onto the first's top (32 px too high).
    void settleOnCrates(const std::vector<StageGizmo>& all, float prevY) {
        const float curY = y;
        for (const StageGizmo& d : all) {
            if (&d == this || !isCrate(d)) continue;
            if (!(left() < d.right() - 0.01f && right() > d.left() + 0.01f && top() < d.bottom() && bottom() > d.top())) continue;
            if (curY == prevY) continue;  // no vertical move: nothing to settle (sideways moves stop in crateRoomX)
            if (std::min(prevY + height(), d.bottom()) - std::max(prevY, d.top()) > 0.01f) continue;  // inside it already
            if (top() + bottom() < d.top() + d.bottom()) {
                y = d.top() - height();
                if (vy > 0) vy = 0;
                onGround = true;
            } else if (vy < 0) {
                y = d.bottom();
                vy = 0;
            }
        }
    }
    // The box enemies and items collide with (TileCollision.h SolidBox).
    SolidBox solidBox() const { return {left(), top(), right(), bottom()}; }
};

// Mario against a solid rectangle (Pixel Art Wall, Crate). dx = how far Mario must move horizontally to leave it (0 if
// none); landOn = he is standing on the top, landY = the feet height then; headHit = his head came up into the bottom,
// headY = the bottom then. Top and bottom contact are settled BEFORE the sideways push (Beta 5.1 crate jitter: a fast
// fall or a jump into the underside used to shove him sideways). vy is this tick's speed, so mb - vy / mt - vy is where
// the feet / head were a tick ago. [guess]
struct SolidHit {
    bool hit = false, landOn = false, headHit = false;
    float dx = 0, landY = 0, headY = 0;
};
inline SolidHit resolveAgainstRect(float ml, float mt, float mr, float mb, float vy, float rl, float rt, float rr, float rb) {
    SolidHit h;
    if (!(ml < rr && mr > rl && mt < rb && mb > rt)) return h;
    h.hit = true;
    if (vy >= 0 && (mb - rt <= 6.0f || mb - vy <= rt + 0.5f)) {  // was above the top a tick ago (or barely in): land
        h.landOn = true;
        h.landY = rt;
        return h;
    }
    // Rising and the head only slightly into the bottom (<= 6 px, and less than the side overlap): a head hit too. Swimming
    // changes vy after the move (stroke / sink), so "where the head was a tick ago" is off there and the old test sent Mario
    // sideways (#95). Mirrors the 6 px landing tolerance above. [guess, verify vs 2.1]
    const float depthUp = rb - mt, sideOverlap = std::min(mr - rl, rr - ml);
    if (vy < 0 && (mt - vy >= rb - 0.5f || (depthUp <= 6.0f && depthUp <= sideOverlap))) {  // was below the bottom a tick ago, rising: bump the head
        h.headHit = true;
        h.headY = rb;
        return h;
    }
    const float mc = (ml + mr) * 0.5f, rc = (rl + rr) * 0.5f;
    h.dx = mc < rc ? -(mr - rl) : (rr - ml);  // out to the side he came from
    return h;
}

}  // namespace mvr
