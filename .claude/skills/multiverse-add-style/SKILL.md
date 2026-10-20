---
name: multiverse-add-style
description: Finish a Multiverse Revival game style (SMB3, SMW, Yoshi's Island, Wario Land, ...) - PhysicsMode, EnemySpriteVersion / E_<Name> sheets, FarBackground<Theme>, SupportedPowerUps / UnsupportedTypes, palette hiding, snapshot check.
---

# Finish a game style

Data: `recovery/data/v5.22/Resources/GameThemes/<Style>/` (2019, ThemeSettings.json encrypted) and Demo
`%USERPROFILE%\Downloads\SFMB-DEMO2.1\Resources\GameThemes\SMB\` (`.sfmb_theme`, bJson). Notes: `docs/game_styles.md`,
sibling notes `styles_data.md`, `physics_modes.md`, `enemy_sprites.md`, `backgrounds_2019.md`.

1. **Read the settings.** Decrypt: `python recovery/tools/sfmb_json.py dec <file> <out>`. Keys that matter: PhysicsMode,
   EnemySpriteVersion, ControllableObjectBigHeight, MarioMinimumSpeedForRun, SupportedPowerUps, UnsupportedTypes, BaseTheme,
   ThemeDefinition (themes), ThemeVersion. Loaded in `LevelViewer::setupLevel` (`tj`); missing definitions inherit BaseTheme then SMB.
2. **PhysicsMode** ("" / SMB3 / SMW, case-insensitive): `Player` constants per mode (`game/physics/Physics.h`), set from setupLevel.
   Every number labelled; add a jump/run case per mode to `tests/physics_test.cpp`.
3. **Enemy frames.** EnemySpriteVersion 1 vs 2 picks the Enemy.sprite frame layout (`enemySpriteVersion_`, `Enemy::frame`).
   Per-enemy `E_<Name>.sprite` in the style's Sprite folder wins over Enemy.sprite (lookup via `objectSheet`).
4. **Backgrounds.** `game/render/Backdrop.cpp`: Demo BgLayer defs, else 2019 `FarBackground<Theme>.png`.
5. **Limits.** `game/states/StyleRules` (SupportedPowerUps / UnsupportedTypes) -> editor palette hides them (`Editor::shownVariants`).
6. **Check.** `build\MultiverseRevival.exe <demo> recovery\data\v5.22 --snapshot <dir>` then view the style's levels
   (`index.txt` lists them), or `multiverse-screenshot-check`. Then `multiverse-ship`, `multiverse-tracker`.
