# Object index: todo and partial objects

Lookup index for the object batches. One entry per palette type id that is todo or partial in `site/data/objects.js`
(regenerate with `python -I site/tools/gen_objects.py`). Ordered by levels (how many levels use the object), highest first, grouped by category.

Sources, in order of preference: **MarioDemo21** (Demo 2.1, base engine, mostly unnamed classes), **Mario2019** (v5.22, RTTI names,
factory tables in `recovery/export/Mario2019/factory_map.json`), **Mario78** (v7.8, RTTI names, same class set; no factory ids yet).
Factory addresses: enemy `0049fae0`, item `004a23c0`, map object `00541af0`, event `004a0e30` (2019).
Demo addresses: enemy `00461130`, item `004b8b60`, map `00511360`, event `004cdfc0`.

Labels: **[C]** read from the factory table in the decomp. **[I]** inferred from a name match or a factory entry for a different name.
"not found" means the class was not in any factory table or RTTI list; the entry says where it was looked for.

Second pass (Mario2019 decomp, v5.22): for entries with a class, "Second pass" lists the largest virtual bodies with float constants
(read with `read_consts.py` from the 2019 exe, [C]), int literals, linked palette ids and string literals. The decomp leaves
virtual functions unnamed (`vfunctionN`), so the roles update / draw / collision are not named; the largest bodies are candidates [I].
Third pass: entries marked "Third pass" were searched in all three decomps, the factory tables, `docs/data/editor_palette.json`
and `docs/data/tile_names.txt`. "Sprite / sound literals" lists the L"..." strings in the class bodies (sprite and sound names
are not separate tables in the 2019 class files, so most entries list none). Demo 2.1 name tables give enemy and item names
but no class or constant; those are marked as such.


## Blocks, Platforms

### 1021 Semi Solid · levels 355 · done
- Class [C]: `MapObjectSemiSolid` (2019 yes, 78 yes, demo base / unnamed)
- Factory: MapObject factory `00541af0` (2019); ctor 2019 005f6450, 78 006a4b50; vftable 2019 007e96ec
- Roles [C] (read at batch 4): vf2 @005f6560 properties (Width, SubType); vf6 @005f6670 size; vf4 @005f69c0 places tiles (top row -> tile layer via FUN_0049c100, rows below -> decoration layer FUN_0049b830); vf9 @005f6b50 draws; FUN_005f6760 picks the piece; FUN_005f6920 the tile id; vf11 @005f6b10 cycles SubType 0..2
- Size [C]: Width default 3, min 2; height 1 + rows below until a whole row of the width is blocked (blocked = tile class not None, or tile 0x31), at most 256; levels of newer builds also carry Height (used when present [I]) and IsBodyPartOnly (no top cap [guess])
- Pieces [C]: 12 per sub type: row 0 left/mid/right = 0x37 0x38 0x39 (+3 per SubType, 0..2); bottom row 0x67 0x68 0x69; middle rows alternate 0x47-49 / 0x57-59 by (column + row) parity. Only the top row collides (one-way: tile table 0x37-0x3F)
- Sprite sheet / sound: none: the pieces are theme tile-sheet tiles (rows 3-6, columns 7-15)
- Evidence: [C] game/objects/Platforms.h, tests/platforms_test.cpp (mvr_platforms_tests)

### 6003 Lift · levels 268 · done
- Class [C]: `Bridge` (2019 yes, 78 yes, demo base / unnamed)
- Factory: Event factory `004a0e30` (2019); ctor 2019 005918d0, 78 not named; vftable 2019 007cfd2c
- Properties [C]: BridgeType 0, Length 3, IsShortSize false, MoveDistance 104 (0x68), MoveDuration 6.0 s (DAT_007a22f4), AnchorHeight 80 (DAT_00793584)
- Roles [C] (read at batch 4): vf2 @00591b50 properties; vf232 @00591f80 size (Length * 16, or * 8 short; 9 tall); vf49 @00592950 init (Length < 1 -> no platform); vf110 @005929f0 per-type speed (switch on type - 1); vf36 @005922f0 move + carry riders; vf60 @005928f0 fall (3 px/tick); vf42 @00593620 / FUN_00593330 draw (8 px pieces: 8 left, 9 mid, 10 right); FUN_00591d90 pairs pulleys
- BridgeType [C]: 0 still; 1 up 1 px/tick wrapping at -16 (FUN_00592df0); 2 down 1 px/tick (FUN_00592db0); 3/5 vertical sine (MoveDistance down/up and back over MoveDuration; FUN_00592e30 / 593170, phase -90 / +90, 360 / (duration * 60) degrees per tick); 4/6 horizontal sine right/left (FUN_00593060 / 592f50); 7/8 pulley pair (partner = other type within 128 px in X; more riders goes down 2 px/tick, the other up; anchor <= 0 breaks the rope, both fall 3 px/tick); 9 down 2 px/tick while ridden. Types 10-14 appear only in newer levels: still [guess]
- Sprite sheet: the deck pieces' sheet was not identified; we cut the deck from the style's one-way platform tiles (placed by eye [guess])
- Evidence: [C] game/objects/Lift.h, tests/platforms_test.cpp

### 1016 River Bridge · levels 238 · done
- Class [C]: `MapObjectRiverBridge` (2019 yes, 78 yes, demo base / unnamed)
- Factory: MapObject factory `00541af0` (2019); ctor 2019 005f4760, 78 006a2ce0; vftable 2019 007e92d0
- Roles [C] (read at batch 4): vf6 @005f4950 auto width; vf4 @005f4a50 writes tiles (param 4: deck into the tile layer, param 5: rail into the decoration layer); vf9 @005f4c20 draws. No update function: it does not sag or fall in the 2019 code [C]
- Width [C]: property Width, default -1 = the empty tiles right of X, at most 16
- Tiles [C]: deck 0x30 left / 0x31 mid / 0x32 right (0x31 if 1 wide) at (X, Y), only over empty tiles; rail 0x20 / 0x21 / 0x22 at (X, Y - 1), decoration. The deck tiles are one-way in the tile table
- Evidence: [C] game/objects/Platforms.h, tests/platforms_test.cpp

### 1019 Mushroom Island · levels 142 · todo
- Class [C]: `MapObjectMushroomIsland` (2019 yes, 78 yes, demo base / unnamed)
- Factory: MapObject factory `00541af0` (2019); ctor 2019 005f5590, 78 006a3b10; vftable 2019 007e957c
- Virtual slots 2019 (first 6, unnamed vfunction): 005f5610, 005f5640, 005f5900, 005f5970, 005f5750, 005f5ca0
- Editor/property strings: ['SubType', 'Width']
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: [C]
- Second pass: 9 virtual bodies of 16+ bytes; role names are not in the decomp, so the largest are listed as candidates [I]
  - vfunction4 @005f5970 size 740: no literals
  - vfunction9 @005f5ca0 size 657: float 00883a78=-0.002943414729088545 [C]; ints 14, 15, 22, 23, 38, 39 [C]
  - vfunction6 @005f5750 size 297: no literals
  - vfunction2 @005f5640 size 262: float 00883a78=-0.002943414729088545 [C]; ints 4294967295 [C]; strings SubType, Width
- Sprite / sound literals in bodies (L"..."): none

### 1013 Island · levels 74 · todo
- Class [C]: `MapObjectIsland` (2019 yes, 78 yes, demo base / unnamed)
- Factory: MapObject factory `00541af0` (2019); ctor 2019 005f3770, 78 006a1af0; vftable 2019 007e9174
- Virtual slots 2019 (first 6, unnamed vfunction): 005f37e0, 005f3810, 005f39f0, 005f3a40, 005f3900, 005f3a00
- Editor/property strings: ['Width']
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: [C]
- Second pass: 8 virtual bodies of 16+ bytes; role names are not in the decomp, so the largest are listed as candidates [I]
  - vfunction9 @005f3c20 size 561: float 00883a78=-0.002943414729088545 [C]; ints 14, 15, 71, 72, 73 [C]
  - vfunction4 @005f3a40 size 471: no literals
  - vfunction2 @005f3810 size 233: float 00883a78=-0.002943414729088545 [C]; ints 4294967295 [C]; strings Width
  - vfunction6 @005f3900 size 225: no literals
- Sprite / sound literals in bodies (L"..."): none

### 6010 Sky Lift · levels 16 · done
- Class [C]: `SkyBridge` (2019 yes, 78 yes, demo base / unnamed)
- Factory: Event factory `004a0e30` (2019); ctor 2019 00597c20, 78 not named; vftable 2019 007d1bf4
- Properties [C]: Length (default 3); size Length * 16 wide, 8 tall (vf232 @00597e50)
- Roles [C] (read at batch 4): vf49 @00598410 init: speed x = 1.0 and the moving state; vf36 @00597e90 moves by the speed and carries riders (as the Lift); vf42 @00598500 draw (an editor marker, frame 7 of Design.sprite, 12 px above); FUN_00598670 draws the deck
- Moves right 1 px per tick from the start [C]; one-way deck, riders only Mario [I]
- Evidence: [C] game/objects/Lift.h, tests/platforms_test.cpp

### 1027 Solid · levels 13 · done
- Class [C]: `MapObjectSolid` (Demo 2.1 only: map-object factory 00511360 case 0x403, _global.c l.196916; v5.22 / v7.8 have no class, the levels still carry the object)
- Roles [C] (read at batch 4): FUN_0051f430 places tiles (0x240 marker first, then the art unless the stage has ground there: 0x79 or 0xB8..0xFE); FUN_0051f590 size floor 2 x 2; FUN_0051f5b0 draws; FUN_0051f640 picks the piece
- Play (b6-solid-corner, checked against running 2.1 + the draw dump): the 0x240 marker goes in first, so the pass 0x14 ground check never sees ground and EVERY cell gets its piece, replacing ground or water (Fertilzed Fields: piece 248 drawn as a tile on a 0x79 cell; BeginnerBrothers 2 Sub1 (65,11) corner covered; BeginnerBrothers 1 (151,10) / (155,8): no water / surface in the blocks, the liquid row under them stays body). Ours: every cell solid, the tile layer skips its cells, the pieces draw right after it, no liquid in its cells (Platforms.h solidCells, LevelViewer tilePass / drawLiquids)
- Properties [C]: Width 3, Height 3, SubType 0 (max 1)
- Art [C]: SubType 0 tiles 242..250 (3 x 3: corners, edges, middle); SubType 1 tiles 8 9 10 / 24 25 26 / 40 41 42. All solid. The 0x240 marker has no collision in our table and is dropped [I]
- Evidence: [C] game/objects/Platforms.h, tests/platforms_test.cpp

### 1026 Wall · levels 8 · todo
- Class [I]: `MapObjectWall` (2019 yes, 78 yes, demo base / unnamed)
- Factory: MapObject factory `00541af0` (2019); ctor 2019 005f5f40, 78 006a4630; vftable 2019 007e95e0
- Virtual slots 2019 (first 6, unnamed vfunction): 005f5fd0, 005f6020, 005f5fe0, 005f6100
- Editor/property strings: []
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: [I]
- Second pass: 5 virtual bodies of 16+ bytes; role names are not in the decomp, so the largest are listed as candidates [I]
  - vfunction9 @005f6100 size 358: ints 14 [C]
  - vfunction4 @005f6020 size 211: no literals
  - vfunction7 @005f5fe0 size 61: no literals
  - ? @005f5f80 size 28: no literals
- Sprite / sound literals in bodies (L"..."): none

### 6 Hard Brick · levels 0 · todo
- Class: not found. Looked at: unknown `?` map (2019), demo factory map, name match in 2019 and 78 classes.tsv
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: not found

### 121 Ground · levels 0 · todo
- Class: not found. Looked at: unknown `?` map (2019), demo factory map, name match in 2019 and 78 classes.tsv
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: not found

### 102 Cloud · levels 0 · todo
- Class [I]: `Cloud` (2019 yes, 78 yes, demo base / unnamed)
- Factory: unknown `?` (2019); ctor 2019 005b0a90, 78 005aae50; vftable 2019 007da894
- Virtual slots 2019 (first 6, unnamed vfunction): 005b0dc0, 005b18a0, 005b1900, 005b0e90, 005ad7e0, 005b0d30
- Editor/property strings: none
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: [I]
- Second pass: 8 virtual bodies of 16+ bytes; role names are not in the decomp, so the largest are listed as candidates [I]
  - vfunction115 @005b0e90 size 2521: float 00785d28=0.0, 00785d2c=1.0, 007899f8=2.0, 00789a10=-0.0, 00789dcc=0.5, 0078f89c=0.10000000149011612, 00790278=3.0, 0079027c=16.0 [C]; ints 4294967295 [C]
  - vfunction230 @005b0bc0 size 353: float 00883a78=-0.002943414729088545 [C]; ints 4294967295 [C]
  - vfunction36 @005b0dc0 size 206: no literals
  - vfunction223 @005b0d30 size 137: no literals
- Sprite / sound literals in bodies (L"..."): none

### 64 Donut Block · levels 0 · todo
- Class [I]: `DonutBlock` (2019 yes, 78 yes, demo base / unnamed)
- Factory: unknown `?` (2019); ctor 2019 005a4e30, 78 not named; vftable 2019 007d733c
- Virtual slots 2019 (first 6, unnamed vfunction): 005a4f30, 005a5430, 005a5480, 005a5080, 005a54d0, 005a5310
- Editor/property strings: []
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: [I]
- Second pass: 10 virtual bodies of 16+ bytes; role names are not in the decomp, so the largest are listed as candidates [I]
  - vfunction36 @005a5080 size 655: float 00785d28=0.0, 007899f8=2.0, 0078f89c=0.10000000149011612, 00883a78=-0.002943414729088545 [C]; ints 4294967295 [C]
  - vfunction40 @005a54d0 size 526: float 00785d2c=1.0, 0078f8a0=8.0, 0079027c=16.0, 00883a78=-0.002943414729088545 [C]; ints 4294967295 [C]
  - vfunction204 @005a4f70 size 221: float 00883a78=-0.002943414729088545 [C]
  - vfunction60 @005a5310 size 122: float 00790e90=4.0, 007abdc0=0.25 [C]
- Sprite / sound literals in bodies (L"..."): none

### 152 Flip Block · levels 0 · todo
- Class [I]: `FlipBlock` (2019 yes, 78 yes, demo base / unnamed)
- Factory: unknown `?` (2019); ctor 2019 005ac8f0, 78 not named; vftable 2019 007d9e20
- Virtual slots 2019 (first 6, unnamed vfunction): 005accf0, 005acb50, 005acb20, 005ac9f0
- Editor/property strings: []
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: [I]
- Second pass: 5 virtual bodies of 16+ bytes; role names are not in the decomp, so the largest are listed as candidates [I]
  - vfunction49 @005acb50 size 402: float 00883a78=-0.002943414729088545 [C]; ints 126, 5950686, 4294967289, 4294967290, 4294967291, 4294967292, 4294967293, 4294967295 [C]
  - vfunction40 @005accf0 size 329: float 00785d2c=1.0, 00883a78=-0.002943414729088545 [C]; ints 4294967295 [C]
  - vfunction230 @005ac9f0 size 296: float 00785d2c=1.0, 00883a78=-0.002943414729088545 [C]; ints 4294967295 [C]
  - vfunction223 @005acb20 size 46: no literals
- Sprite / sound literals in bodies (L"..."): none

### 120 Ice · levels 0 · todo
- Class [I]: `FrozenIce` (2019 yes, 78 yes, demo base / unnamed)
- Factory: unknown `?` (2019); ctor 2019 005a8820, 78 not named; vftable 2019 007d918c
- Virtual slots 2019 (first 6, unnamed vfunction): 005a8a40, 005aab70, 005aa590, 005aa700, 005a94d0, 005aa980
- Editor/property strings: ['%s Hits %s(0x%08x)\\n', 'FrozenBlockBreak', 'FrozenIce::Process']
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: [I]
- Second pass: 22 virtual bodies of 16+ bytes; role names are not in the decomp, so the largest are listed as candidates [I]
  - vfunction36 @005a94d0 size 1125: float 00785d28=0.0, 00785d2c=1.0, 007899f8=2.0, 0078f89c=0.10000000149011612, 00790e90=4.0, 00790eb0=-1.0, 00883a78=-0.002943414729088545 [C]; ints 4294967295 [C]
  - vfunction145 @005aa010 size 675: float 00785d28=0.0, 00883a78=-0.002943414729088545 [C]; ints 4294967295 [C]; strings %s Hits %s(0x%08x)\n
  - vfunction143 @005a9d90 size 625: float 00785d28=0.0, 00883a78=-0.002943414729088545 [C]; ints 4294967295 [C]; strings %s Hits %s(0x%08x)\n
  - vfunction60 @005a9a40 size 551: float 00785d2c=1.0, 00790e90=4.0, 00790eac=-0.5, 007d9564=0.004999999888241291, 007d9568=-0.019999999552965164 [C]
- Sprite / sound literals in bodies (L"..."): none

### 66 Spike · levels 0 · todo
- Class: not found. Looked at: unknown `?` map (2019), demo factory map, name match in 2019 and 78 classes.tsv
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: not found

### 168 Music Block · levels 0 · todo
- Class: not found. Looked at: unknown `?` map (2019), demo factory map, name match in 2019 and 78 classes.tsv
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: not found

### 6061 Music Block Tuner · levels 0 · todo
- Class: not found. Looked at: Event factory `004a0e30` map (2019), demo factory map, name match in 2019 and 78 classes.tsv
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: not found
- Fourth pass: Inline handler (no class): demo event factory FUN_004cdfc0 (_global.c l.149529). [I] Music Block Tuner.

### 136 Death Block · levels 0 · todo
- Class: not found. Looked at: unknown `?` map (2019), demo factory map, name match in 2019 and 78 classes.tsv
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: not found

### 138 Safe Block · levels 0 · todo
- Class: not found. Looked at: unknown `?` map (2019), demo factory map, name match in 2019 and 78 classes.tsv
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: not found

### 256 Marimba Block · levels 0 · todo
- Class: not found. Looked at: unknown `?` map (2019), demo factory map, name match in 2019 and 78 classes.tsv
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: not found
- Fourth pass: Inline handler (no class): demo FUN_00471bd0 (_global.c l.78753), 2019 FUN_00567ad0 (l.195909), 7.8 FUN_00471f80 (l.39188). [I] Marimba block.

### 145 Vertical Line · levels 0 · todo
- Class: not found. Looked at: unknown `?` map (2019), demo factory map, name match in 2019 and 78 classes.tsv
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: not found

## Slopes

### 768 Slope 45 / (ours) · levels 0 · todo
- Class: not found. Looked at: unknown `?` map (2019), demo factory map, name match in 2019 and 78 classes.tsv
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: not found

### 769 Slope 45 \ (ours) · levels 0 · todo
- Class: not found. Looked at: unknown `?` map (2019), demo factory map, name match in 2019 and 78 classes.tsv
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: not found

### 770 Gentle slope / (ours): both halves · levels 0 · todo
- Class: not found. Looked at: unknown `?` map (2019), demo factory map, name match in 2019 and 78 classes.tsv
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: not found

### 772 Gentle slope \ (ours): both halves · levels 0 · todo
- Class: not found. Looked at: unknown `?` map (2019), demo factory map, name match in 2019 and 78 classes.tsv
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: not found

## Items

### 2109 Ice Flower or Mushroom · levels 45 · partial
- Class [I]: `IceFlower` (2019 yes, 78 yes, demo base / unnamed)
- Factory: Item factory `004a23c0` (2019); ctor 2019 0055bb90, 78 0059bdc0; vftable 2019 007c1d94
- Virtual slots 2019 (first 6, unnamed vfunction): 0055bc50
- Editor/property strings: none
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: [I]
- Second pass: 2 virtual bodies of 16+ bytes; role names are not in the decomp, so the largest are listed as candidates [I]
  - vfunction223 @0055bc50 size 92: no literals
  - ? @0055bbf0 size 28: no literals
- Sprite / sound literals in bodies (L"..."): none

### 2024 KeyCoin · levels 42 · done
- Class [C]: `DoorKeyCoin` (2019 yes, 78 yes, demo base / unnamed)
- Factory: Item factory `004a23c0` (2019); ctor 2019 00500510, 78 0059eec0; vftable 2019 007a79ec
- Virtual slots 2019 (first 6, unnamed vfunction): 00500fd0, 00500740, 00500ac0, 00500b40, 00500f70, 00500b10
- Editor/property strings: ['Coin']
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: [C]
- Second pass: 13 virtual bodies of 16+ bytes; role names are not in the decomp, so the largest are listed as candidates [I]
  - vfunction57 @00500b40 size 1062: float 00793564=0.20000000298023224 [C]
  - vfunction32 @00500fd0 size 487: float 00883a78=-0.002943414729088545 [C]; ints 4294967295 [C]
  - vfunction45 @00500740 size 294: ints 5244961, 4294967295 [C]; strings Coin
  - vfunction223 @005009c0 size 171: no literals
- Sprite / sound literals in bodies (L"..."): none
- Game: a KeyCoin is a normal coin (DoorKeyCoin::vfunction45 @00500740 plays "Coin"): item 2024 maps to
  Item::Kind::Coin in LevelViewer::hitBlock. Status: done.

### 2101 Super Leaf or Murhroom · levels 37 · partial
- Class [I]: `SuperLeaf` (2019 yes, 78 yes, demo base / unnamed)
- Factory: Item factory `004a23c0` (2019); ctor 2019 005599a0, 78 005a1fb0; vftable 2019 007bfa78
- Virtual slots 2019 (first 6, unnamed vfunction): 0055a070, 00559b00, 00559fe0, 0055a040, 00559ba0, 00559aa0
- Editor/property strings: none
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: [I]
- Second pass: 7 virtual bodies of 16+ bytes; role names are not in the decomp, so the largest are listed as candidates [I]
  - vfunction115 @00559ba0 size 1087: float 00785d28=0.0, 00785d2c=1.0, 007899f8=2.0, 00789dcc=0.5, 0078f898=0.009999999776482582, 0078f89c=0.10000000149011612, 0078f8a0=8.0, 00790278=3.0 [C]
  - vfunction40 @0055a070 size 410: float 00883a78=-0.002943414729088545 [C]; ints 4294967295 [C]
  - vfunction46 @00559b00 size 151: float 00785d2c=1.0, 007917e0=-4.0 [C]
  - vfunction223 @00559aa0 size 84: ints 28, 29, 4294967295 [C]
- Sprite / sound literals in bodies (L"..."): none

### 2028 Clock · levels 33 · done
- Class [C]: `Clock` (2019 yes, 78 yes, demo base / unnamed)
- Factory: Item factory `004a23c0` (2019); ctor 2019 0055a9a0, 78 005a2fd0; vftable 2019 007c0650
- Virtual slots 2019 (first 6, unnamed vfunction): 0055b070, 0055b3a0, 0055abf0, 0055aef0, 0055ac40, 0055ac90
- Editor/property strings: ['ItemPop']
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: [C]
- Second pass: 11 virtual bodies of 16+ bytes; role names are not in the decomp, so the largest are listed as candidates [I]
  - vfunction32 @0055b070 size 697: float 00883a78=-0.002943414729088545 [C]; ints 5042, 5616131, 5616172, 5616263, 5616329, 5616389, 5616411 [C]; strings ItemPop
  - vfunction40 @0055b3a0 size 557: float 00790eb0=-1.0, 00883a78=-0.002943414729088545 [C]; ints 4294967295 [C]
  - vfunction87 @0055ace0 size 453: float 00785d2c=1.0, 00789dcc=0.5, 00790e90=4.0, 00790eb0=-1.0, 00883a78=-0.002943414729088545 [C]; ints 5042 [C]
  - vfunction78 @0055aef0 size 379: float 00790eb0=-1.0, 00883a78=-0.002943414729088545 [C]; ints 5042 [C]
- Sprite / sound literals in bodies (L"..."): none

### 2025 Key · levels 27 · partial
- Class [C]: `DoorKey` (2019 yes, 78 yes, demo base / unnamed)
- Factory: Item factory `004a23c0` (2019); ctor 2019 00557f20, 78 005a0170; vftable 2019 007beeb8
- Virtual slots 2019 (first 6, unnamed vfunction): 00558100, 00559240, 00559560, 005581e0, 00558560, 00559050
- Editor/property strings: ['DoorKeyAppear', "DoorKey\\'s range is: %.2f\\n", 'ItemPop']
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: [C]
- Second pass: 17 virtual bodies of 16+ bytes; role names are not in the decomp, so the largest are listed as candidates [I]
  - vfunction125 @005587a0 size 1044: float 00785d28=0.0, 00790e88=0.30000001192092896, 00790eb4=-2.0, 00883a78=-0.002943414729088545 [C]
  - vfunction124 @00558bc0 size 1011: float 007917e0=-4.0, 00793568=0.33000001311302185, 00793ad4=60.0, 00883a78=-0.002943414729088545 [C]; ints 4294967295 [C]
  - vfunction32 @00559240 size 799: float 00785d2c=1.0, 00790eb0=-1.0 [C]; ints 5015, 5608446, 5608497 [C]; strings ItemPop
  - vfunction78 @00559050 size 487: no literals
- Sprite / sound literals in bodies (L"..."): ItemPop
- Draw [C]: vfunction223 @00558260 uses Item.sprite frames 0x16-0x19 (22-25)
- Game: Item::Kind::Key (frames 22-25, stays over its block, base gravity); collected into a key inventory; the
  pickup sound "DoorKey" is ControllableObject's item case 0x7e9 [C]. The original key flies to a door and unlocks it
  (vfunction46 @00558560); the inventory is our stand-in [I]. Status: partial.

### 6041 Light Block · levels 27 · done
- [C] SubType 0 "Small & Carriable" (16 px, carried / kicked / thrown up / put down like the POW and P-Switch, bounces, Mario stands on it), 1 "Big & Static" (32 px, never moves); LightingCycle 0-6; held it lights 50 px further. `game/objects/LightBlock.h`, `LevelViewer::updateLightBlocks`.
- Class [C]: `LightBlock` (2019 yes, 78 yes, demo base / unnamed)
- Factory: Event factory `004a0e30` (2019); ctor 2019 005ab4b0, 78 not named; vftable 2019 007d9a28
- Virtual slots 2019 (first 6, unnamed vfunction): 005ab5e0, 005ab9d0, 005ac350, 005ac380, 005abb30, 005ac660
- Editor/property strings: ['%s Hits %s(0x%08x)\\n', 'LightingCycle', 'SubType']
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: [C]
- Second pass: 22 virtual bodies of 16+ bytes; role names are not in the decomp, so the largest are listed as candidates [I]
  - vfunction35 @005ac380 size 703: float 0078f89c=0.10000000149011612, 00790278=3.0, 00790e88=0.30000001192092896, 007a5cdc=20.0 [C]; ints 40 [C]
  - vfunction145 @005abe70 size 692: float 00785d28=0.0, 007899f8=2.0, 00790eac=-0.5, 00883a78=-0.002943414729088545 [C]; ints 4294967295 [C]; strings %s Hits %s(0x%08x)\n
  - vfunction40 @005ac660 size 652: float 00883a78=-0.002943414729088545 [C]; ints 255, 4278190080, 4294967295 [C]
  - vfunction143 @005abbe0 size 650: float 00785d28=0.0, 007899f8=2.0, 00790eac=-0.5, 00883a78=-0.002943414729088545 [C]; ints 4294967295 [C]; strings %s Hits %s(0x%08x)\n
- Sprite / sound literals in bodies (L"..."): none

### 6020 P-Switch · levels 24 · partial
- Class [C]: `PSwitch` (2019 yes, 78 yes, demo base / unnamed). Factory [C]: event factory `004a0e30` (2019), `case 0x1784` -> `PSwitch::PSwitch`; ctor 2019 0059dc30 (133 bytes), dtor 0059dcc0; vftable 2019 007d414c. Base EventObjectBase; id 0x1784 = 6020 in offset_0x20.
- Press trigger [C]: vfunction204 @0059dd20 (210 bytes). A touching object whose type id is not 4000..4998 presses it, if it is on the ground (vfunction167), the switch is not already pressed (offset_0x8 == 0) and its state is not 0x24, 0x25, 0x29..0x2c. The press is vfunction45(0x38).
- Press effect [C]: vfunction45 @0059de90 (381 bytes), case 0x38: sets offset_0x8 = 1, calls FUN_00494d30 and FUN_00444330 (the P effect, not named), sets the owner stage +0x11c (stage = offset_0xa8 +0xa8) to 0x2d0 = 720 ticks, then plays `L"Cannon"` through FUN_004cabb0 [C literal; the sound name is not confirmed at play].
- Bounce / states [C]: case 0x55 (hit from below): field_0x44 = 20 ticks, vfunction20 with the other object's +0x68 as x and DAT_00790278 = 3.0 as y, flag 1, then state 9. Case 0x56 -> state 9. Cases 0x37, 0x6a, 0x6b: field_0x44 = 20, then the base class.
- Can press [C]: vfunction187 @0059de10 returns 1 when state is outside 0x24..0x25 and offset_0x8 < 1. vfunction182 @0059de50 returns 1 when not pressed and the ground check passes [name I].
- Draw: vfunction223 @0059e120 uses sprite frames 54 / 55 (idle) and 56 (pressed) (earlier pass).
- Constants [C]: timer 720 ticks; bounce wait 20 ticks; bounce speed 3.0; collision flags offset_0x40[1..3] = 2, 16, 127 [I].
- Game: LevelViewerDoors.cpp (updateDoors) arms 720 ticks and counts down once per tick; P doors (6023 PSwitchDoor) need the timer; spinning coins and Big Coins hold their first frame while it runs. Conveyor belts are not built yet. Status: partial.

### 2104 Propeller shroom or Mushroom · levels 20 · partial
- Class [I]: `PropellerMushroom` (2019 yes, 78 yes, demo base / unnamed)
- Factory: Item factory `004a23c0` (2019); ctor 2019 0055a310, 78 005a2920; vftable 2019 007c024c
- Virtual slots 2019 (first 6, unnamed vfunction): 0055a750, 0055a4f0, 0055a6e0, 0055a620, 0055a680, 0055a540
- Editor/property strings: none
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: [I]
- Second pass: 8 virtual bodies of 16+ bytes; role names are not in the decomp, so the largest are listed as candidates [I]
  - vfunction40 @0055a750 size 582: float 00883a78=-0.002943414729088545 [C]; ints 4294967295 [C]
  - vfunction115 @0055a540 size 217: float 007bfe58=0.029999999329447746 [C]
  - vfunction57 @0055a6e0 size 99: float 00785d2c=1.0, 00790e90=4.0 [C]
  - vfunction84 @0055a620 size 91: float 007917e0=-4.0, 007c0628=-1.600000023841858 [C]
- Sprite / sound literals in bodies (L"..."): none

### 6026 POW Block · levels 18 · todo
- Class [C]: `PowBlock` (2019 yes, 78 yes, demo base / unnamed)
- Factory: Event factory `004a0e30` (2019); ctor 2019 005a1060, 78 not named; vftable 2019 007d5f10
- Virtual slots 2019 (first 6, unnamed vfunction): 005a21e0, 005a12e0, 005a1800, 005a21a0, 005a2160, 005a2070
- Editor/property strings: ['%s Hits %s(0x%08x)\\n', 'Cannon']
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: [C]
- Second pass: 19 virtual bodies of 16+ bytes; role names are not in the decomp, so the largest are listed as candidates [I]
  - vfunction145 @005a1d20 size 631: float 00785d28=0.0, 00883a78=-0.002943414729088545 [C]; ints 4294967295 [C]; strings %s Hits %s(0x%08x)\n
  - vfunction148 @005a1860 size 610: float 00883a78=-0.002943414729088545 [C]; ints 5904923, 5905065, 4294967295 [C]; strings Cannon
  - vfunction143 @005a1ad0 size 589: float 00785d28=0.0, 00883a78=-0.002943414729088545 [C]; ints 4294967295 [C]; strings %s Hits %s(0x%08x)\n
  - vfunction156 @005a15c0 size 573: float 00785d2c=1.0, 00790278=3.0, 00790eb0=-1.0, 007917e0=-4.0, 00883a78=-0.002943414729088545 [C]; ints 4294967295 [C]
- Sprite / sound literals in bodies (L"..."): none

### 2108 Penguin Suit or Mushroom · levels 14 · partial
- Class [I]: `PenguinSuit` (2019 yes, 78 yes, demo base / unnamed)
- Factory: Item factory `004a23c0` (2019); ctor 2019 0055b650, 78 005a3dc0; vftable 2019 007c19b0
- Virtual slots 2019 (first 6, unnamed vfunction): 0055b7d0, 0055b900, 0055b970, 0055b930
- Editor/property strings: none
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: [I]
- Second pass: 4 virtual bodies of 16+ bytes; role names are not in the decomp, so the largest are listed as candidates [I]
  - vfunction52 @0055b970 size 542: float 00785d2c=1.0, 00789a10=-0.0, 0078f898=0.009999999776482582, 0078f89c=0.10000000149011612, 00790e88=0.30000001192092896, 00793564=0.20000000298023224, 007a11b8=30.0, 007c1d8c=-30.0 [C]
  - vfunction60 @0055b930 size 57: float 00785d28=0.0 [C]
  - vfunction1 @0055b7d0 size 49: no literals
  - vfunction36 @0055b900 size 40: no literals
- Sprite / sound literals in bodies (L"..."): none

### 2022 Super Leaf · levels 13 · done
- Class [C]: `FireFlower` (2019 yes, 78 yes, demo base / unnamed)
- Rules [C] (Demo 2.1), built in 2.0: `game/objects/CloudFlower.h`: 3 FollowingClouds (0x7f3), the mid-air spin (FUN_005dc9b0) makes CraftedCloud 0x1795 at x + clamp(vx,-3,3)*24, y + 16, 240 ticks; one cloud back every 420 ticks.
- Factory: Item factory `004a23c0` (2019); ctor 2019 005557f0, 78 0059bc00; vftable 2019 007bd6a8
- Virtual slots 2019 (first 6, unnamed vfunction): 00555910, 00555950, 005558b0
- Editor/property strings: []
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: [C]
- Second pass: 4 virtual bodies of 16+ bytes; role names are not in the decomp, so the largest are listed as candidates [I]
  - vfunction94 @00555950 size 518: float 00785d28=0.0, 00785d2c=1.0, 0078f89c=0.10000000149011612, 00790e90=4.0 [C]
  - vfunction223 @005558b0 size 92: no literals
  - vfunction46 @00555910 size 54: no literals
  - ? @00555850 size 28: no literals
- Sprite / sound literals in bodies (L"..."): none

### 2027 Propeller shroom · levels 10 · done
- Class [C]: `FireFlower` (2019 yes, 78 yes, demo base / unnamed)
- Factory: Item factory `004a23c0` (2019); ctor 2019 005557f0, 78 0059bc00; vftable 2019 007bd6a8
- Virtual slots 2019 (first 6, unnamed vfunction): 00555910, 00555950, 005558b0
- Editor/property strings: []
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: [C]
- Second pass: 4 virtual bodies of 16+ bytes; role names are not in the decomp, so the largest are listed as candidates [I]
  - vfunction94 @00555950 size 518: float 00785d28=0.0, 00785d2c=1.0, 0078f89c=0.10000000149011612, 00790e90=4.0 [C]
  - vfunction223 @005558b0 size 92: no literals
  - vfunction46 @00555910 size 54: no literals
  - ? @00555850 size 28: no literals
- Sprite / sound literals in bodies (L"..."): none

### 2033 Ice Flower · levels 10 · done
- Class [C]: `FireFlower` (2019 yes, 78 yes, demo base / unnamed)
- Factory: Item factory `004a23c0` (2019); ctor 2019 005557f0, 78 0059bc00; vftable 2019 007bd6a8
- Virtual slots 2019 (first 6, unnamed vfunction): 00555910, 00555950, 005558b0
- Editor/property strings: []
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: [C]
- Second pass: 4 virtual bodies of 16+ bytes; role names are not in the decomp, so the largest are listed as candidates [I]
  - vfunction94 @00555950 size 518: float 00785d28=0.0, 00785d2c=1.0, 0078f89c=0.10000000149011612, 00790e90=4.0 [C]
  - vfunction223 @005558b0 size 92: no literals
  - vfunction46 @00555910 size 54: no literals
  - ? @00555850 size 28: no literals
- Sprite / sound literals in bodies (L"..."): none

### 2018 Mega shroom · levels 10 · done
- Class [C]: `GiantMushroom` (2019 yes, 78 yes, demo base / unnamed)
- Factory: Item factory `004a23c0` (2019); ctor 2019 005567f0, 78 0059d6d0; vftable 2019 007be674
- Virtual slots 2019 (first 6, unnamed vfunction): 00557030, 00557340, 00556f10, 00556fb0, 00556eb0, 00556b30
- Editor/property strings: ['%f -> %f\\n', 'ItemPop']
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: [C]
- Second pass: 9 virtual bodies of 16+ bytes; role names are not in the decomp, so the largest are listed as candidates [I]
  - vfunction225 @00556b30 size 799: float 00785d28=0.0, 00785d2c=1.0, 00789dcc=0.5, 00790270=0.0, 00790e90=4.0, 00790e98=32.0, 00793584=80.0, 00883a78=-0.002943414729088545 [C]; ints 16 [C]
  - vfunction32 @00557030 size 769: float 00785d2c=1.0, 007899f8=2.0, 00789a10=-0.0, 00790eb0=-1.0, 007a22f4=6.0 [C]; ints 5599695 [C]; strings %f -> %f\n, ItemPop
  - vfunction230 @00556900 size 557: float 00785d2c=1.0, 00789a10=-0.0, 0079027c=16.0, 00790e98=32.0, 007bea50=13.0, 007bea54=26.0, 00883a78=-0.002943414729088545 [C]; ints 4294967295 [C]
  - vfunction40 @00557340 size 542: float 00790eb0=-1.0, 00883a78=-0.002943414729088545 [C]; ints 4294967295 [C]
- Sprite / sound literals in bodies (L"..."): none

### 2021 Blue Shell · levels 7 · done
- Class [C]: `FireFlower` (2019 yes, 78 yes, demo base / unnamed)
- Factory: Item factory `004a23c0` (2019); ctor 2019 005557f0, 78 0059bc00; vftable 2019 007bd6a8
- Virtual slots 2019 (first 6, unnamed vfunction): 00555910, 00555950, 005558b0
- Editor/property strings: []
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: [C]
- Second pass: 4 virtual bodies of 16+ bytes; role names are not in the decomp, so the largest are listed as candidates [I]
  - vfunction94 @00555950 size 518: float 00785d28=0.0, 00785d2c=1.0, 0078f89c=0.10000000149011612, 00790e90=4.0 [C]
  - vfunction223 @005558b0 size 92: no literals
  - vfunction46 @00555910 size 54: no literals
  - ? @00555850 size 28: no literals
- Sprite / sound literals in bodies (L"..."): none
- Fourth pass: Found (demo 2.1): class `TurtleShell` is the Blue Shell item, item factory FUN_004b8b60 (_global.c l.132568). [I] Demo only.

### 2030 Hammer Suit · levels 5 · done
- Class [C]: `FireFlower` (2019 yes, 78 yes, demo base / unnamed)
- Factory: Item factory `004a23c0` (2019); ctor 2019 005557f0, 78 0059bc00; vftable 2019 007bd6a8
- Virtual slots 2019 (first 6, unnamed vfunction): 00555910, 00555950, 005558b0
- Editor/property strings: []
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: [C]
- Second pass: 4 virtual bodies of 16+ bytes; role names are not in the decomp, so the largest are listed as candidates [I]
  - vfunction94 @00555950 size 518: float 00785d28=0.0, 00785d2c=1.0, 0078f89c=0.10000000149011612, 00790e90=4.0 [C]
  - vfunction223 @005558b0 size 92: no literals
  - vfunction46 @00555910 size 54: no literals
  - ? @00555850 size 28: no literals
- Sprite / sound literals in bodies (L"..."): none

### 2106 Hammer Suit or Mushroom · levels 5 · partial
- Class [I]: `HammerSuit` (2019 yes, 78 yes, demo base / unnamed)
- Factory: Item factory `004a23c0` (2019); ctor 2019 0055b610, 78 005a3d80; vftable 2019 007c11f0
- Virtual slots 2019 (first 6, unnamed vfunction): none
- Editor/property strings: none
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: [I]
- Second pass: 0 virtual bodies of 16+ bytes; role names are not in the decomp, so the largest are listed as candidates [I]
- Sprite / sound literals in bodies (L"..."): none

### 2032 Penguin Suit · levels 5 · done
- Class [C]: `FireFlower` (2019 yes, 78 yes, demo base / unnamed)
- Factory: Item factory `004a23c0` (2019); ctor 2019 005557f0, 78 0059bc00; vftable 2019 007bd6a8
- Virtual slots 2019 (first 6, unnamed vfunction): 00555910, 00555950, 005558b0
- Editor/property strings: []
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: [C]
- Second pass: 4 virtual bodies of 16+ bytes; role names are not in the decomp, so the largest are listed as candidates [I]
  - vfunction94 @00555950 size 518: float 00785d28=0.0, 00785d2c=1.0, 0078f89c=0.10000000149011612, 00790e90=4.0 [C]
  - vfunction223 @005558b0 size 92: no literals
  - vfunction46 @00555910 size 54: no literals
  - ? @00555850 size 28: no literals
- Sprite / sound literals in bodies (L"..."): none

### 2102 Blue Shell or Mushroom · levels 3 · partial
- Class: not found. Looked at: Item factory `004a23c0` map (2019), demo factory map, name match in 2019 and 78 classes.tsv
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: not found
- Fourth pass: Shared suit/flower item handler (combo id): demo FUN_00555200 (_global.c l.251659-251681), 2019 FUN_00453480 (l.55732-55759), 7.8 FUN_00515f70 (l.128862-128892). No class. [I]

### 2026 Weird shroom · levels 3 · done
- Class [C]: `FireFlower` (2019 yes, 78 yes, demo base / unnamed)
- Factory: Item factory `004a23c0` (2019); ctor 2019 005557f0, 78 0059bc00; vftable 2019 007bd6a8
- Virtual slots 2019 (first 6, unnamed vfunction): 00555910, 00555950, 005558b0
- Editor/property strings: []
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: [C]
- Second pass: 4 virtual bodies of 16+ bytes; role names are not in the decomp, so the largest are listed as candidates [I]
  - vfunction94 @00555950 size 518: float 00785d28=0.0, 00785d2c=1.0, 0078f89c=0.10000000149011612, 00790e90=4.0 [C]
  - vfunction223 @005558b0 size 92: no literals
  - vfunction46 @00555910 size 54: no literals
  - ? @00555850 size 28: no literals
- Sprite / sound literals in bodies (L"..."): none

### 2110 Cloud Flower or Mushroom · levels 2 · partial
- Class [I]: `CloudFlower` (2019 yes, 78 yes, demo base / unnamed)
- Factory: Item factory `004a23c0` (2019); ctor 2019 0055bcb0, 78 0059bbc0; vftable 2019 007c2174
- Virtual slots 2019 (first 6, unnamed vfunction): 0055c2a0, 0055c030, 0055bf90, 0055bed0
- Editor/property strings: none
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: [I]
- Second pass: 5 virtual bodies of 16+ bytes; role names are not in the decomp, so the largest are listed as candidates [I]
  - vfunction60 @0055c030 size 70: no literals
  - vfunction50 @0055c2a0 size 70: no literals
  - vfunction223 @0055bf90 size 68: ints 49, 4294967295 [C]
  - vfunction245 @0055bed0 size 46: no literals
- Sprite / sound literals in bodies (L"..."): none

### 2042 Boomerang Flower · levels 2 · done
- Class: not found. Looked at: Item factory `004a23c0` map (2019), demo factory map, name match in 2019 and 78 classes.tsv
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: not found
- Fourth pass: Found (demo 2.1): class `BoomerangFlower`, item factory FUN_004b8b60 (_global.c l.133041). [C] Demo only.

### 6047 Red Pow Block · levels 2 · todo
- Class: not found. Looked at: Event factory `004a0e30` map (2019), demo factory map, name match in 2019 and 78 classes.tsv
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: not found
- Fourth pass: Inline handler (no class): demo event switch FUN_0047dd70 (_global.c l.87610). Constants not extracted.

### 2051 3UP · levels 1 · todo
- Class [I]: `Mushroom1UP` (2019 yes, 78 yes, demo base / unnamed)
- Factory: Item factory `004a23c0` (2019); ctor 2019 00555700, 78 0059ba90; vftable 2019 007bd2c8
- Virtual slots 2019 (first 6, unnamed vfunction): 005557a0
- Editor/property strings: []
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: [I]
- Second pass: 2 virtual bodies of 16+ bytes; role names are not in the decomp, so the largest are listed as candidates [I]
  - vfunction223 @005557a0 size 68: ints 4294967295 [C]
  - ? @00555740 size 28: no literals
- Sprite / sound literals in bodies (L"..."): none

### 2029 Frog Suit · levels 1 · done
- Class [C]: `FireFlower` (2019 yes, 78 yes, demo base / unnamed)
- Factory: Item factory `004a23c0` (2019); ctor 2019 005557f0, 78 0059bc00; vftable 2019 007bd6a8
- Virtual slots 2019 (first 6, unnamed vfunction): 00555910, 00555950, 005558b0
- Editor/property strings: []
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: [C]
- Second pass: 4 virtual bodies of 16+ bytes; role names are not in the decomp, so the largest are listed as candidates [I]
  - vfunction94 @00555950 size 518: float 00785d28=0.0, 00785d2c=1.0, 0078f89c=0.10000000149011612, 00790e90=4.0 [C]
  - vfunction223 @005558b0 size 92: no literals
  - vfunction46 @00555910 size 54: no literals
  - ? @00555850 size 28: no literals
- Sprite / sound literals in bodies (L"..."): none

### 2107 Tanooki Suit or Mushroom · levels 1 · partial
- Class [I]: `TanookiSuit` (2019 yes, 78 yes, demo base / unnamed)
- Factory: Item factory `004a23c0` (2019); ctor 2019 0055b710, 78 005a3e80; vftable 2019 007c15d0
- Virtual slots 2019 (first 6, unnamed vfunction): none
- Editor/property strings: none
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: [I]
- Second pass: 0 virtual bodies of 16+ bytes; role names are not in the decomp, so the largest are listed as candidates [I]
- Sprite / sound literals in bodies (L"..."): none

### 2111 Boomerang Flower or Mushroom · levels 1 · partial
- Class: not found. Looked at: Item factory `004a23c0` map (2019), demo factory map, name match in 2019 and 78 classes.tsv
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: not found
- Fourth pass: Shared suit/flower item handler (combo id): demo FUN_00555200 (_global.c l.251659-251681), 2019 FUN_00453480 (l.55732-55759), 7.8 FUN_00515f70 (l.128862-128892). No class. [I]

### 2103 Weird shroom or Mushroom · levels 1 · partial
- Class [I]: `WeirdMushroom` (2019 yes, 78 yes, demo base / unnamed)
- Factory: Item factory `004a23c0` (2019); ctor 2019 0055a210, 78 005a2820; vftable 2019 007bfe6c
- Virtual slots 2019 (first 6, unnamed vfunction): 0055a2c0
- Editor/property strings: none
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: [I]
- Second pass: 2 virtual bodies of 16+ bytes; role names are not in the decomp, so the largest are listed as candidates [I]
  - vfunction223 @0055a2c0 size 68: ints 30, 4294967295 [C]
  - ? @0055a260 size 28: no literals
- Sprite / sound literals in bodies (L"..."): none

### 2112 Bubble Flower or Mushroom · levels 1 · partial
- Class: not found. Looked at: Item factory `004a23c0` map (2019), demo factory map, name match in 2019 and 78 classes.tsv
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: not found
- Fourth pass: Shared suit/flower item handler (combo id): demo FUN_00555200 (_global.c l.251659-251681), 2019 FUN_00453480 (l.55732-55759), 7.8 FUN_00515f70 (l.128862-128892). No class. [I]

### 2105 Frog Suit or Mushroom · levels 0 · partial
- Class [I]: `FrogSuit` (2019 yes, 78 yes, demo base / unnamed)
- Factory: Item factory `004a23c0` (2019); ctor 2019 0055b5d0, 78 005a3d40; vftable 2019 007c0e10
- Virtual slots 2019 (first 6, unnamed vfunction): 0055b790
- Editor/property strings: none
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: [I]
- Second pass: 1 virtual bodies of 16+ bytes; role names are not in the decomp, so the largest are listed as candidates [I]
  - vfunction1 @0055b790 size 49: no literals
- Sprite / sound literals in bodies (L"..."): none

### 2031 Tanooki Suit · levels 0 · done
- Class [C]: `FireFlower` (2019 yes, 78 yes, demo base / unnamed)
- Factory: Item factory `004a23c0` (2019); ctor 2019 005557f0, 78 0059bc00; vftable 2019 007bd6a8
- Virtual slots 2019 (first 6, unnamed vfunction): 00555910, 00555950, 005558b0
- Editor/property strings: []
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: [C]
- Second pass: 4 virtual bodies of 16+ bytes; role names are not in the decomp, so the largest are listed as candidates [I]
  - vfunction94 @00555950 size 518: float 00785d28=0.0, 00785d2c=1.0, 0078f89c=0.10000000149011612, 00790e90=4.0 [C]
  - vfunction223 @005558b0 size 92: no literals
  - vfunction46 @00555910 size 54: no literals
  - ? @00555850 size 28: no literals
- Sprite / sound literals in bodies (L"..."): none

### 2034 Cloud Flower · levels 0 · done
- Class [C]: `FireFlower` (2019 yes, 78 yes, demo base / unnamed)
- Factory: Item factory `004a23c0` (2019); ctor 2019 005557f0, 78 0059bc00; vftable 2019 007bd6a8
- Virtual slots 2019 (first 6, unnamed vfunction): 00555910, 00555950, 005558b0
- Editor/property strings: []
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: [C]
- Second pass: 4 virtual bodies of 16+ bytes; role names are not in the decomp, so the largest are listed as candidates [I]
  - vfunction94 @00555950 size 518: float 00785d28=0.0, 00785d2c=1.0, 0078f89c=0.10000000149011612, 00790e90=4.0 [C]
  - vfunction223 @005558b0 size 92: no literals
  - vfunction46 @00555910 size 54: no literals
  - ? @00555850 size 28: no literals
- Sprite / sound literals in bodies (L"..."): none

### 2052 Bubble Flower · levels 0 · done
- Class: not found. Looked at: Item factory `004a23c0` map (2019), demo factory map, name match in 2019 and 78 classes.tsv
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: not found
- Fourth pass: Found (demo 2.1): class `BubbleFlower`, item factory FUN_004b8b60 (_global.c l.133153). [C] Demo only.

### 6048 Yellow Pow Block · levels 0 · todo
- Class: not found. Looked at: Event factory `004a0e30` map (2019), demo factory map, name match in 2019 and 78 classes.tsv
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: not found
- Fourth pass: Inline handler (no class): demo event switch FUN_0047dd70 (_global.c l.87611). Constants not extracted.

### 80 P Block · levels 0 · todo
- Class: not found. Looked at: unknown `?` map (2019), demo factory map, name match in 2019 and 78 classes.tsv
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: not found
- Fourth pass: Inline handler (no class): demo FUN_0047c690 (_global.c l.86368), 2019 FUN_004cfd80 (l.133727). [I] P block.

### 81 P Block (Inactive) · levels 0 · todo
- Class: not found. Looked at: unknown `?` map (2019), demo factory map, name match in 2019 and 78 classes.tsv
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: not found
- Fourth pass: Inline handler (no class): demo FUN_00477cf0 (_global.c l.83133), 2019 FUN_004cfd80 (l.133730). [I] P block (inactive).

### 2017 Vine · levels 24 · todo
- Class [C]: `Vine` (2019 yes; demo factory also has `case 0x7e1`). Factory [C]: item factory `004a23c0` (2019), `case 0x7e1` -> `Vine::Vine`; ctor 2019 00556200 (97 bytes), dtor 00556270. Base ItemObjectBase; id 0x7e1 = 2017 in offset_0x20.
- Roles [C]: vfunction40 @005565d0 (530 bytes) = draw; vfunction33 @005564e0 (230 bytes) = per-tick step (state 0x24 -> vfunction84, state 0x25 -> vfunction85); vfunction232 @00556330 = climb rect (returns height, +0x10 when Mario is in the climb state at Mario+0xa8 +0x60); vfunction245 @005562d0 = true unless state is 0x24.
- Constants [C]: spawn state 0x24 (offset_0x24), offset_0x2c = 2, Vine_data+0x0 = length in px (from the level), Vine_data+0x4 = -1; draw step 16 px (DAT_0079027c = 16.0); draw scale 1.0 (DAT_00785d2c).
- Draw frames [C]: top cap frame 0xb, body frame 0xc every 16 px, layer/flag 0xe (arguments to FUN_00473a20).
- Sound [C] literal: `L"Vine"` passed to FUN_004cabb0 in the state 0x24 and 0x25 branches of vfunction33 (sound name [I]).
- Linked ids: none found. Not in docs/data/editor_palette.json (no palette entry). Game: no `2017` / `0x7e1` handler in game/.
- Evidence: addresses [C]; climb behaviour [I]. Status: todo.

### 2019 Yoshi Egg · levels 1 · todo
- Class [C]: `YoshiEgg` (2019 yes). Factory [C]: item factory `004a23c0` (2019), `case 0x7e3` -> `YoshiEgg::YoshiEgg`; ctor 2019 0055cfa0 (71 bytes), dtor 0055cff0. Base ItemObjectBase; id 0x7e3 = 2019 in offset_0x20.
- Roles [C]: vfunction84 @0055d0a0 (per-tick hook): at timer 30 (0x1e) sets offset_0x70 = -1.5 (DAT_007c30f0, a hop); at timer 42 (0x2a) calls vfunction45 with offset_0x2c. vfunction50 @0055d100: at timer 42 calls FUN_0048c4d0(x, y, 0x1f41, 0), which spawns item 8001 (Yoshi, a vehicle) at the egg, then vfunction45(0x76). vfunction223 @0055d050 returns -1 while state 0x24 with timer < 30, -1 while state 0x25 with timer < 4, else 0x10 (meaning [I]).
- Constants [C]: state 0x24 at spawn; offset_0x2c = 2; hop at 30 ticks; hatch at 42 ticks; hop speed -1.5.
- Linked ids [C]: hatches into 8001 Yoshi (0x1f41). 8001 is in the palette (game/editor/PaletteData.cpp). 2019 itself is not in docs/data/editor_palette.json.
- Sprite / sound literals: none in the class body. Levels: 1 top-level use (Showcase161102.map); a second use sits in SubStage[1] of Showcase161209.map, which the level counter does not scan.
- Evidence: addresses and constants [C]; hatch meaning [I]. Status: todo.

### 2811 Silver Mario costume · levels 4 · partial
- Class: none. No `case 0xafb` in the 2019 item factory `004a23c0` (its cases are 2001-2005 and 2017-2039) and none in the demo factory [C]. Costume items 2801..2990 keep their type and the collect code gives costume N = type - 2801 (note in game/player/Costume.h, 2019 Stage.c:2370) [C].
- Costume number 10 = `Silver Mario` [C] (game/player/Costume.cpp table, from demo FUN_00557da0).
- Linked: collect gives power state 5 (costume), sound "PowerUp", 1000 points (Costume.h) [C].
- Levels: 4 (v7.8 2, v5.22 2, top-level counter). Game: range rule `isCostumeItem` (game/player/Costume.cpp:186); no literal id, so the editor counts it todo.
- Evidence: costume name and number [C]. Status: partial.

### 2812 Golden Mario costume · levels 2 · partial
- Class: none. Same range rule as 2811 (no literal case in either factory) [C]. Costume number 11 = `Golden Mario` [C] (game/player/Costume.cpp).
- Levels: 2 (v7.8 1, v5.22 1). Linked and sound: as 2811 (power state 5, "PowerUp") [C].
- Evidence: name and number [C]. Status: partial.

### 2822 Kart Mario costume · levels 2 · partial
- Class: none. Same range rule as 2811 [C]. Costume number 21 = `Kart Mario` [C] (game/player/Costume.cpp).
- Levels: 2 (v7.8 1, v5.22 1; also one SubStage[1] use in Showcase161209.map, not counted). Linked and sound: as 2811 [C].
- Evidence: name and number [C]. Status: partial.

### 2908 Cat Mario costume · levels 2 · partial
- Class: none. Same range rule as 2811 [C]. Costume number 107 = `Cat Mario` [C] (game/player/Costume.cpp).
- Levels: 2 (v7.8 1, v5.22 1). Linked and sound: as 2811 [C].
- Evidence: name and number [C]. Status: partial.

### 2959 Jumpman costume · levels 2 · partial
- Class: none. Same range rule as 2811 [C]. Costume number 158 = `Jumpman` [C] (game/player/Costume.cpp).
- Levels: 2 (v7.8 1, v5.22 1). Linked and sound: as 2811 [C].
- Evidence: name and number [C]. Status: partial.

## Enemy

### 3030 Fire Bro · levels 39 · todo
- Class [C]: `FireBrothers` (2019 yes, 78 yes, demo HammerBro)
- Factory: Enemy factory `0049fae0` (2019); ctor 2019 0057b5c0, 78 not named; vftable 2019 007cb1a8
- Virtual slots 2019 (first 6, unnamed vfunction): 0057b980, 0057b6a0, 0057ba90, 0057b990, 0057b890, 0057b8f0
- Editor/property strings: ['Pressed']
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: [C]
- Second pass: 7 virtual bodies of 16+ bytes; role names are not in the decomp, so the largest are listed as candidates [I]
  - vfunction52 @0057ba90 size 426: float 00789dcc=0.5, 00790eac=-0.5, 007917dc=-3.0 [C]; ints 16 [C]
  - vfunction45 @0057b6a0 size 387: float 00789dcc=0.5, 00790eac=-0.5, 00790eb4=-2.0, 007a2300=-6.0, 007c733c=-4.5 [C]; ints 5748702, 5748738, 5748756 [C]; strings Pressed
  - vfunction223 @0057b990 size 176: ints 112, 114 [C]
  - vfunction265 @0057b8f0 size 131: float 0079027c=16.0 [C]
- Sprite / sound literals in bodies (L"..."): none

### 3029 Boomerang Bro · levels 37 · todo
- Class [C]: `BoomerangBrothers` (2019 yes, 78 yes, demo HammerBro)
- Factory: Enemy factory `0049fae0` (2019); ctor 2019 0057ad90, 78 not named; vftable 2019 007cace0
- Virtual slots 2019 (first 6, unnamed vfunction): 0057b280, 0057ae70, 0057b410, 0057b2f0, 0057b290, 0057b1b0
- Editor/property strings: ['Pressed']
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: [C]
- Second pass: 8 virtual bodies of 16+ bytes; role names are not in the decomp, so the largest are listed as candidates [I]
  - vfunction45 @0057ae70 size 678: float 00789dcc=0.5, 00790eac=-0.5, 00790eb4=-2.0, 007a2300=-6.0, 007c733c=-4.5 [C]; ints 5746659, 5746688, 5746787, 5746832, 5746907, 5746954 [C]; strings Pressed
  - vfunction52 @0057b410 size 426: float 00789dcc=0.5, 00790eac=-0.5, 007917dc=-3.0 [C]; ints 16 [C]
  - vfunction223 @0057b2f0 size 202: ints 108 [C]
  - vfunction264 @0057b1f0 size 131: float 007a5cdc=20.0 [C]
- Sprite / sound literals in bodies (L"..."): none

### 3039 Wiggler · levels 34 · todo
- Class [C]: `Wiggler` (2019 yes, 78 yes, demo base / unnamed)
- Factory: Enemy factory `0049fae0` (2019); ctor 2019 00582230, 78 not named; vftable 2019 007cced8
- Virtual slots 2019 (first 6, unnamed vfunction): 00582510, 00582db0, 00582b50, 005847c0, 00584c90, 005850f0
- Editor/property strings: ['IsAnger', 'Kicked', 'PowerUp', 'Pressed', 'Winged', 'YoshiStomp']
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: [C]
- Second pass: 29 virtual bodies of 16+ bytes; role names are not in the decomp, so the largest are listed as candidates [I]
  - vfunction52 @00583f50 size 1329: float 00785d28=0.0, 00789dcc=0.5, 0079027c=16.0, 00790eb0=-1.0, 00793560=0.125, 00883a78=-0.002943414729088545 [C]
  - vfunction45 @00582690 size 1101: float 00785d2c=1.0, 00789dcc=0.5, 00790eb0=-1.0, 007917e0=-4.0 [C]; ints 16, 58, 72, 5777857, 5778015 [C]; strings Kicked, Pressed, YoshiStomp
  - vfunction230 @00582dc0 size 743: float 00785d2c=1.0, 00883a78=-0.002943414729088545 [C]; ints 4294967295 [C]
  - vfunction40 @00584c90 size 730: float 00790e90=4.0, 00883a78=-0.002943414729088545 [C]; ints 13, 39, 4294967295 [C]
- Sprite / sound literals in bodies (L"..."): none

### 3016 Lakitu · levels 23 · todo
- Class [C]: `Lakitu` (2019 yes, 78 yes, demo base / unnamed)
- Factory: Enemy factory `0049fae0` (2019); ctor 2019 0056c880, 78 not named; vftable 2019 007c73bc
- Virtual slots 2019 (first 6, unnamed vfunction): 0056c9d0, 0056d2b0, 0056dc50, 0056cba0, 0056d490, 0056d450
- Editor/property strings: ['ThrowType', 'Winged']
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: [C]
- Second pass: 14 virtual bodies of 16+ bytes; role names are not in the decomp, so the largest are listed as candidates [I]
  - vfunction40 @0056dc50 size 1049: float 0078f8a0=8.0, 00790eb0=-1.0, 00883a78=-0.002943414729088545 [C]; ints 71, 72, 4294967295 [C]
  - vfunction45 @0056cba0 size 473: float 007899f8=2.0, 00790eb0=-1.0, 00790eb4=-2.0 [C]
  - vfunction110 @0056d520 size 358: float 007899f8=2.0, 00883a78=-0.002943414729088545 [C]; ints 4294967295 [C]
  - vfunction2 @0056c9d0 size 264: float 00883a78=-0.002943414729088545 [C]; ints 4294967295 [C]; strings ThrowType, Winged
- Sprite / sound literals in bodies (L"..."): none

### 3012 Red Cheep Cheep · levels 21 · todo
- Class [C]: `RedCheepCheep` (2019 yes, 78 yes, demo CheepCheep)
- Factory: Enemy factory `0049fae0` (2019); ctor 2019 0056a890, 78 not named; vftable 2019 007c6238
- Virtual slots 2019 (first 6, unnamed vfunction): 0056a960, 0056ab00, 0056aa20
- Editor/property strings: []
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: [C]
- Second pass: 4 virtual bodies of 16+ bytes; role names are not in the decomp, so the largest are listed as candidates [I]
  - vfunction63 @0056ab00 size 640: float 00785d28=0.0, 0078f8a4=48.0, 00790e90=4.0, 00790eb0=-1.0, 007abdc0=0.25, 00883a78=-0.002943414729088545 [C]
  - vfunction45 @0056a960 size 179: float 007899f8=2.0, 007abdc0=0.25, 007c5d94=-0.25 [C]; ints 21 [C]
  - vfunction223 @0056aa20 size 146: ints 63 [C]
  - ? @0056a900 size 28: no literals
- Sprite / sound literals in bodies (L"..."): none

### 3010 Blooper · levels 21 · todo
- Class [C]: `Bloober` (2019 yes, 78 yes, demo base / unnamed)
- Factory: Enemy factory `0049fae0` (2019); ctor 2019 00569530, 78 not named; vftable 2019 007c5980
- Virtual slots 2019 (first 6, unnamed vfunction): 00569770, 00569640, 00569a40, 00569ac0, 00569b80, 00569c00
- Editor/property strings: ['ItemPop', 'Pressed']
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: [C]
- Second pass: 12 virtual bodies of 16+ bytes; role names are not in the decomp, so the largest are listed as candidates [I]
  - vfunction64 @00569c00 size 446: float 007899f8=2.0, 00789dcc=0.5, 00790e8c=1.5, 007917e0=-4.0, 007c30f0=-1.5, 007c58f4=36.0, 007c5d94=-0.25 [C]
  - vfunction223 @00569780 size 333: float 00785d28=0.0 [C]; ints 59, 60 [C]
  - vfunction45 @00569640 size 234: float 00789dcc=0.5 [C]; ints 5674736, 5674772, 5674790 [C]; strings Pressed
  - vfunction226 @00569940 size 210: float 00883a78=-0.002943414729088545 [C]; ints 4294967289, 4294967291, 4294967295 [C]
- Sprite / sound literals in bodies (L"..."): none

### 3011 Cheep Cheep · levels 20 · todo
- Class [C]: `CheepCheep` (2019 yes, 78 yes, demo CheepCheep)
- Factory: Enemy factory `0049fae0` (2019); ctor 2019 00569dc0, 78 not named; vftable 2019 007c5e1c
- Virtual slots 2019 (first 6, unnamed vfunction): 00569fa0, 00569ee0, 0056a170, 0056a520, 0056a580, 0056a310
- Editor/property strings: ['Pressed']
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: [C]
- Second pass: 14 virtual bodies of 16+ bytes; role names are not in the decomp, so the largest are listed as candidates [I]
  - vfunction63 @0056a650 size 575: float 00785d28=0.0, 0078f8a4=48.0, 00790e90=4.0, 00790eb0=-1.0, 007abdc0=0.25, 00883a78=-0.002943414729088545 [C]
  - vfunction46 @0056a170 size 405: float 00785d2c=1.0, 00790eb0=-1.0, 007917e0=-4.0, 00793ad0=10.0, 007a672c=-7.0, 007abdc0=0.25, 007c5d94=-0.25, 007c6230=-8.199999809265137 [C]
  - vfunction60 @0056a310 size 402: float 00789dcc=0.5, 00790e90=4.0, 007917d0=24.0, 00883a78=-0.002943414729088545 [C]; ints 4294967295 [C]
  - vfunction226 @0056a090 size 191: float 00883a78=-0.002943414729088545 [C]; ints 4294967291, 4294967295 [C]
- Sprite / sound literals in bodies (L"..."): none

### 3022 Bob-omb · levels 17 · todo
- Class [C]: `Bobomb` (2019 yes, 78 yes, demo HammerBro)
- Factory: Enemy factory `0049fae0` (2019); ctor 2019 00572460, 78 not named; vftable 2019 007c8be8
- Virtual slots 2019 (first 6, unnamed vfunction): 00572570, 00573a30, 005747b0, 00573fe0, 005749a0, 00572940
- Editor/property strings: ['Ignited', 'Kicked', 'PowerUp', 'Pressed', 'Winged', '䶋\u0ffc冶蕥瓒謠ﱅ䃆e䶋诼謑ﱍ芋Ș']
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: [C]
- Second pass: 26 virtual bodies of 16+ bytes; role names are not in the decomp, so the largest are listed as candidates [I]
  - vfunction45 @00572940 size 1822: float 007899f8=2.0, 00789dcc=0.5, 00790278=3.0, 00790e88=0.30000001192092896, 00790e94=5.0, 00790ea8=-0.30000001192092896, 00790eac=-0.5, 00790eb0=-1.0 [C]; ints 16, 58, 70, 256, 5712503, 4294967295 [C]; strings Kicked, Pressed, 䶋࿼冶蕥瓒謠ﱅ䃆e䶋诼謑ﱍ芋Ș
  - vfunction223 @00573af0 size 837: float 00785d28=0.0 [C]; ints 86, 87, 88, 89, 90, 91, 162, 163 [C]
  - vfunction32 @005747b0 size 422: float 00883a78=-0.002943414729088545 [C]; ints 4294967295 [C]
  - vfunction122 @00574420 size 402: float 00785d2c=1.0, 00790eac=-0.5, 007a671c=0.75 [C]
- Sprite / sound literals in bodies (L"..."): 䶋࿼冶蕥瓒謠ﱅ䃆e䶋诼謑ﱍ芋Ș

### 3023 Sledge Bro · levels 14 · todo
- Class [C]: `SledgeBrothers` (2019 yes, 78 yes, demo HammerBro)
- Factory: Enemy factory `0049fae0` (2019); ctor 2019 005749c0, 78 not named; vftable 2019 007c909c
- Virtual slots 2019 (first 6, unnamed vfunction): 00574af0, 00574d90, 005754a0, 00574e30, 005752a0, 00575090
- Editor/property strings: ['Cannon']
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: [C]
- Second pass: 13 virtual bodies of 16+ bytes; role names are not in the decomp, so the largest are listed as candidates [I]
  - vfunction112 @00575090 size 516: float 00785d28=0.0, 00785d2c=1.0, 00789dcc=0.5, 00790e90=4.0, 00790e94=5.0, 007a671c=0.75, 007abdc0=0.25 [C]
  - vfunction111 @005752a0 size 510: float 00785d28=0.0, 00785d2c=1.0, 00789dcc=0.5, 00790e94=5.0, 00790eb0=-1.0, 007a671c=0.75, 007abdc0=0.25 [C]
  - vfunction60 @00574e30 size 287: float 00785d2c=1.0, 00790e94=5.0 [C]
  - vfunction122 @00574f90 size 250: ints 5722043, 5722113, 5722139 [C]; strings Cannon
- Sprite / sound literals in bodies (L"..."): none

### 3032 Bowser Jr. · levels 11 · todo
- Class [C]: `BowserJunior` (2019 yes, 78 yes, demo base / unnamed)
- Factory: Enemy factory `0049fae0` (2019); ctor 2019 0057bd50, 78 not named; vftable 2019 007cb7b8
- Virtual slots 2019 (first 6, unnamed vfunction): 0057be60, 0057c420, 0057c830, 0057db50, 0057c080, 0057c870
- Editor/property strings: ['BoomerangSpin', "BowserJunior(%ls)\\'s HP = %d/5000\\n", 'CanFire', 'CanThrowHammer', 'Cannon', 'HitBlock', 'Kicked', 'PowerUp', 'Winged', 'YoshiStompImmune']
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: [C]
- Second pass: 25 virtual bodies of 16+ bytes; role names are not in the decomp, so the largest are listed as candidates [I]
  - vfunction57 @0057cdf0 size 1027: float 00785d28=0.0, 00785d2c=1.0, 007899f8=2.0, 00789dcc=0.5, 0079027c=16.0, 00790e90=4.0, 00790e94=5.0, 00790eb0=-1.0 [C]; ints 4294967295 [C]
  - vfunction46 @0057c870 size 695: float 00785d2c=1.0, 00790ea0=-0.10000000149011612, 00790eb0=-1.0, 007917dc=-3.0, 007917e0=-4.0, 007b463c=-5.0 [C]
  - vfunction107 @0057d4f0 size 673: float 00785d28=0.0, 00785d2c=1.0, 0078f89c=0.10000000149011612, 00790e90=4.0, 007a6718=0.05000000074505806, 007cbbc8=1.7999999523162842, 007cbbcc=-1.7999999523162842 [C]; ints 5756227, 5756276, 5756369, 5756800 [C]; strings BoomerangSpin
  - vfunction40 @0057db50 size 587: float 00883a78=-0.002943414729088545 [C]; ints 4294967295 [C]
- Sprite / sound literals in bodies (L"..."): CanFire, CanThrowHammer, PowerUp, Winged, YoshiStompImmune, HitBlock, Kicked, 䖋诼謐ﱍ芋Ϡ, Cannon

### 3033 Boo · levels 10 · todo
- Class [C]: `Boo` (2019 yes, 78 yes, demo base / unnamed)
- Factory: Enemy factory `0049fae0` (2019); ctor 2019 0057e0a0, 78 not named; vftable 2019 007cbc98
- Virtual slots 2019 (first 6, unnamed vfunction): 0057e1f0, 0057e230, 0057e610, 0057eea0, 0057e3e0, 0057eba0
- Editor/property strings: ['CirclingBuddies', 'ItemPop', 'Kicked', 'PowerUp', 'Pressed', 'Winged', 'YoshiStompImmune']
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: [C]
- Second pass: 17 virtual bodies of 16+ bytes; role names are not in the decomp, so the largest are listed as candidates [I]
  - vfunction40 @0057eea0 size 1339: float 00785d28=0.0, 00785d2c=1.0, 007899f8=2.0, 00790e90=4.0, 00790eb0=-1.0, 00793580=40.0, 007a5cd8=0.017453288659453392, 00883a78=-0.002943414729088545 [C]; ints 4294967295 [C]
  - vfunction115 @0057e720 size 1151: float 00785d28=0.0, 00785d2c=1.0, 007899f8=2.0, 00789dc8=0.02500000037252903, 00789dcc=0.5, 0078f898=0.009999999776482582, 0078f89c=0.10000000149011612, 00790e90=4.0 [C]
  - vfunction110 @0057ec60 size 467: float 00789a10=-0.0, 0078f898=0.009999999776482582, 007a671c=0.75 [C]
  - vfunction2 @0057e230 size 300: float 00883a78=-0.002943414729088545 [C]; ints 4294967295 [C]; strings CirclingBuddies, PowerUp, Winged
- Sprite / sound literals in bodies (L"..."): none

### 3060 Goombrat · levels 8 · todo
- Class: not found. Looked at: Enemy factory `0049fae0` map (2019), demo factory map, name match in 2019 and 78 classes.tsv
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: not found
- Fourth pass: Found (demo 2.1): class `Goombrat`, enemy factory FUN_00461130 case 0xbf4 (_global.c l.67228), ctor FUN_00699920 size 0x158, vftable Goombrat::vftable. [C] Demo only; no 2019/7.8 class.

### 3042 Boom Boom · levels 8 · todo
- Class [C]: `BoomBoom` (2019 yes, 78 yes, demo base / unnamed)
- Factory: Enemy factory `0049fae0` (2019); ctor 2019 00580930, 78 not named; vftable 2019 007cc9d8
- Virtual slots 2019 (first 6, unnamed vfunction): 00580d40, 005811d0, 00581fb0, 00580a70, 00581210, 00581460
- Editor/property strings: ['Cannon', 'HitBlock', 'Kicked', 'Pressed']
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: [C]
- Second pass: 20 virtual bodies of 16+ bytes; role names are not in the decomp, so the largest are listed as candidates [I]
  - vfunction93 @00581770 size 906: float 00883a78=-0.002943414729088545 [C]; ints 18, 5773456, 5773614, 5773711, 5773822, 5773915, 5774013, 5774060 [C]; strings Cannon
  - vfunction57 @00581490 size 735: float 00785d28=0.0, 0078f89c=0.10000000149011612, 00790278=3.0, 00790e90=4.0, 00790eb0=-1.0, 007a2300=-6.0, 007c39c0=0.15000000596046448 [C]
  - vfunction45 @00580a70 size 704: float 00785d2c=1.0, 00790eb0=-1.0, 007917dc=-3.0, 007917e0=-4.0 [C]; ints 16, 18, 5770127, 5770365 [C]; strings HitBlock, Kicked, Pressed
  - vfunction52 @00581d00 size 688: float 00785d28=0.0, 007899f8=2.0, 00789a10=-0.0, 0078f89c=0.10000000149011612, 00790e8c=1.5, 007b8d90=2.5, 007ccde8=0.03999999910593033 [C]
- Sprite / sound literals in bodies (L"..."): none

### 3035 Monty Mole · levels 7 · todo
- Class [C]: `MontyMole` (2019 yes, 78 yes, demo base / unnamed)
- Factory: Enemy factory `0049fae0` (2019); ctor 2019 00586ce0, 78 not named; vftable 2019 007cd86c
- Virtual slots 2019 (first 6, unnamed vfunction): 00586fa0, 00586da0, 005870d0, 00587530, 00587480, 00587200
- Editor/property strings: ['Kicked', 'Pressed', 'YoshiStomp']
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: [C]
- Second pass: 8 virtual bodies of 16+ bytes; role names are not in the decomp, so the largest are listed as candidates [I]
  - vfunction57 @00587200 size 626: float 00785d28=0.0, 007899f8=2.0, 00790e90=4.0, 00790eb4=-2.0, 007c39c0=0.15000000596046448, 007cd2f8=0.019999999552965164 [C]
  - vfunction45 @00586da0 size 497: float 007917dc=-3.0 [C]; ints 58, 118, 5795340 [C]; strings Kicked, Pressed, YoshiStomp
  - vfunction52 @00587530 size 353: float 00785d2c=1.0, 00883a78=-0.002943414729088545 [C]
  - vfunction46 @005870d0 size 304: float 00785d28=0.0, 0078f89c=0.10000000149011612, 00790ea0=-0.10000000149011612, 00790eb0=-1.0, 007917dc=-3.0 [C]
- Sprite / sound literals in bodies (L"..."): none

### 3041 Magikoopa · levels 7 · todo
- Class [C]: `MagiKoopa` (2019 yes, 78 yes, demo base / unnamed)
- Factory: Enemy factory `0049fae0` (2019); ctor 2019 005857c0, 78 not named; vftable 2019 007cd3b8
- Virtual slots 2019 (first 6, unnamed vfunction): 00585ad0, 00586150, 005858d0, 00586190, 00586570, 00586700
- Editor/property strings: ['Kicked', 'Pressed', 'YoshiStomp']
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: [C]
- Second pass: 17 virtual bodies of 16+ bytes; role names are not in the decomp, so the largest are listed as candidates [I]
  - vfunction223 @00585c10 size 645: ints 150, 151, 152 [C]
  - vfunction45 @005858d0 size 510: float 007917dc=-3.0 [C]; ints 58, 118, 5790012 [C]; strings Kicked, Pressed, YoshiStomp
  - vfunction57 @005862b0 size 422: float 00785d28=0.0, 00790e90=4.0, 007c39c0=0.15000000596046448 [C]
  - vfunction225 @00585ae0 size 294: float 00785d28=0.0, 00785d2c=1.0, 007899f8=2.0, 00793ad0=10.0 [C]
- Sprite / sound literals in bodies (L"..."): none

### 3034 Fish Bone · levels 6 · todo
- Class [C]: `FishBone` (2019 yes, 78 yes, demo CheepCheep)
- Factory: Enemy factory `0049fae0` (2019); ctor 2019 00587780, 78 not named; vftable 2019 007cdcf8
- Virtual slots 2019 (first 6, unnamed vfunction): 005879c0, 00588590, 005878d0, 00587ab0, 00587cb0, 00587eb0
- Editor/property strings: ['Pressed']
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: [C]
- Second pass: 11 virtual bodies of 16+ bytes; role names are not in the decomp, so the largest are listed as candidates [I]
  - vfunction128 @00588180 size 1036: float 00785d28=0.0, 007899f8=2.0, 00790eb0=-1.0, 007a54fc=90.0, 007a5500=180.0, 007c8b0c=270.0, 00883a78=-0.002943414729088545 [C]; ints 4294967295 [C]
  - vfunction40 @00588590 size 715: float 00790eb0=-1.0, 00883a78=-0.002943414729088545 [C]; ints 4294967295 [C]
  - vfunction63 @00587eb0 size 708: float 007899f8=2.0, 00790eb0=-1.0, 007a7168=64.0, 00883a78=-0.002943414729088545 [C]; ints 4294967295 [C]
  - vfunction60 @00587cb0 size 500: float 00789dcc=0.5, 00790e90=4.0, 007917d0=24.0, 00883a78=-0.002943414729088545 [C]; ints 4294967295 [C]
- Sprite / sound literals in bodies (L"..."): none

### 3036 Rocky Wrench · levels 6 · todo
- Class [C]: `RockyWrench` (2019 yes, 78 yes, demo base / unnamed)
- Factory: Enemy factory `0049fae0` (2019); ctor 2019 0057f3e0, 78 not named; vftable 2019 007cc104
- Virtual slots 2019 (first 6, unnamed vfunction): 0057fa70, 0057fd40, 005804e0, 0057f640, 00580730, 005803c0
- Editor/property strings: []
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: [C]
- Second pass: 20 virtual bodies of 16+ bytes; role names are not in the decomp, so the largest are listed as candidates [I]
  - vfunction126 @0057fde0 size 637: float 00785d2c=1.0, 00789dcc=0.5, 0078f8a0=8.0, 0079027c=16.0, 00790e90=4.0, 00790eac=-0.5, 00883a78=-0.002943414729088545 [C]; ints 5009 [C]
  - vfunction40 @005804e0 size 586: float 00790eb0=-1.0, 00883a78=-0.002943414729088545 [C]; ints 4294967295 [C]
  - vfunction45 @0057f640 size 573: float 00785d2c=1.0, 0079027c=16.0, 00790eac=-0.5, 00790eb4=-2.0 [C]
  - vfunction111 @00580200 size 306: float 00785d2c=1.0, 0079027c=16.0, 00790eac=-0.5, 00793ad0=10.0 [C]
- Sprite / sound literals in bodies (L"..."): none

### 3044 Stretch · levels 5 · todo
- Class [C]: `Stretch` (2019 yes, 78 yes, demo base / unnamed)
- Factory: Enemy factory `0049fae0` (2019); ctor 2019 0058add0, 78 not named; vftable 2019 007ce670
- Virtual slots 2019 (first 6, unnamed vfunction): 0058af90, 0058af30, 0058b200, 0058b470, 0058b7a0, 0058b750
- Editor/property strings: []
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: [C]
- Second pass: 15 virtual bodies of 16+ bytes; role names are not in the decomp, so the largest are listed as candidates [I]
  - vfunction52 @0058b7a0 size 1777: float 00785d28=0.0, 007899f8=2.0, 0079027c=16.0, 00790eb0=-1.0, 00883a78=-0.002943414729088545 [C]; ints 4294967295 [C]
  - vfunction49 @0058b470 size 583: float 007899f8=2.0, 00883a78=-0.002943414729088545 [C]; ints 4294967295 [C]
  - vfunction153 @0058b290 size 466: float 00793ad0=10.0, 007cea80=-10.0, 00883a78=-0.002943414729088545 [C]; ints 4294967295 [C]
  - vfunction223 @0058b080 size 303: ints 122, 172, 176 [C]
- Sprite / sound literals in bodies (L"..."): none

### 3051 Aggressive Piranha Plant · levels 4 · todo
- Class [I]: `PiranhaPlant` (2019 yes, 78 yes, demo PiranhaPlant)
- Factory: Enemy factory `0049fae0` (2019); ctor 2019 004f1a50, 78 not named; vftable 2019 007a62e8
- Virtual slots 2019 (first 6, unnamed vfunction): 004f22f0, 004f1f10, 004f2c20, 004f2fe0, 004f3700, 004f3530
- Editor/property strings: ['Kicked', 'Pressed', 'YoshiStompImmune']
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: [I]
- Second pass: 31 virtual bodies of 16+ bytes; role names are not in the decomp, so the largest are listed as candidates [I]
  - vfunction45 @004f1f10 size 542: float 007899f8=2.0, 00789dcc=0.5, 00790eb0=-1.0, 007917dc=-3.0 [C]; ints 58, 5185515, 5185805, 5185823 [C]; strings Kicked, Pressed, YoshiStompImmune
  - vfunction223 @004f2740 size 540: float 007a11b8=30.0 [C]; ints 45, 47, 49, 51 [C]
  - vfunction50 @004f3700 size 532: no literals
  - vfunction226 @004f2960 size 496: float 00785d28=0.0, 0078f8a0=8.0, 00790e90=4.0, 007917c8=14.0, 007a22fc=12.0, 007a6724=18.0, 00883a78=-0.002943414729088545 [C]; ints 4294967294, 4294967295 [C]
- Sprite / sound literals in bodies (L"..."): none

### 3083 Rex · levels 4 · todo
- Class: not found. Looked at: Enemy factory `0049fae0` map (2019), demo factory map, name match in 2019 and 78 classes.tsv
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: not found
- Fourth pass: Found (demo 2.1): class `Rex`, enemy factory FUN_00461130 case 0xc0b (_global.c l.67567). [C] Demo only.

### 3074 Goombud · levels 3 · todo
- Class: not found. Looked at: Enemy factory `0049fae0` map (2019), demo factory map, name match in 2019 and 78 classes.tsv
- Demo factory gives `Galoomba` [I]
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: not found
- Fourth pass: Found (demo 2.1): class `Goombud`, enemy factory FUN_00461130 case 0xbf4+14 (_global.c l.67407). [C] Demo only.

### 3078 Heavy Fire Bro · levels 3 · todo
- Class: not found. Looked at: Enemy factory `0049fae0` map (2019), demo factory map, name match in 2019 and 78 classes.tsv
- Demo factory gives `HammerBro` [I]
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: not found
- Fourth pass: Found (demo 2.1): class `HeavyFireBro`, enemy factory FUN_00461130 (_global.c l.67489). [C] Demo only.

### 3031 Chargin' Chuck · levels 2 · todo
- Class: not found. Looked at: Enemy factory `0049fae0` map (2019), demo factory map, name match in 2019 and 78 classes.tsv
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: not found
- Fourth pass: Found (demo 2.1): class `CharginChuck`, enemy factory FUN_00461130 (_global.c l.66811). [C] Demo only.

### 3068 Custom Enemy · levels 2 · done (B12, see "### B12 custom enemy (3068)" at the end)
- Class: not found. Looked at: Enemy factory `0049fae0` map (2019), demo factory map, name match in 2019 and 78 classes.tsv
- Demo factory gives `MetaEnemy` [I]
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: not found
- Fourth pass: Found (demo 2.1): `PixelArtMetaEnemy`, enemy factory FUN_00461130 (_global.c l.67276). Custom Enemy is the editor slot for a pixel-art enemy. [I]

### 3084 Jumping Piranha Plant · levels 1 · todo
- Class [I]: `PiranhaPlant` (2019 yes, 78 yes, demo PiranhaPlant)
- Factory: Enemy factory `0049fae0` (2019); ctor 2019 004f1a50, 78 not named; vftable 2019 007a62e8
- Virtual slots 2019 (first 6, unnamed vfunction): 004f22f0, 004f1f10, 004f2c20, 004f2fe0, 004f3700, 004f3530
- Editor/property strings: ['Kicked', 'Pressed', 'YoshiStompImmune']
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: [I]
- Second pass: 31 virtual bodies of 16+ bytes; role names are not in the decomp, so the largest are listed as candidates [I]
  - vfunction45 @004f1f10 size 542: float 007899f8=2.0, 00789dcc=0.5, 00790eb0=-1.0, 007917dc=-3.0 [C]; ints 58, 5185515, 5185805, 5185823 [C]; strings Kicked, Pressed, YoshiStompImmune
  - vfunction223 @004f2740 size 540: float 007a11b8=30.0 [C]; ints 45, 47, 49, 51 [C]
  - vfunction50 @004f3700 size 532: no literals
  - vfunction226 @004f2960 size 496: float 00785d28=0.0, 0078f8a0=8.0, 00790e90=4.0, 007917c8=14.0, 007a22fc=12.0, 007a6724=18.0, 00883a78=-0.002943414729088545 [C]; ints 4294967294, 4294967295 [C]
- Sprite / sound literals in bodies (L"..."): none

### 3075 Boulder · levels 1 · todo
- Class: not found. Looked at: Enemy factory `0049fae0` map (2019), demo factory map, name match in 2019 and 78 classes.tsv
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: not found
- Fourth pass: Found (demo 2.1): class `Boulder`, enemy factory FUN_00461130 (_global.c l.67422). [C] Demo only.

### 3082 Dry Bowser · levels 1 · todo
- Class [I]: `Bowser` (2019 yes, 78 yes, demo Bowser)
- Factory: Enemy factory `0049fae0` (2019); ctor 2019 00567360, 78 not named; vftable 2019 007c5498
- Virtual slots 2019 (first 6, unnamed vfunction): 005674a0, 00567f60, 005682a0, 005690d0, 005676f0, 00568330
- Editor/property strings: ["Bowser(%ls)\\'s HP = %d/10000\\n", 'CanFire', 'CanThrowHammer', 'HitBlock', 'Kicked', 'PowerUp', 'Pressed', 'RealType', 'Winged', 'YoshiStompImmune']
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: [I]
- Second pass: 27 virtual bodies of 16+ bytes; role names are not in the decomp, so the largest are listed as candidates [I]
  - vfunction57 @005687a0 size 1119: float 00785d28=0.0, 00785d2c=1.0, 007899f8=2.0, 0078f8a0=8.0, 0079027c=16.0, 00790e90=4.0, 00790eb0=-1.0, 007a22fc=12.0 [C]; ints 4294967295 [C]
  - vfunction45 @005676f0 size 734: float 00789dcc=0.5, 00790eac=-0.5, 007917dc=-3.0 [C]; ints 58, 5666965, 5667263 [C]; strings Pressed, YoshiStompImmune
  - vfunction40 @005690d0 size 719: float 00790eb0=-1.0, 00883a78=-0.002943414729088545 [C]; ints 4294967295 [C]
  - vfunction52 @00568e30 size 657: float 00789dcc=0.5, 007c58f0=0.4000000059604645, 007c58f8=-0.4000000059604645 [C]
- Sprite / sound literals in bodies (L"..."): CanFire, CanThrowHammer, PowerUp, RealType, Winged, Pressed, YoshiStompImmune, HitBlock, Kicked, 喋诼謂ﱍ邋Ϡ

### 3077 Heavy Boomerang Bro · levels 0 · todo
- Class: not found. Looked at: Enemy factory `0049fae0` map (2019), demo factory map, name match in 2019 and 78 classes.tsv
- Demo factory gives `HammerBro` [I]
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: not found
- Fourth pass: Found (demo 2.1): class `HeavyBoomerangBro`, enemy factory FUN_00461130 (_global.c l.67471). [C] Demo only.

### 3079 Heavy Ice Bro · levels 0 · todo
- Class: not found. Looked at: Enemy factory `0049fae0` map (2019), demo factory map, name match in 2019 and 78 classes.tsv
- Demo factory gives `HammerBro` [I]
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: not found
- Fourth pass: Found (demo 2.1): class `HeavyIceBro`, enemy factory FUN_00461130 (_global.c l.67507). [C] Demo only.

### 3085 Eerie · levels 0 · todo
- Class: not found. Looked at: Enemy factory `0049fae0` map (2019), demo factory map, name match in 2019 and 78 classes.tsv
- Demo factory gives `MetaEnemy` [I]
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: not found
- Fourth pass: Found (demo 2.1): class `Eerie`, enemy factory FUN_00461130 case 0xc0d (_global.c l.67605). [C] Demo only.

### 3076 RugbyBall · levels 0 · todo
- Class: not found. Looked at: Enemy factory `0049fae0` map (2019), demo factory map, name match in 2019 and 78 classes.tsv
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: not found
- Fourth pass: Found (demo 2.1): class `RugbyBall`, enemy factory FUN_00461130 (_global.c l.67447). [C] Demo only.

### 3080 Pokey · levels 0 · todo
- Class: not found. Looked at: Enemy factory `0049fae0` map (2019), demo factory map, name match in 2019 and 78 classes.tsv
- Demo factory gives `Pokey` [I]
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: not found
- Fourth pass: Found (demo 2.1): class `PokeyBody` (Pokey is a head and body pair), enemy factory FUN_00461130 (_global.c l.67524). [I] Demo only.

## Gizmos

### 6023 Door · levels 101 · partial
- Class [C]: `Door` (2019 yes, 78 yes, demo base / unnamed)
- Factory: Event factory `004a0e30` (2019); ctor 2019 004ff720, 78 not named; vftable 2019 007a757c
- Virtual slots 2019 (first 6, unnamed vfunction): 004ff820, 004ffa70, 004fff60, 004fff20, 00500130, 005002c0
- Editor/property strings: ['DoorLocked', 'DoorUnlock', 'Locked', 'PSwitchDoor', 'PairIndex', 'ResetStage']
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: [C]
- Second pass: 11 virtual bodies of 16+ bytes; role names are not in the decomp, so the largest are listed as candidates [I]
  - vfunction223 @004ffbd0 size 843: ints 57, 58, 59, 60, 61, 62, 63, 120 [C]
  - vfunction42 @005002c0 size 582: float 00785d2c=1.0, 0078f8a0=8.0, 0079027c=16.0, 00790e90=4.0, 007a7568=9.183601463842301e-39, 007a7570=3.030617616063033e-39, 00883a78=-0.002943414729088545 [C]; ints 5243800, 5243972, 4294901760, 4294967295 [C]
  - vfunction40 @00500130 size 394: float 00883a78=-0.002943414729088545 [C]; ints 4294967295 [C]
  - vfunction2 @004ff820 size 348: float 00883a78=-0.002943414729088545 [C]; ints 4294967295 [C]; strings Locked, PSwitchDoor, PairIndex, ResetStage
- Sprite / sound literals in bodies (L"..."): none
- Pairing [C]: FUN_00468fb0 walks the stage's event list and takes the first other door with the same PairIndex;
  GameStateEnterDoor plays "DoorOpen", and Door::vfunction32 @004fff60 plays "DoorUnlock" on a key unlock
- Draw [C]: vfunction223 @004ffbd0 uses MapObject.sprite 57 (closed), 60 (locked), 61 (key-opened), 120/124 (P door,
  switch off), 121/125/126 (P door, switch on)
- Game: game/objects/Door.h + LevelViewerDoors.cpp: parse, pair, draw, Up to travel (also across sub-stages by
  StageName), locked doors take a key, P doors need the P-switch timer. ResetStage is a full respawn, the open
  animation and the "lost doors" error sound are omitted. Status: partial.

### 6009 Text · levels 81 · todo
- Class [C]: `WarpZoneText` (2019 yes, 78 yes, demo base / unnamed)
- Factory: Event factory `004a0e30` (2019); ctor 2019 005972e0, 78 not named; vftable 2019 007d1794
- Virtual slots 2019 (first 6, unnamed vfunction): 00597420, 00597460, 00597650, 00597690, 00597840, 00597a00
- Editor/property strings: ['ActionType', 'Color', 'Design', 'IsFront', 'Scale', 'Shadow', 'Text']
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: [C]
- Second pass: 8 virtual bodies of 16+ bytes; role names are not in the decomp, so the largest are listed as candidates [I]
  - vfunction42 @00597a00 size 531: float 00785d2c=1.0, 0078f8a0=8.0, 0079027c=16.0, 00883a78=-0.002943414729088545 [C]; ints 14, 48, 5864011, 5864091, 2432696319, 4294967295 [C]; strings Design
  - vfunction2 @00597460 size 481: float 00883a78=-0.002943414729088545 [C]; ints 4294967295 [C]; strings ActionType, Color, IsFront, Scale, Shadow, Text
  - vfunction40 @00597840 size 446: float 0078f8a0=8.0, 0079027c=16.0, 00883a78=-0.002943414729088545 [C]; ints 5863563, 5863689, 5863907, 5863928, 4294967295 [C]
  - vfunction32 @00597690 size 427: float 0078f89c=0.10000000149011612, 0078f8a0=8.0, 00883a78=-0.002943414729088545 [C]; ints 5863252, 4294967295 [C]
- Sprite / sound literals in bodies (L"..."): none

### 6025 OneWay Wall · levels 44 · todo
- Class [C]: `OneWayWall` (2019 yes, 78 yes, demo base / unnamed)
- Factory: Event factory `004a0e30` (2019); ctor 2019 005a0c50, 78 not named; vftable 2019 007d5ad4
- Virtual slots 2019 (first 6, unnamed vfunction): 005a0d30, 005a0df0, 005a0e80, 005a0d70, 005a0e30, 005a0e00
- Editor/property strings: []
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: [C]
- Second pass: 7 virtual bodies of 16+ bytes; role names are not in the decomp, so the largest are listed as candidates [I]
  - vfunction40 @005a0e80 size 450: float 007a54fc=90.0, 007a5500=180.0, 007c8b0c=270.0, 00883a78=-0.002943414729088545 [C]; ints 4294967295 [C]
  - vfunction175 @005a0d70 size 109: no literals
  - vfunction223 @005a0e30 size 77: no literals
  - ? @005a0cf0 size 56: no literals
- Sprite / sound literals in bodies (L"..."): none

### 6024 Cannon · levels 32 · todo
- Class [C]: `Cannon` (2019 yes, 78 yes, demo base / unnamed)
- Factory: Event factory `004a0e30` (2019); ctor 2019 0059fdf0, 78 not named; vftable 2019 007d56a4
- Virtual slots 2019 (first 6, unnamed vfunction): 0059ff90, 005a0170, 005a0900, 005a0180, 005a0130, 005a00f0
- Editor/property strings: ['Cannon', 'Chance', 'Direction', 'FireType', 'Ignited', 'Interval']
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: [C]
- Second pass: 8 virtual bodies of 16+ bytes; role names are not in the decomp, so the largest are listed as candidates [I]
  - vfunction50 @005a0180 size 1820: float 007899f8=2.0, 00789a10=-0.0, 0078f8a0=8.0, 00790278=3.0, 00790e8c=1.5, 00793ad0=10.0, 007bfe64=0.699999988079071, 008774c0=nan [C]; ints 16, 63, 64, 3022, 3047, 5009, 5898890, 5899093 [C]; linked ids 3022, 3047; strings Cannon, Ignited
  - vfunction40 @005a0900 size 840: float 00785d2c=1.0, 007899f8=2.0, 00790e90=4.0, 007b4630=45.0, 00883a78=-0.002943414729088545 [C]; ints 28, 4294967295 [C]
  - vfunction2 @0059ff90 size 348: float 00883a78=-0.002943414729088545 [C]; ints 4294967295 [C]; strings Chance, Direction, FireType, Interval
  - vfunction196 @005a00f0 size 64: no literals
- Sprite / sound literals in bodies (L"..."): none

### 6030 Conveyor Belt · levels 20 · todo
- Class [C]: `ConveyorBelt` (2019 yes, 78 yes, demo base / unnamed)
- Factory: Event factory `004a0e30` (2019); ctor 2019 005a4040, 78 not named; vftable 2019 007d6f60
- Virtual slots 2019 (first 6, unnamed vfunction): 005a4180, 005a42c0, 005a4320, 005a48e0, 005a4b70, 005a4820
- Editor/property strings: ['Design', 'Direction', 'Length', 'Speed', '䖋评겈', '쒃謌쑅袋¬']
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: [C]
- Second pass: 9 virtual bodies of 16+ bytes; role names are not in the decomp, so the largest are listed as candidates [I]
  - vfunction36 @005a4320 size 1271: float 00785d28=0.0, 00785d2c=1.0, 00789dcc=0.5, 00790e90=4.0, 00790eb0=-1.0, 00793568=0.33000001311302185, 00883a78=-0.002943414729088545 [C]; ints 4294967295 [C]
  - vfunction42 @005a4b70 size 690: float 00785d2c=1.0, 0078f8a0=8.0, 00790e90=4.0, 007a22f4=6.0, 007a22fc=12.0, 007d6f54=9.183601463842301e-39, 00883a78=-0.002943414729088545 [C]; ints 4294967295 [C]; strings Design, 䖋评겈, 쒃謌쑅袋¬
  - vfunction2 @005a4180 size 305: float 00883a78=-0.002943414729088545 [C]; ints 4294967295 [C]; strings Direction, Length, Speed
  - vfunction244 @005a4860 size 115: no literals
- Sprite / sound literals in bodies (L"..."): none

### 3045 Skewer · levels 16 · todo
- Class [C]: `Skewer` (2019 yes, 78 yes, demo base / unnamed)
- Factory: Enemy factory `0049fae0` (2019); ctor 2019 0058bea0, 78 not named; vftable 2019 007ceb08
- Virtual slots 2019 (first 6, unnamed vfunction): 0058c000, 0058c530, 0058e600, 0058d6e0, 0058e5e0, 0058c1a0
- Editor/property strings: ['Direction', 'Pressed', 'YoshiStompImmune']
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: [C]
- Second pass: 18 virtual bodies of 16+ bytes; role names are not in the decomp, so the largest are listed as candidates [I]
  - vfunction112 @0058d0c0 size 1267: float 0078f8a0=8.0, 0079027c=16.0, 00790e90=4.0, 00790e94=5.0, 007cef18=0.4950000047683716, 007cef1c=384.0, 00883a78=-0.002943414729088545 [C]; ints 4294967295 [C]
  - vfunction49 @0058cc10 size 1180: float 0078f8a0=8.0, 0078f8a4=48.0, 0079027c=16.0, 00790eb0=-1.0, 007917d0=24.0, 00883a78=-0.002943414729088545 [C]; ints 4294967295 [C]
  - vfunction40 @0058d6e0 size 990: float 0079027c=16.0, 00790eb0=-1.0, 007a54fc=90.0, 007a5500=180.0, 007a5504=-90.0, 00883a78=-0.002943414729088545 [C]; ints 117, 118, 4294967295 [C]
  - vfunction230 @0058c540 size 797: float 0078f8a0=8.0, 00790eb0=-1.0, 007a2304=-8.0, 00883a78=-0.002943414729088545 [C]; ints 4294967295 [C]
- Sprite / sound literals in bodies (L"..."): none

### 1022 Message Block · levels 12 · todo
- Class [C]: `MapObjectMessageBlock` (2019 yes, 78 yes, demo base / unnamed)
- Factory: MapObject factory `00541af0` (2019); ctor 2019 005f6c60, 78 006a54a0; vftable 2019 007e9770
- Virtual slots 2019 (first 6, unnamed vfunction): 005f6d30, 005f6d60, 005f6e50, 005f6e60, 005f6f50
- Editor/property strings: ['Message']
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: [C]
- Second pass: 7 virtual bodies of 16+ bytes; role names are not in the decomp, so the largest are listed as candidates [I]
  - vfunction2 @005f6d60 size 233: float 00883a78=-0.002943414729088545 [C]; ints 4294967295 [C]; strings Message
  - vfunction4 @005f6e60 size 226: float 00883a78=-0.002943414729088545 [C]; ints 4294967295 [C]
  - ? @005f6c60 size 153: float 007e9768=0.0 [C]; ints 1022, 4294967295 [C]; linked ids 1022
  - vfunction9 @005f6f50 size 89: ints 15 [C]
- Sprite / sound literals in bodies (L"..."): none

### 6044 Animated Pixel Art · levels 11 · todo
- Class [I]: `PixelArt` (2019 yes, 78 yes, demo base / unnamed)
- Factory: Event factory `004a0e30` (2019); ctor 2019 005468d0, 78 0044a200; vftable 2019 007b4f40
- Virtual slots 2019 (first 6, unnamed vfunction): 00546a40, 00546a80, 00547290, 005474a0, 00547660, 00547820
- Editor/property strings: ['Behavior', 'Design', 'FlipH', 'FlipV', 'IsFront', 'Opacity', 'PixelArtID', 'Scale']
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: [I]
- Second pass: 8 virtual bodies of 16+ bytes; role names are not in the decomp, so the largest are listed as candidates [I]
  - vfunction2 @00546a80 size 518: float 00883a78=-0.002943414729088545 [C]; ints 4294967295 [C]; strings Behavior, FlipH, FlipV, IsFront, Opacity, PixelArtID, Scale
  - vfunction40 @00547660 size 445: float 00883a78=-0.002943414729088545 [C]; ints 14, 16, 48, 4294967295 [C]
  - vfunction32 @005474a0 size 423: float 00790e98=32.0, 00883a78=-0.002943414729088545 [C]; ints 4294967295 [C]
  - vfunction42 @00547820 size 409: float 00785d2c=1.0, 00883a78=-0.002943414729088545 [C]; ints 1627389951, 4294967295 [C]; strings Design
- Sprite / sound literals in bodies (L"..."): none

### 6033 Burner · levels 8 · todo
- Class [C]: `Burner` (2019 yes, 78 yes, demo base / unnamed)
- Factory: Event factory `004a0e30` (2019); ctor 2019 005a56e0, 78 not named; vftable 2019 007d7790
- Virtual slots 2019 (first 6, unnamed vfunction): 005a5810, 005a5b20, 005a5d10, 005a5b70, 005a5bc0, 005a5b30
- Editor/property strings: ['Action', 'Bullet', 'Direction']
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: [C]
- Second pass: 8 virtual bodies of 16+ bytes; role names are not in the decomp, so the largest are listed as candidates [I]
  - vfunction40 @005a5d10 size 823: float 00785d2c=1.0, 007a54fc=90.0, 00883a78=-0.002943414729088545 [C]; ints 28, 4294967295 [C]; strings Bullet
  - vfunction2 @005a5810 size 267: float 00883a78=-0.002943414729088545 [C]; ints 4294967295 [C]; strings Action, Direction
  - vfunction113 @005a5bc0 size 266: float 00883a78=-0.002943414729088545 [C]; ints 4294967295 [C]
  - vfunction49 @005a5b70 size 75: no literals
- Sprite / sound literals in bodies (L"..."): none

### 6059 Magnet · levels 7 (Demo 2.1 built-ins: BeginnerBrothers 3, Peach Lava Cave, neoarc_Invinsible!, Tower and Fall, Liftyard Grotto, CrumblingTowerOfPeril) · done (b6-magnet)
- Class [C]: `Magnet` (Demo 2.1 only; EventObjectBase, event factory FUN_004cdfc0 case 0x17ab, 300 bytes, _global.c l.149470; primary vftable 00c00c70 in bin/demo2.1 Mario.exe, read by RTTI). v5.22 / v7.8 have none.
- Behaviour [C]: no update of its own. Stage setup FUN_0057ec40 calls FUN_00591a00 (_global.c l.296448) once: every object of the stage lists (+0x84 / +0x90 / +0xb4 / +0xa8 / +0xc0 / +0x11c: enemies, items, events, ...) that is not a Magnet and whose vf 0x468 says yes (0044e220 returns 1: enemies, items, crates, events) and whose box touches the magnet's box grown 16 px up and 4 px short at the bottom gets setState(0x8a) = "HeldByMagnet"; then every Magnet is removed from the event list. So it is invisible in play and Mario is never affected.
- Boxes [C]: magnet 16 x 16 (vf 0x530 @004df600) at x - 8 .. x + 7, y - 15 .. y (@00483ed0); held if obj.l <= x + 7, x - 8 <= obj.r, obj.t <= y - 4, y - 31 <= obj.b.
- HeldByMagnet [C]: enemy state dispatch FUN_00563c20 case 0x8a -> vf 0x28c (005abef0) -> vf 0x264 (004975b0) -> vf 0x59c(1) (005ac0c0): only follows a carrier; with none the enemy hangs in place (no walk, no gravity). Moved while held (FUN_00568440) and vf 0x398 true -> state 9 (falls). Crate: slot empty, hangs. Any other state change (stomp, kick, hit) ends it.
- Ours: GizmosBatch4.h StageGizmo::magnetHolds, LevelViewer::holdByMagnets (enemies and crates; items not, no level has one), Enemy::holdByMagnet; magnets not drawn in play (editor: palette icon). Test: mvr_batch3_tests "Magnet: ...". The old pull guess (0.4 px/tick within 64 px) is gone.
- Levels: authors put the magnet one tile under an enemy in the air and a 6040 Pixel Art marker on it (BeginnerBrothers 3: 11 Goombas / Koopas held over gaps).

### 6062 On/Off Button · levels 2 · todo
- Class: not found. Looked at: Event factory `004a0e30` map (2019), demo factory map, name match in 2019 and 78 classes.tsv
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: not found
- Fourth pass: Inline handler (no class): demo event factory FUN_004cdfc0 (_global.c l.149560). [I] On/Off Button.

### 6063 Pixel Art Wall · levels 2 · partial
- Class [C]: `PixelArtWall` (Demo 2.1 only): event factory FUN_004cdfc0 case 0x17af (0x18c bytes, EventObjectBase), destructor @00500cc0;
  not in the 2019 / v7.8 factories. The `PixelArt` lines below were an [I] match and are contradicted by that.
- Old [I] guess: `PixelArt` (2019 yes, 78 yes, demo base / unnamed)
- Factory: Event factory `004a0e30` (2019); ctor 2019 005468d0, 78 0044a200; vftable 2019 007b4f40
- Virtual slots 2019 (first 6, unnamed vfunction): 00546a40, 00546a80, 00547290, 005474a0, 00547660, 00547820
- Editor/property strings: ['Behavior', 'Design', 'FlipH', 'FlipV', 'IsFront', 'Opacity', 'PixelArtID', 'Scale']
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: [I]
- Second pass: 8 virtual bodies of 16+ bytes; role names are not in the decomp, so the largest are listed as candidates [I]
  - vfunction2 @00546a80 size 518: float 00883a78=-0.002943414729088545 [C]; ints 4294967295 [C]; strings Behavior, FlipH, FlipV, IsFront, Opacity, PixelArtID, Scale
  - vfunction40 @00547660 size 445: float 00883a78=-0.002943414729088545 [C]; ints 14, 16, 48, 4294967295 [C]
  - vfunction32 @005474a0 size 423: float 00790e98=32.0, 00883a78=-0.002943414729088545 [C]; ints 4294967295 [C]
  - vfunction42 @00547820 size 409: float 00785d2c=1.0, 00883a78=-0.002943414729088545 [C]; ints 1627389951, 4294967295 [C]; strings Design
- Sprite / sound literals in bodies (L"..."): none

### 6065 Crate · levels 2 · todo
- Class: not found. Looked at: Event factory `004a0e30` map (2019), demo factory map, name match in 2019 and 78 classes.tsv
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: not found
- Fourth pass: Inline handler (no class): demo event switch FUN_0047dd70 (_global.c l.87612), string L"Crate"/"CrateSprite" in FUN_0041c180. [I]

### 6054 Banzai Bill Blaster · levels 0 · todo
- Class [I]: `BillBlaster` (2019 yes, 78 yes, demo base / unnamed)
- Factory: Event factory `004a0e30` (2019); ctor 2019 00599fc0, 78 not named; vftable 2019 007d30a0
- Virtual slots 2019 (first 6, unnamed vfunction): 0059b270, 0059ae70, 0059afb0, 0059a460, 0059a740, 0059a4d0
- Editor/property strings: ['Cannon', 'Ignited']
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: [I]
- Second pass: 10 virtual bodies of 16+ bytes; role names are not in the decomp, so the largest are listed as candidates [I]
  - vfunction50 @0059a740 size 1839: float 00785d2c=1.0, 007899f8=2.0, 00789dcc=0.5, 00790278=3.0, 00790e8c=1.5, 00790eac=-0.5, 00790eb0=-1.0, 00883a78=-0.002943414729088545 [C]; ints 16, 20, 63, 3022, 3047, 5009, 5875738, 5875780 [C]; linked ids 3022, 3047; strings Cannon, Ignited
  - vfunction40 @0059afb0 size 704: float 00785d2c=1.0, 00883a78=-0.002943414729088545 [C]; ints 28, 4294967295 [C]
  - vfunction60 @0059a4d0 size 356: float 00785d2c=1.0, 00790e90=4.0 [C]
  - vfunction33 @0059ae70 size 307: float 00883a78=-0.002943414729088545 [C]; ints 4294967295 [C]
- Sprite / sound literals in bodies (L"..."): none

### 3069 Banzai Bill · levels 0 · todo
- Class [I]: `BulletBill` (2019 yes, 78 yes, demo BulletBill)
- Factory: Enemy factory `0049fae0` (2019); ctor 2019 0056fb20, 78 not named; vftable 2019 007c81c8
- Virtual slots 2019 (first 6, unnamed vfunction): 0056fc50, 0056fd10, 0056fd60, 0056fdd0, 0056fd90, 0056fbf0
- Editor/property strings: []
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: [I]
- Second pass: 9 virtual bodies of 16+ bytes; role names are not in the decomp, so the largest are listed as candidates [I]
  - vfunction45 @0056fc50 size 92: no literals
  - vfunction46 @0056fd10 size 77: float 00790e8c=1.5, 007c30f0=-1.5 [C]
  - vfunction224 @0056fcc0 size 72: ints 14, 44 [C]
  - vfunction181 @0056fbf0 size 63: no literals
- Sprite / sound literals in bodies (L"..."): none

### 3037 Cannon Ball · levels 0 · todo
- Class [C]: `CannonBall` (2019 yes, 78 yes, demo base / unnamed)
- Factory: Enemy factory `0049fae0` (2019); ctor 2019 00580850, 78 not named; vftable 2019 007cc518
- Virtual slots 2019 (first 6, unnamed vfunction): 00580920
- Editor/property strings: []
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: [C]
- Second pass: 2 virtual bodies of 16+ bytes; role names are not in the decomp, so the largest are listed as candidates [I]
  - ? @005808c0 size 28: no literals
  - vfunction223 @00580920 size 16: no literals
- Sprite / sound literals in bodies (L"..."): none

### 176 On/Off Switch · levels 0 · todo
- Class: not found. Looked at: unknown `?` map (2019), demo factory map, name match in 2019 and 78 classes.tsv
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: not found
- Fourth pass: Inline handler (no class): demo FUN_00495980 (_global.c l.105020), 2019 FUN_0048a4d0 (l.93289), 7.8 FUN_0044a780 (l.35145). [I] On/Off switch tile.

### 178 On Block · levels 0 · todo
- Class: not found. Looked at: unknown `?` map (2019), demo factory map, name match in 2019 and 78 classes.tsv
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: not found
- Fourth pass: Inline handler (no class): demo FUN_004975c0 (_global.c l.106160), 2019 FUN_0048a4d0 (l.93290). [I] On block.

### 183 Off Block · levels 0 · todo
- Class: not found. Looked at: unknown `?` map (2019), demo factory map, name match in 2019 and 78 classes.tsv
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: not found
- Fourth pass: Inline handler (no class): demo FUN_004f6bd0 (_global.c l.177311), 2019 FUN_0048a4d0 (l.93293). [I] Off block.

### 1014 River · levels 37 · done
- Class [C]: `MapObjectRiver` (2019 yes, 78 yes, demo base / unnamed)
- Factory [C]: MapObject factory 00541af0 (2019); ctor 2019 005f3e60
- Roles [C]: vfunction4 @005f41d0 writes tiles and zones; vfunction6 @005f4070 sizes it (max 16x16); vfunction9 @005f4440 draws
- Tiles [C]: top 0x55 (85) over body 0x65 (101); a body cell that already holds a tile is left alone (param 2 of the write)
- Zones [C]: it calls the swim / hurt registration only when its own CanSwim / CanHurt properties are set (both default 0)
- Game: `riverCells` in game/objects/MapObjectTiles.h; spawned and drawn by LevelViewerBatch2.cpp. Status: done.

### 1015 Sky Exit · levels 12 · todo
- Class [C]: `MapObjectSkyExit` (2019 yes). Factory [C]: MapObject factory `00541af0` (2019), `case 0x3f7` -> `MapObjectSkyExit::MapObjectSkyExit`; ctor 2019 005f45b0 (51 bytes), dtor 005f45f0. Base MapObjectBase; id 0x3f7 = 1015 in offset_0x18.
- Behaviour [C]: vfunction4 @005f4640 (63 bytes) writes the owner stage +0xfc = X * 16 + 8 (X from the object's field_0x10, in tiles) and stage +0x100 = 0. It writes no tiles.
- Consumer [C]: ControllableObject::ProcessFallOutOfStage @006110c0 (551 bytes, logs "fall out of stage!"). When stage +0x2dc == 3 and stage +0x460 != 0, it calls FUN_0046ad80 (223 bytes). That reads stage +0xfc, moves the camera / scroll to that X (virtual 0x350), and calls FUN_0047cce0(X - 80, 0), so a fall from a sky stage returns to the exit column. Meaning of mode 3 and flag +0x460 [I].
- Draw [C]: vfunction9 @005f4680 (221 bytes) draws the `L"Design"` sprite (FUN_00478470) at the object's position; default frame 0x2d when none is given.
- Palette: no type 1015 entry in docs/data/editor_palette.json, so the editor cannot place it. The rebuild has no `0x3f7` handler. Levels: 12 (4 per data folder).
- Evidence: factory, write, consumer and draw [C]; sky-mode meaning [I]. Status: todo.

### 1023 Water · levels 57 · done
- Class [C]: `MapObjectWater` (2019 yes, 78 yes, demo base / unnamed)
- Factory [C]: MapObject factory 00541af0 (2019); ctor 2019 005f6fb0, 78 006a5e10; vftable 2019 007e97a0
- Roles [C]: vfunction4 writes the tiles and registers the zones; vfunction6 @00637cc0 sizes it (max 16x16); vfunction9 draws
- Tiles [C]: top 0x55 (85) over body 0x65 (101), over empty cells
- Zones [C]: offset_0x24 (swim) = 1, offset_0x25 (hurt) = 0; swim zone starts at Y + 8
- Game: `waterCells` in game/objects/MapObjectTiles.h; spawned and drawn by LevelViewerBatch2.cpp. Status: done.

### 1024 Poison Water · levels 30 · done
- Class [C]: `MapObjectPoisonWater` (2019 yes, 78 yes, demo base / unnamed)
- Factory [C]: MapObject factory 00541af0 (2019); ctor 2019 005f7050, 78 006a5eb0; vftable 2019 007e97d0
- Tiles [C]: top 0x52 (82) over body 0x62 (98), over empty cells; vfunction6 is inherited from MapObjectWaterBase
- Zones [C]: offset_0x24 (swim) = 1, offset_0x25 (hurt) = 1, so it registers both
- Game: `liquidCells` with kPoisonTop / kPoisonBody; treats the hurt zone as a normal hit. Status: done.

### 1025 Lava · levels 27 · done
- Class [C]: `MapObjectLava` (2019 yes, 78 yes, demo base / unnamed)
- Factory [C]: MapObject factory 00541af0 (2019); ctor 2019 005f70f0, 78 006a5f50; vftable 2019 007e9800
- Tiles [C]: top 0x53 (83) over body 0x63 (99), over empty cells
- Zones [C]: offset_0x24 (swim) = 1, offset_0x25 (hurt) = 1, so it registers both
- Game: `liquidCells` with kLavaTop / kLavaBody; kills outright (inferred: the original hurt zone has no tile-specific amount). Status: done.


## Events

### 6032 NPC · levels 84 · todo
- Class [C]: `NonPlayerCharacter` (2019 yes, 78 yes, demo base / unnamed)
- Factory: Event factory `004a0e30` (2019); ctor 2019 00543a10, 78 not named; vftable 2019 007b48ec
- Virtual slots 2019 (first 6, unnamed vfunction): 00543bd0, 00543c10, 00544040, 00546860, 00545370, 005443b0
- Editor/property strings: ['ActionAfterEvent', 'Cannon', 'ItemAfterEvent', 'Kicked', 'Message', 'NpcType', 'PowerUpSmoke', 'ProportionalPitch', 'Trigger', 'WordWrap']
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: [C]
- Second pass: 25 virtual bodies of 16+ bytes; role names are not in the decomp, so the largest are listed as candidates [I]
  - vfunction148 @005444a0 size 2355: float 0078f8a0=8.0, 0079027c=16.0, 00883a78=-0.002943414729088545 [C]; ints 5522943, 5523001, 5523115, 5523178, 5523659, 5523982, 5524174, 5524371 [C]; strings Cannon
  - vfunction42 @005456b0 size 818: float 00790e90=4.0, 00883a78=-0.002943414729088545 [C]; ints 5527291, 5527502, 5527992, 4294967295 [C]
  - vfunction137 @00544fd0 size 682: float 00785d28=0.0, 00877538=2.802596928649634e-42, 00883a78=-0.002943414729088545 [C]; ints 4294967295 [C]
  - vfunction40 @00545490 size 529: float 00790eb0=-1.0, 00883a78=-0.002943414729088545 [C]; ints 4294967295 [C]
- Sprite / sound literals in bodies (L"..."): none

### 6035 Object Generator · levels 29 · todo
- Class [C]: `ObjectGenerator` (2019 yes, 78 yes, demo base / unnamed)
- Factory: Event factory `004a0e30` (2019); ctor 2019 005a6910, 78 not named; vftable 2019 007d818c
- Virtual slots 2019 (first 6, unnamed vfunction): 005a6970, 005a69b0, 005a6ba0
- Editor/property strings: ['Chance', 'GeneratePosition', 'GenerateType', 'Interval', 'MaxCount', 'Range']
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: [C]
- Second pass: 3 virtual bodies of 16+ bytes; role names are not in the decomp, so the largest are listed as candidates [I]
  - vfunction2 @005a69b0 size 481: float 00883a78=-0.002943414729088545 [C]; ints 4294967295 [C]; strings Chance, GeneratePosition, GenerateType, Interval, MaxCount, Range
  - vfunction1 @005a6970 size 49: no literals
  - vfunction3 @005a6ba0 size 16: no literals
- Sprite / sound literals in bodies (L"..."): none

### 6028 Goal Box · levels 26 · todo
- Class [C]: `GoalBox` (2019 yes, 78 yes, demo base / unnamed)
- Factory: Event factory `004a0e30` (2019); ctor 2019 005a2c40, 78 not named; vftable 2019 007d66d0
- Virtual slots 2019 (first 6, unnamed vfunction): 005a36e0, 005a3180, 005a2dc0, 005a3350, 005a2e00, 005a30c0
- Editor/property strings: []
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: [C]
- Second pass: 9 virtual bodies of 16+ bytes; role names are not in the decomp, so the largest are listed as candidates [I]
  - vfunction40 @005a3350 size 856: float 00785d2c=1.0, 007899f8=2.0, 0078f898=0.009999999776482582, 00790eb0=-1.0, 007a22f4=6.0, 007abdc0=0.25, 007b6ebc=0.8500000238418579, 007d6aa8=0.550000011920929 [C]; ints 1895825407, 4294967295 [C]
  - vfunction115 @005a2ea0 size 540: float 007a6718=0.05000000074505806, 00883a78=-0.002943414729088545 [C]; ints 5015, 5017, 4294967295 [C]
  - vfunction32 @005a3180 size 435: float 0079027c=16.0, 00790eac=-0.5, 007a22fc=12.0, 00883a78=-0.002943414729088545 [C]; ints 5001 [C]
  - vfunction49 @005a30c0 size 161: float 007a22f4=6.0 [C]; ints 2002, 2003, 2004, 2005 [C]; linked ids 2002, 2003, 2004, 2005
- Sprite / sound literals in bodies (L"..."): none

### 1017 Enemy Stop · levels 26 · todo
- Class [C]: `MapObjectEnemyStop` (2019 yes, 78 yes, demo base / unnamed)
- Factory: MapObject factory `00541af0` (2019); ctor 2019 005f4d40, 78 006a32c0; vftable 2019 007e9310
- Virtual slots 2019 (first 6, unnamed vfunction): 005f4dd0, 005f4e10, 005f4e50
- Editor/property strings: ['Design']
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: [C]
- Second pass: 4 virtual bodies of 16+ bytes; role names are not in the decomp, so the largest are listed as candidates [I]
  - vfunction9 @005f4e50 size 245: float 00785d2c=1.0 [C]; ints 46 [C]; strings Design
  - vfunction4 @005f4dd0 size 60: no literals
  - vfunction5 @005f4e10 size 56: no literals
  - ? @005f4d80 size 28: no literals
- Sprite / sound literals in bodies (L"..."): none

### 6004 Bowser Fire Generator · levels 22 · todo
- Class [C]: `BowserFireShooter` (2019 yes, 78 yes, demo base / unnamed)
- Factory: Event factory `004a0e30` (2019); ctor 2019 00594100, 78 not named; vftable 2019 007d019c
- Virtual slots 2019 (first 6, unnamed vfunction): 00594770, 00594220, 00594630, 00594270, 005941f0
- Editor/property strings: ['BowserFire', 'Bullet']
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: [C]
- Second pass: 6 virtual bodies of 16+ bytes; role names are not in the decomp, so the largest are listed as candidates [I]
  - vfunction49 @00594270 size 952: float 00883a78=-0.002943414729088545 [C]; ints 5849998, 5850288, 5850633, 4294967295 [C]; strings BowserFire
  - vfunction42 @00594630 size 308: float 00785d2c=1.0, 00883a78=-0.002943414729088545 [C]; ints 4294967295 [C]
  - vfunction4 @00594770 size 85: strings Bullet
  - vfunction36 @00594220 size 75: no literals
- Sprite / sound literals in bodies (L"..."): none

### 6053 Camera Boundary · levels 18 · todo
- Class [I]: `MapObjectCameraStop` (2019 yes, 78 yes, demo base / unnamed)
- Factory: Event factory `004a0e30` (2019); ctor 2019 005f3540, 78 006a18c0; vftable 2019 007e910c
- Virtual slots 2019 (first 6, unnamed vfunction): 005f35d0, 005f3630, 005f3670
- Editor/property strings: ['Design']
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: [I]
- Second pass: 4 virtual bodies of 16+ bytes; role names are not in the decomp, so the largest are listed as candidates [I]
  - vfunction9 @005f3670 size 245: float 00785d2c=1.0 [C]; ints 46 [C]; strings Design
  - vfunction4 @005f35d0 size 82: no literals
  - vfunction5 @005f3630 size 56: no literals
  - ? @005f3580 size 28: no literals
- Sprite / sound literals in bodies (L"..."): none

### 6016 WarpZone Flag · levels 10 · todo
- Class [C]: `WarpZoneFlag` (2019 yes, 78 yes, demo base / unnamed)
- Factory: Event factory `004a0e30` (2019); ctor 2019 0059b750, 78 not named; vftable 2019 007d38ec
- Virtual slots 2019 (first 6, unnamed vfunction): 0059b820, 0059bb30
- Editor/property strings: ['Design', 'WELCOME TO WARP ZONE!', 'WarpZoneFlag', '䗇ü']
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: [C]
- Second pass: 3 virtual bodies of 16+ bytes; role names are not in the decomp, so the largest are listed as candidates [I]
  - vfunction32 @0059b820 size 782: float 007b3794=256.0, 007d38b4=0.0, 007d38b8=6.305843089461677e-44, 00883a78=-0.002943414729088545 [C]; ints 112, 4294967295 [C]; strings WELCOME TO WARP ZONE!
  - vfunction42 @0059bb30 size 463: float 00785d2c=1.0, 00883a78=-0.002943414729088545 [C]; ints 4294967295 [C]; strings Design, WarpZoneFlag, 䗇ü
  - ? @0059b7c0 size 28: no literals
- Sprite / sound literals in bodies (L"..."): none

### 6056 Boundary Warp · levels 5 · todo
- Class: not found. Looked at: Event factory `004a0e30` map (2019), demo factory map, name match in 2019 and 78 classes.tsv
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: not found
- Fourth pass: Inline handler (no class): demo event factory FUN_004cdfc0 (_global.c l.149437). [I] Boundary Warp.

### 6052 NPC (PixelArt) · levels 4 · todo
- Class [I]: `NonPlayerCharacter` (2019 yes, 78 yes, demo base / unnamed)
- Factory: Event factory `004a0e30` (2019); ctor 2019 00543a10, 78 not named; vftable 2019 007b48ec
- Virtual slots 2019 (first 6, unnamed vfunction): 00543bd0, 00543c10, 00544040, 00546860, 00545370, 005443b0
- Editor/property strings: ['ActionAfterEvent', 'Cannon', 'ItemAfterEvent', 'Kicked', 'Message', 'NpcType', 'PowerUpSmoke', 'ProportionalPitch', 'Trigger', 'WordWrap']
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: [I]
- Second pass: 25 virtual bodies of 16+ bytes; role names are not in the decomp, so the largest are listed as candidates [I]
  - vfunction148 @005444a0 size 2355: float 0078f8a0=8.0, 0079027c=16.0, 00883a78=-0.002943414729088545 [C]; ints 5522943, 5523001, 5523115, 5523178, 5523659, 5523982, 5524174, 5524371 [C]; strings Cannon
  - vfunction42 @005456b0 size 818: float 00790e90=4.0, 00883a78=-0.002943414729088545 [C]; ints 5527291, 5527502, 5527992, 4294967295 [C]
  - vfunction137 @00544fd0 size 682: float 00785d28=0.0, 00877538=2.802596928649634e-42, 00883a78=-0.002943414729088545 [C]; ints 4294967295 [C]
  - vfunction40 @00545490 size 529: float 00790eb0=-1.0, 00883a78=-0.002943414729088545 [C]; ints 4294967295 [C]
- Sprite / sound literals in bodies (L"..."): none

### 6038 Wind · levels 2 · todo
- Class [C]: `Wind` (2019 yes, 78 yes, demo base / unnamed)
- Factory: Event factory `004a0e30` (2019); ctor 2019 005a6bb0, 78 not named; vftable 2019 007d86ac
- Virtual slots 2019 (first 6, unnamed vfunction): 005a6fa0, 005a7830, 005a7940, 005a78d0, 005a7a60, 005a7840
- Editor/property strings: ['Design', 'Duration', 'Force', 'Height', 'Interval', 'SubType', 'Width']
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: [C]
- Second pass: 7 virtual bodies of 16+ bytes; role names are not in the decomp, so the largest are listed as candidates [I]
  - vfunction2 @005a6fa0 size 481: float 00883a78=-0.002943414729088545 [C]; ints 4294967295 [C]; strings Duration, Force, Height, Interval, SubType, Width
  - vfunction42 @005a7a60 size 442: float 00785d2c=1.0, 00883a78=-0.002943414729088545 [C]; ints 4294967295 [C]; strings Design
  - vfunction32 @005a7940 size 284: float 0078f898=0.009999999776482582, 00790278=3.0 [C]; ints 20 [C]
  - vfunction232 @005a7840 size 131: ints 16 [C]
- Sprite / sound literals in bodies (L"..."): none

### 6039 Rain · levels 2 · todo
- Class [C]: `Rain` (2019 yes, 78 yes, demo base / unnamed)
- Factory: Event factory `004a0e30` (2019); ctor 2019 005a7c20, 78 not named; vftable 2019 007d8bd8
- Virtual slots 2019 (first 6, unnamed vfunction): 005a7d30, 005a7d70, 005a83c0, 005a8500, 005a8490, 005a8660
- Editor/property strings: ['Design', 'Height', 'IsSoftRain', 'Width', 'WithDarkSky']
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: [C]
- Second pass: 9 virtual bodies of 16+ bytes; role names are not in the decomp, so the largest are listed as candidates [I]
  - vfunction42 @005a8660 size 442: float 00785d2c=1.0, 00883a78=-0.002943414729088545 [C]; ints 4294967295 [C]; strings Design
  - vfunction2 @005a7d70 size 348: float 00883a78=-0.002943414729088545 [C]; ints 4294967295 [C]; strings Height, IsSoftRain, Width, WithDarkSky
  - vfunction32 @005a8500 size 347: no literals
  - vfunction232 @005a83d0 size 131: ints 16 [C]
- Sprite / sound literals in bodies (L"..."): none

### 2050 Magic Orb · levels 0 · todo
- Class: not found. Looked at: Item factory `004a23c0` map (2019), demo factory map, name match in 2019 and 78 classes.tsv
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: not found
- Fourth pass: Found (demo 2.1): class `MagicOrb`, item factory FUN_004b8b60 (_global.c l.133119). [C] Demo only.

### 6036 FrozenIce · levels 1 · todo
- Class [C]: `FrozenIce` (2019 yes). Factory [C]: event factory `004a0e30` (2019), `case 0x1794` -> `FrozenIce::FrozenIce`; ctor 2019 005a8820 (403 bytes). Base EventObjectBase; id 0x1794 = 6036 in offset_0x20.
- Roles [C]: vfunction204 @005a8a80 (340 bytes) = touch. Ignores type ids 4000..4998 and states 0x24, 0x25, 0x29..0x2c. For a touching object when the player is not in power state 0xe (Mega): it is added to the held list (field_0x30), so it is frozen. Under Mega, vfunction45(0x6e) is sent instead (shatter). Largest body (005a94d0, 1125 bytes) = freeze / melt update [I]. 005a9d90 and 005aa010 = "Hits" handlers (debug text). 005aa700 (229 bytes) = Process; logs "Frozen target ... dead condition" (frozenice.cpp line 100). 005a9940 (242 bytes) plays the break sound.
- Constants [C]: offset_0x3c = 600 (copied to offset_0xc, the life timer); offset_0x40 = 420 (0x1a4); offset_0x44 = 120 (0x78); offset_0x48 = 150 (0x96); offset_0x4c = 16 (0x10); collision flags offset_0x40[1..3] = 2, 16, 127 (same as PSwitch) [I]. Floats: 4.0 (DAT_00790e90), -1.0 (DAT_00790eb0), 32.0 (DAT_00790e98, px per tile for the ice offsets), 0.1 (DAT_0078f89c), -0.02 (DAT_007d9568), 0.005 (DAT_007d9564), 2.0 (DAT_007899f8), -0.5 (DAT_00790eac).
- Sound [C]: `L"FrozenBlockBreak"` (005a9940). Sprite literals: none.
- Linked: the frozen object is held by this block. Game: game/objects/Enemy.h line 47 notes the 6036 handling was not decoded. Not in docs/data/editor_palette.json.
- Levels: 1 (v5.22, `-LWOif5hWS_AYv7AsuYr.map`, two instances, Force 7.5). Evidence: addresses and constants [C]; freeze rules [I]. Status: todo.

### 6060 LoopResetter · levels 1 · todo
- Class [C] (demo 2.1 only): `LoopResetter`. Factory [C]: demo event factory `004cdfc0`, `case 0x17ac` -> `LoopResetter::vftable`, object 0x134 bytes (FUN_00699920), base EventObjectBase; sets puVar6[0xd] = 0x17ac. Editor name `L"LoopResetter"` with `L"Index"` in the demo (_global.c around line 17450).
- Not in the 2019 build: no `case 0x17ac` in the Mario2019 event factory `004a0e30` [C]. Ctor, vftable and vfunctions are not named in the demo export.
- Behaviour [I]: the name points at the loop maze (LoopHandler 6014 / LoopFlag 6015, see game/objects/LoopHandler.h). Not verified.
- Levels: 1 (demo 7-4.sfmb_map, 5 instances at X 720, 968, 968, 1232, 2032). Not in docs/data/editor_palette.json. Evidence: factory and name [C]; behaviour [I]. Status: todo.

## Etc

### 8001 Yoshi · levels 23 · todo
- Class [C]: `Yoshi` (2019 yes, 78 yes, demo base / unnamed)
- Factory: Vehicle (Etc) `0049fae0` (2019); ctor 2019 005ace40, 78 005a7050; vftable 2019 007da3bc
- Virtual slots 2019 (first 6, unnamed vfunction): 005acff0, 005ad630, 005ae0e0, 005ae5b0, 005b06d0, 005ad880
- Editor/property strings: none
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: [C]
- Second pass: 30 virtual bodies of 16+ bytes; role names are not in the decomp, so the largest are listed as candidates [I]
  - vfunction40 @005b06d0 size 954: float 007a22f4=6.0, 00883a78=-0.002943414729088545 [C]; ints 4294967295 [C]
  - vfunction46 @005ae8f0 size 692: float 00790278=3.0, 00790eb4=-2.0, 007917dc=-3.0, 00883a78=-0.002943414729088545 [C]; ints 24, 5958072, 5958167, 5958497 [C]; strings Kicked
  - vfunction56 @005ae700 size 453: float 00785d28=0.0, 007899f8=2.0 [C]
  - vfunction118 @005af350 size 446: float 00785d28=0.0, 00785d2c=1.0, 00789dcc=0.5, 00790e90=4.0, 007c30f0=-1.5, 007ce608=-0.8999999761581421 [C]
- Sprite / sound literals in bodies (L"..."): Hatched, IsBaby, Kicked

### 8004 Shoe · levels 10 · todo
- Class [C]: `GoombaShoe` (2019 yes, 78 yes, demo base / unnamed)
- Factory: Vehicle (Etc) `0049fae0` (2019); ctor 2019 005b3bd0, 78 005ae0f0; vftable 2019 007db3b0
- Virtual slots 2019 (first 6, unnamed vfunction): 005b3db0, 005b4510, 005b4070, 005b4bf0, 005b3f30, 005b4da0
- Editor/property strings: none
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: [C]
- Second pass: 25 virtual bodies of 16+ bytes; role names are not in the decomp, so the largest are listed as candidates [I]
  - vfunction52 @005b6490 size 2755: float 00785d28=0.0, 00785d2c=1.0, 007899f8=2.0, 00789a10=-0.0, 0078f89c=0.10000000149011612, 00790e8c=1.5, 00790e90=4.0, 00790e94=5.0 [C]; ints 5991556, 4294967295 [C]
  - vfunction115 @005b55b0 size 2142: float 00785d28=0.0, 00785d2c=1.0, 00789a10=-0.0, 00789dcc=0.5, 0078f89c=0.10000000149011612, 00790278=3.0, 0079027c=16.0, 00790e8c=1.5 [C]; ints 4294967295 [C]
  - vfunction60 @005b50e0 size 1219: float 00785d28=0.0, 00785d2c=1.0, 00790e8c=1.5, 00790e90=4.0, 00883a78=-0.002943414729088545 [C]
  - vfunction74 @005b5e10 size 733: float 00785d2c=1.0, 00790e8c=1.5, 00790e90=4.0, 00790e94=5.0, 007917e0=-4.0, 007a22f4=6.0, 007b8d90=2.5, 00883a78=-0.002943414729088545 [C]
- Sprite / sound literals in bodies (L"..."): PowerUp, ShoeType, Winged, Kicked

### 8006 Yoshi (Yellow) · levels 1 · todo
- Class [I]: `Yoshi` (2019 yes, 78 yes, demo base / unnamed)
- Factory: Vehicle (Etc) `0049fae0` (2019); ctor 2019 005ace40, 78 005a7050; vftable 2019 007da3bc
- Virtual slots 2019 (first 6, unnamed vfunction): 005acff0, 005ad630, 005ae0e0, 005ae5b0, 005b06d0, 005ad880
- Editor/property strings: none
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: [I]
- Second pass: 30 virtual bodies of 16+ bytes; role names are not in the decomp, so the largest are listed as candidates [I]
  - vfunction40 @005b06d0 size 954: float 007a22f4=6.0, 00883a78=-0.002943414729088545 [C]; ints 4294967295 [C]
  - vfunction46 @005ae8f0 size 692: float 00790278=3.0, 00790eb4=-2.0, 007917dc=-3.0, 00883a78=-0.002943414729088545 [C]; ints 24, 5958072, 5958167, 5958497 [C]; strings Kicked
  - vfunction56 @005ae700 size 453: float 00785d28=0.0, 007899f8=2.0 [C]
  - vfunction118 @005af350 size 446: float 00785d28=0.0, 00785d2c=1.0, 00789dcc=0.5, 00790e90=4.0, 007c30f0=-1.5, 007ce608=-0.8999999761581421 [C]
- Sprite / sound literals in bodies (L"..."): Hatched, IsBaby, Kicked

### 8002 Cloud · levels 0 · todo
- Class [C]: `Cloud` (2019 yes, 78 yes, demo base / unnamed)
- Factory: Vehicle (Etc) `0049fae0` (2019); ctor 2019 005b0a90, 78 005aae50; vftable 2019 007da894
- Virtual slots 2019 (first 6, unnamed vfunction): 005b0dc0, 005b18a0, 005b1900, 005b0e90, 005ad7e0, 005b0d30
- Editor/property strings: none
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: [C]
- Second pass: 8 virtual bodies of 16+ bytes; role names are not in the decomp, so the largest are listed as candidates [I]
  - vfunction115 @005b0e90 size 2521: float 00785d28=0.0, 00785d2c=1.0, 007899f8=2.0, 00789a10=-0.0, 00789dcc=0.5, 0078f89c=0.10000000149011612, 00790278=3.0, 0079027c=16.0 [C]; ints 4294967295 [C]
  - vfunction230 @005b0bc0 size 353: float 00883a78=-0.002943414729088545 [C]; ints 4294967295 [C]
  - vfunction36 @005b0dc0 size 206: no literals
  - vfunction223 @005b0d30 size 137: no literals
- Sprite / sound literals in bodies (L"..."): none

### 8003 Clown Car · levels 0 · todo
- Class [C]: `ClownCar` (2019 yes, 78 yes, demo base / unnamed)
- Factory: Vehicle (Etc) `0049fae0` (2019); ctor 2019 005b1a30, 78 005abe50; vftable 2019 007dadd8
- Virtual slots 2019 (first 6, unnamed vfunction): 005b1b50, 005b1d90, 005b22a0, 005b3550, 005b32f0, 005b27a0
- Editor/property strings: none
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: [C]
- Second pass: 13 virtual bodies of 16+ bytes; role names are not in the decomp, so the largest are listed as candidates [I]
  - vfunction115 @005b27a0 size 2488: float 00785d28=0.0, 00785d2c=1.0, 007899f8=2.0, 00789a10=-0.0, 0078f89c=0.10000000149011612, 00790278=3.0, 0079027c=16.0, 00790e88=0.30000001192092896 [C]; ints 4294967295 [C]
  - vfunction225 @005b1da0 size 712: float 00785d2c=1.0, 0079027c=16.0, 00793ad4=60.0, 007a5cdc=20.0, 007db2b0=500.0, 00883a78=-0.002943414729088545 [C]
  - vfunction40 @005b3550 size 627: float 00785d2c=1.0, 00883a78=-0.002943414729088545 [C]; ints 4294967295 [C]
  - vfunction36 @005b22a0 size 255: no literals
- Sprite / sound literals in bodies (L"..."): IsFireClownCar

### 8005 Yoshi (Red) · levels 0 · todo
- Class [I]: `Yoshi` (2019 yes, 78 yes, demo base / unnamed)
- Factory: Vehicle (Etc) `0049fae0` (2019); ctor 2019 005ace40, 78 005a7050; vftable 2019 007da3bc
- Virtual slots 2019 (first 6, unnamed vfunction): 005acff0, 005ad630, 005ae0e0, 005ae5b0, 005b06d0, 005ad880
- Editor/property strings: none
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: [I]
- Second pass: 30 virtual bodies of 16+ bytes; role names are not in the decomp, so the largest are listed as candidates [I]
  - vfunction40 @005b06d0 size 954: float 007a22f4=6.0, 00883a78=-0.002943414729088545 [C]; ints 4294967295 [C]
  - vfunction46 @005ae8f0 size 692: float 00790278=3.0, 00790eb4=-2.0, 007917dc=-3.0, 00883a78=-0.002943414729088545 [C]; ints 24, 5958072, 5958167, 5958497 [C]; strings Kicked
  - vfunction56 @005ae700 size 453: float 00785d28=0.0, 007899f8=2.0 [C]
  - vfunction118 @005af350 size 446: float 00785d28=0.0, 00785d2c=1.0, 00789dcc=0.5, 00790e90=4.0, 007c30f0=-1.5, 007ce608=-0.8999999761581421 [C]
- Sprite / sound literals in bodies (L"..."): Hatched, IsBaby, Kicked

### 8007 Yoshi (Blue) · levels 0 · todo
- Class [I]: `Yoshi` (2019 yes, 78 yes, demo base / unnamed)
- Factory: Vehicle (Etc) `0049fae0` (2019); ctor 2019 005ace40, 78 005a7050; vftable 2019 007da3bc
- Virtual slots 2019 (first 6, unnamed vfunction): 005acff0, 005ad630, 005ae0e0, 005ae5b0, 005b06d0, 005ad880
- Editor/property strings: none
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: [I]
- Second pass: 30 virtual bodies of 16+ bytes; role names are not in the decomp, so the largest are listed as candidates [I]
  - vfunction40 @005b06d0 size 954: float 007a22f4=6.0, 00883a78=-0.002943414729088545 [C]; ints 4294967295 [C]
  - vfunction46 @005ae8f0 size 692: float 00790278=3.0, 00790eb4=-2.0, 007917dc=-3.0, 00883a78=-0.002943414729088545 [C]; ints 24, 5958072, 5958167, 5958497 [C]; strings Kicked
  - vfunction56 @005ae700 size 453: float 00785d28=0.0, 007899f8=2.0 [C]
  - vfunction118 @005af350 size 446: float 00785d28=0.0, 00785d2c=1.0, 00789dcc=0.5, 00790e90=4.0, 007c30f0=-1.5, 007ce608=-0.8999999761581421 [C]
- Sprite / sound literals in bodies (L"..."): Hatched, IsBaby, Kicked

### 9001 BuzzyBeetle Shell · levels 0 · todo
- Class [I]: `BuzzyBeetle` (2019 yes, 78 yes, demo base / unnamed)
- Factory: Enemy factory `0049fae0` (2019); ctor 2019 0056f0e0, 78 not named; vftable 2019 007c7db0
- Virtual slots 2019 (first 6, unnamed vfunction): 0056f1b0, 0056f3e0, 0056f810, 0056fb00, 0056f370, 0056f9c0
- Editor/property strings: []
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: [I]
- Second pass: 14 virtual bodies of 16+ bytes; role names are not in the decomp, so the largest are listed as candidates [I]
  - vfunction223 @0056f440 size 463: ints 35, 36, 37, 41 [C]
  - vfunction36 @0056f810 size 423: float 00785d2c=1.0, 007899f8=2.0, 00883a78=-0.002943414729088545 [C]
  - vfunction204 @0056f1f0 size 178: float 00883a78=-0.002943414729088545 [C]
  - vfunction115 @0056fa50 size 172: float 007a6718=0.05000000074505806 [C]
- Sprite / sound literals in bodies (L"..."): none

### 9002 Spiny Shell · levels 0 · todo
- Class [I]: `Spiny` (2019 yes, 78 yes, demo base / unnamed)
- Factory: Enemy factory `0049fae0` (2019); ctor 2019 0056e070, 78 not named; vftable 2019 007c78d8
- Virtual slots 2019 (first 6, unnamed vfunction): 0056e4d0, 0056e200, 0056e930, 0056efd0, 0056ea50, 0056eee0
- Editor/property strings: ['Kicked', 'Pressed', 'YoshiStompImmune']
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: [I]
- Second pass: 13 virtual bodies of 16+ bytes; role names are not in the decomp, so the largest are listed as candidates [I]
  - vfunction115 @0056ea50 size 1078: float 00785d2c=1.0, 00790e8c=1.5, 00790eb0=-1.0, 007a6718=0.05000000074505806, 007c30f0=-1.5, 00883a78=-0.002943414729088545 [C]; ints 4006, 4294967295 [C]
  - vfunction45 @0056e200 size 639: float 007917dc=-3.0 [C]; ints 58, 70, 96, 5694516 [C]; strings Kicked, Pressed, YoshiStompImmune
  - vfunction223 @0056e600 size 540: ints 21, 23, 27, 31 [C]
  - vfunction46 @0056e930 size 286: float 00785d2c=1.0, 00790eb0=-1.0, 00790eb4=-2.0, 00883a78=-0.002943414729088545 [C]
- Sprite / sound literals in bodies (L"..."): none

## Systems

Same format as the object entries. Each line gives the decomp location of the string or code that owns the job; numbers are only listed where they were read. Anything not read is marked "not extracted", so the next batch knows it still needs a pass.

### Player hitbox and size
- Big Mario box vs sprite (ours, rule from Anthony): SMB MarioBig Idle/Walk are 32 px tall, Jump/AirSpin 34; ThemeSettings ControllableObjectBigHeight is 32 [C] -> box top 2 px below the sprite top [I]; Idle body 16 px wide vs box 12 -> 2 px in per side [I]. Small: 16 px sprite, ControllableObjectSmallHeight 16 [C], no inset. Applied per style/form/costume/Wario/Yoshi as min(32, sprite top - 2) in `costume::bigBoxHeight` (game/player/Costume.cpp); width stays 12. Table: docs/hitbox_audit.md, tools/hitbox_audit.py, tests/hitbox_test.cpp.
- HitBox height: demo settings loader reads `L"HitBoxHeight"` in FUN_0040a8c0 (MarioDemo21 `_global.c` l.5906-5908). [C] location only.
- Small form height: 2019 settings loader reads `L"ControllableObjectSmallHeight"` in FUN_00408b80 (Mario2019 `_global.c` l.4871-4873). [C] location only. The 7.8 loader reads `L"Height"` in FUN_00404a90 (Mario78 l.1714-1721).
- The "height 5" value: not extracted. Read it from the FUN_00408b80 body with `read_consts.py` at the integer address when a batch needs it.
- Per character, form and costume values: not extracted.

### Wall slide and wall jump
- `L"WallJump"` and `L"WallSlide"`: demo FUN_00556d90 (l.253003), FUN_0056b640 (l.268385-268388); 2019 FUN_004cfd80 (l.133551-133554); 7.8 FUN_006a9030 (l.318938, 319246). [C] location.
- Wall style list and numbers: not extracted.

### Note, music and marimba blocks
- `L"Marimba"`: demo FUN_00428d90 (l.26060), a name in the editor/resource list, with the Marimba block as the object 256 entry above. [C] location.
- Music Block and Music Block Tuner: no string literal found in any build. Handled inline per the fourth pass (6061 at FUN_004cdfc0, l.149529). [I]

### Doors, keys, pipes and warps
- Pipe objects: see the MapObjectPipe, MapObjectPipeExit and MapObjectPipeHorz entries (demo factory FUN_00511360).
- `L"WarpTo"`: demo FUN_0041a7f0 (l.16245, 16271). [C] location.
- `L"WarpZoneText"`: 2019 FUN_00412ef0 (l.11648, 11667). [C] location.
- Door and key: see Door (6023) and Key (2025); keys are `DoorKey`, coins `DoorKeyCoin`.

### Liquids (water, lava, poison)
- Water and poison water: MapObjectWater (1023), MapObjectPoisonWater (1024) above; demo factory FUN_00511360.
- Lava: `L"FallIntoLava"` in demo FUN_0056b640 (l.268565); `L"Lava"` in demo FUN_0058d9b0 (l.293095); 7.8 has `L"DarkLava"` (FUN_00584d80, l.198338) and `L"LavaClassic"` (FUN_005859c0, l.198893). [C] location.
- Liquid numbers (gravity, drag, damage): not extracted.

### Auto-scroll
- `L"AutoScroll"`: demo FUN_00427450 (l.25459-25461); 2019 FUN_00403b30 (l.1875-1877); 7.8 FUN_00418210 (l.16486-16488). [C] location.
- Scroll speed: not extracted.

### Luigi, Toad and Peach
- Character define: `L"LuigiCharacterDefine"` demo FUN_0042fe80 (l.31243); `L"ToadCharacterDefine"` demo FUN_00430a00 (l.31791); `L"PeachCharacterDefine"` demo FUN_00431580 (l.32339). [C] location.
- Character selection by name: demo FUN_00554dd0 (l.251455-251459) lists `L"Luigi"`, `L"Toad"`, `L"Peach"`. [C].
- Differences: 2019 `L"LuigiDoesFlutterJump"` and `L"ToadJumpsSameHeightAsMario"` in FUN_00408b80 (l.5376-5378, 5357-5359); 7.8 has the same keys in FUN_0041bd50 (l.18339-18357). The values behind them: not extracted.

### Power-up forms
- Form abilities and numbers: not extracted in this pass. The per-form entries (Super Leaf 2022, Propeller 2027, Penguin 2032, Hammer 2030, Frog 2029, Tanooki 2031, Ice 2033, Cloud 2034, Bubble 2052, Boomerang 2042) are listed in the object entries, with handlers where found.
- Combo ids 2101 to 2112 (`X or Mushroom`): shared handler, see the fourth-pass lines.

### Yoshi, Shoe and Clown Car riding
- Yoshi: the Yoshi class is in 2019 and 7.8 (see the Yoshi entries 8001 and 8005 to 8007). The riding handler was not pinned to a function in this pass.
- Shoe and Clown Car: see the GoombaShoe (8004) and ClownCar (8003) entries; riding numbers not extracted.

### Ability cards / ability flags
- Card effect class: `EffectAbilityFlagCard` in 7.8 (Mario78 `classes.tsv` l.118, decomp `EffectAbilityFlagCard.c`) and 2019 (classes.tsv l.240). [C] It is an effect object, not a gameplay pickup. Bodies: vfunction8 @00442ab0 loads the sprite `L"AbilityFlag"` via FUN_0053dd90; vfunction10 @00442ae0 sets the flag index from a parameter block; vfunction48 @00442b60 draws the card through FUN_00539460 with effect id 0x271e (10014); vfunction38 @00442b10 removes it when its offset 0xc0 reaches 0x140. [C] Constants: the effect id 0x271e and the 0x140 threshold; other values not extracted.
- Stage key: `L"AbilityFlag"` is a stage setting. 7.8 `Stage.c` l.357 (settings table, next to `AutoScroll` and `PlayableCharacters`), l.476 (read/write path), l.1767 (absent key: default 1 when `NaEncryptedString` lookup fails). [C] Stage field offset +0x250 range (not decoded).
- Demo 2.1: stage loader `L"AbilityFlag"` at `_global.c` l.276980 (stage struct offset 0x22c), l.301838 (else branch with PlayableCharacters and Tags). [C] Profile default: `L"defaultAbilityFlag"` at l.244880 (config offset 0x54). [C] Legacy key `L"AbilityFlagLegacy"` at l.141920 (demo `_global.c`). [C]
- Abilities gated by the flag: the decomp uses `L"GroundPound"` in the 7.8 player-state switch (`_global.c` l.317859-317862, case 0xf/0x10, FUN_00534c30 and FUN_00535160 check the state). [I] `L"WallSlide"`, `L"WallJump"` as above. Bit-to-ability table: decoded below (Beta 5).
- UI: no separate ability-card menu string was found beyond the stage setting. Sprite: `AbilityFlag` only (sheet name not decoded).
- Granting: no code path from a level pickup to a profile unlock was found; the flag appears to be a per-stage setting (editor/level file), not a collected card. [I]
- Correction (Beta 5): `FUN_00534c30` / `FUN_00535160` take animation names (`Jump`, `WallSlide`, `GroundPound`, `Idle`, ...) and look up a sprite's named-animation frame range; they are not ability checks. [I] The real check is `FUN_00505250(bit)` / `FUN_0055fd60(bit)` on the stage's AbilityFlag (+0x234), see the bit table below. [C]
- Editor default: `defaultAbilityFlag` (7.8 `MapEditorConfig.c` l.77); `MapEditor.DefaultAbilityFlag` (2019 `GameConfig.c` l.322). [C]
- Pause screen: `GameStatePause.c` l.38 draws the `AbilityFlag` sprite (FUN_0053dd90), so the flag is shown to the player. [C]
- `L"WallJump"` and `L"WallSlide"` are also in 2019 `_global.c` l.133551-133554 (in FUN_004cfd80, a state table). [C]
- Placeable cards: none. The palette has no ability-card object; the only card code is the effect class. [C]

#### Bit table (decoded, Beta 5 build)
Source [C]: v7.8-2023 MarioMapEditor.exe dialog resource 331 "Select ability flags": checkbox control 0x3f4.. bound to its bit at 0x488af4.. (`push bit; push id`), each under an icon (bitmaps 334-337, 344-348, 358, 359, 381, 385) whose tooltip is set at 0x488d53..; Demo 2.1 MarioMapEditor adds 0x2000 (control 0x40c). Card art: `AbilityFlag.sprite` NamedAnimations (8-frame spin, Delay 8). Name per bit [I] (animation name matches the tooltip one for one; icon pictures match too).

| Bit | Card anim | Editor tooltip | Checked in v7.8 | In the remake |
|---|---|---|---|---|
| 0x1 | CarryObject | You can grab Objects (or Shells) | intro card list FUN_005e4b40 | not yet (no carrying) |
| 0x2 | SpinJump | You can spin jump by pressing UP + JUMP | FUN_00672d60 | not yet |
| 0x4 | AutoAccel | Mario runs faster without pressing the accelerator button | CO vfunction61/90/60: run = button 5 \|\| bit | yes [C] |
| 0x8 | AutoWalk | Auto Run | Player::vfunction5 @00548740: forward pressed, back released | yes (forward = right [I]) |
| 0x10 | HighJumpOutOfWater | When Mario comes out of the water, you can jump higher | CO vfunction71 @00686e00, FUN_0067f790: vy -= 3.0 with, 1.0 without, cap -4.0 | yes (with = Demo 2.1's 4.5 / -5.5, without = v7.8's 1.0 / -4.0) |
| 0x20 | ItemBox | You can keep one item and use it whenever you want | FUN_0054a9a0 (HUD reserve box) | not yet |
| 0x40 | WallJump | Wall Jump & Wall Slide | FUN_0068e9e0 / FUN_0068e8e0 (+ MarioSpriteVersion > 1) | yes [C] (slide/kick numbers ours) |
| 0x80 | GetItemByShell | You can get items by kicking shell | ItemObjectBase vfunction223 | not yet |
| 0x100 | NoJump | No Jump Mode | Player::vfunction5: buttons 4 and 8 read 0 | yes |
| 0x200 | GroundPound | Ground pound by pressing DOWN in the air | FUN_00672b10 | not yet |
| 0x400 | AirSpin | mid-air Spin by pressing JUMP in the air | FUN_00672350 | not yet |
| 0x800 | NoAccel | You can't run even if you press the Run button | CO vfunction61/90/60 (after AutoAccel: wins) | yes [C] |
| 0x1000 | HealthPoint | Use Health Point mode | FUN_0054a500 etc. | yes (HealthPoint.h) |
| 0x2000 | SuperJump | Use super jump by holding crouch | Demo 2.1 editor only | not yet |

- Test: `FUN_00505250(bit)` (stage +0x234 & bit, or'd with a profile mask +0x8c in one mode) and `FUN_0055fd60(bit)` (`(f & bit) == bit`). 0 = pause text "It's classic SMB1 mode!". [C]
- Editor presets [C]: SMB1 Classic 0, SMB3 0x11, SMW 0xb3, NSMB 0x6f1, Mario Run 0x4e8, SFMB 0x2b3. Config example "eg. 1747" (0x6d3).
- Wall jump also needs ThemeSettings `MarioSpriteVersion` > 1 (vfunc+0x4d4 = theme +0x90; "Mario sprite version ... Default is v3"). [C]
- Stage intro cards [C]: GameStateStageIntro::vfunction4 -> FUN_005e6c30 on intro tick 0x18 spawns effect 0x13b3 (EffectAbilityFlagCard) per set bit i (card i): row centred, 40 px apart, feet at H - 24; each waits |W/2 - x| / 20 ticks, fades in over 16, dies at 0x140. FUN_005e4b40 (another list with bits 1, 2, 0x200, 0x400 and timings 50/60) was not decoded.
- Missing key: the original's default not traced; remake uses 1747 minus 0x40 outside its wall-jump styles [guess]. A sub-stage without the key uses the main stage's [I].
- Remake: `engine/assets/AbilityFlag.h`, `game/states/LevelViewerAbilities.cpp`, `StageIntroCard` (cards), editor stage settings rows, `tests/ability_flags_test.cpp`.

### Not found
- `L"PoisonWater"`, `Hitbox`, `Riding`, `SubStage`: no string literal in any build; the matching behaviour (poison water is MapObjectPoisonWater, the riding is in the vehicle classes) is covered in the object entries.

### 8001 Yoshi (vehicle)
- Mount flag [I]: `Yoshi_data` offset 0x34 (name is an inference). Every riding branch tests it: vfunction40 (draw), 122 (move), 118, 56, 46 (Yoshi.c:933, 707, 805, 448, 515). Only write in the Yoshi decomp is the ctor (Yoshi.c:37, = 0). `_global.c:174847` writes byte +0x34 but in unrelated FUN_005248d0. Mount trigger (stomp/landing/grab) NOT FOUND.
- Riding movement [C]: vfunction122 mounted branch reads rider state via vfunction16(…,3) and sends Yoshi msgs 2, 9, 0x59 (Yoshi.c:707-760). vfunction56 adds offset_0x6c with vfunction217 (±1 by facing) and sends msg 0x52 at a limit (Yoshi.c:448-505).
- Constants [C] (2019 DAT via read_consts): 00785d2c=1.0, 00789dcc=0.5, 007a671c=0.75, 00790eac=-0.5, 00790eb0=-1.0, 007917dc=-3.0, 00790eb4=-2.0, 00790278=3.0, 00790e90=4.0, 007c30f0=-1.5, 007ce608=-0.9, 007a22f4=6.0, 007899f8=2.0. Which is speed/jump/gravity: [I], not pinned.
- Kick/bounce [C] vfunction46 msg 0x37 when mounted (Yoshi.c:515-545): sets offset_0x6c to +3.0 or -3.0 by side, offset_0x70 = -2.0, facing from side, string L"Kicked", FUN_004cabb0. Meaning [I]: Yoshi is knocked by a hit and launched.
- Hurt while riding [C]: no damage handler in Yoshi.c. The header claim "runs away" is NOT confirmed. Rider-damage route NOT FOUND.
- Timers [I]: offset_0x0 counts down (when offset_0x4 set) and calls FUN_005af510(0) at 0; offset_0x20 counts down (Yoshi.c:400-448). vfunction223 uses offset_0x30 and 0x20 for animation frame choice (Yoshi.c:307-375).
- Mode flag offset_0x2c [I]: toggled by vfunction244 (Yoshi.c:923). 0 vs non-0 selects idle vs tongue/eat code (vfunction36 FUN_005b0350; vfunction118 FUN_005af950).
- Tongue [C] (YoshiTongue class, classes.tsv:517, ctor 005b9780): extends +4 per tick while Mario state (GameObject +0xb8) < 8 and nothing held; retracts -4 when > 0xc (YoshiTongue.c:137-160). Max length: NOT FOUND as constant. Grabbed object in BulletObjectBase +0x4. Special case if held type is 0x1f41 (8001) with state 0x29-0x2c (YoshiTongue.c:137-190). Which enemies/items can be eaten: NOT FOUND (vfunction6 at YoshiTongue.c:195 ignores type 0xfa4).
- Colour [I]: no colour branch in Yoshi.c. 8005/8006/8007 share ctor 005ace40 and vftable 007da3bc. Red fire (YoshiFire, classes.tsv:516), yellow quake, blue flight are NOT confirmed from code. Colour likely comes from the spawn parameter; not traced.
- Sprite/sound [C]: Yoshi.c vfunction2 (line 74) uses literals L"Hatched" and L"IsBaby" as two sprite/anim keys (indexed 0-1). Frame numbers are ints only. No sound name found in Yoshi.c. Kicked is an event name.
- Egg [C]: YoshiEgg hatches into 8001 via FUN_0048c4d0(x,y,0x1f41,0) (see the 2019 Yoshi Egg entry above).
- Header check [C]: `game/objects/Vehicles.h` comment addresses 0x00668a00 and 0x00669b10 do not exist in `recovery/export/Mario2019/functions.tsv`. 0x00669420 exists but is FUN_00669420 (size 58), not the tongue. Real addresses: Yoshi ctor 005ace40, YoshiTongue ctor 005b9780. Header comment is NOT trustworthy for addresses or the colour claims.

### B2 gizmos (6053 6044 6063 6059 6065)

Checked against level data (every .map/.sfmb_map under data/ and recovery/data) and the Mario2019 / Mario78 decomp. Corrections first:
- The old 6044 "PixelArt" class mapping was wrong. The 2019 PixelArt class is factory case 0x1798 = **6040 Pixel Art** (`004a0e30`, `0x1798` at `_global.c` ~106767). 6044 is a separate class.
- The old 6053 "MapObjectCameraStop" mapping was wrong. The decomp class is type **0x3f3 = 1011 "Camera Stop"** (map-object factory `00541af0`, `_global.c` ~190722). 6053 "Camera Boundary" is a Revival-only gizmo with no decomp class.
- No level file contains 6053, 6059, 6063 or 6065. The earlier "levels 18 / 2 / 2 / 3" counts did not reproduce.

| id | name | behaviour | evidence |
|---|---|---|---|
| 6044 | Animated Pixel Art | [C] class `PixelArtAnimation` (Mario78 decomp); behaviour per frame [unknown] | level data: 948 instances in v5.22 + v7.8 copies |
| 6063 | Pixel Art Wall | [C] Demo 2.1 class `PixelArtWall` (factory case 0x17af); methods not exported | palette icon 200 (`PaletteData.cpp:147`); tiles Width x Height, solid; 0 instances |
| 6059 | Magnet | [C] Demo 2.1 class `Magnet` (factory case 0x17ab); stage setup FUN_00591a00 holds touching objects (state 0x8a `HeldByMagnet`) and removes the magnets (see "6059 Magnet" above) | palette icon 194 (`PaletteData.cpp:148`); invisible in play |
| 6065 | Crate | [unknown] no class; demo strings `Crate` / `CrateSprite` in `FUN_0041c180` [I] | palette icon 203 (`PaletteData.cpp:149`); 0 instances |
| 6053 | Camera Boundary | [unknown] Revival-only; decomp behaviour belongs to 1011 Camera Stop (below) | palette icon 162 (`PaletteData.cpp:175`); 0 instances |

**6044 Animated Pixel Art** (decomp `Mario78/decomp/PixelArtAnimation.c`, loader at `@00462c10`, size 737)
- Property keys read by the loader: `PixelArtID`, `IsFront`, `Opacity`, `Scale`, `FlipH`, `FlipV`, `Behavior`, `Delay`, `AnimationBase`. Parents: `PixelArtAttachable` and `EventObjectBase`.
- JSON keys seen in levels, with values: `Type` 6044, `X`, `Y`, `PixelArtID` "Image1,Image2,Image3,Image4" (942 of 948), `Behavior` 4 (944) or 2 (2), `IsFront` true (944), `Scale` 1 (944) or 4 (2), `Delay` 8, 10 or 14 (rare), `AnimationBase` 0 (2).
- Example: `{"Type": 6044, "X": 3336, "Y": 352, "IsFront": true, "PixelArtID": "Image1,Image2,Image3,Image4", "Behavior": 4, "Scale": 1}`.
- `PixelArtID` is a comma list of frame/art names. `Delay` is read as a frame timer [C]. Meaning of `Behavior` values 2 and 4 is [unknown].
- Sprite: frames come from the pixel-art resource named in `PixelArtID`. Sounds: none in literals.

**Camera Stop 1011, the decomp class behind the Camera Boundary idea** (`Mario2019/decomp/MapObjectCameraStop.c`, Mario78 same name)
- Ctor sets object type `0x3f3`. Level JSON has only `Type`, `X`, `Y` (238 instances). Values `field_0x10` / `field_0x14` come from elsewhere [unknown].
- `vfunction4` (`@005f35d0`): if both fields are not -1, writes the camera limit on the level object: `+0xec = field_0x10 * 16` and `+0xf0 = field_0x14 * 16 + 16`. `vfunction5` (`@005f3630`) does the same without the -1 check. Behaviour [C].
- `vfunction9` (`@005f3670`, editor draw): sprite frame 0x2E (46) via the "Design" resource. Sounds: none.

**6063** has a Demo 2.1 class (PixelArtWall, factory case 0x17af) but no exported methods; **6059, 6065**: no decomp class. The game draws a placeholder frame (`game/states/LevelViewerBatch3.cpp:52-53`, `game/objects/GizmosBatch4.h:117`). Keys, frames and sounds are [unknown] until a level or decomp source is found.

**6053 Camera Boundary**: not in any level file, so the JSON keys are [unknown]. Use the 1011 Camera Stop notes above only as a starting point. The editor and the play-mode skip (`LevelViewerBatch3.cpp:878-881`) hide it during play.

### B3 walkers (3035 3041 3036 3083)

Sources: 2019 decomp (v5.22 `Mario2019`) for 3035, 3041, 3036; demo 2.1 (`MarioDemo21`) for 3083. Constants via `read_consts.py`. Sprite rects from `data/v7.8/Resources/Sprite/Enemy.sprite` (frame index = list index, no NamedAnimations in the file).

**3035 Monty Mole** (`MontyMole`, ctor `00586ce0`, type 0xbdb)
- [C] Stomp (`vfunction45` state 0x38): kick flag 3 -> state 0x3a, vy -3.0 (`DAT_007917dc`), sound "Kicked". Flag 4 -> state 0x76, sound "YoshiStomp". Else hit flag (0x61) set -> state 4; otherwise state 0x3a, sound "Pressed".
- [C] Walk (state 4, not hit): vx = +0.1 or -0.1 by facing bit 0xc0 (`DAT_0078f89c`, `DAT_00790ea0`).
- [C] Hop counter (state 7, `MontyMole_data+0`): counts 0..2 with vy -1.0 (`DAT_00790eb0`); on the 3rd, vy -3.0 and facing set from Y test against player.
- [C] Per frame (`vfunction57`): vy += 0.15 (`DAT_007c39c0`) capped at 4.0 (`DAT_00790e90`); vx steps by 0.02 (`DAT_007cd2f8`) capped at +/-3.0 (`DAT_00790278`).
- [C] Frames: 128 squashed (states 0x2e/0x38/0x3a); walk 129/130 (state 4 and default, two-frame cycle from timer). Rects: 128 = 166,226-182,242; 129 = 183,226-199,242; 130 = 200,227-216,242.
- [C] Projectiles: none. HP field: none found in the class.
- [I] Burrow/pop-up is `vfunction52` (`@00587530`) and `FUN_005876a0`; exact burrow speed [unknown].
- [C] JSON: `PowerUp`, `Type`, `Winged`, `X`, `Y`. Example (v7.8 `MarioArcade/4-2.map`): `{"PowerUp": false, "Type": 3035, "Winged": false, "X": 2400.0, "Y": 112.0}`. The loader for these keys is not confirmed for 2019 [I].

**3041 Magikoopa** (`MagiKoopa`, ctor `005857c0`, type 0xbe1)
- [C] Cast counter `MagiKoopa_data+0`: rolls `FUN_007364dc() % 10` each frame (`vfunction60`) or `% 100` when timer > 60 (`vfunction119`); on hit sets 0x48 (72). Ticks down in `vfunction36`. At 60 calls `FUN_00586900` (fire). At 1 goes to state 0x5f (teleport) if not busy.
- [C] Fire (`FUN_00586900`, `_global.c` l.199239): aims at the player (direction times speed, speed = `DAT_007a671c` 0.75 times `FUN_004d5b00`). Spawns MagicBlast 0xfaa (0x20faa if flag at +0x65), then EffectMagicBubble 0x13ac with velocity 2.0 (`DAT_007899f8`) times the blast velocity. Sound "MagicBlast".
- [I] Aim sign convention and the speed magnitude from `FUN_004d5b00` are not confirmed [unknown].
- [C] Teleport (state 0x5f, `vfunction127`): at timer 50 `FUN_005860b0` spawns EffectMagicTeleport 0x13ae; at 60 `FUN_00586740` relocates (up to 50 random tries); at 70 another 0x13ae; at 120 back to state 2. `vfunction225` scales the sprite 51-60 down, 61-70 back up [I].
- [C] Stomp: same as Monty (kick 3 -> "Kicked" vy -3.0; flag 4 -> "YoshiStomp"; else "Pressed"). Hit flag resets the cast counter to 0 and state 2.
- [C] Frames: walk 150/151 (default, two-frame); state 2 uses 150 (timer < 24), 151 (< 36), 152 otherwise, and cast-counter bands 0x25/0x3d pick 150-152; state 0x5f uses 152. Rects: 150 = 174,244-198,270; 151 = 207,243-231,270; 152 = 237,243-252,270.
- [C] Sounds: "Kicked", "Pressed", "YoshiStomp", "MagicBlast".
- [C] Projectile: MagicBlast (item factory 0xfaa, `_global.c` l.104833), bubble effect 0x13ac (`EffectMagicBubble`, l.105451), teleport 0x13ae (`EffectMagicTeleport`, l.105463).
- [C] JSON: `PowerUp`, `Type`, `X`, `Y`. Example (v5.22 `NSMBWiiSuperWorld/4-7.map`): `{"Type": 3041, "X": 232.0, "Y": 208.0}`.

**3036 Rocky Wrench** (`RockyWrench`, ctor `0057f3e0`, type 0xbdc)
- [C] Start state 9 (hidden). `RockyWrench_data+0` = target Y (initially -1), `+4` = throw timer, `+8` = held wrench handle (`+0x100` on the wrench side).
- [C] Throw cycle (`vfunction119`): when frame % 200 == 0 and nothing held, `FUN_0057f8f0` spawns a held Wrench 0xfa8 and sets timer 60. At timer 20, `FUN_005807b0` releases it: spawn at +/-8 px by facing bit 0xc4 and y offset 5 times 0xc8, then message 4.
- [C] `Wrench::vfunction45(4)`: vx = +1.0 (`DAT_00785d2c`) if facing 0, else -1.0 (`DAT_00790eb0`). Message 0x3a: vy -2.0 (`DAT_00790eb4`), vx facing flip. Wrench gravity and lifetime [unknown] (`vfunction247`, 757 bytes, not read).
- [C] Landing (`vfunction126`): two EffectDust 0x1391 at x +/-8 px (`DAT_0078f8a0`) with drift +/-0.5 (`DAT_00789dcc`, `DAT_00790eac`).
- [C] Hop states: 0x44 vy -0.5 times 0xc8; 0x45 vy +1.0 times 0xc8; 0x5e vy -2.0, target Y = Y + 16 times 0xc8 (`DAT_0079027c`).
- [C] Frames: 131 (default, state 2/0x58 with timer under 21), 132 (state 9 falling), 133 (timer 21+), 134/135 (states 0x2e/0x3a by frame % 16 under 9 or not). Rects: 131 = 217,222-233,242; 132 = 234,224-250,242; 133 = 251,222-267,242; 134 = 268,217-284,242; 135 = 285,217-301,242.
- [C] Sounds: none in its functions. Stomp (`vfunction45` 0x38) releases the held wrench (message 0x76) then the base stomp.
- [C] JSON: `Type`, `X`, `Y` only. Example (v5.22 `NSMBWiiSuperWorld/2-8.map`): `{"Type": 3036, "X": 664.0, "Y": 368.0}`.

**3083 Rex** (demo 2.1 only, `Rex`, factory `00461130` case 0xc0b, `_global.c` l.67567)
- [C] Object size 0x158, vftable `Rex::vftable` at VA 0xbceaec (found from the exe RTTI COL at 0xc41bcc, ref at 0x7cdae8). Slot 0 = `FUN_004abbd0` (scalar dtor).
- [C] Property loader `FUN_004abab0` (`_global.c` l.122746): keys `PowerUp` -> +0x7c, `Winged` -> +0x7d, `IsSquished` -> +0x150.
- [C] Largest vtable slots (demo indices): 18 `FUN_00560280` (6164 bytes), 24 `FUN_00561b80` (2524), 28 `FUN_00562a80` (1138). Behaviour names for these [unknown].
- [C] Constants used: 0.5 (`DAT_00c325e4`), 0.25 (`DAT_00c325b8`), 1.0 (`DAT_00c32638`), 2.0 (`DAT_00c326e0`), 4.0 (`DAT_00c327b8`), 0.0625 (`DAT_00c32584`). Meaning [unknown].
- [unknown] Frames, sounds, projectiles, stomp result.
- [C] No v5.22 or v7.8 level file contains type 3083 in its Enemy list, so no real JSON example exists.

### B4 ghosts (3033 3085 3044 3034)

Sources: 2019 decomp (`Mario2019`) for Boo (3033), Stretch (3044), Fish Bone (3034); Eerie (3085) only in the demo 2.1 (`MarioDemo21`). Behaviour bodies are unnamed Ghidra virtual slots, so the rules below come from the handful that could be read. Everything not read is [guess].

**3033 Boo** (`Boo`, ctor `0057e0a0`, vftable `007cbc98`, enemy case 0xbd9)
- [C] Stomp (`vfunction45` state 0x38): no state change, no kill. Plays "Pressed" (kick flag 3 plays "Kicked" and sets vy -3.0 `DAT_007917dc`; flag 4 plays "YoshiStompImmune"). So a plain stomp does nothing to Boo. Invulnerable to stomps [C].
- [I] Hide rule (`vfunction115`, Boo not circling, not dead): when Boo's x <= Mario's x and Mario's facing flag (player +0xc4) is the one facing Boo, Boo goes to state 0x43 (hides, covers its face). Otherwise it chases. Polarity of the facing flag [I].
- [C] Chase accel 0.025 (`DAT_00789dc8`), speed step 0.1 (`DAT_0078f89c`), cap 0.5 (`DAT_00789dcc`, used by the circling variant). Chase speed 0.65 in `ExtendedEnemies.h` is not confirmed [guess].
- [C] Dead path: a state flag at Boo_data+0 toggles via `vfunction244`; a dead Boo runs state 0x76 and `FUN_0057e510`. What kills it (fireball, star) is not confirmed [guess]: the build treats Boo as touch-hurt only.
- [C] Property keys in the loader: `PowerUp`, `Winged`, `CirclingBuddies` (3 buddies, offsets +100/+101/+0xf8 in the ctor). Circling mode is not built.
- [C] Frames/sounds: none named in the functions read. Draw uses `FUN_00473a20` with a 300-tick, 30-step orbit for the circling variant.

**3085 Eerie** (demo 2.1 only, class `Eerie`, factory `00461130` case 0xc0d, `_global.c` l.67605)
- [C] Ctor: object size 700 (0x2bc), class id 0xc0d, flag at +0x3c = 1, +0x10 = 0x58, +0x2d = 0x101, collision record +4 = 5, +8 = 8, +0xc = 0x6b (107), float 0.7 at +0x78 (`0x3f333333`), +0x76 = 2, +0x8d = 3.
- [C] Behaviour (sine wave, touch rule) not found: the vtable slots are unnamed in the demo and `Eerie::vftable` is referenced only at `_global.c` l.124550.
- [guess] Sine glide at 1 px/tick horizontal, +-16 px vertical (already in `ExtendedEnemies.h`). Hurts on touch. Not stompable.

**3044 Stretch** (`Stretch`, ctor `0058add0`, vftable `007ce670`)
- [C] Pops: `vfunction112` (`0058b6c0`) sets state 0x62 when the timer (offset 0xb8) passes 4x Stretch_data+0. State 0x44 at timer > 120 (`vfunction49` / `vfunction111` paths).
- [C] Attack (`vfunction49` `0058b470`): when the touch test (`vfunction15` 1 or 3) hits and `vfunction167` allows, it spawns object id 0xbd9 at its own position via the level-object factory and sets state 0x76 after. [I] 0xbd9 is the factory id for the object the Stretch spawns (not confirmed as Boo; ExtendedEnemies.h calls 0xbd9 Boo). Treat the spawned object as unknown.
- [C] No stomp override in the class (no 0x38 handler), so the base stomp applies [I]. The build treats Stretch as touch-hurt only [guess].
- [C] Sound/effect ids: 0x1391 (spawn effect), 0x44 (sound/effect class ref). Frames not named.

**3034 Fish Bone** (`FishBone`, ctor `00587780`, vftable `007cdcf8`, enemy case 0xbda)
- [C] Ctor: +0x20 = 0xbda, +0x40[1] = 3, +0x40[2] = 8, +0x40[3] = 0x7b (123 frame).
- [C] Stomp (`vfunction45` 0x38): if the hit flag (+0x61) is set, it stops (x vel 0), vy = -0.5 (`DAT_00790eac`), plays "Pressed", state 9. Otherwise it passes to the base stomp [I]. Default flag 0 in the ctor, so the base rule applies: stompable [inferred].
- [C] Touch hurts: the main tick (`vfunction60` `00587cb0`) sends state 0x76 when the hit test (`vfunction15` 3) passes after 2 ticks (`FishBone_data+4 > 2`) and vy >= 4.0 (`DAT_00790e90`).
- [C] Once it is near Mario it turns to state 7 (charge): spawns an effect 0x13a8 and state 7 after a timer. The charge speed 2.2 and 96 px trigger in `ExtendedEnemies.h` are not confirmed [guess].
- [C] Fish Bone vtable slot 223 (`005879d0`): offset_0xb8 bits drive the frame. Frames are not named.

### B5 bosses (3032 3042 3082)
- [C] 3032 Bowser Jr.: class `BowserJunior`, EnemyFactory case 0xbd8 (ctor 0057bd50). HP: ctor +0x0 = 5000 and the editor line "BowserJunior(%ls)'s HP = %d/5000" (confirmed).
- [C] 3032 hit / death `vf161` @ 0057cba0: flash 16 ticks (+0x8 = 0x10); "HitBlock" while alive; on death "Kicked" and 5000 points to the attacker. Damage comes from `vf247(0)` = EnemyObjectBase::vfunction247 @ 005d6080: 1700 for stomp and fire alike [confirmed, see E1].
- [C] 3032 attack timer: reload 0x78 (120) or 0x50 (80) outside classic, counted down each tick; `FUN_0057dfe0` fires every 20 ticks while the timer is in 20 < t < 120 during an attack phase (what it spawns: not read). Phase counter +0x10 cycles 0..7. Revival uses a 120-tick walk then a 60-tick shell charge [guess].
- [C] 3032 properties: PowerUp, Winged, CanFire, CanThrowHammer (vf2 @ 0057be60).
- [C] 3042 Boom Boom: class `BoomBoom`, EnemyFactory case 0xbe2 (ctor 00580930). Stomp `vf45` event 0x38 @ 00580a70: hit counter +3, "Pressed", 100 points, flag only (no kill here). Event 0x3a: counter +1 and flash 16 ("HitBlock") until the limit (9, or 18 with the Winged flag +0x60), then "Kicked" and 2000 points. Kill point of the stomp chain not fully confirmed [guess: Revival kills on the stomp that reaches the limit].
- [C] 3042 properties: Cannon, HitBlock, Kicked, Pressed (strings). Winged flag at +0x60.
- [C] 3082 Dry Bowser: no case 0xc0a in the 2019 enemy factory (`_global.c`, switch around line 105775 has 0xbc0 Bowser and 0xbd8/0xbe2 only). The Bowser ctor (00567360) is only reached by case 0xbc0 (3008). Revival runs 3082 as the Bowser class with CanFire, CanThrowHammer, RealType 8 [guess].
- [C] 3008 Bowser (the class used for 3082): HP 10000 (`Bowser(%ls)'s HP = %d/10000`), fireball 1700 (0x6a4) confirmed in Bowser.h. Stomp on Bowser prints "Pressed" and does no damage (decomp); Revival gives Dry Bowser stomp damage 1700 [guess, follows the B5 brief].
- [I] Dry Bowser's bones are the Bowser hammers in Revival (`b1_.hammers`) [guess].
- Evidence: 3032 [C] for numbers and sounds, behaviour [guess]; 3042 [C] for counter, points, sounds; 3082 [I] for the class, [guess] for the rest.

### B6 variants (3060 3074 3051 3084)
- 3060 Goombrat: demo 2.1 only [C]. Factory FUN_00461130 case 0xbf4 (`_global.c` ~l.67228). Ctor FUN_00699920(0x158) + Goombrat::vftable, flag +0x4e = 1, +0x54 = -1.0f [C]. Walk/turn/stomp bodies not resolved (vftable address not in the export) [guess]: walks, turns at ledges (the Revival `turnAtLedge`), stomp kills, side touch hurts [guess].
- 3074 Goombud: demo 2.1 only [C]. Case 0xc02 (~l.67407) calls base FUN_00491d70 (the Galoomba ctor, sets type 0xbe3, then overwritten to 0xc02), Goombud::vftable, flag +0x4e = 1 [C]. Behaviour as Goombrat, stomp kills [guess].
- 3051 Aggressive Piranha Plant: demo factory case 0xbeb (~l.67168) [C], ctor FUN_0046a580 (0x164 bytes). Revival class: PiranhaPlant base (2019 `PiranhaPlant.c` vfunction45 @004f1f10: stomp shows "Pressed", Kicked when a shell hits it, "YoshiStompImmune" for Yoshi) [C]. Not stompable, touch hurts [I, same as Piranha Plant]. Comes out even when Mario is near the pipe [guess].
- 3084 Jumping Piranha Plant: demo factory case 0xc0c (~l.67586) [C]; class JumpingPiranhaPlant, ctor FUN_0046a580 (0x174 bytes), vftable JumpingPiranhaPlant::vftable, state word +0x168 = -1, +0x164 = 0 [C]. Leaps out of the pipe with gravity [guess]. Not stompable, touch hurts [I].
- Editor strings: E_Goombrat, E_Goombud, E_AggressivePiranhaPlant, E_JumpingPiranhaPlant [C].
- Sprite frames (v5.22 Enemy.sprite, `Frames`): 168 and 169 are 16 x 16 (Rect 102 379 135 395, offset 8 16) [C], used for the goomba walk; 45 and 46 are 16 x 24 (offset 8 23 / 8 24) [C], used for the piranha Idle.
- Evidence: ids and class names [C]; behaviour [guess] unless marked.

### B7 wearables (8004 8003 9001 9002)
- Shoe 8004 (GoombaShoe) [C]: 2019 class `GoombaShoe`, ctor FUN_005b3bd0 (133 bytes). Settings keys in its loader: `PowerUp`, `Winged`, `ShoeType` (ShoeType is a 3-entry list). Kick branch (GoombaShoe.c:186-194): y-speed DAT_007917dc = -3.0 [C], x-speed = -2.0 (DAT_00790eb4) or +2.0 (DAT_007899f8) by side, plays `Kicked` [C]. Riding rules: not extracted. Mount/hop/spike rules are [guess] (see Vehicles.h).
- Clown Car 8003 (ClownCar) [C]: 2019 class `ClownCar`, ctor FUN_005b1a30. Settings key `IsFireClownCar` (one-entry list) [C]. Constants in vfunction225 (ClownCar.c:93-170): 60.0 (DAT_00793ad4), 20.0 (DAT_007a5cdc), 500.0 (DAT_007db2b0) [I], meaning not pinned. Flight numbers not extracted; the fly rules are [guess].
- Clown Car 8003, built in 2.0 (game/objects/Vehicles.h) [C from v7.8 ClownCar.c and Demo 2.1]: body frames 0x19 / 0x1a blink, 0x1b / 0x1c with a rider, fire car 0x23-0x27; the propeller 0x1d (fire 0x29) is drawn 4 px lower, 3 frames, twice as fast going up. The rider's feet are 0.7 x the car's height above its feet when he is 16 px or lower, else 0.5 x (FUN_005ad7e0; 0.7 = DAT_008ca404, 0.5 = DAT_008ca3f4).
- Level clock (Demo 2.1) [C]: set only in GameStateStageIntro @ 0x62f1c0 (start and retry), never by pipes / doors; Stage +0x31c ctor 400, -1 and >= 2000 = none, minimum 10; counts while > -1, every 24 frames. Ours: `stageTimeLimit` (Level.h), `LevelViewer::KeepClock`. Rescue words: `rescuewords` in Princess.h.
- NOT built: an enemy that lands in a Clown Car flies it (Demo 2.1 and v7.8, FUN_005ac810 [C]: every 100 ticks it steers toward Mario on both axes; a fire car charges and lets go). One pack level uses it: NSMBWiiSuperWorld 6-10, area 2, car at (72, 1472) with a winged Bob-omb and a Piranha Plant on top. Ours leaves them stacked on the standing car.
- Bowser's flame (4011) and the car's big flame are drawn as in the sheet when they fly right and mirrored to the left (BowserFire::vfunction48 passes the object's facing) [C].
- Yoshi 8001 / 8005-8007: `Hatched` false (or missing in old files) = an egg first; it hatches in 80 ticks, 36 for a baby [C].
- Castle ending (GameStateCutBridge::vf4, Demo 2.1 _global.c ~l.430300 and v7.8) [C]: Mario hangs until the castle music; then the stage runs on with Right held. In the Classic pack (level file in Resources/Map/Classic) the camera stop 1011 is moved to his right edge + 16 every tick and there is no 600-tick end: it ends when he touches the Princess / Toad 6007 (GameStateRescuePrincess: the stop runs on 1 px a tick to the end of her 256 px page, her ThankWord). Other packs keep the stop and end 600 ticks after the music. Ours keeps the 600 ticks as a way out in Classic levels too.
- The Classic pack also has its own, stricter run and jump rules (Player::setClassicPack): test Classic levels only from a .../Resources/Map/Classic/ folder.
- Buzzy Shell helmet 9001 (HelmetBuzzyBeetle) [C]: ctor FUN_005c0970 sets object id 0x2329 = 9001 and the helmet base (type 9000, HelmetObjectBase FUN_00613ee0) plays `HelmetWear` [C].
- Spiny Shell helmet 9002 (HelmetSpiny) [C]: ctor FUN_005c0b30 sets id 0x232a = 9002 and plays `HelmetWearSpike` [C].
- Helmet filter vfunction247 [I]: HelmetSpiny (FUN_005c0c20) passes through object ids 0xbbe (3006), 0xbd3 (3027), 0xbe5 (3045) and blocks the rest; HelmetBuzzyBeetle (FUN_005c0a10) blocks only ids 0xbc2-0xbc6 and 0xbde. Meaning (which hits the helmet absorbs) not confirmed.
- Wear event HelmetObjectBase vfunction250 (FUN_006140c0): when the param is set, plays sound 0x44 and spawns an effect [I].
- Spike block (tile 66) immunity for the shoe: the tile is solid in TileCollision.cpp; the 2019 spike damage rule is not extracted [guess: shoe immune to spikes].
- Rules used in code (all [guess] unless stated): Shoe mounts on landing from above, hops every 30 ticks on the ground, dismount Run+Down, one hit breaks it. Clown Car mounts on landing, Jump rises, no Jump sinks slowly, Mario follows it, one hit breaks it. Helmets are picked up by touch, one hit is absorbed, a Spiny helmet lets Mario stomp Spiny.

### B8 Weird form (2026 2103)
- Item 2026 (Weird shroom): 2019 factory `FUN_004a23c0` case 0x7ea -> class `WeirdMushroom` (ctor 0055a210 sets object id 0x7ea = 2026, frame 0x24, subclass of `Mushroom`) [C]. Correction: the entry above says `FireFlower`; the ctor and the id say WeirdMushroom [C].
- Item 2103 (Weird shroom or Mushroom, progressive): case 0x837 -> base 0x7ea (`FUN_00453760`, 2019 l.55738 / 55781) [C]. So 2103 is the Mushroom while small and the Weird form while big, like the other "X or Mushroom" ids [C]. Revival: `powerup::progressiveFormForItem`.
- Item frame: case 0x7ea / 0x837 -> `0x1e` = 30 (`FUN_004a23c0` 2019 l.55690-55700, 55736-55741) [C]. Same as `powerup::itemFrame(Form::Weird)`.
- Power state: `WeirdMushroom::vfunction223` returns 0x1e (30) once picked (offset_0x24 0x24 branch returns -1 while offset_0xb8 < 0x1e) [C]. The v5.22 power-state table lists Weird as 6 (`multiverse-add-powerup`); the 0x1e here is the item-side value. Both kept [I].
- Pick-up sound: ControllableObject sound switch case 0x7ea -> `PowerUpWeird` [C] (ControllableObject.c l.2071). Revival plays it in `LevelViewer::tick` item pickup.
- Jump sound: ControllableObject jump case param 0x1c plays `JumpWeird` (ControllableObject.c l.3618) and the top of the jump plays `JumpWeirdTop` (l.9659) [C]. Revival does not play these yet (the sheet's Weird jump animation is used).
- Physics: no Weird-specific jump or gravity constant was found in the read windows. ControllableObject's jump code uses a per-form table at +0x3c in the Demo (`Physics.h` PhysicalProperties note) and the state 0x1e appears in the vfunction103 gravity switch (`+ DAT_00785d2c`, ControllableObject.c l.4140-4160) [I]. Not decoded: the Weird jump multiplier is unknown.
- Revival rule (B8, [guess] numbers): while the Weird form is on, the ground jump and the cloud jump start at jumpSpeed x 1.25 (-4.0 -> -5.0) and the air gravity is x 0.78 (`Player::setWeird`, `kWeirdJumpScale` / `kWeirdGravityScale`). The values are the old `WeirdMarioForm` numbers from `game/objects/StageTiles.h`, which were never read by the Player before B8. Combined with the reduced gravity the apex is about 2x the plain jump [guess]; tuned by eye later.
- Loss: a hit or a lost life goes through `LevelViewer::clearForm` -> `setForm(None)` -> `setWeird(false)` [C in code]. Original rule for losing a suit on hit: not checked here [guess: same as the other suits, Big -> Small].
- Sprite: `MarioWeird` sheet (`Resources/Sprite/MarioWeird.sprite`) is used for the form look; the sheet is present in the demo 2.1 and v5.22 data folders [C] (checked by file listing).
- Evidence: ids, frames, sounds [C]; jump and gravity numbers [guess]; the duration is none (lasts until a hit or a life lost) [guess].

### B9 chuck group (3031 3076 3075 3080)
- Decomp (Demo 2.1, [C]): enemy factory `FUN_00461130` cases 0xbd7 (3031, CharginChuck, size 0x168), 0xc03 (3075, Boulder, 0x160), 0xc04 (3076, RugbyBall, 0x15c), 0xc08 (3080, Pokey, ctor `FUN_004a5300`, 0x1bc), 0xc09 (PokeyBody segment, 0x1c4). Pokey and Chuck function bodies are unnamed in `_global.c`; state strings used: `ChargingChuckRun`, `ChargingChuckHit`, `ChargingChuckClap`, `Stomped`, `Length`.
- Chargin' Chuck 3031: factory fields [0x10]=2, [0x4a]=75, [0x57]=3 (read as the stomp count) [I], [0x58]=2, [0x59]=10 [I]. Stomp count 3 [I]. Charge speed 1.3 px a tick, throw every 90 ticks, box 24 x 26 [guess].
- Rugby Ball 3076: a thrown or placed ball; thrown by Chuck 12 px above his feet, speed 2.5 toward Mario [guess]; placed speed -2.0 [guess]; lifetime 240 ticks [guess]. Hurts on any touch, never stomped [guess]. Its motion code is not decompiled yet. Art: placeholder, Boulder frame 0xb5 [guess].
- Boulder 3075: factory [0xe]=4, [0x56]=1, sprite frames 7/8/0xfb/1 [C]. Rolls left at 1.5 px a tick [guess], hurts on any touch, a stomp does nothing [guess], lifetime 480 ticks [guess].
- Pokey 3080: ctor sets [0x69]=5, [0x6a]=25, [0x6b]=12.0, [0x6c]=1.5, [0x6d]=5.0, [0x6e]=5.0 [C]. The Length key is read at `FUN_004a51e0` [C]. Segments 16 px each, default 4 (existing code) [guess]. Side touch hurts; a falling stomp on the top bounces and removes the top segment; the last one ends Pokey [guess].
- Evidence: ids, factories, Length key [C]; speeds, boxes, stomp rules, lifetimes [guess].

### B10 heavy bros (3077 3078 3079)
- Decomp (Demo 2.1, [C]): enemy factory `FUN_00461130` cases 0xc05 (3077, `HeavyBoomerangBro`), 0xc06 (3078, `HeavyFireBro`), 0xc07 (3079, `HeavyIceBro`). Each ctor calls base `FUN_004751f0` (not named), sets its own vftable (both slots), `+0x5a = 120` [C], and the id at `+0x34` (0xc05/0xc06/0xc07) [C]. Object size 0x16c for 3077 and 3078 [C].
- Projectile field `+0x58` (the bullet class id, as the Bros use it): 3077 = 0xfa9 (4009 Boomerang) [C]; 3078 = -1 (none set; Fire uses the Fireball path) [I]; 3079 = 0xfab (4011 IceBall) [C]. The Boomerang and IceBall ids match `BoomerangBrothers` and `IceBrothers` in code.
- Sprite names [C]: `E_HeavyBoomerangBros`, `E_HeavyFireBros`, `E_HeavyIceBros` (demo `_global.c` sprite table, around l.28675-28681). Frames: not mapped; the Revival uses the Sledge Bro frames 100-103 [guess].
- Class bodies (update, throw, HP, stomp, quake) are not named in the demo export: the vftable names only. Hit points, stomp count, throw interval and the quake are [guess]. Revival rule (B10): the Sledge Bro body (`SledgeBrothers`: hop, landing quake, throw timer) plus the Bro's projectile; 2 stomps defeat it [guess]; a fireball or star kills it at once [guess].
- Sledge Bro 3023 for comparison (2019 `SledgeBrothers`): constants as in `game/objects/SledgeBrothers.h` (hop -4.5, drop -2.0, throw chance 1 in 60, quake on landing) [C].
- Evidence: ids, classes, ctor fields, sprite names [C]; stomp count, throw interval, art, and rules [guess].
- Revival code: `game/objects/HeavyBrothers.h` (wrapper), `game/states/LevelViewerBatch1.cpp` (spawn, update, draw), `tests/batch1_objects_test.cpp` (`heavyBro`).

### B11 on/off (176 178 183 6062)
Decomp read in batch B11 (2019 = recovery/export/Mario2019/decomp, _global.c; demo names checked too).
- [C] Trigger: the tile-hit dispatch calls `FUN_0049c440` on tile `0xB0` (= 176) at `_global.c` l.97682 (`case 0xb0`, `FUN_00491210` path) and l.101236 (`case 0xb0`, `FUN_00497b45`). So the On/Off Switch is a block hit from below, like a `?` block.
- [C] `FUN_0049c440` (size 2724, l.103155): if the stage timer `+0x348` is below 1 it (a) walks the tile grid (tiles at `+0xcc`, width `+0x3d0`, height `+0x3d4`) and swaps `0xB2 <-> 0xB3` (178 <-> 179) and `0xB6 <-> 0xB7` (182 <-> 183); (b) toggles the global flag `+0x344`; (c) sets `+0x348 = 15` (0xf). If the timer is still running it only prints a log line and does nothing.
- [C] Flag `+0x344` starts at 1 (`_global.c` l.102652, stage init next to `+0x348 = 0`). The log strings say "Begin" for flag 0 and "End" for flag 1.
- [C] Redraw/collision flag is set only when a tile becomes `0xB2` or `0xB6`. Those two are the solid forms; `0xB3` and `0xB7` are the dotted (passable) forms. [I] from that flag, not from art.
- [C] Id map: On Block solid 178 / dotted 179; Off Block solid 182 / dotted 183. The editor places 178 and 183, so at level start On Blocks are solid and Off Blocks are dotted. [I] for the names; the flag order is [C].
- [C] Sound name `OnOffSwitch` (Game.c l.919 sound preload list; demo `_global.c` l.184018 too). The play call site is not identified; the switch plays it on press. [I]
- [C] Tile objects in the grid are not StageObjects: the swap is on tile ids, so collision and art follow the id. TileCollision (ours) already gives 178/182 Solid and 179/183 None. [I]
- [guess] Timer length 15 is the decomp value per press; whether it counts 60 Hz ticks is not confirmed (the decrement is in `FUN_0049cf00`, not read).
- [guess] Objects standing in a block that turns solid: the decomp has a "stucked" loop (`[ONOFF] %ls (%ls, %ls) is stucked?`, `_global.c` l.103624) that calls two virtuals on overlapping objects. Not built; a block turning solid under Mario/enemy is not resolved (open gap).
- Button 6062: demo event factory `case 0x17ae` (= 6062) at `MarioDemo21/decomp/_global.c` l.149568 builds an `OnOffButton` (size 0x134, EventObjectBase vftable, flag `+0x129 = 1`). No `OnOffButton::` method bodies are in the export, so its trigger is unknown. [guess] stepping on it (landing, like the P-Switch floor test in LevelViewerDoors.cpp) presses the same switch; it is not tied to the tile swap in the 2019 decomp.
- Ours: `OnOffSystem` (game/objects/StageTiles.h) holds the flag and the 15-tick timer; `LevelViewer::pressOnOff` does the swap (setTile on each pair). 6062 frame 0x4a / 0x4b (on / off) is still the placeholder MapObject frame.


### B12 custom enemy (3068)
Status: every template key runs (B1, 2026-11-24). Code: `game/objects/CustomEnemy.h` + `CustomEnemy.cpp` (template reader `resolveCustomEnemy` / `resolveCustomTemplate`, option label lists, the pure-logic `CustomEnemy` class), `game/states/LevelViewerCustomEnemy.cpp` (Mario contact, Mario's projectiles, weapons, sounds), `LevelViewerBatch3.cpp` (spawn from `Enemy`, also under `SubStage[i].Enemy`; templates = the stage's list then the main stage's), `LevelViewerBatch2.cpp` `drawCustomEnemyArt` (picture). 3068 is no longer a `VariantEnemy` walker.
- [C] Demo 2.1 enemy factory `FUN_00461130`, `case 0xbfc` (= 3068) in `MarioDemo21/decomp/_global.c` ~l.67285-67322: builds a `CustomEnemy` (vftable `CustomEnemy::vftable`) with a `PixelArtMetaEnemy` base. The ctor names three picture lists: `PixelArtID-Walk`, `PixelArtID-Jump`, `PixelArtID-Throw`. Stored type id `0xbfc` at offset 0x34. Demo-only: 2019 has no `CustomEnemy` class. RTTI vftables CustomEnemy 00bcadc8 (384 slots), PixelArtMetaEnemy 00bcff4c (385 slots); the slot bodies are NOT read, so every runtime number below is [guess].
- [C] Level save/load of the template data: the level's `CustomEnemyTemplate` list (matched by `ID`) and `Texture` (the pictures, see 6040). Key list, option strings: see "C1 custom enemy template and custom theme formats" above (option index order [I]).
- [C] Instance-to-template reference: `TemplateID` on the object. Object keys first, then the template [guess on precedence; the editor writes both and the shipped objects repeat them].
- [C] Shipped values surveyed (5 demo levels, scripted): PixelArtDelay 8 everywhere [I as default]; OnStomp 1 in 53 objects / 17 templates (lifts and spiky things), 0 in the rest; FlyStyle 3 (Chase Smooth Horz, FlySpeed 0.75) in 29 objects; templates use FlyStyle 7 Patrol (speed 6, distance 143-295, angle +-90/180), 1 Straight; RollingStyle 4 with RollingSpeed 3.4 / 1.8; JumpStyle 5 + JumpSpeed 5.0; Weapon 1 Hammer (interval 2, chance 10) and Weapon 6 FlyingFireBall (interval 0, chance 5 / 15); TransformCondition 3 (nearer) with value 1 on 26 objects, 2 (after frame) value 1-600 on templates; TransformDelay 0; AIUpdateFrequency 2-8; CanHurtPlayer false in 28.
- What runs now (all numbers [guess] unless a label says otherwise):
  - Behavior: Static (no move, no gravity), Stand (gravity, can hop), Walk, Fly (no gravity). Missing = Walk (the old walker). Gravity 0.15 [I, walkerFall] unless `MVR_Gravity`.
  - WalkStyle: Stupid (turn at walls, walk off ledges), No fall (also turn at ledges), Chase (face Mario every AIUpdateFrequency ticks, stop at walls), Chase smooth (speed eases). RollingSpeed replaces WalkSpeed while rolling on the ground.
  - JumpStyle: hop every 90 ticks (Goomba), on every landing (Koopa), 120 (Bowser Jr.), 150 (HammerBro) at JumpSpeed (default 3.0 [C literal]); the winged styles also show wings.
  - FlyStyle: Straight (along FlyAngle, 0 = right, 90 = up, back and forth over FlyDistance; distance 0 = never turns), Wave (horizontal, sine of FlyWaveAmount px at FlyWaveFrequency cycles a second), Chase smooth horz / Chase smooth (accelerate 0.01 a tick [C value from Boo], capped at FlySpeed), Chase rough (re-aim every AIUpdateFrequency ticks), HomingBill (turn at most 2 degrees a tick), HomingBill-Rolling (also spins), Patrol (Straight with a 30 tick pause at each end, default distance 100).
  - RollingStyle: picture rotates (true rolling at the nominal speed; dynamic = by the real move; air only; always).
  - OnStomp / OnHitSpinJump: None (= squashed [guess], and a solid top wins when CanPlayerStandOn), Hurt attacker (Mario is hurt, no bounce, nothing when CanHurtPlayer is false), Paralyzed (240 ticks, harmless), Squashed (flat 30 ticks), Damaged (HP loss), Die w/ smoke, Flip over. OnHitSpinJump None = the OnStomp reaction.
  - OnHitFireBall / Boomerang / Shell / Object: Damaged, Pushed (15 ticks at 3 px), Paralyzed, Immune. OnHitIceBall: Frozen (360 ticks, solid top, harmless), Evaporate (nothing), Immune. Mario's fireballs, ice balls, boomerangs, hammers (Object) and sliding shells are routed in `updateCustomEnemies`; a star knocks it out.
  - HP: default 100; each hit takes 100 [guess], 20 ticks of blink after a hit; OnDie Normal (flipped, falls away), Smoke (vanishes, no puff drawn yet), Bobomb (a lit Bob-omb with a 1-tick fuse).
  - Weapon: every WeaponInterval seconds (0 = every half second) it rolls WeaponChance percent and fires toward Mario (walkers: along their walk): Hammer, FireBall, IceBall = the existing projectiles; Bobomb = a lit thrown Bob-omb; Shell = a green shell sliding away; FlyingFireBall = Bowser's flame (closest existing). Throw pictures show 20 ticks.
  - Transform: conditions After HP (HP <= value), After frame (age >= value, ticks), Nearer / Farther than N px (the gap between the boxes), Face each other, Look away (Mario's facing); TransformDelay ticks the condition must hold; it becomes the template named by TransformID in place; TransformKeepPowerUp keeps PowerUp.
  - CanPlayerStandOn: a solid top that carries Mario; CanHurtPlayer false = never hurts. ShowHPBar: a small bar over it (ours look). Winged: two pale rectangles as wings (a stand-in, no wing frame exists).
  - Pictures: the jump / throw / walk / base list in that order of need, one picture every PixelArtDelay ticks. AbleToFlip mirrors the picture when it faces right (the art is assumed to face left [guess]).
  - Sounds: stomp "Pressed", hit "HitBlock", die "Kicked", jump "JumpSmall", shoot = the weapon's own (Hammer, FireBall, ThrowIceBall, BowserFire, ThrowFireball); OURS `MVR_SoundStomp / Hit / Die / Jump / Shoot` replace them. OURS `MVR_Gravity` (default 0.15).
- Read but not run [guess, no rule]: BehaviorPreset (what a preset fills in is unknown), SwimStyle, CanBeEaten, CanInteractWithEnemies, PowerUp (not dropped on death), the OnDie smoke puff.
- Fallback: no template and no picture gives a walker at Goomba speed with the Goomba placeholder frame (3001 Walk) and the 16-px box.
- Behaviour change in B1: OnStomp is the enum above. The old reading (0 = a stomp hurts, anything else kills) is gone; shipped OnStomp 1 now hurts Mario, a missing / 0 value squashes it.
- Count: the generator (`site/tools/gen_objects.py`, `[2 lv]`) and the 5 demo files found by scanning do not agree. The scan found no 3068 in the 2019 folders (v5.22, v7.8). Unresolved; the number in the palette does not change behaviour.
- Tests: `tests/batch3_objects_test.cpp` `customEnemy()`.

### B13 B14 banzai and P blocks
Lookup for batches B13 (Banzai Bill 3069, Banzai Bill Blaster 6054) and B14 (P Block 80, P Block (Inactive) 81), 2026-11-10. The 2019 export has no Banzai class names; the demo decomp (`recovery/export/MarioDemo21/decomp/_global.c`) has them.
- [C] 6054 = 0x17a6: the event factory case at l.149421 builds `BanzaiBillBlaster` (vftable at l.149428, size 0x154). Its fired enemy id is stored at word 0x4e (+0x138) = 0xbfd, which is 3069. Word 0x53 (+0x14c) = 1. The Blaster fires Banzai Bills, not Bullet Bills (3019 is what the Bill Blaster 1018 fires).
- [C] 3069 = 0xbfd: the enemy factory case at l.67333 builds `BanzaiBill` (size 0x16c, ctor FUN_00478f60 at l.67340, vftable set at l.67340). Ctor writes: byte +0xf0 = 1, word +0x164 = 0, word +0x168 = 1.0f, and a sub-object (word 0x17 at +0x5c) with +4 = 5, +8 = 8, +0xc = 0x7b, +0x10 = 3. Meaning of the sub-object is not named [I].
- [C] Sprite / texture strings: `BanzaiBill` (l.5260, l.5277), `E_BanzaiBill` (l.28660, the enemy-sprite key for 0xbfd).
- [C] No level in the shipped folders uses 6054 or 3069 (scan of SFMB-DEMO2.1 and recovery/data/v5.22 found 0 objects), so no property key is confirmed. The code reads an "Interval" key in seconds.
- [guess] Behaviour (not in the export as named bodies): flight speed 2.0 (Bullet Bill speed, borrowed), 64 x 64 box, side touch hurts, falling stomp bounces Mario and the bill falls out of the stage, fire interval 5 s, fires only while on screen, muzzle toward Mario's side, no MaxCount.
- Correction: the earlier entry for 6054 said `BillBlaster` (2019, ctor 00599fc0). That is the 1018 / 6013 Bill Blaster family. 6054 is the demo `BanzaiBillBlaster` (0x17a6); the 2019 ctor is not confirmed to be the same class.
- Ours: `game/objects/GizmosBatch4.h` (`BanzaiBill`, `BanzaiBillBlaster`), spawn and tick in `LevelViewerBatch3.cpp` (`spawnBatch3`, `updateBatch3`, `drawBatch3`; the bill art is still the Bullet Bill placeholder frame 85 at scale 4, the blaster is frame 0x88 at scale 2). Tests: `tests/batch3_objects_test.cpp` `banzaiBill()`, `banzaiBlaster()`.

- [C] Tile solidity (`game/physics/TileCollision.cpp`): 80 (0x50) is in the solid list; 81 (0x51) is not listed, so it is passable. The old TILE_PARTIAL note "81: solid only" was wrong.
- [C] P-Switch timer: `FUN_0047fd30` (l.86254, size 94) decrements stage +0x11c once per tick. At 0 it calls `FUN_00444330(0)`, which writes stage +0x340 = -1 (off), then `FUN_004cad40`. `FUN_00444330(1)` writes +0x340 = 1 (on). The P-Switch press (6020, see 6020 above) sets +0x11c = 720 and calls `FUN_00444330`.
- [C] Not found: a game-code reader that swaps tiles 80 and 81. The readers of +0x340 that were checked are in the curl code (other struct) and are not P-block code. The `FUN_004cfd80` handler (l.133727 and l.133730, earlier [I] "P block" note) is a sound-name table (`VineGrow`, `Hatch` and others), so that label is not supported.
- [guess] The swap as built: when the P timer starts, every inactive 81 becomes 80 and the indices are recorded; when the timer ends (or a reset), exactly those tiles that are still 80 go back to 81. A placed 80 stays solid throughout. Rule in `game/objects/StageTiles.h` (`PBlockSystem`), wired in `game/states/LevelViewerDoors.cpp` (`pressPBlocks`, `releasePBlocks`, `updateDoors`, `resetDoors`, `spawnDoors`). Tests: `pBlocks()` in `tests/batch3_objects_test.cpp`.
- [guess] Whether the original reverts all 80s or only the ones it turned is not confirmed.

### B15 B16 block tiles
Lookup for batches B15 (Donut 64, Flip 152, Ice 120, Spike 66) and B16 (Death 136, Safe 138, Vertical Line 145, Music Block Tuner 6061), 2026-11-10. These are tile ids (palette < 1000), so the decomp side is the EventObject class that the 2019 event factory builds for the same block.
- [C] Donut 64: class `DonutBlock` (2019 ctor 005a4e30, size 179). Event factory case 0x178f = 6031 at `Mario2019/decomp/_global.c` l.106649. The ctor sets collision flags offset_0x40 [1..3] = 2, 16, 126 and the fall timer offset_0x10 = DAT_0079027c = 16.0 [C].
- [C] Donut behaviour: vfunction36 (update, 655 bytes) counts the stood-on timer; while falling, vfunction40 draws sprite frame 0x40 scaled by counter / 16; vfunction104 at counter == 16 calls FUN_0049c100(x, y, 0x40) (the tile is cleared) and event 0x76 (remove the object) [C]. No respawn code was found [C].
- [C] CORRECTED 2026-12-27 (this said: 30 ticks, never comes back): Demo 2.1 counts every tick something stands on it (FUN_00597200 / FUN_005972f0), more than 0x40 lets it fall (gravity 0.25, max 4, what stands on it rides down), and once out of the object window it grows back in 16 ticks (vfunction113 / 104: the call with 0x40 SETS the tile). Loose Light Blocks are weight too (video of v7.23). Tile 65 is also named "Donut Block" in tile_names.txt; not wired.
- [C] Donut 64 is in the one-way (SemiSolid) list of TileCollision.cpp, not the solid list as the old TILE_PARTIAL note said. Kept as is.
- [C] Flip 152: class `FlipBlock` (2019 ctor 005ac8f0, size 160). Event factory case 0x179a = 6042 at `Mario2019/decomp/_global.c` l.106784; collision flags offset_0x40 [1..3] = 3, 16, 126.
- [C] Flip behaviour: vfunction49 (update, 402 bytes) has a 16-entry Y-offset table (0, 0, 0, 1, -1, -3, -4, -5, -6, -7, -7, -7, -6, -6, -5, -3, -1 indexed by 16 - counter) for the bounce. When counter > 0xf0 (240) and FUN_004322c0 says the block is empty, it calls FUN_0049c100(x, y, 0x98) (tile back to 152) and event 0x76. vfunction223 picks the spin frame 152 + (counter mod 32) / 8 (frames 152..155) [C].
- [guess] Passable while spinning: the tile is cleared on the hit and restored at the end; the 2019 grid behaviour during the spin was not read. The old StageTiles note said 90 ticks; the decomp says 240 [C].
- [I] Ice 120: the Player walk comment (Player.cpp, from Demo 2.1 vfunc+0x4d0 at 00569930) gives a x0.2 friction on tile 0x78 [C]. Built as Player::kIceGrip = 0.2 on the ground walk accel and decel (which quantity the hook scales is [guess]). The x0.5 "some stages" variant is not built.
- [C] Correction: the earlier note "120 Ice: class FrozenIce" is wrong. `FrozenIce` is object 6036 (the frozen-enemy event, see 6036 above). The Ice tile has no class of its own in the export [C].
- [C] Spike 66 and Safe 138, Vertical Line 145: no class in classes.tsv or the decomp by name ("Spike" hits only SpinySpike, SpikeTop, and the HelmetWearSpike sound) [C].
- [C] Death 136: no class by name. The hurt path that matches an insta-death block is `ControllableObject::ProcessHurtByInstaDeathBlock` (demo, @005d0ff0, size 550, the string at `MarioDemo21/decomp/_global.c` l.347358; the Vehicle variant at l.365042) [C]. The tile id check that feeds it was not read [guess: tile 136].
- [guess] Spike 66 hurts on any contact (feet, side); a Goomba's Shoe rider is immune (GoombaShoe::spikeImmune, existing [guess] from B7). Death 136 is lethal like lava (hurtPlayer(true); a star does not save Mario).
- [guess] Safe Block 138: solid, no special behaviour (no decomp rule found). Vertical Line 145: passable and drawn only as a guide; the play code has nothing for it.
- [C] Music Block Tuner 6061: class `MusicBlockTuner` in the demo event factory (`MarioDemo21/decomp/_global.c` l.149544 vftable, ctor l.183680); the 2019 build is not named. Id 0x17AD = 6061 per NoteBlock.h. Our rule (LevelViewerNotes.cpp spawnNotes and tunedProgram): a block takes the nearest Tuner at or left of it (+8 px), Piano 1 before any; the rule was already built in B12/B13 and is [I] for the original.
- Ours: `game/states/LevelViewerBlockTiles.cpp` (updateBlockTiles, hitFlipBlock, drawBlockTiles, onIce, resetBlockTiles), `game/objects/StageTiles.h` (DonutLiftState, FlipBlockState, boxTouchesTile), `game/player/Player.*` (setSlippery, kIceGrip). Tests: `blockTiles()` in `tests/batch3_objects_test.cpp`.

### R2 auto-scroll and lighting
- Auto-scroll, editor enum (`kAutoScroll`, Editor.cpp l.77) and demo table `FUN_00587a80` (`MarioDemo21/decomp/_global.c` l.288657): 1-6 X 0.3 / 0.5 / 1 / 2 / 3 / 4 px a frame; 7-12 Y -0.1 / -0.15 / -0.3 / -0.5 / -1 / -2; 13 Custom (AutoScrollXSpeed / YSpeed). [C]
- Mode 14 "Dynamic" (editor name) and 15: no case in that table, so no speed; the scroll-settings writer (demo `FUN_00598700`, l.301874) writes only the X speed for 14. Behaviour: the view follows as with 0 [C]. Mode 15 has no name anywhere in the decomp or the editor enum: treated as None [C].
- Mario and the scroll: the view moves with the speed whatever Mario does; nothing in our camera pushed him before R2. Ours (R2): with auto-scroll right, Mario is carried at the view's left edge; a solid tile blocking him there is a crush (hurtPlayer lethal). The exact original push is not traced: [guess].
- Environment key (stage settings, `"Environment"`): editor enum (`docs/data/editor_enums.txt`) 0 Normal, 1 Dark cave, 2 Lighthouse, 3 ThunderStorm, 4 Silhouette, 5 ThunderStorm (far), 6 Dark cave (less). [C] names. Stage loader reads `L"Environment"` (`Mario2019/decomp/Stage.c` l.340; demo `_global.c` l.1736). The per-value effect is not traced.
- Light: the original builds a `LightOverlay` buffer (`Mario2019/decomp/RenderManager.c` l.658-703); `LightBlock` (6041) radius 96 [C], `LightingCycle` (`LightBlock.c` l.68), `GradationLightInDarkStage` (ThemeSetting), `WithDarkSky` (Rain). [C] string locations.
- Lighthouse (2): no beam in any decomp string, so not built. [C] absence.
- Ours (R2): Environment 1 darkens the play view (alpha 200 [guess]), 6 lighter (alpha 120 [guess]); a lit disc round Mario (radius 80 [guess]) and round each Light Block (radius 96 [C]). Drawn per row in `LevelViewerBatch3.cpp` `drawDarkness`, pure spans in `game/render/LightMask.h`. Fireballs are not light sources (not built).
- Levels in the data: 2019 folder: Environment 1 in `1-4.map`; 2 in `HubWorld.map`, `5-3.map`. Demo: 2 in `4-2.sfmb_map`. AutoScroll in the demo: 2 (`1-1`, `JDFRG - Just a normal Airship`), 5 (`Toad's Underground Speedrun`), 9 (`Tower and Fall`). No level uses 14 or 15.

### R3 characters
Ours (R3): Options > Character (`GameConfig` "Character", `game/player/Character.h`), sheets in play, HUD head, style limit.
- Selection names [C]: demo FUN_00554dd0 looks up "Mario", "Luigi", "Toad", "Peach" in that order (`_global.c` l.251455-251459); the 2019 build (l.56345-56349) also has "NyleLuigi".
- Character defines [C] location only: `LuigiCharacterDefine` demo FUN_0042fe80 (l.31243), `ToadCharacterDefine` FUN_00430a00 (l.31791), `PeachCharacterDefine` FUN_00431580 (l.32339). Their data was not read.
- Sheet names [C]: 2019 FUN_005c15c0 / demo FUN_005c1be0 build `"Luigi%ls"` and `"Toad%ls"` (l.207580, 207629 of 2019 `_global.c`), and `"NyleLuigi%ls"` when not small (l.208019-208023). We use `<Character><Form>` with the Mario sheet suffix: `LuigiSmall`, `ToadBig`, ... Present in v5.22: Luigi and Toad sheets for every form (Small, Big, Fire, Boomerang, Ice, Raccoon, Tanooki, Frog, Hammer, Penguin, Propeller, Shell, Cloud, Weird); no Bubble or Giant for Luigi/Toad. Demo 2.1 has Peach sheets (PeachSmall, PeachBig, PeachFire, ...). v5.22 has no Peach sheet, so Peach falls back to Mario's there [C file listing].
- Style list [C]: the 2019 default ThemeSettings (FUN_004c7550, `_global.c` l.129867) passes `"Mario,Luigi,Toad,Costume,NyleLuigi"` [C]. Reading that string as the `SupportedCharacters` key is [I]; the key is not in the readable data. Peach is not in that default. Our rule: a missing key allows all; a listed style blocks other characters (play as Mario).
- Per-character power-ups [C]: the 2019 default `SupportedPowerUps` (l.129865) [C] string at l.129865 has `Luigi:<Form>` and `Toad:<Form>` for Shell, Raccoon, Weird, Propeller, Frog, Hammer, Tanooki, Penguin, Ice, Cloud (no Boomerang, Fire, Bubble), and `NyleLuigi:Raccoon`. Reading it as the `SupportedPowerUps` key is [I]. Peach has none. `StyleRules::supportsPowerUp(name, character)` and `allows(type, character)` enforce it at item spawn (a blocked suit becomes a Fire Flower, as for Mario).
- Physics [C] keys only: `ToadJumpsSameHeightAsMario` (2019 FUN_00408b80 l.5357-5359) and `LuigiDoesFlutterJump` (l.5376-5378). The values behind them were not extracted, so no physics difference is implemented. Peach has no physics key found [C].
- HUD [C]: Hud frames 40 Luigi, 41 Toad, 43 Peach (Hud.sprite, `game/ui/Hud.h`); `HudValues::Character` order Mario, Luigi, Toad, Peach matches.
- Per-stage `PlayableCharacters` [C]: a map key ("Mario", "Luigi", "Costume0", "") in v5.22 Credits.map and SuperMarioBrosMultiDemo 2-C.map; not read by the game yet (not a style setting).

### R4 HP mode and mini game
Audit only: no code changed. HP mode was checked against the demo decomp and the existing tests; the mini game is not in any build we have.
- HP mode built [C]: `game/player/HealthPoint.h` (rules, comment block cites `FUN_0067db90`, `GameStateLoseHP` 0x1d, HUD `FUN_0054a500`), `LevelViewer.cpp` hurt path, `collectV78Item` in `LevelViewerObjects.cpp` (Heart "HPGet" 500 / HeartContainer "HPMaxGet" 1000, 200 each with HP mode off), Hud hearts. Tests: `tests/v78_objects_test.cpp` `healthPoint()`.
- Pickup ids [C]: demo `FUN_005e2950` switch maps 0x7f8 (2040) to "HPGet" and 0x7f9 (2041) to "HPMaxGet" (`MarioDemo21/decomp/_global.c` l.359251-359255). Lose sound "HPLose" at l.361513 [C].
- HP per boss: no HUD evidence [C]. The only "HP" text near boss code is the debug string `BowserJunior(%ls)'s HP = %d/5000`, and `FUN_005adf10` builds a "HP: %d/%d" line from object fields 0x4a/0x4b for a debug print, not a HUD [I]. Not built.
- 1UP heal: no decomp link found between 1UP (2003 / 2051) and HP. Not changed [I].
- Mini game [C] (shell only): `GameStateMiniGame` is state 0x3b. Its constructor `FUN_005ccb90` (`MarioDemo21/decomp/_global.c` l.343665, case 0x3b at l.344721) makes the state and one UIElement, and creates no minigame object. Its only caller is `FUN_005456b0` (InitState-style, l.239143), which has no direct callers in `functions.tsv`, so the state is reached at most through an indirect call [I]. v5.22 (`Mario2019`) has no minigame code or strings [C]. `MiniGame1.png` is the only trace; it looks like a card-matching screen [I], with no rules in the exe.
- Decision: not built. There is no rule set in any build, so a game here would be invented. Documented as "not in any build we have" in `docs/AUDIT.md` and `docs/ROADMAP.md`.

### R5 pixel art editor

- Texture entry format [C]: `{ID, Width, Height, DataType, Data}`; all 400 shipped entries use DataType `ZippedBase64`;
  Data = base64(zlib(RGBA)), rows top to bottom. Largest shipped picture 64x64; common sizes 16x16 (213), 48x16 (46), 16x32 (36).
- Decomp: the original's "Manage PixelArt" dialog is not in the game exes; default examples in `MarioDemo21/decomp/_global.c`
  (`32,32,ZippedBase64,...` at l.146518) show the same encoding. No size cap found there [I: 64 chosen from the data].
- Ours: `game/editor/PixelArtEditor.*`, test `tests/pixelart_editor_test.cpp`. Readers: `game/objects/PixelArt.cpp`
  (6040), `LevelViewerBatch2.cpp` (6044 / 6063), `CustomEnemy.h` (3068) all read the same list by ID.

### R6 profiles and avatars
Ours (R6): local profile in config.json key "Profile" (`game/profile/Profile.h`, `profile::current()`), Options > Profile (`ProfileScreen`, `game/states/MenuScreens.cpp`), avatar painter = the R5 `PixelArtEditor` on a 16 x 16 Texture entry, avatar + name at the title's top-left (`TitleScreen::drawProfile`).
- Avatar size [C]: 2019 `GameStateAvatarPaint` constructor creates a NaCustomTexture "DrawingAvatar" and sets its size to 0x10 x 0x10 (`recovery/export/Mario2019/decomp/GameStateAvatarPaint.c`, vfunction3 around l.240-330). Text form "16,16,ZippedBase64,..." (same as the level pictures). Preset avatars: `Resources/Sprite/UserAvatar.sprite` has 9 frames of 16 x 16 on a 256 x 256 sheet (v5.22 and v7.8) [C]; not used yet (future hook: a preset picker).
- Upload [C]: `updateUserAvatar` sends `avatar` (text-encoded) to the server, optional `itemUid` (`docs/server_protocol.md`). Not sent anywhere here.
- Profile fields 2019 [C]: `UserProfile` saves `Name`, `SpecialCodes`, `ClearedSingleStages`, `LikedStages` in a local slot; 4 slots (`UserProfile.c` l.190-220). Ours keeps only the name (16 characters max, printable ASCII) [ours].
- Country [C]: `GameStateRegisterUser` (`_global.c` l.141752-141867) shows "Select your country" with the "WorldFlag" sheet; `updateUserCountry` sends the country to the server. The 2019 WorldFlag sheet has 45 frames (v5.22 `WorldFlag.sprite`, confirmed); the 7.8 sheet has 197 frames with names (Afghanistan ... Zimbabwe). The 2019 country NAMES are not in the data, so ours stores the frame index (0..44) and shows the flag picture, or "#n" when the sheet is missing. [I] that frame order matches the 7.8 names: not checked.
- Extended avatars 7.4 [C]: `UserAvatarBaseData`, `UserAvatarSpriteData`, `UserAvatarCustomTextureData` are only in 7.8 (`docs/v78_findings.md`); not built.
- Level cards: no author shown yet (LevelsHub files off limits this round). Future hook: `mvr::profile::current().name`.
- Tests [ours]: `tests/profile_test.cpp` (`build/mvr_profile_tests`), 31 checks; `tests/menu_test.cpp` Options walk now steps past the Profile row.

### R7 touch controls
Ours (R7, not in any original build): `engine/platform/TouchControls.h/.cpp`. Pure logic: `TouchControls` takes finger down / motion / up in normalized window coordinates (0..1, SDL's `tfinger.x/y`) and returns press / release edges (`TouchEdge`) for `TouchButton` (Left, Right, Up, Down, Jump, Run, Start, Back). Up to 10 fingers; a button is held while any finger is on it.
- Zones [ours, by eye]: d-pad box x 0..0.32, y 0.40..1.00, a 3 x 3 cross (arms: Left x<0.11, Right x>0.21, Up y<0.60, Down y>0.80; centre square = nothing; corners = two directions). A finger that starts on the d-pad follows its position (slide); a finger that starts on a button does not. Jump x 0.76..1.00, y 0.46..0.96; Run x 0.60..0.74, y 0.66..0.92; Start top-right 0.84..1.00 x 0..0.16; Back top-left 0..0.16 x 0..0.16.
- Overlay: `touchOverlayVisible(android, configOn, touched, lastTouchMs, nowMs)`: always on Android, on when config.json "TouchControls" is true, otherwise for 5 s after any touch (`kOverlayMs`). `drawTouchOverlay` draws translucent arms / circles / corner boxes with arrows and labels (JUMP, RUN, START, BACK) through the game's `UiSkin::text`. Drawn after `window.endUi()` in `app/main.cpp`, not in the Editor.
- App wiring [ours]: `app/main.cpp` `touchFinger` / `onTouch` (before `mvr::GameLoop loop`). Play: arrows / Jump / Run go through `keyEvent` to `viewer.handleEvent` with the default keys; Start and Back open the pause. Menus: arrows, Jump = confirm, Run and Back = cancel, Start = confirm (cancel on the pause screen); Levels hub gets pad buttons; Avatar Run / Back = Esc. Editor ignores touch.
- Synthetic mouse [SDL 2.30 hints, `SDL_hints.h`]: `SDL_HINT_TOUCH_MOUSE_EVENTS = "1"` (a tap reaches menu rows as a click, as before), `SDL_HINT_MOUSE_TOUCH_EVENTS = "0"` (the mouse never makes fingers). While any finger is on a control, SDL's synthetic mouse events (`which == SDL_TOUCH_MOUSEID`) are dropped, so one press is not also a click. Limit: a menu-row tap made while another finger holds a control is dropped too.
- Not done: 'tap anywhere on the title = Start' was not built as written (it would double-activate a row tapped through the synthetic click); the Start corner does it instead. Not tested on an Android device or a touch screen.
- Tests [ours]: `tests/touch_test.cpp` (`build/mvr_touch_tests`): d-pad arms and corners, slide, off-cross release, Run / Start / Back zones, multi-touch (hold Right + press Jump, release order), releaseAll, unknown or extra fingers, overlay visibility rule.

### E1 faithful: 3032 3033 3042 3060

Method: decomp read with Ghidra names. Note: Ghidra `vfunctionN` = vtable slot N-1 (checked: 2019 BowserJunior slot 160 = 0x0057cba0 = vfunction161). Address of each body is the `// @` line in `decomp/<Class>.c` or `_global.c`. Demo-only classes are noted.

**3032 Bowser Jr.** (2019 `BowserJunior`, ctor 0057bd50, vftable 007cb7b8)
- [confirmed] HP 5000 (ctor +0x0, editor line "HP = %d/5000").
- [confirmed] Every hit is 1700: vf161 (hit/death, 0057cba0) calls vf247(this, 0) = `EnemyObjectBase::vfunction247` @ 005d6080 (0x6a4, halved if +0x60). The stomp path (vf45 0x38, 0057c080) also goes through vf161. So a stomp is 1700, not 2000. 3 hits kill.
- [confirmed] Flash 16 ticks (vf161 sets +0x8 = 0x10). Death: vy -3.0 (DAT_007917dc), vx -1.0 / +1.0 (DAT_00790eb0 / DAT_00785d2c), "Kicked", 5000 points.
- [confirmed] Attack timer reload 0x78 (120), 0x50 outside classic (vf36 0057c830 / vf57 0057cdf0).
- [confirmed] Walk cycle (vf46 0057c870, event 7): 4 phases, vx -1.0 / +1.0, vy -3.0 on phases 0-2 and -5.0 (DAT_007b463c) on phase 3. Phase timing not recovered.
- [guess] walk 0.75 px/tick (Revival keeps this; decomp is the hop cycle above), charge 2.5 px/tick for 60 ticks, shell 90 ticks after a counted stomp (the decomp stomp sets no shell state). Fireball damage 1700 is confirmed.
- Code: `game/objects/Bosses.h` (BowserJr). Test: `tests/batch3_objects_test.cpp` (B5 block).

**3033 Boo** (2019 `Boo`, ctor 0057e0a0, vftable 007cbc98; Revival `BooEnemy`)
- [confirmed] Stomp does nothing (vf45 0x38: "Pressed" only).
- [confirmed value] Chase accel 0.01 px/tick per axis (DAT_0078f898) and cap 0.75 (DAT_007a671c), vfunction110 @ 0057ec60. Replaces the old 0.65 diagonal guess.
- [confirmed value] Friction 0.025 (DAT_00789dc8) toward 0 and floor 0.1 (DAT_0078f89c), vfunction115 @ 0057e720. Role (hide/freeze) inferred.
- [confirmed] Circling variant: orbit 1 degree a tick (DAT_007a5cd8), 3 buddies, 300 ticks / 30 steps (vf40 @ 0057eea0). Not built.
- [inferred] Hide when Mario faces it: Boo stops and covers its face. Facing polarity [inferred].
- [guess] Touch radius 8 px; a dead Boo's removal (state 0x76, FUN_0057e510) and what kills it (fireball, star).

**3042 Boom Boom** (2019 `BoomBoom`, ctor 00580930, vftable 007cc9d8)
- [confirmed] Stomp (vf45 0x38, 00580a70): counter +3, 100 points (vf248), vx = vy = 0. No kill in that path.
- [confirmed] Hit (event 0x3a): counter +1 and flash 16 while below the limit. At or above the limit: vx -1.0 / +1.0 away from Mario, vy -3.0, 2000 points, "Kicked".
- [confirmed values] Walk accel 0.1 (DAT_0078f89c) and turn decel 0.04 (DAT_007ccde8), vf52 @ 00581d00. Charge vx 3.0 (DAT_00790278) after 60 ticks grounded, jump vy -6.0 (DAT_007a2300), gravity 0.15 (DAT_007c39c0), fall cap 4.0, vf57 @ 00581490.
- [guess] Limit 9 (18 Winged): the decomp compares against a local that Ghidra did not recover, so the number is unverified.
- [guess] Stomp that reaches the limit kills (the decomp kills on the next hit event); spiked shell rules; winged leap 20 px / 90 ticks; walk cap (1.5 [I]); Revival walks at 1.4 and does not run the charge yet.

**3060 Goombrat** (demo 2.1 only `Goombrat`; no 2019 or 7.8 class)
- [confirmed] Factory FUN_00461130 case 0xbf4; ctor FUN_00699920 (0x158 bytes); the id store is at 00462c2f: vftable 0x00bb7208 (slot 0), secondary vptr 0x00bb71d0 at +0xc, id 0xbf4 at +0x34.
- [confirmed] vfunction47 (slot 46) = FUN_00564cb0: while grounded, when the probe at vtable offset 0x4b0 (arg 1) is >= 2.0 (DAT_00c326e0), it turns and sets state 0x4a. Turn threshold 2.0 is in `VariantEnemy::kTurnProbe`.
- [confirmed] Ctor: flag +0x3c = 1, +0x4e (byte 0x138) = 1, dword 0x54 = -1.0 (initial facing, meaning [inferred]).
- [guess] Walk speed 0.5 (Goomba's; the state 0x4a speed is not read), stomp kill, side touch hurts. vfunction46 (slot 45) is the empty base FUN_0044d450, so the stomp rule is not in that slot.
- Code: `game/objects/ExtendedEnemies.h` (VariantEnemy). Test: `tests/batch3_objects_test.cpp` (variants()).

**Still guessed after E1:** Bowser Jr walk speed, charge and shell timing; Boo touch radius and dead path; Boom Boom limit and stomp-kill rule; Goombrat walk speed and stomp kill.

### E2 faithful: 3035 3041 3034 3036

Method: 2019 decomp (`Mario2019`, v5.22) read by hand: `MontyMole.c`, `MagiKoopa.c`, `FishBone.c`, `RockyWrench.c`, `Wrench.c`, and the `_global.c` helpers they call (FUN_00586900 fire, FUN_005860b0 / FUN_00586740 teleport, FUN_00586070 busy, FUN_005876a0 Monty sway, FUN_00588860 kill effect). Constants by `recovery/tools/read_consts.py 2019 f`. Ghidra `vfunctionN` = vtable slot N-1. Field names: 0x64 X, 0x68 Y (Rocky, Fish), 0x6c vx, 0x70 vy, 0xb8 object timer, 0xc0 facing, 0x61 hit flag, 0x28 state. Where the pseudocode sign or the role is unclear it is marked [I].

**3035 Monty Mole** (`MontyMole`, ctor 0x00586ce0, vftable 0x007cd86c)
- [C] Stomp points 100 (vf45 0x38 @ 0x00586da0, `vfunction248(this, pts, 100, 1)`). Kick flag 3: vy -3.0 (DAT_007917dc), "Kicked". YoshiStomp (flag 4) kills. Plain stomp: "Pressed", state 0x3a. Hit flag: state 4.
- [C] Walk vx +-0.1 (DAT_0078f89c, DAT_00790ea0) by facing. Hops vy -1.0 (DAT_00790eb0) x2, third hop -3.0 (DAT_007917dc), turns toward Mario.
- [C] Gravity 0.15 (DAT_007c39c0) capped at 4.0 (DAT_00790e90) (vfunction57 @ 0x00587200). vx accel 0.02 (DAT_007cd2f8), thresholds +2.0 (DAT_007899f8) and -2.0 (DAT_00790eb4) [I role].
- [C] Frames: squashed 128; walk 129 + ((timer % 16) >= 8) (vfunction223 default branch, period 16).
- [guess] Hop interval 48 ticks (the state-7 timer is not recovered). Squash time 30.
- [guess / not built] Burrow: vfunction52 @ 0x00587530 calls FUN_005876a0 @ 0x005876a0 (vy steps 0.02 between +-2.0, [C]), but the trigger and pop-up timing are not recovered. The mole still walks from the start.

**3041 Magikoopa** (`MagiKoopa`, ctor 0x005857c0, vftable 0x007cd3b8)
- [C] Stomp points 100; kick flag 3: vy -3.0 "Kicked"; YoshiStomp kills; plain stomp "Pressed" and dies; hit flag: counter 0, state 2.
- [C] Cast counter (data +0): an idle one with counter 0 rolls `FUN_007364dc() % 10 == 0` (vfunction60; `% 100` in vfunction119 when the timer is over 60) and sets 72 (0x48). Decremented each tick (vfunction36). The gap before a cast is random, not a fixed 72-tick period (the old model was wrong).
- [C] Fire at counter 60 (FUN_00586900 @ 0x00586900): speed 0.75 (DAT_007a671c) on the normalised aim; bubble effect 0x13ac with 2.0 (DAT_007899f8) x the blast velocity; blast item 0xfaa (0x20faa if flag +0x65); sound "MagicBlast". Aim sign and muzzle offset [I].
- [C] Teleport at counter 1 when not busy: state 0x5f, object timer 50 effect 0x13ae (FUN_005860b0), 60 relocate (FUN_00586740: up to 50 random tile tries, at least 48 px from Mario, DAT_0078f8a4 = 48), 70 effect again, 120 back to state 2. Shrink 51-60 / grow 61-70 with divisor DAT_00793ad0 = 10.0 (vfunction225). Busy window 51-70 (FUN_00586070).
- [C] Frames (vfunction223): timer < 24 -> 150, < 36 -> 151; then counter 1-35 -> 150/151 (8-tick halves), 36-60 -> 151, else 152; teleport 152.
- [guess] Relocation offset (the build uses 64 px on a random side); the RNG is an LCG (the decomp uses FUN_007364dc).

**3034 Fish Bone** (`FishBone`, ctor 0x00587780, vftable 0x007cdcf8)
- [C] Trigger: Mario within 64 px (DAT_007a7168 = 64.0) of the fish -> state 0x60 (vfunction63 @ 0x00587eb0). With the hit flag the radius is 128 (x DAT_007899f8).
- [C] Turn every 500 ticks (timer % 500 == 499): facing flips and vx *= -1.0 (DAT_00790eb0).
- [C] Wind-up (vfunction128 @ 0x00588180): 72 ticks (timer < 0x48) turning toward Mario, still. At timer 72 the velocity is the unit vector toward Mario, x2 with the hit flag (DAT_007899f8). So the charge is 1.0 px a tick. Sign of the X term reads opposite in Ghidra [I]; the build aims toward Mario.
- [C] After the wind-up, any touch ends the fish (state 0x76 with FUN_00588860). Mario's damage on that touch: [guess] (the build hurts on a side touch).
- [C] Stomp with the hit flag: vx 0, vy -0.5 (DAT_00790eac), "Pressed", state 9. Without it the base stomp applies [I].
- [C] Frames: swim 124 + ((timer % 16) >= 8); charge 126 + ((timer % 8) >= 4); ctor frame 123.
- [guess] Wander speed -0.4. Wander vertical accel (vfunction60, 0.5 DAT_00789dcc, cap 4.0 DAT_00790e90) not built.

**3036 Rocky Wrench** (`RockyWrench`, ctor 0x0057f3e0, vftable 0x007cc104)
- [C] Starts in state 9 (hidden); target-Y data +0 = -1; throw timer data +4; held Wrench data +8.
- [C] Throw cycle (vfunction119 @ 0x00580340): object timer % 200 == 0 and no held Wrench -> FUN_0057f8f0 spawns it, throw timer 60; at 20 FUN_005807b0 releases it. So the release is 40 ticks into each 200-tick cycle.
- [C] Pop (state 0x5e, vfunction45 @ 0x0057f640): vy -2.0 (DAT_00790eb4), target Y = Y + 16 x dir (DAT_0079027c). The stop condition is in vfunction111/112 and is not fully recovered; the build keeps 20 ticks hidden [guess].
- [C] Wrench release: vx +1.0 (DAT_00785d2c) facing right / -1.0 (DAT_00790eb0) facing left; bounce message 0x3a vy -2.0 (DAT_00790eb4). Spawn offset from vfunction232 @ 0x0057fa80: x 16 x facing (DAT_0079027c), y 20 x dir (DAT_007a5cdc = 20.0).
- [C] Wrench frames (Wrench::vfunction223 @ 0x005bbee0): 17 while moving; when vx and vy are both 0 it spins 17 + ((age % 12) / 3).
- [C] Landing (vfunction126 @ 0x0057fde0): two dust effects 0x1391 at x +-8 (DAT_0078f8a0), drift +-0.5 (DAT_00789dcc / DAT_00790eac).
- [C] Frames: hidden 131 (vy <= 0) / 132 (falling); popped with throw timer >= 21 -> 133; 134/135 are the throw states 0x2e/0x3a (shown 40-59 of the cycle [guess]).
- [C] Stomp: releases the held Wrench (message 0x76), then the base stomp.
- [guess] Wrench gravity 0.15 / cap 4.0 and lifetime 240: the flight code is in the base class (vfunction2 / 149 / 170) and is not read. Wrench touch damage: the decomp's Wrench::vfunction247 (@ 0x005bc0c0) is a Mario-side overlap check, not read in full.

**Still guessed after E2:** Monty hop interval, squash time and burrow trigger; Magikoopa relocation offset, aim sign and muzzle, RNG; Fish Bone wander speed, touch damage after the charge; Rocky Wrench pop stop, Wrench gravity and lifetime, Wrench-on-Mario damage.

Code: `game/objects/ExtendedEnemies.h` (MontyMole, RockyWrench, Magikoopa, FishBone). Tests: `tests/batch3_objects_test.cpp` (walkers, ghosts, e2Faithful). Wiring unchanged: `game/states/LevelViewerBatch3.cpp`.

### E3 faithful: 3044 3051 3083 3074

Method (Haiku, E3 pass): 2019 decomp read by hand: `Stretch.c` (vfunction numbers = Ghidra name minus 1), `EnemyObjectBase.c` (base stomp, vf45 event 0x38 @ 005d63e0), `Galoomba.c` (Goombud's base, see below). Demo 2.1 for the Aggressive Piranha (`PiranhaPlant` with id 0xbeb, ctor FUN_0046a580, state/event FUN_0046aac0 @ 0046aac0, distance FUN_0046c800 / FUN_0046c950) and Goombud (ctor FUN_00491d70 = Galoomba base, Goombud vftable). Constants by `recovery/tools/read_consts.py`. Field names: 0x64 X, 0x68 Y, 0x6c vx, 0x70 vy, 0xb8 object timer, 0xc0 facing (1 = left), 0x61 hit flag, 0x24 state.

**3044 Stretch** (2019 `Stretch`, ctor 0058add0, vftable 007ce670, enemy case 0xbe4)
- [C] Hidden (state 0x62): not drawn, not hittable (vf183 / vf193 gating). At timer 60 it relocates (vf153 @ 0058b290, 10 tries) to a column within +-10 tiles (DAT_007cea80 -10.0, DAT_00793ad0 10.0) with ground under the feet and air above. After timer 120 (0x78, vf153) it pops up.
- [C] Pop-up (state 0x44, vf223 @ 0058b080): frames 176 -> 173 over the first 32 ticks, then 173. At timer > 32 it walks (vf111 @ 0058b710).
- [C] Walk (state 4, vf46 @ 0058b200): vx +0.75 (DAT_007a671c) facing right, -0.75 (DAT_007c9a08) facing left. Frame 172. Ledge turn with ground under its column (vf52 @ 0058b7a0). At timer 241 (0xf1) it sinks.
- [C] Sink (state 0x45): frames 173 -> 176 over 32 ticks, then 176. At timer > 32 it hides (vf112 @ 0058b6c0).
- [C] Boo spawn (vf52 / vf49 spawn branch): no ground ahead and none under its own column -> effect 0x1391 at its x, y, then Boo at its x, y, and state 0x76. Factory id 0xbd9 = Boo (3033) [C, see B4]. Copies its flag byte +0x60 to the Boo's +0x64 [C]. The gate vf167 is not recovered: treated as always true [I].
- [C] Stomp: no 0x38 override, so the base rule (EnemyObjectBase vf45 @ 005d63e0): 100 points, "Pressed", vy -3.0 (DAT_007917dc), state 0x3a (frame 122). Yoshi stomp (4) kills.
- [I] Start state: the ctor leaves state 0 (walk-like). The build starts hidden.
- [guess] The fall-out after a stomp (the build removes it at once). The walk-turn gate vf169 is not built.
- Revival: `game/objects/ExtendedEnemies.h` (StretchEnemy), wiring `game/states/LevelViewerBatch3.cpp` (ghost section: tick, Boo spawn, stomp, draw). Test: `tests/batch3_objects_test.cpp` (ghosts()).

**3051 Aggressive Piranha Plant** (demo 2.1 `PiranhaPlant` with id 0xbeb; ctor FUN_0046a580 shares `PiranhaPlant::vftable`, type word 0xbbb set in the ctor)
- [C] Factory case 0xbeb (demo `_global.c` l.67168) calls the same ctor as the plain plant. The 0xbeb id is what the rules check (FUN_0046c950 l.74390-74420, FUN_0046aac0 l.73077 / 73545 / 74394).
- [C] Emerge (out-of-pipe trigger, demo state code near l.73540): timer > 0x77 (120), then out when the distance to Mario is more than 16 px (0xbeb; the plain plant needs 25, 0x19). So it does not hold back at a 16-25 px range as the plain plant does.
- [C] Rise (states 0x56 / 0x57): 1.0 a tick (DAT_00c32638 = 1.0); the plain plant rises at 0.5 (DAT_00c325e4).
- [C] Event 0x33 (FUN_0046aac0 @ 0046aac0): during the rise, if the distance is under 16 it goes to state 0x4a (back in the pipe); otherwise 9. [I] the trigger is a touch event; not built.
- [guess] Time out before it sinks: 91 ticks (the Enemy.cpp plain-plant figure); sink speed 1.0.
- [I] Never stomped; a touch while out hurts (event 0x48 with type 3/6 sends it to state 0x4a, so the build does not reproduce the retreat).
- Revival: `VariantEnemy` (3051) in `ExtendedEnemies.h`; `tick(solid, floorY, marioX)` gets Mario's x from `LevelViewerBatch3.cpp`. Test: `variants()`.

**3074 Goombud** (demo 2.1, ctor FUN_00491d70 = Galoomba base, then `Goombud::vftable`, flag +0x4e = 1; the Goombud vftable slots are not named)
- [C] Galoomba walk (`Galoomba::vfunction46` @ 005899d0, state 4): vx 0.5 (DAT_00789dcc) facing right, -0.5 (DAT_00790eac) facing left. Build uses 0.5.
- [C] Galoomba stomp (`Galoomba::vfunction45` @ 00588d90, event 0x38): with no hit flag it plays "Kicked" and sets the knock-away (FUN_00440270); with the hit flag it plays "Pressed" and walks again; kind 3 (shell) -> vy -3.0 (DAT_007917dc), state 0x3a; kind 4 (Yoshi) -> dies (state 0x76). Points 100.
- [I] Goombud uses the base stomp: a stomp kills. Override not verified.
- [guess] Turns at ledges (the build does), side touch hurts.
- [C] Galoomba state 7 is a hop (vy -1.0 x2 then -3.0, DAT_00790eb0 / DAT_007917dc), the Goomba-like Galoomba's own rhythm. Goombud's use of it is not confirmed [unknown]; the build walks.

**3083 Rex** (demo 2.1 only, `Rex`, factory case 0xc0b, ctor FUN_005a9ee0, vftable `Rex::vftable`; not changed in E3)
- [C] Tried: the three largest vtable slots, FUN_00560280 (6164 bytes), FUN_00561b80 (2524) and FUN_00562a80 (1138), named by the export. FUN_00560280 is a bool-returning overlap test with a state-pair switch (rectangle maths), not the walk/squash tick. Its constants are DAT_00c325e4 0.5, DAT_00c325b8 0.25, DAT_00c32638 1.0, DAT_00c326e0 2.0, DAT_00c327b8 4.0, DAT_00c32584 0.0625 (meaning unknown). Not read further: FUN_00561b80 and FUN_00562a80 were not opened.
- [guess] Walk 0.5, squash speed 1.2, half width 6 / height 8 when squashed, two stomps. The stomp counts and the walk speed are not confirmed.

**Confirmed in E3:** Stretch (vf/state numbers, speeds, timers, frames, Boo spawn, base stomp); Aggressive Piranha (trigger 120 / 16 px, rise 1.0, frames unchanged); Goombud walk 0.5 (base class).

**Still guessed after E3:** Stretch fall-out after a stomp and the vf167 / vf169 gates; Aggressive Piranha out-time 91 and sink speed, retreat rule; Goombud walk-turn and touch rules (base class only); Goombrat walk speed; Rex everything (demo vtable slots unnamed).

### E4 faithful: 3078 3031 3068 3082

Method (E4): the demo class vftables were NOT in the export (`functions.tsv` has no `HeavyFireBro::vftable` etc.), so each was found in the exe. Script idea: search `Mario.exe` for the MSVC RTTI name `.?AV<Class>@@`, take the TypeDescriptor (name minus 8), find the CompleteObjectLocator that points at it, then the word after the COL is slot 0 of the vftable; read slots as VAs and match them to `functions.tsv` (`recovery/bin/demo2.1/Mario.exe`, 4-byte absolute pointers, so no PE relocation is needed). Helper written in the session scratchpad, not in the repo. Slot number = the Ghidra `vfunctionN` index.

**3078 Heavy Fire Bro / 3077 Heavy Boomerang Bro / 3079 Heavy Ice Bro** (demo 2.1 `HeavyFireBro`, `HeavyBoomerangBro`, `HeavyIceBro`; factory cases 0xc06 / 0xc05 / 0xc07, `_global.c` l.67477-67520; vftables: Fire 00bcd0d0, Boomerang 00bcca64, Ice 00bcd73c)
- [C] Base class is `HammerBro`, not Fire/Sledge: the ctor calls FUN_004751f0 (HammerBro base ctor: vftable `HammerBro::vftable` 00bbcd64, type 0xbc7, hammer id 0xfa3, throw counter +0x5a = 60). Heavies then set +0x5a = 120 [C] (`kStartCounter`), size 0x16c.
- [C] Vtable diff vs HammerBro: Fire overrides 8 slots, Boomerang 10, Ice 7 (slots 2 and 6 are one-line name stubs shared by all three; the rest is frame 319, the Fire throw slot 386 FUN_004848c0, the Boomerang 61 / 332 / 388, Ice 387 / 388). Slots 389 and up are not code (the vtable runs past its end into strings).
- [C] Fire throw (slot 386 -> FUN_00484900, `_global.c` l.92400): when the reload `+0x56` is 0 and the roll passes, one fireball with bullet id 0xfa1 (4001) and velocity 2.0 (0x40000000, both components [I] for the layout); then `+0x56 = 0x30` = 48 ticks [C]. Fire frames: 0xdc idle, 0xde when counter > 30 [C] (slot 319 FUN_004a4be0; `ThrowFire` / `Idle` labels).
- [C] Stomp: the base HammerBro slot 45 is a 3-byte stub in the demo, so the demo does not show the stomp path here; the 2019 HammerBrothers stomp (event 0x38) is the generic base rule, which also is not a counted stomp [I]. Heavy HP and stomp count: not recovered.
- [I] Body: the Sledge Bro hopper stays the Revival body. 2019 `SledgeBrothers` derives from `HammerBrothers` [C], so this matches the family, but the heavy class's own move code is not read.
- Revival: `game/objects/HeavyBrothers.h` (`throwsNow` 48-tick fire reload, `kStartCounter` 120, bullet ids), wired in `game/states/LevelViewerBatch1.cpp`. Test: `tests/batch1_objects_test.cpp` `heavyBro()`.
- [guess] Still guessed: Fire roll chance (the Sledge 1 in 60 roll is used), Boomerang and Ice reload, two stomps, the frames (Sledge 100-103).

**3031 Chargin' Chuck** (demo 2.1 `CharginChuck`, factory case 0xbd7 `_global.c` l.66811, size 0x168, vftable 00bcb774, ctor FUN_0049e940)
- [C] Factory fields: HP counter `+0x4a` = 75 and `+0x4b` = 75; `+0x40` = 2; `+0x158` (word 0x57) = 3, `+0x160` = 2, `+0x164` = 10.
- [C] Hit (event 0x48, FUN_0049ec10): the counter drops by 25, or 12 when the flag at `+0x7c` is set (that byte is 0 on a plain Chuck). Event 0x4b zeroes it. Event 0x4a (kill check) with attacker type 0x10 zeroes it too.
- [I] 75 / 25 = 3 hits, which matches the stomp count 3 kept in the Revival. Fire-type hits (attacker type 6) take the whole counter in one go [C] (the code path); the Revival does not model fire on Chuck yet [guess].
- [C] Run (FUN_0049f1c0 case 4): horizontal speed 1.75 (DAT_00c32674) [C]; 2.0 (DAT_00c326e0) when the flag at `+0x7d` is set [C]. Reversed by the facing flag (XOR -0.0). Revival now uses 1.75 (`ChargingChuck::kChargeSpeed`).
- [C] Jump (case 7): vy -4.0 (DAT_00c32b1c), or -2.0 (DAT_00c329f8) when the state is 3 and speed is 0 [C]. Not used by the Revival.
- [C] Charge check: FUN_0049f800 (`_global.c` l.112080) calls the Run / state chooser every tick and checks `% 0x1e` (30) for a state change; the Chuck's Clap (event 0x85) and Run strings are `ChargingChuckHit`, `ChargingChuckClap`, `ChargingChuckRun` [C].
- [guess] Throw interval 90 and Rugby Ball speed; the box 24 x 26. The throw code was not found in the read windows (the factory sets `+0x57..+0x59`; `FUN_0049e940`, `FUN_0049ec10`, `FUN_0049f800`, `FUN_0049fa30`, `FUN_0049f1c0` read; the throw is not in them).
- Revival: `game/objects/ExtendedEnemies.h` (`ChargingChuck`, `kChargeSpeed`, `kHitPoints`, `kHitDamage`), wired in `LevelViewerBatch3.cpp`. Test: `tests/batch3_objects_test.cpp` `chuckGroup()`.

**3068 Custom Enemy** (demo 2.1 `CustomEnemy` on `PixelArtMetaEnemy`, factory case 0xbfc `_global.c` l.67276)
- [C] RTTI vftables: `CustomEnemy` 00bcadc8 (384 code slots), `PixelArtMetaEnemy` 00bcff4c (385 slots). Found with the RTTI method above; the slot bodies are not named in the export and were not read.
- [guess] Nothing new is confirmed for the walker numbers. The Revival still runs walk, stomp (OnStomp), and the box from the template. Flyers (Behavior 3 / FlyStyle), lifts (TransformID), shells, fire / ice reactions, weapons and jumps remain open (Revival runs a walker for all of them).
- Revival: `game/objects/CustomEnemy.h` (`resolveCustomEnemy`), `ExtendedEnemies.h` (VariantEnemy walker), `LevelViewerBatch3.cpp`. Tests: `customEnemy()` in `tests/batch3_objects_test.cpp` (unchanged).

**3082 Dry Bowser** (demo 2.1 `DryBowser`, factory case 0xc0a `_global.c` l.67550, size 0x184, vftable 00bba104)
- [C] Present in the demo (not in 2019, which is why the 2019 notes said "absent"). Ctor FUN_00470620 is the Bowser base (type 0xbc0 set first, then 0xc0a); overrides: ctor slot 0 (FUN_00472a50), 5, 6, 62 (event handler FUN_00472aa0), 254, 319 (frame FUN_004731e0). 6 slots differ from Bowser.
- [C] Bullets: `+0x58` = 0xfb1, `+0x59` = 0xfb2. The classes `DryBowserFire` (`_global.c` l.50143) and `DryBowserBone` (l.50155) build them; which id maps to which is [guess] until the factory cases are read.
- [C] Collapse: event 0x4a in slot 62 runs FUN_00472c50 (1282 bytes, the bone burst) with the "BreakBlock" sound, after which the object is removed. Case 2 of the same handler zeroes the counter and sends death. The collapse trigger is event 0x4a [C].
- [C] The DryBowser ctor does not write the HP word, so it keeps the Bowser base value: demo base writes 100 to +0x4a (scale not reconciled); 2019 Bowser ctor writes 10000 (`Bowser.c` l.22, the `/10000` HP line) [C].
- [guess] Events outside slot 62's table (the `0x51 < param_2 - 7` branch) go to the base handler; the 0x48 (hit) branch was not read.
- [guess] Bone and fire timings, bone count, whether a stomp damages him, the bone and breath speeds. Revival keeps the Bowser class with hammers as bones and the 1700 fire (see `game/objects/Bosses.h` B5 note).
- Tests: none for Dry Bowser in E4 (no code constants changed).

**Confirmed in E4:** Chargin' Chuck run speed 1.75, HP counter 75 with 25 a hit (3 hits), factory fields; Heavy bros base class (HammerBro), counter 120, fire bullet 0xfa1 and 48-tick fire reload; Dry Bowser exists in the demo with id 0xc0a, base, bullets 0xfb1/0xfb2 and the collapse event 0x4a; Custom Enemy vftables located.

**Still guessed after E4:** Heavy HP and stomp count; Heavy Boomerang and Ice reloads; Chuck throw interval 90, Rugby Ball speed, box; Custom Enemy's flyer, lift, shell, weapon and reaction rules; Dry Bowser bone and breath timings and the stomp rule.

### E5 faithful: 3075 3084 3085 3076

Method (E5, Haiku): demo 2.1 only (no 2019 class for any of the four). Class vftables found with the E4 RTTI method: `.?AV<Class>@@` name, TypeDescriptor = name - 8, the CompleteObjectLocator that points at it, then the word after the COL is slot 0. Each class has two COLs: the offset-0 one (the primary vftable, used here; `vfunctionN` = slot N-1) and an offset-0xc one with 13 slots (secondary). Base = `EnemyObjectBase` primary vftable 00c15d68 (388 slots; set by the base ctor FUN_005a9ee0). Overrides were found by diffing slot by slot. Helper scripts are in the session scratchpad, not in the repo. Constants by `recovery/tools/read_consts.py demo f`.

Vftables [C]: Boulder 00bcbdd4 (COL 00c41888, 384 slots, factory case 0xc03 `_global.c` l.67422, size 0x160). RugbyBall 00bcc414 (COL 00c418f8, 388 slots, case 0xc04 l.67447, size 0x15c). Eerie 00bcf8a0 (COL 00c41cb4, 389 slots, case 0xc0d l.67605, size 0x2bc). JumpingPiranhaPlant 00bcf1d4 (COL 00c41c40, 386 slots, case 0xc0c l.67586, size 0x174; base is `PiranhaPlant` primary 00bb8ca4).

**3084 Jumping Piranha Plant** (`JumpingPiranhaPlant`)
- [C] Event handler (slot 61 = vf62) is FUN_004acd20 (796 bytes), replacing the PiranhaPlant event FUN_0046aac0. States 0x56 / 0x57 in mode 0 (`+0x5a` word 0x58 = 0) set the vertical speed (field +0x8c) to DAT_00c32b38 = -7.0 (int literal 0xC0E00000). Other states set +0x8c to 0.5 (DAT_00c325e4) and change state.
- [C] Event 0x33 sets +0x8c = -3.0 (literal 0xC0400000) and state 9; with the type-0x11 check and the distance from FUN_0046c800 under 16 it goes to state 0x4a instead.
- [C] Walk/draw overrides: slot 319 (vf320, FUN_004adb80, frames), slot 62 (vf63, FUN_004ad110), slot 66 (vf67, FUN_004ad320), slot 73 (vf74, FUN_004ad490, 395 bytes: a speed ramp using DAT_00c32598 0.125, DAT_00c32728 2.5, DAT_00c32b18 -3.5; role [I]), slot 76 (vf77, FUN_004ad620: a damped speed, DAT_00c329d0 -1.0). The gravity constant and the leap timer were not read in these.
- [guess] Gravity (Revival 0.15), the wait before a leap (120), and the peak (2.7 launch). The decomp launch is -7.0 with its own gravity, so kLeapSpeed is not replaced.
- Code: `game/objects/ExtendedEnemies.h` (VariantEnemy: new `kLeapLaunchDecomp = -7.0f` [C]). Test: `tests/batch3_objects_test.cpp` variants(), check "E5 Jumping Piranha: decomp launch speed -7.0".

**3075 Boulder** (`Boulder`)
- [C] Factory fields: +0x38 = 4 (`[0xe]`), +0x56 = 1 byte, sprite frames 7 / 8 / 0xfb / 1 (`[0x17]` +4..+0x10). Overrides vs EnemyObjectBase: slots 0-2, 6, 10, 47, 55 (frame FUN_004a36a0, `timer % 14 < 7`), 58 (draw FUN_004a37e0, not motion), 61-62, 65, 68, 70, 76, 118, 156, 248-277, 319 (frame), 321, 332, 344.
- [C] Slot 44 (the stomp / event 0x38 slot) is NOT overridden, so a stomp uses the EnemyObjectBase rule (100 points, "Pressed", vy -3.0, state 0x3a; see E3). [I] So the B9 guess "a stomp does nothing" is contradicted at the vtable level. Not changed in the C++ (needs the roll state checked first).
- [guess] Roll speed (Revival 1.5), lifetime 480. Candidate tick: slot 76 = FUN_004a2c00 (599 bytes). It reads +0x6c / +0x74, calls the velocity setter (0x138) with 0.75 / 1.0 / 0.5 and vy 4.0 (0x40800000) by the stage value, and is a walker routine; not confirmed as the roll.

**3076 Rugby Ball** (`RugbyBall`)
- [C] Overrides are the same family as Boulder (slots 0-2, 6, 10, 47, 55, 58 draw FUN_004a46d0, 61, 66, 68, 76, 118, 156, 250, 254, 262, 319, 321, 332, 344). Slot 44 is not overridden, so the base stomp applies [I].
- [C] Slot 76 = FUN_004a4150 (429 bytes): DAT_00c325e4 0.5, DAT_00c327b8 4.0, the same velocity-setter pattern as Boulder's slot 76.
- [guess] Speed 2.5 / -2.0, gravity, bounce, lifetime 240, the 12 px throw height. The Chuck throw code is not read; the throw interval (90) is in the Chuck group, not confirmed.

**3085 Eerie** (demo 2.1 `Eerie`)
- [C] Overrides vs EnemyObjectBase: slot 45 (vf46, FUN_004ae760, 196 bytes) is NOT the glide. It steps the int at +0x2b8 toward 20, 30 or 40 (DAT_00c32590 = 0.1, DAT_00c328e8 threshold) [I: a wing / frame selector]. Other overrides: slots 0-2, 6, 40-41, 47-48, 55, 58 (draw), 61-62, 65-66, 68, 70, 73, 76, 79-80, 114, 149, 153, 156, 164, 184-189, 221, 230-231, 246-257, 260, 262, 266-277, 283-287, 319-320, 323, 332, 334, 344, 354, 373.
- [I] FUN_004b4670 (259 bytes, 0.75 / 1.0 / vy 4.0) and FUN_004b4780 (353 bytes) are walker-style velocity routines by their contents; they were read and do not show a sine, so they are not used as the Eerie glide.
- [guess] The sine glide (1 px a tick, +-16 px, period 0.08 rad), and the touch rule. The per-tick function was not located in these reads.

**Confirmed in E5:** Jumping Piranha launch speed -7.0 (state 0x56 / 0x57 mode 0, FUN_004acd20) and the event 0x33 drop -3.0; the four vftables and their override lists; Boulder does not override the stomp slot.

**Still guessed after E5:** Boulder roll speed, lifetime and stomp outcome; Rugby Ball speed, gravity, bounce and lifetime; Eerie sine amplitude, period, speed and touch rule (per-tick not found); Jumping Piranha gravity, leap timer and peak.

### E6 faithful: 3080 3077 3079

Method (E6): the same MSVC RTTI vtable lookup as E4/E5, in a helper script in the session scratchpad (`vt.py`, not in the repo): the `.?AV<Class>@@` name, TypeDescriptor = name - 8, the COL that points at it (offset 0 = primary), then the words after the COL are the slots (slot 0 = Ghidra `vfunction1`). Diffed against `HammerBro` to find overrides. Constants by `recovery/tools/read_consts.py demo f`. Vtables [C]: Pokey 00bce494 (primary, 383 slots, COL offset 0; the secondary COL at offset 0xc has 13 slots); HeavyBoomerangBro 00bcca64 (395); HeavyIceBro 00bcd73c (391); HammerBro primary (393) is the base.

**3080 Pokey** (`Pokey`, factory case 0xc08, ctor FUN_004a5300, size 0x1bc, sprite `E_Pokey` [C])
- [confirmed] Length (segment count) is word +0x1a4 (index 0x69). The ctor writes 5; the "Length" loader FUN_004a51e0 overwrites it when the level has the key. Default 5, not 4 (Revival: `PokeyEnemy::kDefaultSegments`, spawn in `LevelViewerBatch3.cpp`).
- [confirmed] Cap: word +0x6a (index 0x6a) = 25. The death/rebuild routine FUN_004a7360 clamps Length to min(25, Length) (`kMaxSegments`).
- [confirmed] Segment step: FUN_004a7360 moves the head up by (count - 1) * 16 * [+0x3e] (DAT_00c32834 = 16.0). Draw FUN_004a61f0 draws Length segments, the top one with the "BodyBottom" frame, the rest with "Body" (frame ids not mapped).
- [confirmed] Hit routing (event 0x48, FUN_004a6530): attacker type 3 and type 6 run the virtual at slot 228 (FUN_00568880, which only clears the Winged flag +0x7d) and then FUN_004a7f40, which sends event 0xf4 to the children and then event 0x4a (death). Type 4 (Yoshi) is immune (`YoshiStompImmune`).
- [confirmed] Unlabelled ctor fields +0x6b = 12.0, +0x6c = 1.5, +0x6d = 5.0, +0x6e = 5.0. Their meaning (sway, walk, box) is not recovered.
- [guess] Which segment a stomp removes. The decomp sends both a stomp and a fire hit through the same kill path (FUN_004a7f40), which conflicts with "a stomp removes the top segment" in the Revival; the Revival rule stays until the segment-removal code (inside FUN_004a7360 / FUN_004a7f40) is read. Sway (sin 0.05 x 0.3), box, and frames (Walk 21/22) [guess].
- Not recovered: the walk or sway speed; the box size.

**3077 Heavy Boomerang Bro** (`HeavyBoomerangBro`, 0xc05; vtable 00bcca64) and **3079 Heavy Ice Bro** (`HeavyIceBro`, 0xc07; vtable 00bcd73c)
- [confirmed] Neither overrides the throw gate. Slot 386 is the HammerBro base FUN_005aee50 for both, and Fire is the only one of the three that overrides it (slot 386 = FUN_004848c0). The base gate fires when the counter is 0 and the roll (slot 385) passes, then calls slot 387 (the throw body). The counter then counts up; 0x10 (16) releases the held object, and 0x30 (48) resets it to 0. So the cycle is 48 ticks [confirmed: the 0x30 reset; the tick alignment is inferred]. Revival: `HeavyBrothers::kBaseReload = 48`, `throwsNow` gates Boomerang and Ice the same as Fire.
- [confirmed] Boomerang throw body is the base FUN_005af020 (slot 387, not overridden) with bullet id +0x58 = 0xfa9 (4009) passed to FUN_0058d510.
- [confirmed] Ice throw body is FUN_0049a110 (slot 387 override, 880 bytes) with bullet id +0x58 = 0xfab (4011).
- [confirmed] Throw origin helpers (slot 388): Boomerang FUN_004a4b60 puts the hand at x = (+/-9) * facing + x, y = y - h * 25 (DAT_00c3284c = 25.0); Ice FUN_004a5160 puts it at x = (+/-10) * facing + x, y = y - h * 28 (DAT_00c32870 = 28.0).
- [guess] Throw velocities: the throw bodies hold no float constants; the speed is set by the projectile classes (not read).
- [guess] HP and stomp count. Slot 44 (the base stomp) is a stub in the demo (E4), so the base stomp path is not shown; 2 stomps kept. Frames: the Sledge Bro 100-103 stand-in is kept; `E_HeavyBoomerangBros` / `E_HeavyIceBros` frames not mapped.
- Revival: `game/objects/HeavyBrothers.h` (`kBaseReload`, `throwsNow` for all three kinds), `game/states/LevelViewerBatch1.cpp` (unchanged wiring). Tests: `tests/batch1_objects_test.cpp` `heavyBro()` (boomerang and ice every 48 ticks over 97 calls, 3 throws each).

**Confirmed in E6:** Pokey default Length 5 and cap 25 (+0x6a), 16 px segment step, the hit routing (types 3 and 6 to the kill path, type 4 immune); Heavy Boomerang and Ice reload 48 through the base gate, bullet ids 0xfa9 / 0xfab, throw bodies and hand offsets.

**Still guessed after E6:** Pokey: which segment a stomp removes, sway, box, frames. Heavy Boomerang and Ice: HP and stomp count, throw speeds, frames.

### C1 custom enemy template and custom theme formats (2026-11-24)
Lookup for the Custom Enemy editor and the theme editor (Haiku pass, Demo 2.1). Full notes: side-session-notes `custom_editors_lookup.md`.

**CustomEnemyTemplate**
- [C] Level JSON: top-level `CustomEnemyTemplate` (list, matched by `ID`) and top-level `Texture` (pictures). 3068 objects sit in `Enemy`, top-level or under `SubStage[i].Enemy` (Shell Whacker, Liftyard, BONUS). 23 templates / 103 objects in the demo levels.
- [C] Property table `_global.c` l.110270-110440 (key -> struct offset): BehaviorPreset 0x14c, Behavior 0x150, HitBoxWidth 0x154, HitBoxHeight 0x158, AIUpdateFrequency 0x15c, CanPlayerStandOn 0x164, CanHurtPlayer 0x165, ShowHPBar 0x178, AbleToFlip 0x179, WingPosition 0x17c, PixelArtID-Walk 0x180, -Jump 0x194, -Throw 0x1a8, RollingStyle 0x1bc, RollingSpeed 0x1c0, WalkSpeed 0x1c8, WalkStyle 0x1cc, JumpStyle 0x1d0, JumpSpeed 0x1d4, FlyStyle 0x1d8, FlyAngle 0x1dc, FlySpeed 0x1e0, FlyDistance 0x1f4, SwimStyle 0x208, Weapon 0x20c, WeaponInterval 0x210, WeaponChance 0x214, CanBeEaten 0x218, CanInteractWithEnemies 0x219, OnStomp 0x21c, OnHitSpinJump 0x220, OnHitFireBall 0x22c, OnHitIceBall 0x230, OnHitBoomerang 0x234, OnHitShell 0x238, OnHitObject 0x23c, OnDie 0x240, TransformKeepPowerUp 0x244, TransformCondition 0x248, TransformConditionValue 0x24c, TransformDelay 0x250, TransformID 0x254, PixelArtDelay 0x2b8, PixelArtID 0x2c0, TemplateID 0x2fc, Winged +0x7d, PowerUp +0x7c. Also in the table, unused by demo levels: Brightness, FlyWaveFrequency, FlyWaveAmount.
- [C] No `Gravity`, `HP`-sound or any `Sound` key exists for custom enemies. `HP` appears once (100). JumpSpeed literal 3.0 (l.6063) [C literal, I as default].
- Option lists (strings [C] from Mario.exe .rdata pointer tables 0xc9c808..0xc9c978; index order [I] from pointer order, fits the observed values):
  - BehaviorPreset: Custom, Undefined, Goomba, Goombrat, Hammer Bro, Bullet Bill, Nipper Plant, SkipSquek, Spike SkipSquek.
  - Behavior: Static, Stand, Walk, Fly. WalkStyle: Stupid, No fall, Chase player, Chase player (Smooth).
  - JumpStyle: None, Goomba, Koopa, Goomba (Winged), Koopa (Winged), Bowser Jr., HammerBro. SwimStyle: None, Walk, CheepCheep, Red CheepCheep, Blooper.
  - FlyStyle: None, Straight, Wave, Chase (Smooth)(Horz), Chase (Rough), Chase (Smooth), Chase (HomingBill), Patrol, Chase (HomingBill-Rolling).
  - WingPosition: None, Single, Double. RollingStyle: Never, On ground (constant), On ground (dynamic), Air + fixed on ground, Always.
  - Weapon: None, Hammer, FireBall, IceBall, Bobomb, Shell, FlyingFireBall.
  - OnStomp / OnHitSpinJump: None, Hurt attacker, Paralyzed, Squashed, Damaged, Die w/ smoke, Flip over.
  - OnHitFireBall / Boomerang / Shell / Object: Damaged, Pushed, Paralyzed, Immune. OnHitIceBall: Frozen, Evaporate, Immune. OnDie: Normal, Smoke, Bobomb.
  - TransformCondition: None, After certain HP, After certain frame, Nearer than pixel, Farther than pixel, Face each other, Look away.
- [C] Editor strings (MarioMapEditor.exe): "Manage CustomEnemy Template v0.1", "Save this CustomEnemy as template", "Select CustomEnemy template to use", "Template ID", "Load properties from template"; sections Base, Appearance, Attack, Interaction, Transformation.
- [guess] Runtime numbers (fly/roll defaults, wave shape, chase gains, damage per hit) are not read; the Revival's are labelled in `game/objects/CustomEnemy.h`.

**Custom game themes**
- [C] A theme is a `ThemeDefinition` entry (Name, DisplayName, BgColor (name into BgColorDefinition), Background (BgObjectSet), Layers (BgLayerDefinition names), Environment, BGM, <Prefix>Sprite) inside a style's `Resources/GameThemes/<Style>/ThemeSettings.sfmb_theme` `GameThemeDefinitions` (same bJson container as .sfmb_map; loader l.330280). BgLayerDefinition keys: Name, ScrollRatio, ScrollRatioY, UseSameScrollRatioForXY, AutoScrollH, AutoScrollV, FixedTo.
- [C] A level only references a theme (`GameTheme` style, `Theme` name; rare `ThemeSet`, `CustomThemeName`, `BackgroundColor`, `Gravity`). `GameThemeUUID` is read (l.25266, 276992, 301824) but no demo level has it. No level embeds a theme, so the original has no way to carry one in a level code.
- [C] Physics per style only (`PhysicsMode` in ThemeSettings); lighting has no theme key (`GradationLightInDarkStage` style flag, Environment on the theme).
- Revival (ours, labelled): a level may carry `MVR_CustomTheme` (ThemeDefinition keys + its own BgLayerDefinition list + tile overrides + physics / lighting), so it travels with the level code; the original ignores the key and shows the `Theme` it names.

### Beta5 lifts (6003 Lift, types 0-14; 6010 Sky Lift)

Sources: `recovery/export/Mario2019/decomp/Bridge.c` (v5.22, vf110 switch on type-1, cases 0-8 = types 1-9), `recovery/export/Mario78/decomp/Bridge.c` (v7.8, vfunction119 switch on the type itself, cases 1-10), `GameObjectBase.c` in both (vfunction70 / 214 / 219), editor names `game/editor/Editor.cpp` (kBridgeTypes, 0-14). No decomp export has types 11-14.

- Type names, editor list, indices 0-14 [C] (Editor.cpp kBridgeTypes): 0 Static, 1 CycleUp, 2 CycleDown, 3 Down->Up, 4 Right->Left, 5 Up->Down, 6 Left->Right, 7 Balanced (Left), 8 Balanced (Right), 9 Fall (stand on), 10 Fall (after once), 11 D->U (after once), 12 R->L (after once), 13 U->D (after once), 14 L->R (after once).
- Type 9 "Fall (stand on)" [C, both builds]: riders > 0 and the Mario flag at Mario object +0x60 clear: v5.22 sets speed 2.0 px per tick (DAT_007899f8 = 2.0 [C]); flag set: `vfunction62(0.1, 3.0)` = accelerate 0.1 px per tick to a 3.0 px per tick cap [C]. v7.8: flag path gives 2.0, else `vfunction70(0.1, 3.0)`. No riders: speed 0 (stops) [C]. Our Lift.h implements only the 2 px branch. Meaning of the flag [unknown].
- Type 10 "Fall (after once)" [C, v7.8 case 10]: no riders and speed 0 = do nothing; otherwise `vfunction70(0.1, 3.0)`, so once something has stood on it, it accelerates to 3.0 and keeps falling after the rider leaves. Same Mario-flag branch as type 9 [C]. Not in the v5.22 switch (stops at type 9), so it is a later addition [I]. Implemented (Lift.h case 10).
- Types 11-14 (D->U, R->L, U->D, L->R, all "after once"): no decomp, no constants, the switch ends at 10 in v7.8 [C]. Direction from the names only [guess]. Implemented as: still until ridden, then 1 px per tick up / left / down / right, forever [guess]. Speed 1.0 is a guess.
- Speed of vfunction70 accel: 0.1 and cap 3.0 are literal arguments in the decompiled calls [C]. `FUN_00469770()` is a frame-time factor [unknown].
- Rider list [C]: each Bridge keeps a list of riders at +0xf4 (v5.22, iterated in case 8) or +0xfc..+0x100 (v7.8). `Bridge::vfunction219` (v7.8 @0044f4b0) adds an object to the list when the object's virtual test (vtable +0x358) returns true, no duplicates. Which classes return true [unknown]. When the platform ends (v5.22 case 8, offset_0x28 <= 0) it sends message 1000 to each rider and clears the list [I].
- Per-tick carry of riders: the code that moves riders with the deck was NOT located in Bridge.c (v5.22 vf42 is the draw function; v5.22 vf36 not checked) [unknown]. Lift.h says vf36 carries riders; that claim is not verified here.
- Our carry (game/objects/Lift.h claimRiders / carryRiders, game/states/LevelViewerPlatforms.cpp updatePlatforms): an Enemy (walking, shell or sliding shell, not Piranha / Bullet Bill) or an Item (state Active) whose feet are 2 px above to 6 px below the deck top and whose x overlaps the deck rides it; it moves by the deck's dx and its feet go on the new top. Rider count includes them [guess: built from the rider list above, the band is ours].

### Climbing a vine (6019, Beanstalk 2017)
- [C] Demo 2.1 climb state is 0x24 (holding still, `FUN_005e4a60`) / 0x25 (moving, `FUN_005e4cb0` "OnClimbMove"); entry in `FUN_005d2b50` case 0x24: vx = vy = 0. Up held: vy -1.0. Down held: vy 2.0 (`DAT_00c326e0`), or 1.125 (`DAT_00c32640`) with the style's UseClimbBackForVine (theme +0x18a, `FUN_005e7760`).
- [C] Jump pressed (`+0x94(4)`) on the vine: state 7, the plain jump, from vx 0. Ours was a 1.5 / -3.5 hop with a direction held until 2.0, which made gaps between vines too wide.
- [C] Grab (`FUN_005e1e20`, types 0x1783 / 0x7e1): Up held while touching it, not in state 3 or 0x30, nothing carried, no vehicle. In stages of kind 1/1 (+0x15c: 0x30 and 0x48 both 1) touching it while moving toward it is enough, but not in the first 24 ticks of a jump.
- [I] Ours: he snaps to the centre line, and cannot take hold again for 12 ticks after letting go.

### Our extra keys in 3068 templates and levels (2.0; the original ignores them)
- `MVR_Glow` (template): light radius in px in dark stages. `MVR_Blast` (template): as it appears it flips the ON/OFF blocks and hits the creatures around it like an explosion; Mario is not hurt.
- `MVRKeyCoinsAllAreas` (level): the key coins of all areas count together, one key for the last one.
- Theme add-on `GradationLightInDarkStage`: soft light rings in dark stages. Silhouette stages: pipes are drawn black too.

### Tracks (6049, ours, 2.0)
- "Track" is only a name in the original [C: no class in any decompile, 0 uses in 537 levels]; the design is ours. Rules, saved keys and
  numbers: header of `game/objects/TrackRail.h`. Editor: `game/editor/EditorTracks.cpp`. Drawing: `LevelViewer::drawTracks`.
- Palette tiles 6105 Track Curve, 6106 Track Circle, 6107 Track Stop are saved as 6049 with `Shape` 1 / 2 / 3.
- Riders: a Static Lift (6003, BridgeType 0) and the Grinders (3048, 3027), within 12 px of a track. Keys `MVRTrackSpeed`, `MVRTrackBack`, `MVRTrackWait`.
- Super Mario World's line guides are 1 px black lines [C: GFX file 16 of the ROM]; its speeds were not read: ours are placed by eye.
- Tests: `tests/track_test.cpp`. Demo level: `tools/make_track_demo.py`.
