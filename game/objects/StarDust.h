#pragma once
#include <algorithm>

namespace mvr {

// Effect 5012 (0x1394) EffectStarDust: the puff an enemy leaves when a Safe Block (tile 138) kills it.
// Original: EffectStarDust ctor @ 0x0054fba0, frame vf223 @ 0x0054fc40, vf32 @ 0x0054fcf0, draw vf40 @ 0x0054fd30 (v5.22);
// the Safe Block spawn is the "ProcessHurtByStarBlock" routine (Demo 2.1 FUN_004a5cf0 / FUN_005aa3a0 -> FUN_005a91a0).
//   frame        Effect sheet frame 0x29 + (age & 1): 41, 42 alternating each tick                              [C]
//   lifetime     0x16 = 22 ticks, then it is removed (vf32 switches it to state 0x76 at age 0x16)              [C]
//   fade         from age 0x13 the colour alpha drops 0x30 a tick (0x30000000 on the ARGB word)                  [C]
//   spawn        two puffs per kill, at the enemy's middle: scale x +1.0 and -1.0 (mirror), 0.3 in the second
//                field (FUN_005a91a0 local_78 / local_74)                                                        [C values, meaning I]
//   drift        none is read from the class itself; we move each puff sideways by `dir` * 0.3 px a tick         [guess]
//   ours         the enemy itself goes to the usual knocked-away state (original state 0xaa); no coin spawns.    [I]
struct StarDust {
    float x = 0, y = 0;
    int dir = 1;  // +1 / -1: the mirror of the scale x field
    int age = 0;
    static constexpr int kLife = 0x16;
    static constexpr int kFirstFrame = 0x29;

    void tick() { ++age; x += static_cast<float>(dir) * 0.3f; }
    bool done() const { return age >= kLife; }
    int frame() const { return kFirstFrame + (age & 1); }
    // 255 until age 0x12, then 0x30 less each tick (clamped).
    int alpha() const { return age <= 0x12 ? 255 : std::max(0, 255 - (age - 0x12) * 0x30); }
};

}  // namespace mvr
