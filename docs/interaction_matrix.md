# Interaction matrix

How every object reacts to every way it can be hit or touched. Demo 2.1 wins.

Labels: **[C]** read from the Demo 2.1 code. **[I]** inferred. **needs decomp** = not read yet.
Status: **ok** = Revival does the same. **fixed** = fixed on this branch. **gap** = still different.

Code: `game/objects/HitRules.h` (the table), `game/states/LevelViewerAttack.cpp` (one attack against every enemy list).
Test: `tests/interaction_matrix_test.cpp` (`build/mvr_interaction_tests <data dirs> [--shots dir]`).

## How Demo 2.1 decides [C]

Every object class has a vtable. Three slots decide a hit:

| Slot | Offset | Question |
|---|---|---|
| 254 | +0x3f8 | Can attack kind *k* hit me? (`canBeHit`) |
| 252 | +0x3f0 | Can a block bump under me reach me? |
| 61 | +0xf4 | The message handler: what happens (0x33 bump, 0x48 landing hit, 0x4a attack) |

An attacker collects the objects its box touches. It asks each one slot 254. On "yes" it sends message 0x4a with the kind.
On "no", the attack passes through or bounces off. A fireball plays "HitBlock".

Found by reading each class's RTTI vtable in the Demo 2.1 exe: 257 game classes, 37 different slot-254 bodies.
The full list of bodies is in the shared notes (`matrix_canbehit_demo21.md`).

## Columns: the hit sources

| Kind | Source | Who sends it in Demo 2.1 [C] |
|---|---|---|
| bump | block hit from below | the stage's block hit `FUN_0058a210`: message 0x33 to what stands on the block, its sideways speed flipped |
| land | ground pound / landing | message 0x48 (`FUN_005d6fb0`) |
| 1 | tail | `FUN_004584b0`: enemy, item and map object lists |
| 2 | fireball | FireBall |
| 4 | Yoshi's fire | YoshiFire |
| 5 | kicked shell | the shell; Blue Shell slide |
| 6 | player move | player slot 132 [I: which move] |
| 7 | hammer | ThrowingHammer, Dry Bowser's bone |
| 8 | boomerang | Boomerang, Baseball, Bubble |
| 9 | wrench | Rocky Wrench's wrench |
| 0xb | burner flame | BurnerFlame |
| 0xc | Bob-omb blast | needs decomp (sent through a variable) |
| 0xd | Skewer | Skewer tip: every type 3000-3999 in its box |
| 0xe | enemy hits enemy | enemy base slot 183 [I: thrown / moving enemy] |
| 0xf | Banzai Bill | Banzai Bill: map objects only (crates), not enemies |
| 0x10 | Giant Mario | his touch, to every object he overlaps |
| 0x11 | object hit | object base slot 258 [I] |
| 0x12 | Goomba's Shoe pound | the shoe |

Lava, water, spikes and Star Mario are not attack kinds. See "Other touches" below.

## What a hit does [C]

- **Bump (0x33), enemies:** knocked up (vy -3.0), turned upside down, 100 points. A **Winged** enemy loses its wings
  (`+0x7d` cleared). Base state 0x33 in `FUN_005aad60`.
- **Bump (0x33), items:** hop up (vy -4.0). The block hit already turned them away from the block. Base `FUN_00565770`.
- **Bump, crates:** damage Wooden / Pumpkin 1, Metal 0, Ice / Crystal 3 (`crateBumpDamage`).
- **Attack (0x4a), enemies:** knocked away (vy -3.0, pushed away from the attacker), `FUN_005ab5e0`. Bosses take damage instead.
- **Big** (`+0x7c`) only changes the crate's hit class (a big shell, a big Skewer). **Winged** only matters for Buzzy's kind 6
  and the bump.

## Rows: enemies (Demo 2.1 canBeHit) and Revival

Y = takes it. - = refuses. Rules for stateful classes are in `HitRules.h`.

| Object (type) | bump | 1 | 2 | 4 | 5 | 7 | 0xc | 0xd | 0x10 | Revival |
|---|---|---|---|---|---|---|---|---|---|---|
| Goomba, Galoomba, Goombrat, Goombud (3001/3043/3060/3074) | Y | Y | Y | Y | Y | Y | Y | Y | Y | fixed: Giant, tail on Goombrat/Goombud. Skewer: after b65-play |
| Koopa, Red Koopa, Spiny (3002/3004/3018) | Y | Y | Y | Y | Y | Y | Y | Y | Y | fixed: Giant. Skewer: after b65-play |
| Buzzy Beetle (3017) | Y | Y* | - | Y | Y | Y | - | Y | Y | ok (fireproof); fixed: Giant. Skewer: after b65-play. *not a fresh spinning shell |
| Piranha Plant (3003/3026) | Y | Y | Y | Y | Y | Y | Y | Y | Y | fixed: Giant. Skewer: after b65-play |
| Muncher (3020) | Y | - | - | - | - | - | - | Y | - | fixed: tail bounces off. Fireball: after b65-play (one fire rule) |
| Bullet Bill / Cannon Ball (3019/3037) | Y | Y | - | Y | Y | Y | - | - | Y | ok |
| Hammer / Fire / Boomerang / Sledge / Ice / Heavy Bros | Y | Y | Y | Y | Y | Y | Y | Y | Y | fixed: tail, hammer, Giant. Skewer: after b65-play |
| Blooper, Cheep Cheeps | Y | Y | Y | Y | Y | Y | Y | Y | Y | fixed: tail, hammer, Giant. Skewer: after b65-play |
| Lakitu (3016) | Y | Y | Y | Y | Y | Y | Y | Y | Y | fixed: tail, hammer, Giant. Skewer: after b65-play |
| Rex, Chargin' Chuck, Pokey, Monty Mole, Magikoopa | Y | Y | Y | Y | Y | Y | Y | Y | Y | fixed: tail, hammer, Giant. Skewer: after b65-play. gap: fireball |
| Rocky Wrench (3036) | Y | Y | Y | Y | Y | Y | Y | Y | Y | fixed: tail, hammer, Giant. Skewer: after b65-play. gap: fireball |
| Dry Bones (3025) | Y | Y | - | Y | Y | Y | - | Y | Y | fixed: tail, hammer, Giant. Skewer: after b65-play. gap: fireball still hits (row 172, play worker) |
| Chain Chomp (3021) | Y | Y | - | - | Y | Y | Y | off stake | Y | fixed: tail, hammer, Giant |
| Bob-omb (3022) | Y | Y | Y | Y | Y | Y | Y | Y | Y | lit: only kind 6. fixed: tail, hammer, Giant. Skewer: after b65-play |
| Boo (3033) | no | - | - | - | Y | Y | - | - | Y | fixed: hammer, Giant |
| Fish Bone (3034) | Y | Y | - | Y | Y | Y | Y | Y | Y | fixed: tail, hammer, Giant. Skewer: after b65-play |
| Wiggler (3039) | Y | Y | - | - | Y | Y | Y | Y | Y | fixed: tail, hammer, Giant. Skewer: after b65-play |
| Thwomp (3024) | no | - | - | - | - | Y | - | - | Y | fixed: hammer, Giant (base 0x4a knock-away via FUN_004801b0) |
| Podoboo (3007) | Y | - | - | - | Y | Y | Y | - | Y | fixed: hammer, Giant. gap: shell, blast |
| Stretch (3044) | Y | Y | - | - | Y | Y | Y | Y | Y | fixed: tail, hammer, Giant (while out of the ground). gap: shell, blast, Skewer |
| Boulder (3075) | Y | Y | - | Y | Y | Y | - | - | Y | fixed: tail, hammer, Giant. gap: shell |
| Rugby Ball (3076) | Y | Y | Y | Y | Y | Y | - | - | Y | fixed: tail, hammer, Giant (own knock-away, vy -5). gap: fireball, shell |
| Banzai Bill (3069) | Y | - | - | - | - | Y | - | - | Y | gap: hammer, Giant (its 4x picture needs a scaled death ghost) |
| Roto Disc (3064), Ball 'n' Chain (3056) | no | - | - | - | - | Y/- | - | - | Y | fixed: Roto Disc hammer, Giant. gap: Ball 'n' Chain Giant |
| Bowser (3008) | Y | Y | Y | Y | Y | Y | - | Y | Y | ok for fireball (damage). fixed: Giant defeats him (HP zeroed). needs decomp: tail / hammer damage on 2.1's HP scale |
| Bowser Jr. (3032) | Y | Y | Y | Y | Y | Y | - | Y | Y | ok for fireball. fixed: Giant. needs decomp: tail / hammer damage |
| Dry Bowser (3082) | Y | Y | - | Y | Y | Y | - | Y | Y | fixed: fireballs bounce off; Giant. needs decomp: tail / hammer damage |
| Boom Boom (3042) | Y | - | Y | Y | Y | Y | - | Y | Y | fixed: Giant. needs decomp: hammer / fireball damage |
| Custom Enemy / Eerie (3068/3085) | Y | Y | Y* | Y | Y | Y | Y | Y | Y | partly: Custom Enemy has its own hit kinds. *fire setting 3 refuses |
| Spike Top (3049) | Y | Y | - | Y | Y | Y | - | Y | Y | not in Demo 2.1: played as a fireproof Buzzy [I] |

Every column not shown (6, 8, 9, 0xb, 0xe, 0x11, 0x12) is in `HitRules.h`. Revival has no sender for 6, 0xe or 0x11 yet.

## Rows: crates (all SubTypes) [C]

Crate damage per source. HP 6. Wooden, Pumpkin, Metal, Ice, Crystal.

| Source | W | P | M | I | C | Revival |
|---|---|---|---|---|---|---|
| block bump (0x33) | 1 | 1 | 0 | 3 | 3 | ok |
| ground pound, small / big / shoe | 1/1/1 | 1/1/1 | 1/1/1 | 2/3/6 | 2/3/6 | ok |
| tail (1) | 3 | 3 | 0 | 3 | 3 | ok |
| fireball (2) | - | - | - | 2 | - | ok ("HitBlock" on the rest) |
| shell (5), big shell | 3, 6 | 3, 6 | 0 | 3, 6 | 3, 6 | ok |
| hammer (7) | 2 | 2 | 0 | 2 | 2 | ok |
| Bob-omb blast (0xc) | 3 | 3 | 0 | 6 | 3 | ok |
| Skewer (0xd), big Skewer | 3, 6 | 3, 6 | 0 | 6, 6 | 3, 6 | ok |
| Banzai Bill (0xf), Giant Mario (0x10) | 6 | 6 | 6 | 6 | 6 | ok |
| Yoshi's fire, boomerang, ice ball, star | - | - | - | - | - | ok (Demo 2.1 crates refuse 4, 8, 9) |

Crates refuse every kind while breaking (state 0x97). After an attack that did not break it: 2 ticks with no attack. After a
landing hit: 4 ticks with no landing hit and no bump.

## Rows: items, blocks, gizmos [C]

- **Items** (Mushroom, Fire Flower, Star, 1-UP, shells, coins, P-Switch, Spring, Yoshi Egg ...): slot 254 says no to
  every kind. Attacks pass through. A bump under them makes them hop (vy -4.0) and turn away. Revival: gap, items do
  not hop on a bump yet (needs a check in the game).
- **Super Leaf, Propeller Mushroom:** cannot be bumped (slot 252 no).
- **POW blocks:** shell, player kind 6, blast, Skewer, shoe pound. Not while thrown. Revival: gap.
- **Frozen ice block:** shell or Skewer only. Revival: Giant Mario shatters it, other kinds needs a check.
- **Gizmos** (platforms, Fire Bar, Grinder, Skewer, Bill Blaster, springs, doors, pipes ...): no attack kind hits them.

## Other touches

| Touch | Demo 2.1 | Revival |
|---|---|---|
| Star Mario | needs decomp (the enemy side of Mario's touch was not found) | enemies_, Bros, Dry Bones, Chomps, Lakitu knocked away; Batch 3 lists not |
| Lava, poison | needs decomp for objects | Mario only |
| Spikes (tile 66) | needs decomp for objects | Mario only |
| Water | crates float (`FUN_00503a20`) [C] | ok |
| Objects landing on each other | needs decomp | crates stack (`settleOnCrates`); enemies walk on crates |

## Still to do

0. After b65-play merges: the Skewer calls `attackEnemies` (kind 0xd), and the fireball loop asks `hit::canBeHit`
   (Muncher, Dry Bones), so one table rules every source.
1. Fireball against the Batch 3 enemies (Rex, Chuck, Pokey, Monty Mole, Magikoopa, Rocky Wrench): Demo 2.1 lets it hit them.
2. Banzai Bill (needs a scaled death ghost) and Ball 'n' Chain against Giant Mario. (Thwomp, Podoboo, Stretch, Boulder,
   Rugby Ball and Roto Disc are done.)
3. Boss damage from the tail and hammer: 2.1's damage function FUN_005acda0 gives 17 (5 in Mario state 0x23; 8 for type 4001,
   6 for 4009; half for a Big boss), but on 2.1's boss HP scale. Revival's boss HP uses v7.8 numbers (Bowser 10000, fireball
   1700), so 2.1's boss HP has to be read first. Giant Mario is done (kind 0x10 zeroes the HP).
4. The Bob-omb blast against enemies (sender not read yet).
5. Star Mario on Batch 3 enemies; lava and spikes for objects. (Items hopping on a bump: fixed, vy -4.0.)
