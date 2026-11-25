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

## Themes and per-theme sheets (theme sweep)

Run `build/mvr_theme_sweep build/theme_sweep "<Demo 2.1>" "<Classic 2019>" "<v7.8>"` (add `--hd` for @2x, `--only <style>`):
one sample stage per style x theme, PNGs + `themes.json` / `themes.js` in build/ (git-ignored, original art), shown by
`site/themes.html`. 2026-10-20: 1129 pairs over the three folders (581 distinct style/theme names), 0 broken.

- Theme list: ThemeVersion >= 2 with a ThemeDefinition list -> that list. Otherwise the Demo's legacy builder
  (FUN_005bd550): 8 built-ins {Overworld, Underground, Castle, Underwater, Ghosthouse, AirShip, Snow, Athletic} plus one
  theme per `Tile<Name>.png/.bmp` in the style's own Sprite folder (skips .sprite, .workinfo_, @2x, .remove) [C].
  Names compare case-insensitively (wcslwr) [C]. The legacy themes' BgColor names Sky / Underground / Water map to the
  style's ColorSky / ColorUnderground / ColorWater [I]; their Environment is 3 for Castle, 1 for Underwater and any
  `*CastleUnderWater*`, 2 for AirShip [C].
- Colours: BgColorDefinition by name; an empty or unknown name uses the style's ColorSky [I]. ThemeSetting defaults:
  ColorSky 0xFF708BFF, ColorWater 0xFF4040FF, ColorUnderground 0xFF000000 (constructor, Demo) [C].
- Sheet lookup (FUN_00613950 -> FUN_00613c90; tiles FUN_00613210) [C]: folder groups style -> BaseTheme -> shared
  Resources/Sprite; in each group `<Prefix><suffix>` for each suffix, then `<Prefix>Overworld`, then the plain image.
  Suffixes: Tile / Liquid / Pipe = the ThemeDefinition `<Prefix>Sprite` when set, else the theme name [C].
  Enemy / Item / Vehicle = theme name, then the comma list in `EnemySprite` / `ItemSprite` / `VehicleSprite` (e.g.
  "GhostHouse,Underground") [C]; Effect / Hud / MapObject / Helmet / NPC the same shape [I].
  Consequence [C]: City Castle uses City's own TileOverworld before the shared TileCastle.
- E_ sheets: per-theme picture `E_<Name>_<Theme>.png` with the same .sprite (SMB3 E_Bobomb_Underground), then
  `_Overworld`, then the sheet's own image [C order; "_" joiner I].
- Layers (FUN_0060ff50): `Layer<N>` then `FarBackground<N>` in the style folder (slot list {1}), then both in the
  BaseTheme folder ({5}); never the shared folder [C]. The SMB style keeps its art in shared Resources/Sprite, so for
  style/BaseTheme "SMB" the shared folder stands in [I]. FUN_00613c90's generic Overworld / plain steps are not used for
  layers [I] (a castle would get sky layers). Before this, Yoshi's Island Overworld drew SMB's shared cloud layer.
- Water: Environment 1 makes the whole stage water when LiquidLayer is 0 [I] (was: theme name contains "Underwater").
- Known data gaps (the original shows only the colour too): SMB Castle/GhostHouse/Underground/Underwater layers name
  images no folder has; NSMBR Beach, Yoshi's Island Overworld1, NSMBWii Sky1; WL2 has no Effect sheet.
- HD textures: Options > HD textures (config key `loadHDTexture`, Demo string [C]; default on, ours). A picture's
  `<name>@2x.png` in the same folder (Demo path "%s\%s@2x.png" [C]) is drawn at half size: the world target becomes
  2x (only when the window shows at least 2 pixels per game pixel) and normal art is drawn 2x with sharp pixels.
  Takes effect on the next level set-up. v7.8 ships ~373 @2x files (NSMBU, NSMBWii, NSMBR, SMBLL).
- Not done: Liquid sheet drawing (LiquidLayer water/lava/poison surfaces), per-theme Hud sheets (HUD draws from the
  main folder), OverridenThemeSetNames (display-only per backgrounds_2019 note [I]).

## One style list, newest data first (StyleCatalog)

`engine/assets/StyleCatalog.*`, used by LevelViewer, the editor's style / theme lists and the sweep.
- Data folders newest first: Demo 2.1, v7.8, 2019 (play copies' `data_folders.txt`; ours, "newest wins"). The first
  folder with a style's ThemeSettings supplies it; sprite / sound folders are searched newest first. Levels from
  every folder stay listed. 2026-10-20: 191 of 491 themes now draw from newer files (CandyArcade, City, MarioInKA,
  MegaSMM, NSMBU, NSMBWii, SMA4, SMB, SMBLL, SMEW, WarioLand), e.g. NSMBU / NSMBWii from v7.8's ThemeSettings.
- Hidden: the 2019 v3 copies (SMB2v3, SMB3v3, SMASv3, SML2v3, SMWv3, MegaSMMv3); their levels use the base style [I].
- E add-ons merged into their base (SMB1E, SMB2E, SMB3E -> SMB/SMB2/SMB3, SMASE -> SMAS, SMWE -> SMW). The Demo's
  old-map migration FUN_0057b710 does this collapse and renames each slot (table in StyleCatalog.cpp) [C]. Ours on
  top: add-on themes with their own tile art stay as extra base themes, "<Theme> (E)" on a name clash, drawn from the
  add-on folder first. Only SMWE has art: SMW gains Overworld/Underground/Castle/Underwater/Ghosthouse/AirShip/Snow/
  Athletic (E) and DarkForest, ForestTop, Night, Volcano. The others' slots map to base themes (e.g. SMB1E Overworld
  -> SMB Forest, SMB3E AirShip -> SMB3 Sky).
- Saving: a level opened under an old style / theme keeps its original GameTheme / Theme on save when they were not
  changed, so the original game still opens it.
- Old theme names: the same rename tables for every style, applied only when the old name is not a theme of the style
  and the new one is (the exe gates them by map version; the guard is ours).
- Result: 23 styles, 491 themes, all drawn, playable (2 s of play) and in the editor lists; 680 old-level names
  (each folder's int Theme 0-11 and ThemeSet 1-8) load. Contact sheets: `python recovery/tools/theme_sheets.py`
  -> `build/theme_sweep/sheets/<Style>.png`.
- The 2019 JSON sprite variant with frames as strings ("x1 y1 x2 y2 ox oy", WL2 Effect.sprite) now loads.

## v7.25 theme pack (2023) and theme lists across versions

Data folder `v7.25` (not in git; built from Anthony's GameThemes.7z: `725<Style>` folders as `<Style>`, `25ASMB` as
`ASMB`; see SOURCE.txt in that folder). Order: Demo 2.1, v7.25, v7.8, Classic 2019.
- Every v7.25 ThemeSettings is Demo SMB's settings word for word ("FullName": "CLONE of SMB": the same 38
  ThemeDefinitions, SMB physics, SMB power-up lists); only the pictures, sounds and BGM are the style's [C, data].
  So (ours, StyleCatalog::settings): gameplay keys come from the newest version that is not such a copy; the theme list
  is the merged list of every version: the newest real version's themes, then each other version's themes it lacks
  (from a copy only the themes the pack has its own Tile picture for). Older legacy lists (2019 / ThemeVersion 1)
  become ThemeDefinitions marked "MvrLegacy" that still draw the 2019 way. Pictures and sounds: newest folder first.
- ASMB ("25th Anniversary Super Mario Bros.", BaseTheme SMB, EnemySpriteVersion 2, 38 themes, 46 files) is a new
  style; it uses the SMB classic forward-only camera [I].
- 5.22NSMBWii / 522NSMBU from the same archive add no pictures (only a copy of SMB's settings and a soundfont): left out.

## Our own styles: SM64 (Super Mario 64)
- Made by `python -I tools/build_sm64_style.py` from **your own** SM64 US ROM + an n64decomp/sm64 checkout (env
  `SM64_ROM`, `SM64_DECOMP`). `tools/sm64/make_sm64_style.py` (from branch feature/sm64-style, first made for the
  Multiverse Mayhem video) renders the real 64 Mario model and animations to pixel art (+ smooth @2x HD twin), BoB
  ground and checker blocks, the yellow item box as the ? block, the water skybox, the power meter and 64's sounds into
  `tools/sm64/cache/` (git-ignored). The build script installs them as the play copy's `Data\SM64` data folder (after
  Demo 2.1 in data_folders.txt) with a test level `SM64 Test - 1-1`. Nothing Nintendo-derived goes into git.
- Themes: one per Super Mario 64 course (20: Bob-omb Battlefield ... Bowser in the Sky), each from that course's own
  texture bank and skybox (levels/<course>/script.c), named after the course (`make_sm64_style.THEMES`). ThemeVersion 2
  with "MvrLegacy" definitions (drawn the 2019 way: Tile<Name> / FarBackground<Name>); ours in Theme.cpp: such a
  definition's Environment (water courses) and BGM (a base-style track) are used. Themes the style lacks map to its
  closest course ("MvrThemeMap" keywords, else "MvrThemeDefault"; StyleCatalog::canonical, ours), so the theme strip
  lists only the 64 courses and old levels never draw SMB tiles. BaseTheme SMB (music; pipes etc. until they get 64 art).
- ThemeSettings `"PowerMeter": 8` (ours, game/player/HealthPoint.h `setupMeter`): HP mode with 8 wedges whatever the
  level says; a hit costs one wedge with the usual LoseHP blink, Mario never shrinks or loses his power-up, 0 = die.
  Mario starts every level full size. HUD: `PowerMeter<hp>.png` 40 px at the top centre instead of the heart row.
- Every Mario form uses the same 64 Mario sheet (64 Mario has no suits).
- Enemies (`tools/sm64/make_sm64_enemies.py`, models via the generic loader `tools/sm64/actor.py`: geo layout, switch
  cases, billboard cards unscaled like mtxf_billboard, the actor's own animations): E_Goomba, E_Koopa (+ koopa_shell),
  E_Bobomb (+ 'Lit'), E_RedKoopa (the green one recoloured), E_PiranhaPlant (the upright part of the
  grow clip), E_ChainChomp (+ metal-ball Chain / Stake), E_Thwomp (front view; Near / Anger + Horz / Up), E_Boo (Shy =
  see-through, as in 64), E_BulletBill; the game's E_ animation names (Enemy::animation and each class's draw call).
  All in pure side view facing right like 64 Mario (Anthony: "exactly 2D"); the Thwomp stays face-on.
- Every 64 frame is the smooth HD render (Gouraud, bilinear, anti-aliased): the 1x frame is that render box-shrunk,
  never pixel art (Anthony: not pixelated).
- Thwomp (LevelViewerBatch1) and Chain Chomp (LevelViewerBatch2) now try the style's E_ sheet first (ours; they drew
  only Enemy.sprite frames), like the Batch3 / v7.8 classes already did.
- No SMB art in this style (Mario Maker rule): build_sm64_style.py hides every palette enemy and item without 64 art
  (UnsupportedTypes) and allows no suits (SupportedPowerUps "": the "<suit> or Mushroom" items give the Mushroom).
- Items (`tools/sm64/make_sm64_items.py`): the Demo's Item.sprite rects with 64's coin (gold / red key coin, from the
  coin textures), Mushroom (the 1-up recoloured), 1UP, Power Star (Super Star), Bowser key, heart, sparkles; every other
  frame empty. HUD: the Demo's Hud.png with 64's HUD coin and Mario head icons, used because ThemeSettings say
  "MvrOwnHud" (LevelViewer styleHudTextures_, ours; other styles' Hud.png files have other layouts).
- Tiles 64 has no art for (pipes, platforms, gimmick blocks) keep the Demo sheet's shapes and shading re-skinned with 64
  textures (make_sm64_style.full_tiles: warp-pipe green, the course's ground, its stone; ON/OFF and coloured notes keep
  their hue).
- No SMB pixels (2026-11-25, Anthony: "some are just taking SMB textures and they are glitched"): every other tile gets a
  64 version built from its SHAPE only (make_sm64_style.full_tiles: real pipes, course platforms, wood bridges, 64 lava /
  water / poison, cloud, ice, spikes, cannons, the blue ! message block; gimmick blocks 64 never had are hidden and drawn
  as a plain course block). MapObject, Enemy, Bullet, Vehicle, Helmet, Effect, NPC, Etc: 64-textured from the shape
  (make_sm64_sheets.py). In play, hidden types are not spawned ("MvrSkipHidden", LevelViewer::spawnEnemies, ours).
  mvr_sm64_style_tests fails if any SM64 sheet comes from another folder.
- Music: tools/sm64/music.py plays the US .m64 sequences from your own ROM (a port of the decomp's seqplayer.c and
  note / ADSR code) into the music library (Music\Super Mario 64, OGG + .bgm loops + credits). Each course theme names
  its song ("MvrMusic", LevelViewer::refreshStageMusic, ours); the style's BGM folder gets 64's jingles (Starman,
  LevelComplete, CastleComplete, Boss, FinalBoss).
- HD: the @2x partners of the 64 models are rendered at 4x. Window::beginWorld draws the HD world at 2-4x (as many
  real pixels per game pixel as the window shows; ours, the original stops at 2) and partners scale by their real size.
- Timing: Walk/Run frames step once per footstep (PlayerAnim.h), so 64 Mario's clips use the game's pace (5-frame walk,
  4-frame run, no Delay), not the video's slow loops.
