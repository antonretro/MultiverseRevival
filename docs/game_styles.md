# Game styles (themes) — how they differ

Source: decrypted `Resources/GameThemes/<Style>/ThemeSettings.json` (v5.22-era packages, 34 styles) and
`ThemeSettings.sfmb_theme` (Demo 2.1). Like Super Mario Maker 2's game styles, a style changes **gameplay** as well as looks.

## Gameplay settings that vary by style

| Setting | Meaning (inferred from the name and values) | SMB | SMB3 | SMW | NSMB | Yoshi's Island |
|---|---|---|---|---|---|---|
| `PhysicsMode` | movement physics variant | "" (classic) | SMB3 | SMW | SMW | SMW |
| `MarioMinimumSpeedForRun` | speed at which running starts | 3.5 | 3.11 | 3.11 | 3.11 | 3.11 |
| `ControllableObjectBigHeight` | big Mario's hitbox height (px) | 32 | 28 | 29 | 32 | 32 |
| `SupportedPowerUps` / `SupportedCharacters` | allowed suits / characters per style | many | fewer | … | Raccoon, Shell, Penguin, Propeller, Ice | … |
| `UnsupportedTypes` | object type ids not allowed | 3049 | 2042, 3049 | 2042, 3049, 2047–2049 | 2042, 3049, 3054 | 3049 |
| `UseClimbBackForVine`, `LuigiDoesFlutterJump`, `ToadJumpsSameHeightAsMario` | per-style quirks | | | | | |
| `MarioUsesSameSpeedForRunAnimation`, `GradationLightInDarkStage`, `ClassicWaterAnimationStyle`, `BoomBoomSpriteShouldFlip` | presentation quirks | | | | | |

## Sprite layout versions

- `EnemySpriteVersion` 1 or 2: which frame layout the style's `Enemy.sprite` uses. Version 2 is the shared/Demo layout
  (2019 shared sheet = 179 frames; Demo 2.1 = 244, extended at the end). Version 1 is used by SMB3 and SMW style sheets, among others.
- `MarioSpriteVersion` = 3 everywhere: Mario/Luigi/Toad sheets share one frame layout, so the shared sheet's named animations apply to every style.
- Old sprite files (84 of them, 2019 styles) are plain text: one frame per line, `x1 y1 x2 y2 offsetX offsetY flag`.

## Rebuild status

- Done: per-style tiles, theme colours, `ControllableObjectBigHeight`.
- Done: `SupportedPowerUps` / `UnsupportedTypes` hide entries from the editor palette (`game/states/StyleRules`). In play the demo
  does not gate suits (2019 fell back to Fire Flower; the demo kept that only for 2052 Bubble Flower).
- Done: `PhysicsMode` (Demo 2.1 FUN_005bcad0 -> int 0/1/2; 2019 loads it but never branches). It only changes: SMB3 ground
  decel x0.725, skid x0.6, skid above |vx| 2.0 (else 1.0); SMB3/SMW free air turning with GoBackOnAirFactorFree; SMW air max/accel
  x1.5 (005d80a0, 005dbb70, 005e42d0) [C]. Jumps, gravity and top speeds are the same in every mode [C]. Water: walk max /1.5,
  x0.5, /2.5; sink gravity 0.75 / 0.4 / 0.35 (x0.25 in water); swim stroke -2.0 (Classic) or the SMB3/SMW table (005d2b50,
  005de020) [C] — built in `game/player/Player.cpp`, values in `game/physics/Physics.h`.
- Done: enemy frames. EnemySpriteVersion does not remap numbers (all Enemy.sprite sheets share one layout; newer ones append);
  version 2 turns on per-type `E_<Name>.sprite` sheets with named animations, searched only in the style and BaseTheme Sprite
  folders (Demo FUN_005600f0, FUN_00611980) [C]. Default named-animation delay 6 is placed by eye.
- Todo: character restrictions.

## Backgrounds (BgLayer / BgObjectSet), from Demo 2.1

- Theme entry: `Layers` (comma list of BgLayerDefinition names, drawn back to front) and `Background` (a BgObjectSetDefinition).
  Levels cannot override either. Code: `game/render/Backdrop.cpp`.
- Layer image `Layer<Name>` (FUN_0060ff50). x = tick*AutoScrollH - camX*ScrollRatio, wrapped and tiled sideways (FUN_006102d0).
  FixedTo (enum strings in the exe): 0 "Top & Bottom", 1 "Bottom", 2 "Bottom + Repeat" (only one that tiles vertically and uses AutoScrollV).
  Bottom: y = (1-ScrollRatioY)*(camY-(LH-256)) + (LH-h-camY). Confirmed.
- The lowest camera Y is LH-256, so the level's last row stays below the 240-pixel screen. Applied to the rebuild's camera (inferred).
- Decorations: pattern `Name:XxY` in tiles, repeated every 48 tiles. Placement 1 (Ground) uses row LH/16-3 and needs ground tile 121 under
  every column of the object's Width. HideIfBgLayerExist hides it when the theme has layers. Confirmed (FUN_00614eb0).
- 2019 styles (no GameThemeDefinitions): one `FarBackground<Theme>.png`, x = -(camX + 2t on AirShip)/3 tiled, y slides top->bottom
  with the camera (FUN_0049a710) [C]. 2019 int themes: CustomThemeName, else ThemeSet 1..8 presets (with the style's ColorSky /
  ColorUnderground / ColorWater), else the int Theme -> legacy names (FUN_00537840, FUN_00537ea0) [C]. Ground decorations for those
  styles still come from the inherited SMB sets, not the BackgroundTheme int classes [I]; see sibling note backgrounds_2019.md.
- Not done: decoration colour tint for dark environments, the "Top & Bottom" config flag.
