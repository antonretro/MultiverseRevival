#pragma once
#include "game/objects/SledgeBrothers.h"

namespace mvr {

// 3077 Heavy Boomerang Bro, 3078 Heavy Fire Bro, 3079 Heavy Ice Bro.
// Original: HeavyBoomerangBro / HeavyFireBro / HeavyIceBro (Demo 2.1 enemy factory FUN_00461130 cases 0xc05, 0xc06,
// 0xc07; each ctor calls FUN_004751f0 (base, not named) and sets its own vftable and +0x5a = 120 [C]; size 0x16c [C]
// for 3077 and 3078). Class bodies are unnamed in the demo export, so the numbers below are [guess] unless marked.
// Status: [C] class names and factory cases; the rest [guess] unless marked.
//   body      the Sledge Bro hopper (SledgeBrothers): patrol, hop, landing quake that stuns Mario on the ground (the
//             quake is the Sledge Bro's, inherited unchanged) [guess: the heavy bros share the Sledge Bro's body]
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

    static constexpr int kStompsToDefeat = 2;  // [guess]

    static Kind kindOf(int type) {
        return type == 3078 ? Kind::Fire : type == 3079 ? Kind::Ice : Kind::Boomerang;
    }

    HeavyBrothers(int type, float feetX, float feetY, unsigned seed)
        : kind(kindOf(type)), body(feetX, feetY, seed) {}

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
};

}  // namespace mvr
