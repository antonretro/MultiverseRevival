#pragma once
// Demo 2.1's "can this object be hit by attack kind k" rules, one place for every hit loop (docs/interaction_matrix.md).
//
// Source [C]: every RTTI class's vtable in Demo 2.1 Mario.exe, slot 254 (+0x3f8). An attacker asks the target this before it
// sends message 0x4a (attack) with the kind; a "no" means the attack passes through or bounces off (a fireball plays
// "HitBlock"). The function addresses are the slot-254 bodies in the Demo 2.1 decomp. Who sends each kind is [C] from the
// callers of +0x3f8 with a constant (FireBall slot 358 sends 2, ThrowingHammer 7, ...).
//
// The block bump (message 0x33) is a different path: the stage's block hit FUN_0058a210 sends 0x33 to every object standing
// on the hit block whose slot 252 (+0x3f0) and slot 230 (+0x398) say yes, and flips its sideways speed (x -1.0, DAT_00c329d0)
// when it moves toward the block's centre [C]. bumpable() below is slot 252.
#include <initializer_list>

namespace mvr::hit {

// Attack kinds (message 0x4a payload). Names say who sends them in Demo 2.1 [C] unless marked.
enum Kind : int {
    Tail = 1,          // Raccoon / Tanooki tail (FUN_004584b0)
    Fireball = 2,      // FireBall slot 358 (FUN_0044efa0)
    YoshiFire = 4,     // YoshiFire slot 358 (FUN_00454f60)
    Shell = 5,         // a kicked shell (FUN_004686a0), Blue Shell / player slides (player slots 130, 143)
    PlayerHit = 6,     // the player (slots 132 / FUN_005cfa00) [I: which move]
    Hammer = 7,        // ThrowingHammer / DryBowserBone slot 358 (FUN_004522a0)
    Boomerang = 8,     // Boomerang slots 357/358, BaseBall, Bubble (FUN_0045e520)
    Wrench = 9,        // Rocky Wrench's Wrench (FUN_00457800)
    Kind10 = 10,       // no constant sender found [I]
    Burner = 0xb,      // BurnerFlame (FUN_0045b3c0)
    Explosion = 0xc,   // Bob-omb explosion (task brief; no constant sender found: passed as a variable [I])
    Skewer = 0xd,      // Skewer (FUN_00498050, FUN_00481b80)
    EnemyHit = 0xe,    // enemy base slot 183 (FUN_005ac730): a thrown / moving enemy hits others [I]
    Banzai = 0xf,      // BanzaiBill slot 68 (FUN_0049c670)
    Giant = 0x10,      // Giant Mario's touch and other player paths (FUN_00590150, FUN_005e58b0 ...)
    ObjectHit = 0x11,  // object base slot 258 (FUN_00568c00) [I: what it models]
    ShoePound = 0x12,  // Goomba's Shoe ground pound (FUN_00510170)
    Kind13 = 0x13,     // FUN_004600e0; only Bowser's fire takes it, Yoshi's tongue refuses it [I: Yoshi's tongue]
    // Revival-only id, not a 2.1 payload: the Safe Block tile 138. 2.1 does not ask slot 254 for it: every enemy class's slot
    // 357 is ProcessHurtByStarBlock FUN_005aa3a0 (61 classes, bosses included; Pokey has its own) -> star dust, state 0xaa
    // "Dead", no knock-back, no points [C]. So every rule but Never (items, gizmos) takes it.
    SafeBlock = 0x100,
    // Revival-only id: lava / poison (0x4e FallIntoLava, FUN_00564970, slot 43 of every class but Banzai Bill's no-op). Its
    // gates (slots 230 / 231) only refuse dying states [C]; the objects with no tile body in Revival (Podoboo lives in lava,
    // Boo, Roto Disc, Ball 'n' Chain, Thwomp, Lakitu on its cloud) are left out [I: 2.1 also skips objects with no collider
    // (+0x5c == 0), not mapped per class].
    Liquid = 0x101,
};

// One entry per distinct slot-254 body. The comment names the classes that use it [C].
enum class Rule {
    Never,        // 0044e2b0: every item, gizmo, block object, Skewer, Bill Blaster, ... (96 classes)
    Base,         // 00568be0: any kind while alive (+0x6c < 1 and +0x64 < 1): Goomba, Galoomba, Goombrat, Bros, Blooper,
                  //           Cheep Cheeps, Rex, Monty Mole, Pokey, Chuck, Magikoopa, helmets, projectiles ... (89 classes)
    Player,       // 005e79b0: Mario / Luigi / Toad / Peach / vehicles: any kind unless hurt / invincible timers run;
                  //           form 9 with vf 0x644 refuses 2, 7, 8, 9
    Custom,       // 004b48f0: CustomEnemy / Eerie / MetaEnemy: alive; kind 2 refused when its fire setting (+0x22c) is 3;
                  //           kind 8 follows +0x234
    KoopaFamily,  // 00468d10: Koopa, Red Koopa, Spiny: refused in state 0x92 and while a shell is fresh
                  //           (states 0x26/0x2d < 32 ticks, 0x27 < 8, 0x4c with kind 1 < 16), else alive
    Pow,          // 004d1fc0: POW blocks: 5, 6, 0xc, 0xd, 0x12 unless thrown (state 0x97)
    BowserFire,   // 00451850: Bowser's fire, Dry Bowser's fire: only 0x13
    BulletBill,   // 00479ca0: Bullet Bill, Cannon Ball: 1, 4, 5, 6, 7, 0xe, 0x10, 0x11
    SkewerOnly,   // 00484310: Chain Chomp Stake, Crafted Cloud: only 0xd
    Piranha,      // 0046cce0: Piranha Plant (+ Muncher type 3020 = 0xbcc), Jumping Piranha Plant
    BallNChain,   // 0049b440: only 0x10 (while its vf 0x398 says yes)
    BanzaiBill,   // 0049cce0: 7, 0x10
    Bobomb,       // 0047ee10: 2, 6, 10 always; 0xe, 0x10, 0x11 while alive; others only when +0xb0 == 0; lit (0x97): 6 only
    Boo,          // 00487da0: 5, 7, 10, 0xe, 0x10, 0x11
    BoomBoom,     // 00491690: not in state 3; refuses 1, 0xc, 0xe
    Boulder,      // 004a3580: 1, 4, 5, 7, 0xe, 0x10, 0x11
    Bowser,       // 004720e0: alive, refuses 0xc
    BowserJunior, // 004862c0: alive, refuses 0xc, not in states 0x39 / 0x3a / 0x48
    Buzzy,        // 00478690: 1 (unless a fresh spinning shell, state 0x4c <= 15 ticks), 4, 5, 7, 10, 0xd, 0xe, 0x10, 0x11;
                  //           6 only when not Winged (+0x7d); never 2 (fireproof walking or in its shell)
    ChainChomp,   // 0047c570: 1, 5, 7, 10, 0xc, 0xe, 0x10, 0x11; 0xd only while it is off its stake
    Crate,        // 00503ce0: not breaking (0x97); 1, 5, 6, 7, 0xc, 0xd, 0xf, 0x10, 0x11, 0x12; 2 only for SubType 3 (Ice)
    DryBone,      // 00483850: 1, 4, 5, 6, 7, 8, 10, 0xd, 0xe, 0x10, 0x11 (never 2: fireballs bounce off)
    DryBowser,    // 00473160: alive, refuses 2 and 0xc
    FishBone,     // 0048fff0: everything but 2
    FrozenIce,    // 004f5a70: 5, 0xd
    Lakitu,       // 00476e70: any kind, except while its cloud flag +0x160 is set and +0x15c is 2000..2999
    Podoboo,      // 00470210: 5, 7, 10, 0xc, 0xe, 0x10, 0x11
    Always,       // 0044e2f0: Rocky Wrench, any kind
    RotoDisc,     // 00499bb0: 7, 0x10
    RugbyBall,    // 004a44b0: 1, 2, 4, 5, 6, 7, 0xb, 0xe, 0x10, 0x11
    Stretch,      // 00495640: 1, 5, 7, 0xc, 0xd, 0xe, 0x10, 0x11
    Thwomp,       // 00482380: 7, 0x10, 0x11
    Wiggler,      // 0048c000: 1, 3, 5, 6, 7, 10, 0xc, 0xd, 0xe, 0x10, 0x11
    YoshiTongue,  // 00453db0: alive, refuses 0x13
};

// What the stateful rules need to know about the target right now.
struct Target {
    bool dying = false;        // +0x6c / +0x64 timers (stomped, knocked away, dying): the Base gate
    bool winged = false;       // +0x7d
    int subType = 0;           // Crate SubType (+0x168)
    bool freshShell = false;   // Koopa family: the shell is in its no-hit window
    bool spinningShell = false;// Buzzy: state 0x4c and <= 15 ticks (kind 1 refused)
    bool lit = false;          // Bob-omb state 0x97
    bool thrown = false;       // POW / Crate state 0x97 (breaking / thrown)
    bool onStake = true;       // Chain Chomp still chained
    bool muncher = false;      // Piranha type 3020 (0xbcc)
    bool fireSettingOff = false; // CustomEnemy +0x22c == 3
};

constexpr bool in(int k, std::initializer_list<int> ks) {
    for (int x : ks)
        if (x == k) return true;
    return false;
}

// Slot 254 [C], simplified only where the state is Revival's own (see Target).
constexpr bool canBeHit(Rule r, int k, const Target& t = {}) {
    if (k == SafeBlock) return r != Rule::Never;
    if (k == Liquid)
        return r != Rule::Never && r != Rule::BanzaiBill && r != Rule::Podoboo && r != Rule::Boo && r != Rule::RotoDisc &&
               r != Rule::BallNChain && r != Rule::Thwomp && r != Rule::Lakitu;
    switch (r) {
        case Rule::Never: return false;
        case Rule::Base: return !t.dying;
        case Rule::Player: return !t.dying;
        case Rule::Custom: return !t.dying && !(k == Fireball && t.fireSettingOff);
        case Rule::KoopaFamily: return !t.dying && !t.freshShell;
        case Rule::Pow: return !t.thrown && in(k, {Shell, PlayerHit, Explosion, Skewer, ShoePound});
        case Rule::BowserFire: return k == Kind13;
        case Rule::BulletBill: return in(k, {Tail, YoshiFire, Shell, PlayerHit, Hammer, EnemyHit, Giant, ObjectHit});
        case Rule::SkewerOnly: return k == Skewer;
        case Rule::Piranha:
            if (t.dying) return false;
            if (t.muncher) return k == Skewer || k == ObjectHit;
            return true;
        case Rule::BallNChain: return k == Giant;
        case Rule::BanzaiBill: return k == Hammer || k == Giant;
        case Rule::Bobomb:
            if (t.lit) return k == PlayerHit;
            if (in(k, {Fireball, PlayerHit, Kind10})) return true;
            if (in(k, {EnemyHit, Giant, ObjectHit})) return !t.dying;
            return true;  // other kinds: +0xb0 == 0 [C]; +0xb0 is its carried / held field [I: 0 while it walks]
        case Rule::Boo: return in(k, {Shell, Hammer, Kind10, EnemyHit, Giant, ObjectHit});
        case Rule::BoomBoom: return !in(k, {Tail, Explosion, EnemyHit});
        case Rule::Boulder: return in(k, {Tail, YoshiFire, Shell, Hammer, EnemyHit, Giant, ObjectHit});
        case Rule::Bowser: return k != Explosion && !t.dying;
        case Rule::BowserJunior: return k != Explosion && !t.dying;
        case Rule::Buzzy:
            if (k == Tail) return !t.spinningShell;
            if (k == PlayerHit) return !t.winged;
            return in(k, {YoshiFire, Shell, Hammer, Kind10, Skewer, EnemyHit, Giant, ObjectHit});
        case Rule::ChainChomp:
            if (k == Skewer) return !t.onStake;
            return in(k, {Tail, Shell, Hammer, Kind10, Explosion, EnemyHit, Giant, ObjectHit});
        case Rule::Crate:
            if (t.thrown) return false;
            if (k == Fireball) return t.subType == 3;
            return in(k, {Tail, Shell, PlayerHit, Hammer, Explosion, Skewer, Banzai, Giant, ObjectHit, ShoePound});
        case Rule::DryBone:
            return in(k, {Tail, YoshiFire, Shell, PlayerHit, Hammer, Boomerang, Kind10, Skewer, EnemyHit, Giant, ObjectHit});
        case Rule::DryBowser: return k != Fireball && k != Explosion && !t.dying;
        case Rule::FishBone: return k != Fireball;
        case Rule::FrozenIce: return k == Shell || k == Skewer;
        case Rule::Lakitu: return true;  // the +0x160 / +0x15c exception is not modelled: Revival's Lakitu has no such state [I]
        case Rule::Podoboo: return in(k, {Shell, Hammer, Kind10, Explosion, EnemyHit, Giant, ObjectHit});
        case Rule::Always: return true;
        case Rule::RotoDisc: return k == Hammer || k == Giant;
        case Rule::RugbyBall:
            return in(k, {Tail, Fireball, YoshiFire, Shell, PlayerHit, Hammer, Burner, EnemyHit, Giant, ObjectHit});
        case Rule::Stretch: return in(k, {Tail, Shell, Hammer, Explosion, Skewer, EnemyHit, Giant, ObjectHit});
        case Rule::Thwomp: return in(k, {Hammer, Giant, ObjectHit});
        case Rule::Wiggler:
            return in(k, {Tail, 3, Shell, PlayerHit, Hammer, Kind10, Explosion, Skewer, EnemyHit, Giant, ObjectHit});
        case Rule::YoshiTongue: return k != Kind13 && !t.dying;
    }
    return false;
}

// What a 0x4a hit takes from an HP enemy (Bowser, Dry Bowser, Bowser Jr, Boom Boom, Chargin' Chuck), in Demo 2.1's units [C]:
// their damage call (slot 221: Bowser 00471810, Bowser Jr 00486180, Boom Boom 00491550, Chuck 004a1420) subtracts slot 361
// FUN_005acda0(attacker): FireBall (type 4001) 8; type 4009 6; Mario himself (7000s: the tail) 17, or 5 in his state 0x23 [not
// modelled]; anything else (Mario's ThrowingHammer 4003 ...) 17; half of it (rounded down) with the PowerUp flag +0x7c. Kind 0x10
// zeroes the HP before the call (Giant Mario, the Bob-omb blast). 2.1 HP [C]: Bowser 100 (ctor FUN_00470620), Bowser Jr 50,
// Boom Boom 75, Chuck 75 (factory FUN_00461130 cases 0xbd8 / 0xbe2 / 0xbd7). Revival's Bowser and Bowser Jr keep v7.8's
// numbers x100 (10000 / 5000), so they multiply this by 100.
constexpr int bossDamage(int k, bool powerUp) {
    const int full = k == Fireball ? 8 : 17;
    return powerUp ? full / 2 : full;
}

// Slot 252 [C]: may a block bump (message 0x33) reach it at all. 0044e200 (no) for Ball 'n' Chain, Boo, Fire Bar, Grinder,
// Roto Disc, Skewer, Thwomp, Super Leaf, Propeller Mushroom, platforms, gizmos; 0044e220 (yes) for every other enemy and item;
// POW / Frozen Ice: not while carried or thrown (states 0x26, 0x27, 0x97); Crate 00503ca0, Big Coin, Door Key, Light Block,
// Cannon have their own.
enum class Bump { No, Yes, NotWhileCarried, Own };

// Demo 2.1 type id -> its slot-254 rule (factories: side-session-notes/factories.md; class -> rule from the vtables) [C].
// Ids not listed are items / gizmos (Rule::Never) or classes with no Demo 2.1 counterpart (Revival-only: see the doc).
constexpr Rule ruleForType(int id) {
    switch (id) {
        case 3002: case 3004: case 3005: case 3009: case 3018: case 3070: case 3071: case 3073: return Rule::KoopaFamily;
        case 3003: case 3020: case 3026: case 3051: case 3084: return Rule::Piranha;
        case 3007: return Rule::Podoboo;
        case 3008: return Rule::Bowser;
        case 3017: case 3072: return Rule::Buzzy;
        case 3019: case 3037: return Rule::BulletBill;
        case 3021: return Rule::ChainChomp;
        case 3022: case 3047: return Rule::Bobomb;
        case 3024: return Rule::Thwomp;
        case 3025: return Rule::DryBone;
        case 3028: return Rule::SkewerOnly;
        case 3032: return Rule::BowserJunior;
        case 3033: return Rule::Boo;
        case 3034: return Rule::FishBone;
        case 3036: return Rule::Always;
        case 3039: return Rule::Wiggler;
        case 3042: return Rule::BoomBoom;
        case 3044: return Rule::Stretch;
        case 3056: return Rule::BallNChain;
        case 3064: return Rule::RotoDisc;
        case 3068: case 3085: return Rule::Custom;
        case 3069: return Rule::BanzaiBill;
        case 3075: return Rule::Boulder;
        case 3076: return Rule::RugbyBall;
        case 3082: return Rule::DryBowser;
        case 3016: return Rule::Lakitu;
        case 3001: case 3010: case 3011: case 3012: case 3013: case 3014: case 3015: case 3023: case 3029: case 3030:
        case 3031: case 3035: case 3041: case 3043: case 3054: case 3060: case 3074: case 3077: case 3078: case 3079:
        case 3080: case 3081: case 3083:
            return Rule::Base;
        case 6065: return Rule::Crate;
        case 3049: return Rule::Buzzy;  // Spike Top: not a Demo 2.1 enemy (Revival / v7.8); played as a fireproof Buzzy [I]
        default: return Rule::Never;
    }
}

}  // namespace mvr::hit
