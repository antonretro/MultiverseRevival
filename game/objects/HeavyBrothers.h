#pragma once
#include "game/objects/SledgeBrothers.h"

namespace mvr {

// 3077 Heavy Boomerang Bro, 3078 Heavy Fire Bro, 3079 Heavy Ice Bro.
// Original: HeavyBoomerangBro / HeavyFireBro / HeavyIceBro (Demo 2.1 enemy factory FUN_00461130 cases 0xc05, 0xc06,
// 0xc07; each ctor calls FUN_004751f0 (base, not named) and sets its own vftable and +0x5a = 120 [C]; size 0x16c [C]
// for 3077 and 3078). Class bodies are unnamed in the demo export, so the numbers below are [guess] unless marked.
// Status: [C] class names and factory cases; the rest [guess] unless marked.
// E4 (demo 2.1): all three are HammerBro-family classes. Their ctor calls FUN_004751f0, the HammerBro base ctor (it writes
// HammerBro::vftable, type 0xbc7, hammer id 0xfa3) [C]; they then set the throw counter +0x5a = 120 [C] (the base sets 60,
// `_global.c` l.81019) and their own bullet id at +0x58 (3077 0xfa9, 3079 0xfab, 3078 -1) [C]. The vtables (found from the
// MSVC RTTI in Mario.exe, see docs/object_index.md E4) match HammerBro in all but 7-10 slots. Fire overrides the
// throw slot (FUN_004848c0 -> FUN_00484900): a fireball (bullet 0xfa1 = 4001) every 48 ticks once the reload is 0 [C].
//   body      the Sledge Bro hopper (SledgeBrothers): patrol, hop, landing quake that stuns Mario on the ground.
//             The Sledge Bro is also a HammerBrothers subclass in 2019 [C], so the body is an inferred match [I], not read
//             from the heavy class.
//   attack    the Sledge Bro's throw timer, but the thing thrown is the Bro's own projectile:
//             Boomerang -> Boomerang (bullet 4009 / 0xfa9, the ctor writes 0xfa9 to +0x58 [C]),
//             Fire      -> Fireball,
//             Ice       -> IceBall (bullet 4011 / 0xfab, the ctor writes 0xfab to +0x58 [C]).
//             Fire ctor writes -1 to +0x58, so no bullet id is set for it [C].
//   hp        2 stomps [guess]; the 2nd stomp (or a fireball / star) defeats it. Side touch hurts.
//   art       Enemy.sprite Sledge frames (100-103) until the heavy frames are mapped [guess]
class HeavyBrothers {
public:
    enum class Kind { Boomerang, Fire, Ice };

    static constexpr int kStompsToDefeat = 2;   // [guess]
    static constexpr int kFireReload = 48;      // [C] demo FUN_00484900: param_1[0x56] = 0x30 after each fireball
    static constexpr int kStartCounter = 120;   // [C] demo heavy ctors: throw counter +0x5a = 0x78
    static constexpr int kFireBulletId = 0xfa1; // [C] demo FUN_00484900 passes 0xfa1 (4001 Fireball) to FUN_0058d510
    static constexpr int kBoomerangBulletId = 0xfa9;  // [C] +0x58 of HeavyBoomerangBro (4009)
    static constexpr int kIceBulletId = 0xfab;        // [C] +0x58 of HeavyIceBro (4011)

    static Kind kindOf(int type) {
        return type == 3078 ? Kind::Fire : type == 3079 ? Kind::Ice : Kind::Boomerang;
    }

    HeavyBrothers(int type, float feetX, float feetY, unsigned seed)
        : kind(kindOf(type)), body(feetX, feetY, seed) {}

    // Called once a tick with the Sledge body's throw roll. Fire obeys the 48-tick reload [C]; the other two throw on
    // every roll as before [guess for their interval]. Returns true when a projectile leaves the hand this tick.
    bool throwsNow(bool rollWantsThrow) {
        if (kind != Kind::Fire) return rollWantsThrow;
        // Same order as FUN_00484900: fire when the reload is 0, else count it down.
        const bool fire = rollWantsThrow && fireReload_ == 0;
        if (fire) fireReload_ = kFireReload;
        if (fireReload_ > 0) --fireReload_;  // the decomp counts down in the same call that fires
        return fire;
    }

    // A stomp: returns true when this stomp defeats the Bro (it is knocked away like the Sledge Bro).
    bool stomp(float marioX) {
        if (--stompsLeft_ > 0) return false;
        body.knockAway(marioX);
        return true;
    }
    int stompsLeft() const { return stompsLeft_; }

    Kind kind;
    SledgeBrothers body;

private:
    int stompsLeft_ = kStompsToDefeat;
    int fireReload_ = 0;
};

}  // namespace mvr
