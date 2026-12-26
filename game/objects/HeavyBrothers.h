#pragma once
#include "game/objects/SledgeBrothers.h"

namespace mvr {

// 3077 Heavy Boomerang Bro, 3078 Heavy Fire Bro, 3079 Heavy Ice Bro.
// Original: HeavyBoomerangBro / HeavyFireBro / HeavyIceBro (Demo 2.1 enemy factory FUN_00461130 cases 0xc05, 0xc06,
// 0xc07; each ctor calls FUN_004751f0 (base, not named) and sets its own vftable and +0x5a = 120 [confirmed]; size 0x16c [confirmed]
// for 3077 and 3078). Class bodies are unnamed in the demo export, so the numbers below are [guess] unless marked.
// Status: [confirmed] class names and factory cases; the rest [guess] unless marked.
// E4 (demo 2.1): all three are HammerBro-family classes. Their ctor calls FUN_004751f0, the HammerBro base ctor (it writes
// HammerBro::vftable, type 0xbc7, hammer id 0xfa3) [confirmed]; they then set the throw counter +0x5a = 120 [confirmed] (the base sets 60,
// `_global.c` l.81019) and their own bullet id at +0x58 (3077 0xfa9, 3079 0xfab, 3078 -1) [confirmed]. The vtables (found from the
// MSVC RTTI in Mario.exe, see docs/object_index.md E4) match HammerBro in all but 7-10 slots. Fire overrides the
// throw slot (FUN_004848c0 -> FUN_00484900): a fireball (bullet 0xfa1 = 4001) every 48 ticks once the reload is 0 [confirmed].
//   body      the Sledge Bro hopper (SledgeBrothers): patrol, hop, landing quake that stuns Mario on the ground.
//             The Sledge Bro is also a HammerBrothers subclass in 2019 [confirmed], so the body is an inferred match [I], not read
//             from the heavy class.
//   attack    the Sledge Bro's throw roll, but the thing thrown is the Bro's own projectile:
//             Boomerang -> Boomerang (bullet 4009 / 0xfa9, the ctor writes 0xfa9 to +0x58 [confirmed]),
//             Fire      -> Fireball,
//             Ice       -> IceBall (bullet 4011 / 0xfab, the ctor writes 0xfab to +0x58 [confirmed]).
//             Fire ctor writes -1 to +0x58, so no bullet id is set for it [confirmed].
//             E6: Boomerang and Ice do NOT override the throw gate (slot 386 = HammerBro FUN_005aee50), so they use the
//             base reload: throw only at reload 0 with the roll, then the counter counts to 0x30 = 48 and resets [confirmed].
//             Their throw bodies are the base FUN_005af020 (Boomerang, bullet +0x58 = 0xfa9) and FUN_0049a110 (Ice,
//             bullet +0x58 = 0xfab) [confirmed]. Their throw speeds are set by the projectile classes, which were not read [guess].
//   hp        one stomp (or a fireball / star) defeats it [confirmed]. Side touch hurts.
//   art       Enemy.sprite Sledge frames (100-103) until the heavy frames are mapped [guess]
class HeavyBrothers {
public:
    enum class Kind { Boomerang, Fire, Ice };

    static constexpr int kStompsToDefeat = 1;   // [confirmed] Demo 2.1: the Hammer Bro stomp, no second hit
    static constexpr int kFireReload = 48;      // [confirmed] demo FUN_00484900: param_1[0x56] = 0x30 after each fireball
    static constexpr int kBaseReload = 48;      // [confirmed] base gate FUN_005aee50 resets the counter at 0x30 (Boomerang, Ice)
    static constexpr int kStartCounter = 120;   // [confirmed] demo heavy ctors: +0x5a = 0x78, the throw roll (1 in 120 a tick)
    static constexpr int kFireBulletId = 0xfa1; // [confirmed] demo FUN_00484900 passes 0xfa1 (4001 Fireball) to FUN_0058d510
    static constexpr int kBoomerangBulletId = 0xfa9;  // [confirmed] +0x58 of HeavyBoomerangBro (4009)
    static constexpr int kIceBulletId = 0xfab;        // [confirmed] +0x58 of HeavyIceBro (4011)

    static Kind kindOf(int type) {
        return type == 3078 ? Kind::Fire : type == 3079 ? Kind::Ice : Kind::Boomerang;
    }

    HeavyBrothers(int type, float feetX, float feetY, unsigned seed)
        : kind(kindOf(type)), body(feetX, feetY, seed) { body.setThrowChance(kStartCounter); }

    // Called once a tick with the Sledge body's throw roll. All three obey a 48-tick reload: Fire through its own
    // wrapper (FUN_004848c0 -> FUN_00484900, 0x30) [confirmed], Boomerang and Ice through the base gate (FUN_005aee50, 0x30) [confirmed].
    // The exact tick alignment of the base gate is [I]. Returns true when a projectile leaves the hand this tick.
    bool throwsNow(bool rollWantsThrow) {
        // Same order as FUN_00484900: fire when the reload is 0, else count it down.
        const bool fire = rollWantsThrow && reload_ == 0;
        if (fire) reload_ = kBaseReload;
        if (reload_ > 0) --reload_;  // the decomp counts down in the same call that fires
        return fire;
    }

    // A stomp: returns true when this stomp defeats the Bro (it is knocked away like the Sledge Bro).
    bool stomp(float marioX) {
        if (--stompsLeft_ > 0) return false;
        body.knockAway(marioX);
        return true;
    }
    int stompsLeft() const { return stompsLeft_; }
    int type() const { return kind == Kind::Fire ? 3078 : kind == Kind::Ice ? 3079 : 3077; }
    const char* holdAnimation() const { return kind == Kind::Fire ? "ThrowFire" : "AimWeapon"; }
    // Enemy.sprite pictures (FUN_004a48f0, 004a4be0, 004a4ef0) [C]: Boomerang 216 / 217, weapon in hand 218 / 219; Fire 220 / 221,
    // throwing 222; Ice 223 / 224, 225 / 226.
    int frame(uint64_t tick) const {
        const int step = static_cast<int>((tick % 16) / 8);
        const bool hold = body.holding();
        if (kind == Kind::Fire) return hold ? 222 : 220 + step;
        return (kind == Kind::Ice ? 223 : 216) + (hold ? 2 : 0) + step;
    }

    Kind kind;
    SledgeBrothers body;

private:
    int stompsLeft_ = kStompsToDefeat;
    int reload_ = 0;
};

}  // namespace mvr
