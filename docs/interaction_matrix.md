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
| Goomba, Galoomba, Goombrat, Goombud (3001/3043/3060/3074) | Y | Y | Y | Y | Y | Y | Y | Y | Y | fixed: Giant, tail on Goombrat/Goombud. fixed: Skewer |
| Koopa, Red Koopa, Spiny (3002/3004/3018) | Y | Y | Y | Y | Y | Y | Y | Y | Y | fixed: Giant. fixed: Skewer |
| Buzzy Beetle (3017) | Y | Y* | - | Y | Y | Y | - | Y | Y | ok (fireproof); fixed: Giant. fixed: Skewer. *not a fresh spinning shell |
| Piranha Plant (3003/3026) | Y | Y | Y | Y | Y | Y | Y | Y | Y | fixed: Giant. fixed: Skewer |
| Muncher (3020) | Y | - | - | - | - | - | - | Y | - | fixed: tail bounces off; fireballs refused (one fire rule) |
| Bullet Bill / Cannon Ball (3019/3037) | Y | Y | - | Y | Y | Y | - | - | Y | ok |
| Hammer / Fire / Boomerang / Sledge / Ice / Heavy Bros | Y | Y | Y | Y | Y | Y | Y | Y | Y | fixed: tail, hammer, Giant. fixed: Skewer |
| Blooper, Cheep Cheeps | Y | Y | Y | Y | Y | Y | Y | Y | Y | fixed: tail, hammer, Giant. fixed: Skewer |
| Lakitu (3016) | Y | Y | Y | Y | Y | Y | Y | Y | Y | fixed: tail, hammer, Giant. fixed: Skewer |
| Rex, Chargin' Chuck, Pokey, Monty Mole, Magikoopa | Y | Y | Y | Y | Y | Y | Y | Y | Y | fixed: tail, hammer, Giant, Skewer, fireball |
| Rocky Wrench (3036) | Y | Y | Y | Y | Y | Y | Y | Y | Y | fixed: tail, hammer, Giant, Skewer, fireball |
| Dry Bones (3025) | Y | Y | - | Y | Y | Y | - | Y | Y | fixed: tail, hammer, Giant. fixed: Skewer. fireballs refused (row 172) |
| Chain Chomp (3021) | Y | Y | - | - | Y | Y | Y | off stake | Y | fixed: tail, hammer, Giant |
| Bob-omb (3022) | Y | Y | Y | Y | Y | Y | Y | Y | Y | lit: only kind 6. fixed: tail, hammer, Giant. fixed: Skewer |
| Boo (3033) | no | - | - | - | Y | Y | - | - | Y | fixed: hammer, Giant |
| Fish Bone (3034) | Y | Y | - | Y | Y | Y | Y | Y | Y | fixed: tail, hammer, Giant. fixed: Skewer |
| Wiggler (3039) | Y | Y | - | - | Y | Y | Y | Y | Y | fixed: tail, hammer, Giant. fixed: Skewer |
| Thwomp (3024) | no | - | - | - | - | Y | - | - | Y | fixed: hammer, Giant (base 0x4a knock-away via FUN_004801b0) |
| Podoboo (3007) | Y | - | - | - | Y | Y | Y | - | Y | fixed: hammer, Giant, shell, blast |
| Stretch (3044) | Y | Y | - | - | Y | Y | Y | Y | Y | fixed: tail, hammer, Giant, shell, blast, Skewer (while out of the ground) |
| Boulder (3075) | Y | Y | - | Y | Y | Y | - | - | Y | fixed: tail, hammer, Giant, shell |
| Rugby Ball (3076) | Y | Y | Y | Y | Y | Y | - | - | Y | fixed: tail, hammer, Giant, fireball, shell (own knock-away, vy -5) |
| Banzai Bill (3069) | Y | - | - | - | - | Y | - | - | Y | fixed: hammer, Giant (real sprite drawn 4x as it falls) |
| Roto Disc (3064), Ball 'n' Chain (3056) | no | - | - | - | - | Y/- | - | - | Y | fixed: Roto Disc hammer, Giant. gap: Ball 'n' Chain Giant |
| Bowser (3008) | Y | Y | Y | Y | Y | Y | - | Y | Y | fixed: fireball 800 (2.1's 8 of 100; was 1700). fixed: Giant defeats him (HP zeroed). fixed: tail / hammer / Skewer take 17 of 2.1's 100 (1700 of 10000); fixed: Bob-omb blast refused (0xc) |
| Bowser Jr. (3032) | Y | Y | Y | Y | Y | Y | - | Y | Y | fixed: fireball 800 (2.1's 8 of 50 x100; was 1700). fixed: Giant. fixed: tail / hammer / Skewer take 17 of 2.1's 50 (1700 of 5000) |
| Dry Bowser (3082) | Y | Y | - | Y | Y | Y | - | Y | Y | fixed: fireballs bounce off; Giant. needs decomp: tail / hammer damage |
| Boom Boom (3042) | Y | - | Y | Y | Y | Y | - | Y | Y | fixed: Giant. fixed: 2.1's HP 75: stomp 25 (12 PowerUp), hammer / Skewer 17, fireball 8 (was v7.8's stomp counter; Winged no longer doubles it) |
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
| Lava, poison | every object with GameObjectBase slot 43 (FUN_00564970 l.263021: Goomba, Mushroom, FireBall, Podoboo, Spiny ... 241 classes) touching a lava (stage+0x3d0) or poison (+0x3dc) rect gets 0x4e FallIntoLava: vx 0, vy +0.15, sinks (FUN_005aad60); pushed out of a solid -> 0x4b -> Burnt (vy -3.0, "Kicked", no points). Exempt: held / ridden, dead, states 0x28 / 0x4e / 0x92; Banzai Bill (no-op slot 43) [C] | fixed for enemies_ (Goomba, Koopas, Buzzy, Spiny, Piranha, Bullet Bill) and moving items: they sink at +0.15 and burn at the floor (Enemy / Item sinkInLiquid). Gap: the other enemy lists, and the stage-wide LiquidLayer lava / poison (it hurts nobody in Revival, Mario included) |
| Spikes (tile 66) | enemies and items are not hurt: only Mario and the Bubble read the spike bit (FUN_0056e8e0 l.271045) [C]. Tile 0x8a hurts enemies (ProcessHurtByStarBlock FUN_005aa3a0: state 0xaa Dead) [C] | ok for spikes. Safe Block 138 (= 0x8a): every enemy list, bosses included (HitRules SafeBlock, silent: no sound, no points, no death ghost); the main list and the bumpDefeat walkers still show their knocked-away fall [I] |
| Water | crates float (`FUN_00503a20`) [C] | ok |
| Objects landing on each other | needs decomp | crates stack (`settleOnCrates`); enemies walk on crates |

## Still to do

0. Done: the Skewer calls `attackEnemies` (kind 0xd); the main fireball loop asks `hit::canBeHit` (Muncher refuses);
   fireballs take Rex, Chuck, Pokey, Monty Mole, Magikoopa and Rocky Wrench (`attackBatch3Walkers`).
1. Fireballs on the other lists still use each list's own fire code (Bros, Ice Bros, bosses, variants), each already gated; the
   hazards now take a fireball through `attackEnemies(..., AttackLists::Hazards)` (only the Rugby Ball says yes). A kicked shell
   now goes through `attackEnemies(..., hit::Shell, AttackLists::NoMain)` instead of its own rule-less list: Thwomp, Roto Disc,
   Banzai refuse it; Podoboo, Stretch, Boulder, Rugby Ball and bosses take it (bosses / Chuck by HP).
2. Done: Banzai Bill is knocked away by the hammer and Giant Mario; its death picture is the real Banzai sprite drawn 4x at draw
   time (`DeathGhost::scale`). Still open: Ball 'n' Chain against Giant Mario.
3. Done: boss damage on 2.1's scale (`hit::bossDamage`). 2.1 HP [C]: Bowser 100 (ctor FUN_00470620), Bowser Jr 50, Boom Boom 75,
   Chargin' Chuck 75 (factory FUN_00461130). Tail / hammer / Skewer take 17, fireball 8, half with PowerUp (FUN_005acda0).
   Revival's Bowser and Bowser Jr use v7.8's HP x100 (10000 / 5000), so the 17 becomes 1700 there: same share as 2.1. One hit
   per 60-tick flash. Boom Boom keeps v7.8's stomp counter, so only kind 0x10 reaches him [I]. Chuck now takes 17 of 75 per
   hit (he went down at once before). Mario state 0x23 (5 damage) is not modelled.
   Fireballs now take 2.1's 8: 800 from Bowser and Bowser Jr (thirteen fireballs for Bowser), PowerUp halves Bowser Jr's hits too.
   Boom Boom has 2.1's 75 HP: stomp 25 (12 PowerUp, so seven stomps), hammer / Skewer 17, fireball 8.
4. Done: the Bob-omb blast (FUN_0047dd70) sends 0x4a kind 0x10 to every enemy 3000-3999 in its box (16 px round it) [C]. The
   canBeHit gate is taken as 0xc [I], since only the bosses and Thwomp refuse 0xc and nothing else sends it.
5. Done: Star Mario knocks away every Batch 3 enemy he touches (kind 0x10, Batch 3 lists only; the other lists keep their own
   star code) [I: 2.1's star sender not found]. Lava / poison: main enemies and items sink (see Other touches); spikes do not hurt objects in 2.1 [C]. (Items hopping on a bump: fixed.)
6. Done: the Safe Block (138) on every enemy list (FUN_005aa3a0 is slot 357 of 61 enemy classes, bosses included: state 0xaa
   Dead, no points) [C]. Done: lava / poison sinking for the other enemy lists (HitRules Liquid through attackEnemies: death
   ghosts sink upright then burn; lists with their own knocked-away state and the bosses show that instead [I]; Podoboo, Boo,
   Roto Disc, Ball 'n' Chain, Thwomp, Lakitu, Banzai Bill and the swimmers are left out [I]). Done: the stage-wide LiquidLayer
   lava / poison zone (BgLiquidBase FUN_0060c630 puts its rect FUN_0060ce80 in the stage's lava / poison list [C]; it was drawn
   only, so it hurt nobody): Mario, enemies and items now meet it like a pool.
