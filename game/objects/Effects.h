#pragma once
#include <algorithm>

namespace mvr {

// Short sprite effects of the original's effect factory (Demo 2.1 effect ids 5001+; classes in the v5.22 decomp).
// All numbers [C] from decomp/Effect<Name>.c (v5.22 addresses) unless marked. An effect lives a fixed number of ticks; `age`
// starts at -delay (Twinkle's vf32 re-bases it that way) and the effect is hidden while age < 0.
//   Dust      5009 / 0x1391  ctor @0x0054f190, frame vf223 @0x0054f250, draw vf40 @0x0054f620
//     frame = Effect.sprite 0x20 + {3,3,3,3,3,3,3,3,2,2,1,1,0,0}[age] (DAT_008776c4), 14 ticks; for age < 8 the size is
//     (age / 16 + 0.5) x its scale; after age 8 the colour alpha falls 0x10 a tick; layer 0x32.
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
enum class FxKind { Dust, Twinkle, Hit, FireBoom, Moon3Up };

struct Effect {
    FxKind kind = FxKind::Dust;
    float x = 0, y = 0;  // centre, world px
    int age = 0;         // negative = waiting

    static int life(FxKind k) {
        switch (k) {
            case FxKind::Dust: return 14;
            case FxKind::Twinkle: return 18;
            case FxKind::Hit: return 13;
            case FxKind::FireBoom: return 7;
            case FxKind::Moon3Up: return 48;
        }
        return 0;
    }
    float rise() const { return kind == FxKind::Moon3Up && age > 0 ? age * 0.5f : 0.0f; }  // px above the spawn point
    void tick() { ++age; }
    bool done() const { return age >= life(kind); }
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
        }
        return -1;
    }
    float scale() const {
        if (kind == FxKind::Dust && age >= 0 && age < 8) return static_cast<float>(age) / 16.0f + 0.5f;
        if (kind == FxKind::Hit && age > 7) return std::max(0.0f, 1.0f - static_cast<float>(age - 7) * 0.1f);
        return 1.0f;
    }
    int alpha() const {  // 0..255
        if (kind == FxKind::Dust && age > 8) return std::max(0, 255 - (age - 8) * 0x10);
        return 255;
    }
    bool flipX() const { return kind == FxKind::Hit && age / 2 == 1; }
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

}  // namespace mvr
