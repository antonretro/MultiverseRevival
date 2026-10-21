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

### 1021 Semi Solid · levels 355 · todo
- Class [C]: `MapObjectSemiSolid` (2019 yes, 78 yes, demo base / unnamed)
- Factory: MapObject factory `00541af0` (2019); ctor 2019 005f6450, 78 006a4b50; vftable 2019 007e96ec
- Virtual slots 2019 (first 6, unnamed vfunction): 005f6530, 005f6560, 005f68d0, 005f69c0, 005f6670, 005f68e0
- Editor/property strings: ['MapObject', 'SubType', 'Width']
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: [C]
- Second pass: 9 virtual bodies of 16+ bytes; role names are not in the decomp, so the largest are listed as candidates [I]
  - vfunction4 @005f69c0 size 323: no literals
  - vfunction9 @005f6b50 size 263: ints 14, 15 [C]
  - vfunction2 @005f6560 size 262: float 00883a78=-0.002943414729088545 [C]; ints 4294967295 [C]; strings SubType, Width
  - vfunction6 @005f6670 size 225: no literals
- Sprite / sound literals in bodies (L"..."): none

### 6003 Lift · levels 268 · todo
- Class [C]: `Bridge` (2019 yes, 78 yes, demo base / unnamed)
- Factory: Event factory `004a0e30` (2019); ctor 2019 005918d0, 78 not named; vftable 2019 007cfd2c
- Virtual slots 2019 (first 6, unnamed vfunction): 00591a40, 00591b50, 00591f70, 00593280, 005922f0, 005932d0
- Editor/property strings: ['AnchorHeight', 'BridgeType', 'Design', 'IsShortSize', 'Length', 'MoveDistance', 'MoveDuration']
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: [C]
- Second pass: 15 virtual bodies of 16+ bytes; role names are not in the decomp, so the largest are listed as candidates [I]
  - vfunction42 @00593620 size 1825: float 00785d2c=1.0, 0078f8a0=8.0, 0079027c=16.0, 00790e90=4.0, 00883a78=-0.002943414729088545 [C]; ints 4294967295 [C]; strings Design
  - vfunction36 @005922f0 size 1522: float 00785d28=0.0, 0078f89c=0.10000000149011612, 007c2928=0.8999999761581421, 00883a78=-0.002943414729088545 [C]; ints 4294967295 [C]
  - vfunction110 @005929f0 size 915: float 00785d2c=1.0, 007899f8=2.0, 00789a10=-0.0, 0078f89c=0.10000000149011612, 00790278=3.0, 00883a78=-0.002943414729088545 [C]
  - vfunction170 @00592020 size 705: float 00883a78=-0.002943414729088545 [C]; ints 4294967295 [C]
- Sprite / sound literals in bodies (L"..."): none

### 1016 River Bridge · levels 238 · todo
- Class [C]: `MapObjectRiverBridge` (2019 yes, 78 yes, demo base / unnamed)
- Factory: MapObject factory `00541af0` (2019); ctor 2019 005f4760, 78 006a2ce0; vftable 2019 007e92d0
- Virtual slots 2019 (first 6, unnamed vfunction): 005f4830, 005f4860, 005f49d0, 005f4a50, 005f4c00, 005f4950
- Editor/property strings: ['MapObject', 'Width']
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: [C]
- Second pass: 10 virtual bodies of 16+ bytes; role names are not in the decomp, so the largest are listed as candidates [I]
  - vfunction4 @005f4a50 size 432: ints 32, 33, 34, 48, 49, 50 [C]
  - vfunction9 @005f4c20 size 279: ints 15, 32, 33, 34, 48, 49, 50 [C]
  - vfunction2 @005f4860 size 233: float 00883a78=-0.002943414729088545 [C]; ints 4294967295 [C]; strings Width
  - ? @005f4760 size 169: ints 1016, 4294967295 [C]; linked ids 1016; strings MapObject
- Sprite / sound literals in bodies (L"..."): none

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

### 6010 Sky Lift · levels 16 · todo
- Class [C]: `SkyBridge` (2019 yes, 78 yes, demo base / unnamed)
- Factory: Event factory `004a0e30` (2019); ctor 2019 00597c20, 78 not named; vftable 2019 007d1bf4
- Virtual slots 2019 (first 6, unnamed vfunction): 00597d10, 00597d50, 00597e40, 00598490, 00597e90, 005984d0
- Editor/property strings: ['Design', 'Length']
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: [C]
- Second pass: 10 virtual bodies of 16+ bytes; role names are not in the decomp, so the largest are listed as candidates [I]
  - vfunction36 @00597e90 size 1401: float 00785d28=0.0, 007899f8=2.0, 00883a78=-0.002943414729088545 [C]; ints 4294967295 [C]
  - vfunction42 @00598500 size 356: float 00785d2c=1.0, 00883a78=-0.002943414729088545 [C]; ints 4294967295 [C]; strings Design
  - vfunction2 @00597d50 size 235: float 00883a78=-0.002943414729088545 [C]; ints 4294967295 [C]; strings Length
  - vfunction49 @00598410 size 117: float 00785d2c=1.0 [C]
- Sprite / sound literals in bodies (L"..."): none

### 1027 Solid · levels 13 · todo
- Class: not found. Looked at: MapObject factory `00541af0` map (2019), demo factory map, name match in 2019 and 78 classes.tsv
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: not found
- Fourth pass: Found: class `MapObjectSolid`, demo map-object factory FUN_00511360 (_global.c l.196916). [C] Demo only; 2019/7.8 have no MapObjectSolid.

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

### 2024 KeyCoin · levels 42 · todo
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

### 2028 Clock · levels 33 · todo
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

### 2025 Key · levels 27 · todo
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

## Systems

Same format as the object entries. Each line gives the decomp location of the string or code that owns the job; numbers are only listed where they were read. Anything not read is marked "not extracted", so the next batch knows it still needs a pass.

### Player hitbox and size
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

### Not found
- `L"PoisonWater"`, `Hitbox`, `Riding`, `SubStage`: no string literal in any build; the matching behaviour (poison water is MapObjectPoisonWater, the riding is in the vehicle classes) is covered in the object entries.
