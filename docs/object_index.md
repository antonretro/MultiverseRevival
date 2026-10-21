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
