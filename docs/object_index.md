# Object index: todo and partial objects

Lookup index for the object batches. One entry per palette type id that is todo or partial in `site/data/objects.js`
(regenerate with `python -I site/tools/gen_objects.py`). Ordered by levels (how many levels use the object), highest first, grouped by category.

Sources, in order of preference: **MarioDemo21** (Demo 2.1, base engine, mostly unnamed classes), **Mario2019** (v5.22, RTTI names,
factory tables in `recovery/export/Mario2019/factory_map.json`), **Mario78** (v7.8, RTTI names, same class set; no factory ids yet).
Factory addresses: enemy `0049fae0`, item `004a23c0`, map object `00541af0`, event `004a0e30` (2019).
Demo addresses: enemy `00461130`, item `004b8b60`, map `00511360`, event `004cdfc0`.

Labels: **[C]** read from the factory table in the decomp. **[I]** inferred from a name match or a factory entry for a different name.
"not found" means the class was not in any factory table or RTTI list; the entry says where it was looked for.

Not yet extracted for any entry (do at batch time with `multiverse-add-object` and `read_consts.py`): constants, sprite sheet and frames,
sound names, linked objects, and named update/draw/collision functions (the decomp leaves them as `vfunctionN`; map N to the vtable at batch time).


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

### 1027 Solid · levels 13 · todo
- Class: not found. Looked at: MapObject factory `00541af0` map (2019), demo factory map, name match in 2019 and 78 classes.tsv
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: not found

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
