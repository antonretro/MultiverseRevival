# Costume numbers

Rule (Anthony, 2026-12-02):

- **0-999 are reserved for neoarc's original numbering.** The game's own table is 0-163 today. Any number from 164 to 999 that a data folder ships (`Resources/Sprite/Costumes/CostumeNNN.png`) loads as a normal original costume. Future neoarc costumes therefore work with no code change. Originals are free to wear.
- **Revival's own costumes are 1000 and up.** They come only from our data folder (`data/ours`, shipped as `Ours` next to the exe) and must be bought in the Shop.

| Number | Costume | Was (Beta 5) | Source |
|---|---|---|---|
| 1000 | Tomataro (Paintra) | 164 | `tools/make_paintra_costume.py`, ships in data/ours |
| 1001 | Hotel Mario | 167 | `tools/build_hotelmario_costume.py`, ships in data/ours |
| 1002 | Yumetaro (Gimmick!) | 166 | built on the player's PC from their own ROM (`tools/build_gimmick_costume.py`), never in git |
| 1003 | Noob | 165 | `tools/animation/art/noob3d.py`, ships in data/ours |

## Placing one of ours in a level

The level file's set-costume item type (2801 + N) only goes up to 2990 (the original's cap). An item of ours is therefore stored as a **Random Mystery shroom (2800) with `"MVRCostume": <number>`** in its `Item` entry. The original game reads a valid random shroom. Revival gives that costume.

## Migration (nothing lost)

Old numbers are mapped on load, and the new number is written back on the next save:

- **Profile:** bought costumes (`Shop.Costumes`) map 164/165/166/167 to 1000/1003/1002/1001. Only ours were ever sold.
- **Levels:**
  - `CostumePool` entries 164-167 are mapped (the pool key is Revival-only).
  - A set-costume item `2801 + 164..167` becomes `2800 + MVRCostume`. This happens only when no data folder ships an original costume of that number.
- **Yumetaro file:** a sheet built by Beta 5 (`Costume166.png` in our folder) is still found under its old name.
- **Avatar presets and adventure saves:** neither stores a costume number, so there is nothing to migrate.

Code: `game/player/Costume.h` (`kOursFirst`, `migrateLegacy`, `migrateItemType`, `itemCostumeOf`), `LevelViewer::migrateOurCostumes`, `shop::fromJson`. Tests: `tests/costume_test.cpp`, `tests/shop_test.cpp`.
