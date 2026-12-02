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
