---
name: multiverse-add-object
description: Step-by-step recipe for adding an enemy, item or gizmo (map object / event) to Multiverse Revival - type id from the palette, class from the decomp factories, constants via read_consts.py, behaviour in game/objects, sprite frames, a test, evidence labels, tracker update. Use whenever adding or fixing any placeable object's behaviour.
---

# Add an object (enemy / item / gizmo)

Load `multiverse-find` first for paths and build/test commands.

0. **Read the index first.** `grep -n "^## .*<type id>\|<Name>" docs/object_index.md` gives the class or inline
   handler, the update/draw/collision addresses, constants [C], sprite/sound names and linked ids for every object, plus a
   Systems section (hitbox, wall jump, liquids, warps, forms, vehicles). Use it and skip steps 2-3 and the decomp hunt
   in 5. Only search the decomp when the entry is missing or wrong, then FIX the entry in the index in the same commit.
   No index entry for a new id? Run the `multiverse-index` skill first (Haiku, cheap). Batches: about 4 objects, one
   game-code writer in the checkout at a time, never list a file in CMakeLists.txt before it exists.

1. **Type id + name.** `grep -n '"name": "<Name>"' -B3 docs/data/editor_palette.json` → `type`, `icon`. Group by id: 1xxx MapObject, 2xxx Item, 3xxx Enemy, 6xxx EventObject, 8xxx Vehicle, 9xxx Helmet (`groupOfType` in `game/editor/Palette.h`). The sibling note `factories.md` already lists id → class for both builds.
2. **Class.** In the 2019 decomp the factories are `FUN_0049fae0` (enemies), `FUN_004a23c0` (items), `FUN_00541af0` (map objects), `FUN_004a0e30` (events):
   `grep -n "case 0x<hex id>\|== 0x<hex id>" -A6 recovery/export/Mario2019/decomp/_global.c` near the factory → ctor → vftable → class name. Then read `recovery/export/Mario2019/decomp/<Class>.c` (and `MarioDemo21/decomp/<Class>.c` if the demo has it; the demo is the base engine, prefer it when they differ).
   Enemy virtuals seen so far: vfunction46 = walk/process, vfunction45 = "Kicked", vfunction261 = kicked shell speed.
3. **Constants.** Floats appear as `DAT_xxxxxxxx` / `_DAT_xxxxxxxx`:
   `python recovery/tools/read_consts.py 2019 f DAT_00c0ffee ...` (`d` double, `i` int, `b` raw bytes; `demo` for Demo 2.1). Immediate hex in code (`0x3f000000` = 0.5f) can be decoded with `struct.unpack('<f', bytes.fromhex(...)[::-1])`.
4. **Behaviour.** Follow `game/objects/Enemy.cpp` (Kind enum + State machine, `tick(collisionAt, stageGravity, marioX)`, moveX/moveY against `TileCollision`, stomp/kick/knockAway, `frame(tick)`), or `Item.cpp` for items. Map objects / events live in `LevelViewer` (see pipes, flag, checkpoints) until they get their own class; new class = new file named after the original RTTI class, added to `CMakeLists.txt` (`mvr_game`).
   Wire spawning in `LevelViewer::spawnEnemies` / `loadBlockContents` / `objectsChanged`; hit rules in `updateEnemies` / `updateItems`.
5. **Sprite frames.** Find the frame names in the style's `Resources/Sprite/Enemy.sprite` / `Item.sprite` (or `E_<Name>.sprite`; EnemySpriteVersion changes the Enemy.sprite layout) with `python recovery/tools/sfmb_json.py <file>`; return the index from `frame(tick)` and draw in `drawEnemies` / `drawItems`. Note the style folder the frames came from.
6. **Test.** Add cases to `tests/enemy_test.cpp` (mvr_tests) or `tests/item_test.cpp` (mvr_item_tests): flat-ground `CollisionFn` lambda, tick N times, check speeds/timers against the decomp numbers. New test file → new `add_executable` in `CMakeLists.txt`.
7. **Evidence.** Header comment per class/function: `// Original: Class::fn @ 0x... (v5.22) / @ 0x... (v8.3)` and `// Status: confirmed | inferred | guess`. Every number gets one label: **confirmed** (read from code/data), **inferred** (structure clear, value derived), **placed by eye** (tuned visually). Never paste Ghidra output.
8. **Tracker.** Update `site/data/project.js` (roadmap item status / `now` / `next`, `updated` date). Build, run all tests, commit (trailer `Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>`), refresh play copies.
