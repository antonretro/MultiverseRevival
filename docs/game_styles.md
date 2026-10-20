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
- Todo: `PhysicsMode` SMB3/SMW movement (separate code paths in the original), power-up/character restrictions, version-1 enemy frames.
