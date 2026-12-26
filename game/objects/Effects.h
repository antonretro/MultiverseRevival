#pragma once
#include <algorithm>
#include <cmath>

namespace mvr {

// Short sprite effects of the original's effect factory (Demo 2.1 effect ids 5001+; classes in the v5.22 decomp).
// All numbers [C] from decomp/Effect<Name>.c (v5.22 addresses) unless marked. An effect lives a fixed number of ticks; `age`
// starts at -delay (Twinkle's vf32 re-bases it that way) and the effect is hidden while age < 0.
//   Dust      5009 / 0x1391  ctor @0x0054f190, frame vf223 @0x0054f250, draw vf40 @0x0054f620
//     frame = Effect.sprite 0x20 + {3,3,3,3,3,3,3,3,2,2,1,1,0,0}[age] (DAT_008776c4), 14 ticks; for age < 8 the size is
//     (age / 16 + 0.5) x its scale; after age 8 the colour alpha falls 0x10 a tick; layer 0x32.
//     Demo 2.1 is the same [C]: frame FUN_004c7c50 (0x1391 -> base 0x20, + DAT_00be0198 = {3,3,3,3,3,3,3,3,2,2,1,1,0,0}),
//     draw FUN_004c7af0 (age < 8: size x (age * 0.0625 [DAT_00c32584] + 0.5 [DAT_00c325e4]); age > 8: alpha - (age - 8) * 0x10),
//     end FUN_004c7a60 (age 14). So the SMB puff (frame 0x23, 13 x 15) is 0.5, 0.5625 ... 0.9375 x for ages 0-7, then 1 x
//     while it shrinks frame by frame and fades. In pixel styles we round each drawn size to whole source pixels
//     (pixelScale; ours, Anthony: "never smooth or blurry"), so 13 x 15 at 0.5 is 7 x 8, never 6.5 x 7.5.
//   Twinkle   5015 / 0x1397  ctor @0x00550230, frame vf223 @0x00550300, draw vf40 @0x00550880
//     frame = Effect.sprite 0x2e + {0,0,1,1,3,3,2,2,2,2,3,3,3,3,4,4,0,0}[age], 18 ticks, layer 0x32 (default).
//   Hit       5011 / 0x1393  ctor @0x0054f800, frame vf223 @0x0054f930 (always 0x28), size vf225 @0x0054f8a0, vf32 @0x0054f9f0
//     one frame (Effect.sprite 0x28), 13 visible ticks (removed at age 13); mirrored on ages 2 and 3; from age 8 the scale
//     drops 0.1 a tick (DAT_0078f89c = 0.1); layer 0x32.
//   FireBoom  5004 / 0x138c  ctor @0x0054dfb0, frame vf223 @0x0054e060, end vf32 @0x0054e1c0
//     frame = Effect.sprite 0x0f + min(age / 2, 2) (15, 15, 16, 16, 17 ...), removed at age 7 (variant 0x138d adds the
//     "Cannon" sound at age 0; not built).
// Where the original spawns them (call sites of FUN_0055e080, Demo 2.1): Dust 50, Twinkle 43 (18 in FUN_004bd640), Hit 12,
// FireBoom 8. Our spawn points are [I] and listed where they are wired (LevelViewerEffects.cpp).
//   Moon3Up   the 3UP Moon's "3UP" sign: Effect.sprite frame 151 (devlog 2023-12-31, neoarc: "effect in Effect.sprite index 151")
//     [doc]; it rises 0.5 px a tick for 48 ticks from above Mario's head [I] (the Moon3UP class body is not in the Demo export).
//   Pop       5008 / 0x1390  ctor @0x0054f070, frame vf223 @0x0054f110, end vf32 @0x0054f150 (v5.22)
//     frame = Effect.sprite 0x1c + {0,0,1,1,2,2,3,3}[age] (DAT_008776a4), 0x1f from age 8; at age 8 it ends (state 0x76).
//     Demo 2.1 spawns one per enemy the goal clears away (FUN_005ca270, every goal state's entry) [C].
// The second batch is Demo 2.1's own small effects (classes Effect<Name>; numbers and frames [C], Effect.sprite):
//   AirBubble 5006      frame 0x13, rises 0 or 1 px a tick at random, gone when it leaves the water
//   SpinSplash 5045     the air spin's sparkle, 26 ticks, frames 0x6b.. two ticks each
//   EggShell 5007       four pieces (variant 0-3), frame 0x14 + variant, + 4 after age 16
//   Bones 5014          Dry Bones 0-2 (0x2b..), Fish Bone 3-5 (0x3d..): vy += 0.125 below 4
//   ChainBits 5029      the Chain Chomp's chain, frame 0x43
//   FireDust 5040       the lava ball's sparks, 14 ticks, 0x60 + (age % 10) / 2, then 100
//   FireSplash 5041     the lava ball leaving / entering lava, 70 ticks, 0x65 + a frame table, grows for 8 ticks
//   MagicRing 5036      Magikoopa's shot, 10 ticks, 0x4b + age / 2, twice the size
//   MagicFlash 5038     Magikoopa vanishing / appearing, 25 ticks, 0x55-0x57 with 0x58-0x5a over it
//   MegaRing 5068, MegaStar 5067  growing with the Mega Mushroom: 80 and 60 ticks
//   IceDebris 5057-5059 a frozen block breaking: three pieces (0x85-0x87) thrown up, each turning at its own speed
//   Paralyze 5028       two sparks beside something stunned, 24 ticks, 0x37 / 0x38 in turn, the left one mirrored
//   Leaf 5046-5047      what the wind carries: constant speed, 0x78 / 0x79 with an empty picture between them as it tumbles, faster in a
//                       strong wind, once or twice the size; gone 128 px off the screen
enum class FxKind {
    Dust, Twinkle, Hit, FireBoom, Moon3Up, Pop,
    AirBubble, SpinSplash, EggShell, Bones, ChainBits, FireDust, FireSplash, MagicRing, MagicFlash, MegaRing, MegaStar, IceDebris, Paralyze, Leaf
};

struct Effect {
    FxKind kind = FxKind::Dust;
    float x = 0, y = 0;  // centre, world px
    int age = 0;         // negative = waiting
    float vx = 0, vy = 0;   // px per tick (the second batch)
    float size = 1;         // leaves: 1 or 2
    float turn = 0;         // degrees per tick (ice pieces)
    int variant = 0;        // which piece of a broken thing
    bool classic = false;   // the Classic pack's falling eggshell; other styles' shells slow down and shrink [C]

    static int life(FxKind k) {
        switch (k) {
            case FxKind::Dust: return 14;
            case FxKind::Twinkle: return 18;
            case FxKind::Hit: return 13;
            case FxKind::FireBoom: return 7;
            case FxKind::Moon3Up: return 48;
            case FxKind::Pop: return 9;  // ages 0..8; ends at age 8 [C], the last frame 0x1f shows one tick [I]
            case FxKind::AirBubble:
            case FxKind::EggShell:
            case FxKind::Bones:
            case FxKind::IceDebris:
            case FxKind::Leaf:
            case FxKind::ChainBits: return 600;  // gone off the stage or out of the water long before (LevelViewer::updateEffects)
            case FxKind::SpinSplash: return 26;
            case FxKind::FireDust: return 14;
            case FxKind::FireSplash: return 70;
            case FxKind::MagicRing: return 10;
            case FxKind::MagicFlash: return 25;
            case FxKind::MegaRing: return 80;
            case FxKind::MegaStar: return 60;
            case FxKind::Paralyze: return 24;
        }
        return 0;
    }
    // Pieces that fall until they are off the stage.
    bool falls() const { return kind == FxKind::EggShell || kind == FxKind::Bones || kind == FxKind::ChainBits || kind == FxKind::IceDebris; }
    float rise() const { return kind == FxKind::Moon3Up && age > 0 ? age * 0.5f : 0.0f; }  // px above the spawn point
    void tick() {
        ++age;
        if (age <= 0) return;
        switch (kind) {
            case FxKind::AirBubble:
            case FxKind::MagicFlash: {  // up 0 or 1 px at random [C]; the roll is our own, so a replay stays the same
                uint32_t h = static_cast<uint32_t>(age) * 2654435761u ^ static_cast<uint32_t>(static_cast<int>(x)) * 40503u;
                h ^= h >> 15;
                vy = (h & 1u) != 0 ? -1.0f : 0.0f;
                break;
            }
            case FxKind::EggShell:
                if (classic) vy += 0.25f;
                else { vx *= 0.95f; vy *= 0.85f; }
                break;
            case FxKind::Bones:
                if (vy < 4.0f) vy += 0.125f;
                break;
            case FxKind::ChainBits:
                if (vy < 0) vy += 0.1f;
                else if (vy < 3.0f) vy += 0.2f;
                else vx *= 0.95f;
                break;
            case FxKind::IceDebris:  // FUN_004cb6f0 [C]
                if (vy < 0) vy += 0.125f;
                else if (vy < 5.0f) vy += 0.1f;
                else vx *= 0.95f;
                break;
            case FxKind::MegaStar:
                vx *= 0.975f;
                vy += 0.04f;
                break;
            default: break;
        }
        x += vx;
        y += vy;
    }
    bool done() const { return age >= life(kind) || (kind == FxKind::EggShell && !classic && age >= 24); }
    // Degrees: bones turn as they fly outside the Classic pack [C: 12 x vx x age].
    float angle() const { return kind == FxKind::IceDebris ? turn * static_cast<float>(std::max(0, age)) : kind == FxKind::Bones && !classic ? vx * 12.0f * static_cast<float>(age) : 0.0f; }
    // The picture drawn over the first one (Magikoopa's flash: a ring over the lines), or -1.
    int overFrame() const {
        if (kind != FxKind::MagicFlash || !visible()) return -1;
        return age < 8 ? 0x58 : age < 16 ? 0x59 : 0x5a;
    }
    bool visible() const { return age >= 0 && !done(); }
    // Effect.sprite frame, or -1 when not shown.
    int frame() const {
        if (!visible()) return -1;
        static constexpr int kDust[14] = {3, 3, 3, 3, 3, 3, 3, 3, 2, 2, 1, 1, 0, 0};
        static constexpr int kTwinkle[18] = {0, 0, 1, 1, 3, 3, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 0, 0};
        switch (kind) {
            case FxKind::Dust: return 0x20 + kDust[age];
            case FxKind::Twinkle: return 0x2e + kTwinkle[age];
            case FxKind::Hit: return 0x28;
            case FxKind::FireBoom: return 0x0f + std::min(age / 2, 2);
            case FxKind::Moon3Up: return 151;
            case FxKind::Pop: return age < 8 ? 0x1c + age / 2 : 0x1f;
            case FxKind::AirBubble: return 0x13;
            case FxKind::SpinSplash: return 0x6b + age / 2;
            case FxKind::EggShell: return 0x14 + variant + (age > 16 ? 4 : 0);
            case FxKind::Bones: return variant < 3 ? 0x2b + variant : 0x3a + variant;
            case FxKind::ChainBits: return 0x43;
            case FxKind::FireDust: return age > 10 ? 100 : 0x60 + (age % 10) / 2;
            case FxKind::FireSplash: {  // the table at 00be6510 [C]
                if (age < 8) return 0x65;
                if (age < 24) return 0x66;
                if (age < 36) return 0x67;
                if (age < 52) return 0x68 + ((age - 36) / 4) % 2;
                return 0x68 + ((age - 52) / 2) % 2;
            }
            case FxKind::MagicRing: return 0x4b + age / 2;
            case FxKind::MagicFlash: return age < 8 ? 0x55 : age < 16 ? 0x56 : 0x57;
            case FxKind::MegaRing: return age > 60 && (age & 1) != 0 ? -1 : 0x95 + (age % 4) / 2;
            case FxKind::IceDebris: return 0x85 + variant;
            case FxKind::Paralyze: return 0x37 + (age & 1);
            case FxKind::Leaf: {  // FUN_004cb370 [C]
                const float speed = std::fabs(vx);
                const int step = (speed >= 12.0f ? age : speed >= 6.0f ? age / 2 : age / 4) % 4;
                return step == 0 ? 0x78 : step == 2 ? 0x79 : -1;
            }
            case FxKind::MegaStar: return age < 50 ? 0x90 + age / 10 : 0x94;
        }
        return -1;
    }
    float scale() const {
        if (kind == FxKind::Dust && age >= 0 && age < 8) return static_cast<float>(age) / 16.0f + 0.5f;
        if (kind == FxKind::Hit && age > 7) return std::max(0.0f, 1.0f - static_cast<float>(age - 7) * 0.1f);
        if (kind == FxKind::EggShell && age > 20) return std::max(0.0f, 1.0f - static_cast<float>(age - 20) * 0.2f);
        if (kind == FxKind::FireSplash && age >= 0 && age < 8) return static_cast<float>(age) * 0.0625f + 0.5f;
        if (kind == FxKind::MagicRing) return 2.0f;
        if (kind == FxKind::Leaf) return size;
        if (kind == FxKind::MegaRing && age >= 0) return 1.0f + static_cast<float>(age % 20) * 0.05f;
        return 1.0f;
    }
    // A scale snapped so a srcPx-wide (or tall) frame draws a whole number of source pixels, at least 1 (pixel styles; ours).
    static float pixelScale(float scale, int srcPx) {
        if (srcPx <= 0) return scale;
        return std::max(1.0f, std::round(scale * static_cast<float>(srcPx))) / static_cast<float>(srcPx);
    }
    int alpha() const {  // 0..255
        if (kind == FxKind::Dust && age > 8) return std::max(0, 255 - (age - 8) * 0x10);
        return 255;
    }
    bool flipX() const { return (kind == FxKind::Hit && age / 2 == 1) || (kind == FxKind::Paralyze && variant == 1); }
};

// The costume flying off when costume Mario is hit (ours, Anthony: "the costume does a parabola off of the screen, spins a
// little", like Mario Maker). Not in the decomp; every number is [guess]. The costume stays the original rule (becomes small,
// PowerDownHelmet sound); this is only the extra picture.
struct FlyingCostume {
    float x = 0, y = 0;          // feet, world px
    float vx = 0, vy = -4.6f;    // px / tick; up and away from where Mario faced
    float angle = 0;             // degrees
    int frame = 0, sheet = 0;    // costume sheet [0] / [1] (mirrored copy) and its frame
    bool flip = false;
    int age = 0;
    static constexpr float kGravity = 0.3f, kSpin = 7.0f;
    static constexpr int kMaxAge = 150;
    void tick() {
        ++age;
        vy += kGravity;
        x += vx;
        y += vy;
        angle += (vx < 0 ? -kSpin : kSpin);
    }
    bool done(float levelBottomPx) const { return age >= kMaxAge || y > levelBottomPx + 48.0f; }
};

// The 10 / 30 / 50 Coin's collect effect (v7.8 / 2023 exe, all [C]): BigCoin's pick-up FUN_005a4710 spawns EffectCoin
// (0x138a) with variant 0x13c4 / 0x13c5 / 0x13c6 at the coin. EffectCoin::vfunction38 @0043eea0: at age 0 the sound
// "BigCoin"; for ages 0..29 y += kHop[age] / 3 (kHop = the int table DAT_008ca970.. + 4, 5; divisor DAT_008ca4c4 = 3.0):
// a hop about 14 px up and 11 back down; vfunction238 @0043f250: Item.sprite frame 0x37 / 0x3b / 0x3f + (age % 12) / 3,
// a spin four times faster than the resting coin; at age 30 an EffectScore (0x1389) worth 1000 / 2000 / 5000 with
// vy -0.5 is made at the coin and the coin effect ends. (Sheet = Item: the variant switches the sprite slot to
// +0x3bc in vfunction8; the frames are BigCoin's own [I].)
struct BigCoinFx {
    static constexpr int kHop[30] = {-5, -5, -5, -4, -4, -4, -4, -3, -2, -2, -2, -1, -1, -1, 0,
                                     0,  0,  1,  1,  1,  2,  2,  2,  2,  3,  3,  4,  4,  4,  5};
    float x = 0, y = 0;  // the coin's anchor, world px
    int value = 10;      // 10 / 30 / 50
    int age = 0;
    int baseFrame() const { return value == 30 ? 0x3b : value == 50 ? 0x3f : 0x37; }
    int frame() const { return baseFrame() + (age % 12) / 3; }
    int points() const { return value == 30 ? 2000 : value == 50 ? 5000 : 1000; }
    void tick() {
        if (age < 30) y += static_cast<float>(kHop[age]) / 3.0f;
        ++age;
    }
    bool done() const { return age >= 30; }
};

// EffectScore (0x1389, v7.8 / 2023 exe [C]): adds its points at age 0 (AddScore; 10000+ is a 1UP instead), rises by its
// vy (-0.5 from the coin) and ends at age 48 (vfunction38 @0043e680). Drawn by FUN_0043e7b0 / FUN_0043ea20 from
// Effect.sprite: each digit d is frame kDigit[d] (DAT_008ca9b0 / 008caa00 + 0xc, -1: -1 means frame 0xd), left to right,
// each advancing by its frame's width, top at y - 8 (y - 6 under 1000).
struct ScoreFx {
    static constexpr int kDigit[10] = {13, 8, 9, -1, 10, 11, -1, -1, 12, -1};
    float x = 0, y = 0, vy = -0.5f;
    int points = 0;
    int age = 0;
    void tick() { y += vy; ++age; }
    bool done() const { return age >= 48; }
    static int digitFrame(int d) { const int f = (d >= 0 && d <= 9) ? kDigit[d] : -1; return f < 0 ? 0xd : f; }
};

}  // namespace mvr
