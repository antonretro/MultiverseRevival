# Draw order (layers) of the original engine

## Demo 2.1 (the base) [C] - Revival follows this
Read from the Demo 2.1 decomp (`recovery/export/MarioDemo21`, vtables from `bin/demo2.1/Mario.exe`; priority virtual = vtable +0x500).
Queue `FUN_005a6590` / `FUN_005a6770` (priority argument), flush `FUN_005c7fa0` with a stable ascending sort (`*a <= *b`):
low = back, equal priorities keep call order. Drop shadows are copies at 16. The numbers differ from 2019 (below): Mario moved
above the enemies.

| Priority | What (function) |
|---|---|
| 2 | backdrop layers (BgLayer FUN_00610620) |
| 14 | backdrop objects, underwater layer (BgObject 0060c280, BgUnderWater 0060c3e0) |
| 18-20 | tile layers 3 / 2 |
| 22 | main-layer decoration tiles (FUN_00585fb0; set FUN_004930d0: 0x20-0x22, 0x36, 0x46-0x4f, 0x52, 0x53, 0x55, 0x57-0x5f, 0x62, 0x63, 0x65, 0x67-0x6f) |
| 32 | vines; Semi Solid / Island / Mushroom / Bill Blaster bodies; Wall; Water / Poison / Lava map objects; pixel art 6040 / 6044 / 6063 not IsFront; items and enemies coming out of blocks; Piranha Plant moving in / out (states 0x56 / 0x57) |
| 33 | main tile layer (ground, blocks, hidden block 3); platform tops; River; PipeBody 1010; PipeHorz 1009; MessageBlock; FlipBlock |
| 35 | a bouncing tile |
| 36 | Thwomp, FireBar, Podoboo, Skewer, Magnet, Ball'n'Chain, RotoDisc (body) |
| 38 / 39 | GoalPoint / NPC |
| 46 | event default (Bill Blaster, Burner, Cannon, Bridge, P-Switch, Donut, Princess); Piranha Plant (normal) |
| 47 | items, coins |
| 59 | enemies (generic); Wiggler 58 |
| 61 | Yoshi |
| 67 | **Mario** and every character (pipe states 29; state 0x46: 80) |
| 69 / 70 | helmets, Clown Car, Shoe / projectiles, Bullet Bill, Banzai Bill |
| 71 | **MapObjectPipe 1001** (every piece), PipeExit, SkyExit |
| 72 | editor markers (start, checkpoint, camera / enemy stop) |
| 73 / 74 | liquid tiles in the main layer (0x52, 0x53, 0x55, 0x62...) / the stage-wide liquid layer (BgLiquidBase 0060c820) - body art alpha 64: a tint over Mario |
| 75 | Boo, Bumper, Grinder, FireBar / RotoDisc arms |
| 76 | pixel art IsFront |
| 79 / 81 | bubbles / effects (dust, score, debris, splash) |
| 10002+ / 10014 / 10020 | UI widgets / HUD text / scene fade |

Revival's render passes and their priorities: `LevelViewer::layerPasses()` (checked by mvr_platicon_tests: never goes down).
Approximations kept: the objects pass (hazards 36 .. Yoshi 61, helmets on the ground 69, projectiles 70, Boo 75) is one
block between the structures and the items.

## 2019 / 7.8 (older numbers, same family)

Evidence labels: [C] read from the decompiled code, [I] inferred. Source: 2019 / v5.22 (`recovery/export/Mario2019`, RTTI names) and 7.8
(`recovery/export/Mario78`). **Demo 2.1 has no game-class decomp (only MFC/editor code), so its numbers are unknown**; the 2019 numbers are
assumed to be the same family [I]. 7.8 shifts most layers up by 13 but keeps the same relative order.

## The queue [C]
- Every sprite draw is queued by `FUN_00473a20` with a **priority** (9th argument). Nothing draws immediately.
- `FUN_00478350` (once per frame) stable-sorts the queue ascending by priority (`FUN_004753e0`: `*a < *b`) and executes it.
  **Low number = back, high number = front. Equal priority keeps call order** (no x / y / id tie-break).
- Drop shadows are queued as copies at priority 5.
- There is no clip / scissor: things are hidden inside a pipe only because the pipe is drawn at a higher priority.

## Priorities (2019) [C unless noted]
| Priority | What |
|---|---|
| 2 | sky row |
| 3 | far backgrounds (BackgroundObjectBase classes), underwater layer |
| 5 | drop shadows |
| 6 / 7 | tile layer 3 / tile layer 2 (decoration); main-layer decoration tiles (set 0x20-0x22, 0x36, 0x46-0x4f, ...) are demoted 15 -> 7 |
| 8 | SignArrow |
| 10 / 11 | Mario in some states / Mario inside a pipe (states 0x29-0x2c) |
| 14 | Vine and VineLadder; Wall; Water / Poison / Lava; semisolid, island, mushroom-island, bill-blaster **bodies**; anything emerging from a block (states 0x24 / 0x25); **Piranha Plant while moving in / out** (states 0x44 / 0x45, state meaning [I]) |
| 15 | main tile layer (ground, ? and brick blocks); semisolid / island / bill-blaster **tops**; River, RiverBridge; PipeBody (1010), PipeHorz (1009); message block; checkpoint flag, start arrow; FlipBlock |
| 16 | a tile that is bouncing (hit block) [I: pops in front] |
| 17 | FireBar, Bumper, Grinder, Podoboo, Skewer, Thwomp |
| 20 / 21 / 23 | Door / NPC / Yoshi |
| 28 | **Mario**; Piranha Plant (normal); PSwitch / POW; Donut block; Cannon, Burner, bridge |
| 29 | **items** (mushroom, flower, coins, star ...) |
| 41 | **enemies** (Goomba, Koopa, ... ); FireBar arm pieces |
| 43 / 44 | helmets, Clown Car, Goomba Shoe / projectiles (fireball, hammer, tongue ...), Bullet Bill |
| **45** | **MapObjectPipe (1001): every piece, head and body; PipeExit; SkyExit** |
| 46 | editor markers (start, checkpoint, camera / enemy stop) |
| 50 | effects (dust, stars, debris, score) |
| 60 / 10002+ / 10014 / 10020 | pause overlay / UI widgets / HUD text / scene fade |

Full table with function addresses: `side-session-notes/.../layer_priorities_raw.md` (2019 and 7.8 numbers per class).

## What this means (and what is by design)
- A `MapObjectPipe` (45) draws **over** Mario (28), items (29) and enemies (41): they pass behind the pipe head. `PipeBody` / `PipeHorz` (15) are
  plain tile-level pieces. A pipe that overlaps ground tiles (15) always wins over them, so "pipe inside the dirt" is the level's design.
- A Piranha Plant is hidden in its pipe by priority alone (plant 28, or 14 while moving, pipe 45). Draw it first, the pipe last.
- Vines (14) are **behind** blocks and ground (15). Blocks never need a layer of their own: ? / brick blocks are tiles.
- Mario (28) is behind items (29) and enemies (41).
- Semisolid / island / mushroom bodies (14) are behind main tiles; their tops (15) tie with main tiles, so call order decides.

## Revival renderer (`LevelViewer::render`) after this change
sky + far bg -> decorations -> back structures (water / wall / semisolid bodies 14, tops 15) -> liquids -> emerging items -> **vines (14)** ->
tiles (15) -> back Piranha Plants -> structures (PipeBody / PipeHorz / blasters / flagpole) -> objects -> platforms -> **Mario (28) -> items (29)
-> enemies (41) -> MapObjectPipe pieces (45)** -> foreground.
Ties at 14: `Stage::vfunction9` @00499de0 submits the event list (6000s: Vine / VineLadder) before the item, enemy and vehicle lists, the tile loop and
the map objects, and equal priorities keep call order. So Semi Solid / Wall / Water bodies (14) are drawn after, and cover, vines. The vine pass
therefore runs before `drawBackStructures` and `drawLiquids` ([C] order, checked on [DEMO] Autumn Mario Bro Sub1: its teal cells are 12 Semi Solid
body parts (1021, IsBodyPartOnly) and 5 type 1026 objects).

Mario's own priority per state ([C] `ControllableObject::vfunction224` @005fcf10): 28 normally, 11 in the pipe states 0x29-0x2c, and **49** in state 0x36
(above enemies 41 and pipes 45). What state 0x36 is (death? goal? carried?) is **not identified** in the decomp, so dying Mario is not given
priority 49 here: he draws at 28 like normal Mario, under items and enemies. Change this only once 0x36 is identified.

Still approximations (not 1:1): objects at 17-23 and 43-44 (FireBar, NPC, Yoshi, helmets, projectiles) are drawn in one block before Mario;
the semisolid-top vs main-tile tie uses our own order; Demo 2.1 numbers are unconfirmed.

## Revival vs 2.1 vs 7.8 (Beta 6 #16, 2026-12-08)
Both numbers read per class: Demo 2.1 = the priority virtual at vftable +0x500 of `bin/demo2.1/Mario.exe` (RTTI vftables), 7.8 =
vftable +0x3b8 (Ghidra's vfunction239) of `bin/v7.8-2023/Mario.exe` (the build `export/Mario78` was made from), plus the explicit
numbers in the draw functions. Low = back. "Before" is Revival before this change. [C] for every 2.1 / 7.8 number below.

| Object | Revival before | Demo 2.1 | 7.8 | Revival now |
|---|---|---|---|---|
| main tile layer | 33 | 33 | 28 (body pieces 27) | 33 |
| Piranha Plant moving in / out | 32 | 32 (FUN_0046d530) | 27 (00468bf0) | 32 |
| Piranha Plant out (3003 / 3026 / jumping) | 59 (enemies pass) | 46 | 40 (= Mario) | 59 (unchanged, see below) |
| Thwomp, Podoboo, FireBar body, RotoDisc, Ball'n'Chain, Skewer, Magnet | 36 | 36 (0045e060) | 30 (0046f1b0) | 36 (band Low) |
| NPC | 36 | 39 (004ef250) | 33 (00449e80) | 36 (band Low) |
| gizmos / events (Bill Blaster, Burner, Cannon, Bridge, P-Switch, Princess, Spring, doors, signs) | 36 | 46 (004f62d0) | 40 default | 36 (band Low) |
| Goal Post left post / bar / right post | all 36 | 32 / 47 / 71 (FUN_004ea2f0) | 27 / 41 / 58 (GoalPost::vfunction48) | 32 / 47 / 71; bar hidden once hit (2.1 and 7.8 draw it only in state 0) |
| items, coins | 47 | 47 (005b8410) | 41 (0066ff10) | 47 |
| Wiggler | 36 | 58 (0048c2c0) | 52 (00488870) | 59 (band Enemy) |
| enemies in enemies_ (Goomba, Koopa, Buzzy, Spiny, Bullet Bill...) | 59 | 59 (005ade80) | 53 (006e2b20) | 59 |
| every other enemy class (Bros, Chomp, Bowser, Bob-omb, Rex, Chuck, Pokey, Lakitu, Blooper, Cheep, Dry Bones, Monty, Magikoopa, Ice Bros, bosses, Custom Enemy...) | 36 | 59 | 53 | 59 (band Enemy) |
| what Yoshi's tongue holds | (removed at once) | its own (enemy 59) | its own (53) | 59, riding the tip |
| Yoshi | 36 | 61 (0050b9c0) | 35 (005a8860) | 61 (band Yoshi) |
| Mario | 67 | 67 (005e8bd0) | 40 (00674c30) | 67 |
| Shoe, Clown Car, helmets on the ground | 36 | 69 (0059e880) | 56 (0068d480) | 69 (band High) |
| projectiles: hammers, Bros' fireballs, boomerangs, Ice Balls, Bowser fire, Dry Bowser fire | 36 | 70 (explicit 0x46) | 57 | 70 (band High) |
| Banzai Bill | 36 | 70 (0049ce10) | - | 70 (band High) |
| Bullet Bill | 59 | 70 (00479e70) | 57 (00478f90) | 59 (not moved: it lives in enemies_) |
| Yoshi's tongue | 36, a pink box drawn by us | 70 (FUN_00453eb0, Bullet frames 10 / 11) | 57 (YoshiTongue::vfunction48, frames 10 / 11) | 70, Bullet frames 10 / 11 |
| Mario's fireballs / form projectiles | 47 (with items) | 70 | 57 | 47 (not moved yet) |
| MapObjectPipe | 71 | 71 | 58 | 71 |
| main-layer / stage liquid | 32 | 73 / 74 | 61 | 32 (held back, see the liquid note above) |
| Boo, Eerie, Bumper, Grinder | 36 | 75 (00487f10, 00499520) | 62 (004852b0, 0045d2c0) | 75 (band Top) |
| Fire Bar balls | 36 | 75 | 41 (2019) | 75 (band Top) |
| effects | 81 | 81 | 65 | 81 |

How: `LevelViewer::render` calls `drawV78Objects` (and with it drawBatch1 / 2 / 3 / drawFinal) once per band (`ObjBand` Low 36-46,
Enemy 58-59, Yoshi 61, High 69-70, Top 75); each object list draws only in its band (`band(list, ObjBand::X)`). The Goal Post
has its own three calls (`drawGoalPosts`), Yoshi's tongue its own (`drawYoshiTongues`).

### Where 2.1 and 7.8 disagree (kept at 2.1; Anthony decides)
- **Mario vs items and enemies**: 2.1 Mario 67 over items 47 and enemies 59; 7.8 Mario 40 under items 41 and enemies 53. In
  2.1 Mario covers a Goomba / coin he overlaps; in 7.8 the Goomba / coin covers Mario.
- **Yoshi vs items and enemies**: 2.1 Yoshi 61 over both; 7.8 Yoshi 35 under items, enemies (and NPC-level gizmos 40). Both put
  Yoshi under Mario.
- **Piranha Plant (out) vs Mario**: 2.1 46, under Mario 67 and under items 47; 7.8 40, the same number as Mario (call order
  decides). Revival keeps it with the enemies (59): under Mario either way.
- **Gizmos / NPC vs items**: 2.1 gizmos 46 / NPC 39 under items 47; 7.8 default 40 / NPC 33 under items 41. Same order, no decision.
