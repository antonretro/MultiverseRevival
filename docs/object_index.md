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
Not extracted: sprite sheet and frame names (no literal names in the class files), sound effect names, and Demo 2.1 / v7.8 constants.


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

## Items

### 2109 Ice Flower or Mushroom · levels 45 · partial
- Class: not found. Looked at: Item factory `004a23c0` map (2019), demo factory map, name match in 2019 and 78 classes.tsv
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: not found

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

### 2101 Super Leaf or Murhroom · levels 37 · partial
- Class: not found. Looked at: Item factory `004a23c0` map (2019), demo factory map, name match in 2019 and 78 classes.tsv
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: not found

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

### 6041 Light Block · levels 27 · todo
- Class [C]: `LightBlock` (2019 yes, 78 yes, demo base / unnamed)
- Factory: Event factory `004a0e30` (2019); ctor 2019 005ab4b0, 78 not named; vftable 2019 007d9a28
- Virtual slots 2019 (first 6, unnamed vfunction): 005ab5e0, 005ab9d0, 005ac350, 005ac380, 005abb30, 005ac660
- Editor/property strings: ['%s Hits %s(0x%08x)\\n', 'LightingCycle', 'SubType']
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: [C]

### 6020 P-Switch · levels 24 · todo
- Class [C]: `PSwitch` (2019 yes, 78 yes, demo base / unnamed)
- Factory: Event factory `004a0e30` (2019); ctor 2019 0059dc30, 78 not named; vftable 2019 007d414c
- Virtual slots 2019 (first 6, unnamed vfunction): 0059e650, 0059e310, 0059e6c0, 0059de90, 0059e380, 0059e4d0
- Editor/property strings: ['Cannon']
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: [C]

### 2104 Propeller shroom or Mushroom · levels 20 · partial
- Class: not found. Looked at: Item factory `004a23c0` map (2019), demo factory map, name match in 2019 and 78 classes.tsv
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: not found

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

### 2108 Penguin Suit or Mushroom · levels 14 · partial
- Class: not found. Looked at: Item factory `004a23c0` map (2019), demo factory map, name match in 2019 and 78 classes.tsv
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: not found

### 2022 Super Leaf · levels 13 · partial
- Class [C]: `FireFlower` (2019 yes, 78 yes, demo base / unnamed)
- Factory: Item factory `004a23c0` (2019); ctor 2019 005557f0, 78 0059bc00; vftable 2019 007bd6a8
- Virtual slots 2019 (first 6, unnamed vfunction): 00555910, 00555950, 005558b0
- Editor/property strings: []
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: [C]

### 2027 Propeller shroom · levels 10 · partial
- Class [C]: `FireFlower` (2019 yes, 78 yes, demo base / unnamed)
- Factory: Item factory `004a23c0` (2019); ctor 2019 005557f0, 78 0059bc00; vftable 2019 007bd6a8
- Virtual slots 2019 (first 6, unnamed vfunction): 00555910, 00555950, 005558b0
- Editor/property strings: []
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: [C]

### 2033 Ice Flower · levels 10 · partial
- Class [C]: `FireFlower` (2019 yes, 78 yes, demo base / unnamed)
- Factory: Item factory `004a23c0` (2019); ctor 2019 005557f0, 78 0059bc00; vftable 2019 007bd6a8
- Virtual slots 2019 (first 6, unnamed vfunction): 00555910, 00555950, 005558b0
- Editor/property strings: []
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: [C]

### 2018 Mega shroom · levels 10 · todo
- Class [C]: `GiantMushroom` (2019 yes, 78 yes, demo base / unnamed)
- Factory: Item factory `004a23c0` (2019); ctor 2019 005567f0, 78 0059d6d0; vftable 2019 007be674
- Virtual slots 2019 (first 6, unnamed vfunction): 00557030, 00557340, 00556f10, 00556fb0, 00556eb0, 00556b30
- Editor/property strings: ['%f -> %f\\n', 'ItemPop']
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: [C]

### 2021 Blue Shell · levels 7 · partial
- Class [C]: `FireFlower` (2019 yes, 78 yes, demo base / unnamed)
- Factory: Item factory `004a23c0` (2019); ctor 2019 005557f0, 78 0059bc00; vftable 2019 007bd6a8
- Virtual slots 2019 (first 6, unnamed vfunction): 00555910, 00555950, 005558b0
- Editor/property strings: []
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: [C]

### 2030 Hammer Suit · levels 5 · partial
- Class [C]: `FireFlower` (2019 yes, 78 yes, demo base / unnamed)
- Factory: Item factory `004a23c0` (2019); ctor 2019 005557f0, 78 0059bc00; vftable 2019 007bd6a8
- Virtual slots 2019 (first 6, unnamed vfunction): 00555910, 00555950, 005558b0
- Editor/property strings: []
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: [C]

### 2106 Hammer Suit or Mushroom · levels 5 · partial
- Class: not found. Looked at: Item factory `004a23c0` map (2019), demo factory map, name match in 2019 and 78 classes.tsv
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: not found

### 2032 Penguin Suit · levels 5 · partial
- Class [C]: `FireFlower` (2019 yes, 78 yes, demo base / unnamed)
- Factory: Item factory `004a23c0` (2019); ctor 2019 005557f0, 78 0059bc00; vftable 2019 007bd6a8
- Virtual slots 2019 (first 6, unnamed vfunction): 00555910, 00555950, 005558b0
- Editor/property strings: []
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: [C]

### 2102 Blue Shell or Mushroom · levels 3 · partial
- Class: not found. Looked at: Item factory `004a23c0` map (2019), demo factory map, name match in 2019 and 78 classes.tsv
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: not found

### 2026 Weird shroom · levels 3 · partial
- Class [C]: `FireFlower` (2019 yes, 78 yes, demo base / unnamed)
- Factory: Item factory `004a23c0` (2019); ctor 2019 005557f0, 78 0059bc00; vftable 2019 007bd6a8
- Virtual slots 2019 (first 6, unnamed vfunction): 00555910, 00555950, 005558b0
- Editor/property strings: []
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: [C]

### 2110 Cloud Flower or Mushroom · levels 2 · partial
- Class: not found. Looked at: Item factory `004a23c0` map (2019), demo factory map, name match in 2019 and 78 classes.tsv
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: not found

### 2042 Boomerang Flower · levels 2 · partial
- Class: not found. Looked at: Item factory `004a23c0` map (2019), demo factory map, name match in 2019 and 78 classes.tsv
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: not found

### 6047 Red Pow Block · levels 2 · todo
- Class: not found. Looked at: Event factory `004a0e30` map (2019), demo factory map, name match in 2019 and 78 classes.tsv
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: not found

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

### 2029 Frog Suit · levels 1 · partial
- Class [C]: `FireFlower` (2019 yes, 78 yes, demo base / unnamed)
- Factory: Item factory `004a23c0` (2019); ctor 2019 005557f0, 78 0059bc00; vftable 2019 007bd6a8
- Virtual slots 2019 (first 6, unnamed vfunction): 00555910, 00555950, 005558b0
- Editor/property strings: []
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: [C]

### 2107 Tanooki Suit or Mushroom · levels 1 · partial
- Class: not found. Looked at: Item factory `004a23c0` map (2019), demo factory map, name match in 2019 and 78 classes.tsv
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: not found

### 2111 Boomerang Flower or Mushroom · levels 1 · partial
- Class: not found. Looked at: Item factory `004a23c0` map (2019), demo factory map, name match in 2019 and 78 classes.tsv
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: not found

### 2103 Weird shroom or Mushroom · levels 1 · partial
- Class: not found. Looked at: Item factory `004a23c0` map (2019), demo factory map, name match in 2019 and 78 classes.tsv
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: not found

### 2112 Bubble Flower or Mushroom · levels 1 · partial
- Class: not found. Looked at: Item factory `004a23c0` map (2019), demo factory map, name match in 2019 and 78 classes.tsv
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: not found

### 2105 Frog Suit or Mushroom · levels 0 · partial
- Class: not found. Looked at: Item factory `004a23c0` map (2019), demo factory map, name match in 2019 and 78 classes.tsv
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: not found

### 2031 Tanooki Suit · levels 0 · partial
- Class [C]: `FireFlower` (2019 yes, 78 yes, demo base / unnamed)
- Factory: Item factory `004a23c0` (2019); ctor 2019 005557f0, 78 0059bc00; vftable 2019 007bd6a8
- Virtual slots 2019 (first 6, unnamed vfunction): 00555910, 00555950, 005558b0
- Editor/property strings: []
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: [C]

### 2034 Cloud Flower · levels 0 · partial
- Class [C]: `FireFlower` (2019 yes, 78 yes, demo base / unnamed)
- Factory: Item factory `004a23c0` (2019); ctor 2019 005557f0, 78 0059bc00; vftable 2019 007bd6a8
- Virtual slots 2019 (first 6, unnamed vfunction): 00555910, 00555950, 005558b0
- Editor/property strings: []
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: [C]

### 2052 Bubble Flower · levels 0 · partial
- Class: not found. Looked at: Item factory `004a23c0` map (2019), demo factory map, name match in 2019 and 78 classes.tsv
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: not found

### 6048 Yellow Pow Block · levels 0 · todo
- Class: not found. Looked at: Event factory `004a0e30` map (2019), demo factory map, name match in 2019 and 78 classes.tsv
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: not found

### 80 P Block · levels 0 · todo
- Class: not found. Looked at: unknown `?` map (2019), demo factory map, name match in 2019 and 78 classes.tsv
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: not found

### 81 P Block (Inactive) · levels 0 · todo
- Class: not found. Looked at: unknown `?` map (2019), demo factory map, name match in 2019 and 78 classes.tsv
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: not found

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

### 3060 Goombrat · levels 8 · todo
- Class: not found. Looked at: Enemy factory `0049fae0` map (2019), demo factory map, name match in 2019 and 78 classes.tsv
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: not found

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

### 3083 Rex · levels 4 · todo
- Class: not found. Looked at: Enemy factory `0049fae0` map (2019), demo factory map, name match in 2019 and 78 classes.tsv
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: not found

### 3074 Goombud · levels 3 · todo
- Class: not found. Looked at: Enemy factory `0049fae0` map (2019), demo factory map, name match in 2019 and 78 classes.tsv
- Demo factory gives `Galoomba` [I]
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: not found

### 3078 Heavy Fire Bro · levels 3 · todo
- Class: not found. Looked at: Enemy factory `0049fae0` map (2019), demo factory map, name match in 2019 and 78 classes.tsv
- Demo factory gives `HammerBro` [I]
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: not found

### 3031 Chargin' Chuck · levels 2 · todo
- Class: not found. Looked at: Enemy factory `0049fae0` map (2019), demo factory map, name match in 2019 and 78 classes.tsv
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: not found

### 3068 Custom Enemy · levels 2 · todo
- Class: not found. Looked at: Enemy factory `0049fae0` map (2019), demo factory map, name match in 2019 and 78 classes.tsv
- Demo factory gives `MetaEnemy` [I]
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: not found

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

### 3075 Boulder · levels 1 · todo
- Class: not found. Looked at: Enemy factory `0049fae0` map (2019), demo factory map, name match in 2019 and 78 classes.tsv
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: not found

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

### 3077 Heavy Boomerang Bro · levels 0 · todo
- Class: not found. Looked at: Enemy factory `0049fae0` map (2019), demo factory map, name match in 2019 and 78 classes.tsv
- Demo factory gives `HammerBro` [I]
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: not found

### 3079 Heavy Ice Bro · levels 0 · todo
- Class: not found. Looked at: Enemy factory `0049fae0` map (2019), demo factory map, name match in 2019 and 78 classes.tsv
- Demo factory gives `HammerBro` [I]
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: not found

### 3085 Eerie · levels 0 · todo
- Class: not found. Looked at: Enemy factory `0049fae0` map (2019), demo factory map, name match in 2019 and 78 classes.tsv
- Demo factory gives `MetaEnemy` [I]
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: not found

### 3076 RugbyBall · levels 0 · todo
- Class: not found. Looked at: Enemy factory `0049fae0` map (2019), demo factory map, name match in 2019 and 78 classes.tsv
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: not found

### 3080 Pokey · levels 0 · todo
- Class: not found. Looked at: Enemy factory `0049fae0` map (2019), demo factory map, name match in 2019 and 78 classes.tsv
- Demo factory gives `Pokey` [I]
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: not found

## Gizmos

### 6023 Door · levels 101 · todo
- Class [C]: `Door` (2019 yes, 78 yes, demo base / unnamed)
- Factory: Event factory `004a0e30` (2019); ctor 2019 004ff720, 78 not named; vftable 2019 007a757c
- Virtual slots 2019 (first 6, unnamed vfunction): 004ff820, 004ffa70, 004fff60, 004fff20, 00500130, 005002c0
- Editor/property strings: ['DoorLocked', 'DoorUnlock', 'Locked', 'PSwitchDoor', 'PairIndex', 'ResetStage']
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: [C]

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

### 6059 Magnet · levels 3 · todo
- Class: not found. Looked at: Event factory `004a0e30` map (2019), demo factory map, name match in 2019 and 78 classes.tsv
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: not found

### 6062 On/Off Button · levels 2 · todo
- Class: not found. Looked at: Event factory `004a0e30` map (2019), demo factory map, name match in 2019 and 78 classes.tsv
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: not found

### 6063 Pixel Art Wall · levels 2 · todo
- Class [I]: `PixelArt` (2019 yes, 78 yes, demo base / unnamed)
- Factory: Event factory `004a0e30` (2019); ctor 2019 005468d0, 78 0044a200; vftable 2019 007b4f40
- Virtual slots 2019 (first 6, unnamed vfunction): 00546a40, 00546a80, 00547290, 005474a0, 00547660, 00547820
- Editor/property strings: ['Behavior', 'Design', 'FlipH', 'FlipV', 'IsFront', 'Opacity', 'PixelArtID', 'Scale']
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: [I]

### 6065 Crate · levels 2 · todo
- Class: not found. Looked at: Event factory `004a0e30` map (2019), demo factory map, name match in 2019 and 78 classes.tsv
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: not found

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

### 176 On/Off Switch · levels 0 · todo
- Class: not found. Looked at: unknown `?` map (2019), demo factory map, name match in 2019 and 78 classes.tsv
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: not found

### 178 On Block · levels 0 · todo
- Class: not found. Looked at: unknown `?` map (2019), demo factory map, name match in 2019 and 78 classes.tsv
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: not found

### 183 Off Block · levels 0 · todo
- Class: not found. Looked at: unknown `?` map (2019), demo factory map, name match in 2019 and 78 classes.tsv
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: not found

### 85 Water · levels 0 · todo
- Class [I]: `MapObjectWater` (2019 yes, 78 yes, demo base / unnamed)
- Factory: unknown `?` (2019); ctor 2019 005f6fb0, 78 006a5e10; vftable 2019 007e97a0
- Virtual slots 2019 (first 6, unnamed vfunction): 005f7020
- Editor/property strings: []
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: [I]

### 82 Poison Water · levels 0 · todo
- Class [I]: `MapObjectPoisonWater` (2019 yes, 78 yes, demo base / unnamed)
- Factory: unknown `?` (2019); ctor 2019 005f7050, 78 006a5eb0; vftable 2019 007e97d0
- Virtual slots 2019 (first 6, unnamed vfunction): 005f70c0
- Editor/property strings: []
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: [I]

### 83 Lava · levels 0 · todo
- Class [I]: `MapObjectLava` (2019 yes, 78 yes, demo base / unnamed)
- Factory: unknown `?` (2019); ctor 2019 005f70f0, 78 006a5f50; vftable 2019 007e9800
- Virtual slots 2019 (first 6, unnamed vfunction): 005f7160
- Editor/property strings: []
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: [I]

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

### 6056 Boundary Warp · levels 5 · todo
- Class: not found. Looked at: Event factory `004a0e30` map (2019), demo factory map, name match in 2019 and 78 classes.tsv
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: not found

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

### 2050 Magic Orb · levels 0 · todo
- Class: not found. Looked at: Item factory `004a23c0` map (2019), demo factory map, name match in 2019 and 78 classes.tsv
- Update / draw / collision: unnamed virtual slots only (see above); match at batch time
- Constants (speed, gravity, timers, HP, hitbox, spawn offset, score): not extracted; read class .c with read_consts at batch time
- Sprite sheet, frames, sound effects: not extracted
- Linked objects: not checked
- Evidence: not found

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
