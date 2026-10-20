---
name: multiverse-add-powerup
description: Add a Mario form / power-up (Raccoon, Frog, Hammer, Ice, Propeller, ...) to Multiverse Revival - item id, power state id, sprite sheet, ability, per-style allow list, tests.
---

# Add a power-up

1. **Ids.** Item type from `docs/data/editor_palette.json` (Items tab: 2022 Super Leaf, 2029 Frog, 2030 Hammer, 2031 Tanooki,
   2032 Penguin, 2021 Shell, 2027 Propeller, 2033 Ice, 2034 Cloud, 2042 Boomerang, 2026 Weird, 2052 Bubble, 2018 Mega;
   21xx = "X or Mushroom" block contents). Power-state ids (v5.22 `FUN_00408790`, [C]): Small 1, Big 3, Fire 4, Weird 6,
   Raccoon 7, Frog 8, Hammer 9, Tanooki 10, Shell 0xc, Penguin 0xd, Giant 0xe, Propeller 0xf, Ice 0x10, Cloud 0x11.
   Name <-> item: `StyleRules::powerUpOf` (`game/states/StyleRules.cpp`).
2. **Original code.** Item class from the item factory (`multiverse-decomp-lookup`), the form's ability in the Mario/
   ControllableObject class (search the power-state id compare `== 7` etc. near the form's strings).
3. **Sprites.** Sheets in Resources/Sprite (style folder first): `Mario<Form>.sprite` like `MarioSmall`, `MarioBig`, `MarioFire`;
   loaded in `LevelViewer::loadPlayerSprites`, chosen in `drawPlayer`. MarioSpriteVersion 3 everywhere -> same animation names.
4. **Behaviour.** Item: `game/objects/Item.*` Kind + `loadBlockContents`/`hitBlock`/`updateItems` in LevelViewer.
   Form: replace the `fire_` bool with a form enum when adding the first suit; ability (fly, swim, throw) in Player/LevelViewer.
   Projectiles follow `game/objects/Fireball.*`.
5. **Style limits.** Already handled in the editor by StyleRules (Mario entries of SupportedPowerUps). In play the demo does
   not gate suits (only 2052 Bubble -> Fire Flower when unsupported).
6. **Tests** in `tests/item_test.cpp`: item moves/emerges, collecting sets the form, ability numbers. Label every number
   confirmed / inferred / placed by eye. Then `multiverse-ship`, `multiverse-tracker`.
