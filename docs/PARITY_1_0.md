# 1.0 parity: Revival vs Demo 2.1 and v7.8

Date: 2026-12-01. Branch: `feature/multiverse-mayhem-animation`. Read-only sweep: no build, no exe run, no server contacted.
Compared against: Demo 2.1 (`recovery/export/MarioDemo21`), v7.8 (`recovery/export/Mario78`, `docs/v78_findings.md`), the v5.22 decomp where the 7.8 decomp is silent, and `docs/AUDIT.md`, `docs/parity_beta5.md`, `docs/demo21_parity.md` (B0), `docs/editor.md`, `docs/roadmap_features.md`.

**Status words:** Done / Partial / Missing / Dropped-on-purpose (intentionally not in 1.0). Replaced (section 7 only): our server or Discord tab takes the 7.8 feature's place.
**Evidence labels:** [C] confirmed in decomp, data or code location given. [I] inferred. [U] not verified in this sweep (no run, no per-theme check).

**Caveats, read first**
- Per-theme loading for all 350 v7.8 themes and the Demo 2.1 list was not checked one by one. The loader is shared code; a row says Partial [U] until a snapshot run confirms it. No build or run was done for this sweep.
- `docs/AUDIT.md` contradicts itself: its summary says 147 built / 54 partial, its generated list says 200 built. Its "missing" list (Magnet, Crate, Pixel Art Wall, Camera Boundary, Banzai, Music Tuner, On/Off) is stale: those have code. `docs/parity_beta5.md` (2026-11-25) is the newer source and is used here.
- The 7.8 decomp has **no classes for** Magnet, Crate, Pixel Art Wall, Camera Boundary, Banzai Bill or Blaster; Revival-only objects, so they are not parity rows.

## Missing for 1.0 (sorted by how visible each is to a player)

1. **Lift riders are not carried.** Enemies and items on a lift fall off. Lifts are in 268 levels. [I] `game/objects/Lift.h`
2. **Lift types 10-14 stand still** (5 of 15). Editor names them "Fall (after once)", "D->U", "R->L", "U->D", "L->R". [C] `Editor.cpp:76-79`, `Lift.h` default branch.
3. **`BackgroundTheme` level key is never read.** About 85 v5.22, 80 v7.8, 1 demo level set it. Effect in play still unknown. [C] `LevelViewer.cpp:1574` reads only `BackgroundColor`.
4. **Cannon ignores Chance, FireType and Ignited** (32 levels). [C] `LevelViewerBatch3.cpp:257`.
5. **Object Generator ignores Range** (29 levels). [C] `LevelViewerBatch3.cpp:218-230`.
6. **Conveyor Belt ignores Design** (20 levels). [C] `LevelViewerBatch3.cpp:254`.
7. **Yoshi (23 levels):** mounted Yoshi does not raise Mario; colours have no art and no original colour abilities; the Yoshi egg never hatches Yoshi (`LevelViewerFinal.cpp:45-56`); Fire Mario fires and the tongue on one press. Mount trigger and tongue length are guesses. [C] `docs/parity_beta5.md` section 2.
8. **Enemy fidelity:** Bowser Jr. (11 levels), Boo (10), Boom Boom (8), Goombrat (8), Monty Mole (7), Magikoopa (7) still carry guessed numbers. Rex, Eerie and Rugby Ball cannot be checked with the current decomp. [C] `docs/parity_beta5.md` section 3.
9. **Goomba Shoe (10 levels):** riding rules are guesses; `ShoeType`, `Winged`, `PowerUp` keys ignored. [C] `LevelViewerBatch3.cpp:171-186`.
10. **Luigi and Toad play like Mario.** Luigi slides about 3x longer (decel 0.025 vs 0.075) and jumps about 15 px higher (-4.5); Toad walks 1.75 (Revival 1.5), runs 3.15 / 3.75, jumps -3.5, hitbox 24 (duck) vs 31. [C] `docs/parity_beta5.md` section 1.
11. **Donut, flip, ice, P, on/off blocks are solid only.** `DonutLiftState` and `FlipBlockState` are declared but unused. [C] `TileCollision.cpp:15-17`, `docs/AUDIT.md:30`.
12. **Burner ignores Action and Bullet** (8 levels). [C] `GizmosBatch4.h:39-44`.
13. **Level `EntranceType`** not read (8-9 levels per set). **Sky stages** (`SkyStageName`, sky enter, sky intro) not built (about 5 levels per set). [C] `docs/parity_beta5.md` section 5.
14. **`HideHUD` and `InitialLifeCount` are editable but never read** by `LevelViewer` (`lives_` is hard-coded to 3). [C] `Editor.cpp:1162-1163`, F12/F13 in section 6.
15. **Ability flags picker (F36) and per-stage Playable Characters picker (F37)** not built; only bit `0x1000` is checked. [C] `LevelViewerObjects.cpp:70`.
16. **Config v2 options** missing: Lower FrameRate, Rough movement, Limit Sprite count, LightEngine quality, Screen shake strength, Show realtime timer, Language code. [C] `GameConfig.cpp` keys list.
17. **Safe Block 138** (enemy-only instant-kill) is solid only. [C] `LevelViewer` / `TileCollision.cpp:16`.
18. **Gradation / lighting cycle, Lighthouse and other environments (ThunderStorm, Silhouette)** not built. 0 shipped levels use 3, 4, 5; Lighthouse is in 3 levels. [C] `docs/parity_beta5.md` section 5.
19. **Auto-save recovery screen** and **Editor cross-level copy** missing. [C] `docs/AUDIT.md`, `docs/editor.md`.
20. **Custom Enemy `WeaponPosition` and Baseball** (F38) missing. [C] `CustomEnemy.h`.

## 1. Objects (palette: enemies, items, gizmos, blocks, events)

| Feature | Status | Evidence | Revival file |
|---|---|---|---|
| Enemies, 50 palette types: spawn, move, hurt Mario, die | Done (behaviour) | [C] `docs/parity_beta5.md` section 3 ("none spawn-and-draw only") | `game/objects/Enemy.cpp`, `CustomEnemy.cpp`, `ExtendedEnemies.h` |
| Enemy fidelity: 23 enemies with guessed numbers | Partial | [C] parity_beta5 section 3 table (E1-E6) | `game/objects/Bosses.h`, `ExtendedEnemies.h` |
| Bowser, Bowser Jr., Boom Boom, Dry Bowser (bosses) | Partial | [C] Bowser built; Jr., Boom Boom, Dry Bowser tick and draw only (AUDIT); Dry Bowser HP 100 vs 10000 | `game/objects/Bosses.h`, `Bowser.cpp` |
| Heavy Fire / Ice / Boomerang Bro, Sledge Bro | Partial | [C] HP / stomp counts guessed (parity_beta5 E4/E6) | `game/objects/HeavyBrothers.h` |
| Custom Enemy 3068 (walker only; flyers, lifts, shells, reactions not run) | Partial | [C] AUDIT | `game/objects/CustomEnemy.h` |
| Items: coins, mushrooms, flowers, stars, 1UP, Key, Heart, Heart Container, Magic Orb, 3UP | Done | [C] `docs/AUDIT.md` item rows (DONE) | `game/objects/Item.cpp`, `game/states/LevelViewer.cpp:547-559` |
| Magic Orb / 3UP sprite and SFX polish (F24, F25) | Partial | [C] devlog section 6 | `LevelViewerBatch3.cpp` |
| Gizmos: 26 of 36 with behaviour | Partial | [C] AUDIT gizmos line | `game/objects/GizmosBatch4.h` |
| Magnet, Crate, Pixel Art Wall, Camera Boundary, Banzai Bill Blaster and Bill | Done (Revival-only) | [C] no original class in 2019 or 7.8 (parity_beta5 section 4) | `game/objects/GizmosBatch4.h:137-290` |
| On/Off Button 6062 | Partial | [C] press on landing only (guess) | `game/states/LevelViewerOnOff.cpp`, `GizmosBatch4.h:233` |
| Music Block Tuner 6061 (single Instrument key; F27 dialog missing) | Partial | [C] parity_beta5 section 4; F27 | `game/states/LevelViewerNotes.cpp:19`, `NoteBlock.h:20-30` |
| Red / Yellow POW 6047 / 6048 | Partial | [C] Yellow in-play effect not verified (parity_beta5) | `game/objects/PowBlock.h:13-18, 66-76` |
| Message Block 1022 | Done | [C] built (GizmosBatch4.h:14-20); popup look not compared | `game/objects/GizmosBatch4.h:11-20` |
| Animated Pixel Art 6044 (frame loop and Behavior guessed) | Partial | [C] parity_beta5 section 4 | `game/objects/GizmosBatch4.h:204-209` |
| Pixel Art `6040` Brightness glow (F11) | Missing | [C] devlog section 6 | `LevelViewerBatch3.cpp:1466` |
| Snow 6046 (class exists; 0 palette entry, 0 levels) | Missing (palette) | [C] `game/editor/PaletteData.cpp` has no 6046 | `game/objects/Snow.h` |
| Lift types 0-9 | Done | [C] Lift.h setSpeed | `game/objects/Lift.h`, `LevelViewerPlatforms.cpp` |
| Lift types 10-14 | Missing | [C] see Missing #2 | `game/objects/Lift.h` |
| Lift riders (enemies and items) | Missing | [I] see Missing #1 | `game/objects/Lift.h` |
| Sky Lift 6010 | Done | [C] SkyBridge.c keys Length, Design | `game/objects/Lift.h` |
| Cannon 6024 | Partial | [C] Missing #4 | `game/states/LevelViewerBatch3.cpp:257` |
| Conveyor Belt 6030 | Partial | [C] Missing #6 | `LevelViewerBatch3.cpp:254` |
| Burner 6033 | Partial | [C] Missing #12 | `GizmosBatch4.h:39-44` |
| Object Generator 6035 | Partial | [C] Missing #5 | `LevelViewerBatch3.cpp:218` |
| Enemy Generator 6012 | Done (loads from levels) | [C] not in palette of either original build | `game/objects/EnemyGenerator.h` |
| NPC 6032 | Done | [C] 40 / 40 / 20 levels | `game/states/LevelViewerBatch3.cpp` |
| Message / Speech / NPC talk states | Done | [C] GameStateSpeech, NPC (parity_demo21 section A) | `game/objects/SpeechPoint.cpp` |
| Solid, semi-solid, island, mushroom island, river bridge, wall, boss bridge | Done | [C] AUDIT | `game/states/LevelViewerPlatforms.cpp`, `LevelViewerBatch2.cpp` |
| Slopes 768-772 (Revival) | Done | [C] AUDIT | `game/physics/TileCollision.cpp:6` |
| Donut 64, flip 152, ice 120, P 80/81, on/off 176/178/183 | Partial | [C] Missing #11 | `TileCollision.cpp:15-17` |
| Spike 66 | Done | [C] hurts on contact (guess on Shoe immunity) | `LevelViewerBlockTiles.cpp:81-86` |
| Death 136, Safe 138 | Partial | [C] Missing #17 | `LevelViewerBlockTiles.cpp:81` |
| Goal Box, Goal Post, Magic Orb axe, Princess, flagpole, castle | Done | [C] AUDIT goals line | `LevelViewerBatch2.cpp`, `LevelViewer.cpp:921` |
| Flagpole `PlayerCanJumpOver` (F35) | Missing | [C] devlog section 6 | `LevelViewer.cpp:883` |
| Checkpoint flag, Checkpoint emblems per character (F3) | Partial | [C] flag exists; emblem flip not built | `game/objects/CheckPointFlag.h` |
| Weird mushroom (2026 / 2103) | Partial | [C] `WeirdMarioForm` never read by Player | `LevelViewerBatch3.cpp:153` |
| Wind 6038, Rain 6039 (soft-rain flag unread) | Done | [C] drawn in play; IsSoftRain not read | `LevelViewerBatch3.cpp:1443` |
| Mystery mushroom, costume pickers | Done | [C] `EditorCostumes.cpp` | `game/editor/EditorCostumes.cpp` |
| Eerie 3085, Rugby Ball 3076, Rex 3083 (no original numbers) | Partial | [C] parity_beta5 E3/E5 | `ExtendedEnemies.h` |

## 2. Power-ups, player forms, characters, vehicles, helmets

| Feature | Status | Evidence | Revival file |
|---|---|---|---|
| Super Leaf / Raccoon, Tanooki, Hammer, Frog, Penguin suits | Done | [C] `docs/AUDIT.md` PowerUp rows | `game/player/PowerUp.cpp:34-44`, `StyleRules.cpp:37-44` |
| Blue Shell, Propeller shroom, Fire, Ice, Bubble, Cloud flowers | Done | [C] AUDIT | `game/player/PowerUp.cpp` |
| Giant mushroom | Partial | [I] `PowerUp.h:14` | `game/player/PowerUp.h` |
| Turtle Shell (ride) | Partial | [I] | `game/player/PowerUp.h:13` |
| Power-up allow lists per style and character | Done | [C] `StyleRules::supportsPowerUp` | `game/states/StyleRules.cpp` |
| Mario | Done | [C] physics values match (parity_beta5 section 1) | `game/objects/Physics.h` |
| Luigi (slide, jump, flutter) | Partial | [C] Missing #10; flutter only in SMB2, not built (low impact) | `game/player/Costume.cpp:15` |
| Toad (walk, run, jump, hitbox, jump-same-height in WL2) | Partial | [C] Missing #10 | `game/player/Costume.cpp:15` |
| Peach (demo factory = Mario numbers; float unknown) | Partial | [C] parity_beta5 section 1 | `game/player/Costume.cpp` |
| Peach sprites (v5.22 has none; demo only) | Partial | [C] Mario sheets used | `game/player/Character.h` |
| Wario, Yoshi as playable | Dropped-on-purpose | [C] not original playable characters; Revival roadmap characters | `game/states/RoadmapHub.cpp` |
| Yoshi mount (23 levels) | Partial | [C] Missing #7 | `game/states/LevelViewerBatch3.cpp:332-368` |
| Yoshi colours (4) | Partial | [C] no original colour abilities; no tint art | `LevelViewerBatch3.cpp:1336-1341` |
| Yoshi egg hatch | Missing | [C] Missing #7 | `game/states/LevelViewerFinal.cpp:45-56` |
| Goomba Shoe (riding rules) | Partial | [C] Missing #9 | `LevelViewerBatch3.cpp:447-486` |
| Clown Car | Partial | [C] fire variant (`IsFireClownCar`) not built | `LevelViewerBatch3.cpp:486-516` |
| Lakitu's Cloud | Done | [C] movement numbers from Revival, not decomp | `game/objects/Lakitu.h:51-66` |
| Buzzy and Spiny shell helmets | Partial | [C] hit filter not built; any hurt absorbed | `LevelViewerBatch3.cpp:518-560` |
| Pumpkin helmet (9500) | Done | [C] `ShellHelmet::Kind::Pumpkin` | `game/objects/Vehicles.h` |
| Character costumes (Wario 16, Yoshi 13) | Partial | [C] art only | `game/player/Costume.cpp:35` |
| Character HUD frames (Luigi 40, Toad 41, Peach 43) | Done | [C] `Hud.sprite` | `game/ui/Hud.cpp` |
| Per-stage PlayableCharacters (F37) | Missing | [C] key not read | `game/states/LevelViewer.cpp:1430` |
| Player HP mode, HP section, max HP | Done | [C] AUDIT | `game/player/HealthPoint.h` |

## 3. Styles, themes, backgrounds, music

| Feature | Status | Evidence | Revival file |
|---|---|---|---|
| Demo 2.1 theme list | Partial [U] | Loader is shared; not run per theme | `engine/assets/Theme.cpp`, `game/render/Backdrop.cpp` |
| v7.8 themes: 350 (2019: 273), 28 style folders | Partial [U] | [C] `docs/v78_findings.md` themes section; per-theme check not run | `engine/assets/StyleCatalog.cpp` |
| 7.8-only theme lists (NSMBU 21, NSMBWii 18, MarioInKA 15, WarioLand 14, CandyArcade 9) | Partial [U] | [C] v78_findings | `engine/assets/StyleCatalog.cpp` |
| ThemeVersion 2 settings (SMA4, SMEW) | Partial [U] | [C] v78_findings | `engine/assets/Theme.h` |
| `BackgroundTheme` level override | Missing | [C] Missing #3 | `game/states/LevelViewer.cpp:1574` |
| Backgrounds: data-driven Theme, BgLayer, BgObject, Bg*Define | Done | [C] both designs match (v78 "removed" list) | `game/render/Backdrop.cpp:78-101` |
| Liquids: water, poison, lava, underwater backdrop | Partial | [C] liquid tiles built; `BgPoison` / `BgUnderWater` [I] | `game/states/LevelViewer.cpp:317` |
| `LiquidLayer`, `FallIntoLava` (7.2) | Done | [C] AUDIT (lava sink) | `game/states/LevelViewer.cpp:317` |
| HD `@2x` textures (7.8: 373 PNGs) | Missing [U] | [C] v78_findings: 2019 looks for `.bmp`, 7.8 for `.png` @2x | `engine/render/TextureCache.cpp` |
| Sprite v2 JSON with named animations (7.8) | Partial [U] | [C] v78_findings | `engine/assets/Sprite.cpp` |
| Sound: 7.8 ships 1,142 new audio files (WAV, OGG) | Partial [U] | [C] v78_findings "The big one: sound" | `engine/audio/Audio.h` |
| 13 new 7.8 BGM tracks (Challenge, Avatar, Profile, Update, MarioMap) | Missing [U] | [C] v78_findings | `engine/audio` |
| Environments: dark cave (1, 6) | Done | [C] `LevelViewerBatch3.cpp:1455` | `game/states/LevelViewerBatch3.cpp:1455` |
| Environments: Lighthouse, ThunderStorm, Silhouette | Missing | [C] Missing #18 | — |
| Lighting cycle, gradation, light overlay (7.8 `InitLightOverlay`) | Missing | [C] Missing #18 | — |
| Stage intro card, `SkipStageIntro` | Done | [C] 7.8 key present | `game/states/MenuScreens.h:573` |
| Music per stage (BGM Area, music picker) | Done | [C] AUDIT | `game/editor/MusicPicker.cpp` |
| Pause and clear music behaviour, RestartBGMMethod (F14) | Missing | [C] devlog section 6 | — |

## 4. Level format keys, sub-stages, warps, events, camera, ability flags

| Feature | Status | Evidence | Revival file |
|---|---|---|---|
| `.map` and `.sfmb_map` read and write | Done | [C] `engine/assets/Level.cpp`, `LevelWriter.cpp`; 631 levels load (AUDIT release check) | `engine/assets/Level.cpp` |
| Encrypted maps (8 renamed 7.8 levels, same key as ThemeSettings) | Done [U] | [C] v78_findings; Codec decodes | `engine/assets/Codec.cpp` |
| Keys: Gravity, MaxHP, LiquidLayer, Environment (1, 6), AutoScroll 1-13 | Done | [C] parity_beta5 "Covered" | `game/states/LevelViewer.cpp`, `StageCamera.h` |
| AutoScroll modes 14, 15 | Partial | [I] speed 0; 0 levels use them | `game/states/StageCamera.h:71-73` |
| `AutoScrollX/YSpeed` in editor | Missing | [C] F29 | `game/editor/Editor.cpp` settings |
| `BackgroundTheme` | Missing | [C] Missing #3 | — |
| `InitialX` / `InitialY` (7.8, 2 levels) | Missing | [C] parity_beta5 section 5 | — |
| `InitialShape` (7.8 `GameStateShapeChange`) | Missing | [C] no shipped level sets a real shape | — |
| `EntranceType` | Missing | [C] Missing #13 | — |
| `HideHUD`, `InitialLifeCount` | Missing | [C] Missing #14 | `game/editor/Editor.cpp:1162-1163` |
| `RestartBGMMethod` | Missing | [C] Missing (F14) | — |
| `AbilityFlag` bit 0x1000 (HP mode) | Done | [C] read | `LevelViewerObjects.cpp:70` |
| `AbilityFlag` full picker (shell carry, spin jump, wall jump, etc.) | Missing | [C] F36 | — |
| `PlayerCanJumpOver` on FlagPole | Missing | [C] F35 | — |
| Sub-stages (Sub1-4; 69 v5.22, 66 v7.8, 32 demo levels) | Done | [C] parity_beta5 "Covered" | `game/states/LevelViewerStages.cpp:1` |
| Warps, pipes, doors, boundary warp, warp zone | Done | [C] docs/ROADMAP "covered" | `game/objects/WarpZone.h`, `LevelViewerDoors.cpp` |
| Events (Speech, NPC triggers, message) | Partial | [C] `ActionAfterEvent`, `ItemAfterEvent`, `LookAt` unread (F5-F7) | `game/objects/NonPlayerCharacter.h` |
| Camera (StageCamera, boundaries, camera stop) | Done | [C] AUDIT | `game/states/StageCamera.h` |
| Camera Boundary (Revival object) | Done [U] | [C] no 7.8 class | `GizmosBatch4.h:265-270` |
| Level `Shape` as save-record power-up | Done | [C] `game/levels/Adventure.cpp:168` | — |
| Stage-level `PlayableCharacters` | Missing | [C] Missing (above) | — |
| Level comment / Creator name | Done | [C] hub shows comment | `game/states/LevelsHub.cpp:1548` |
| Stage pack / Challenge stage list | Done | [C] `game/states/MenuScreens.cpp:146` | `game/screens/Challenge.cpp` |

## 5. Editor

Dialogs and ribbon: full row list in `docs/demo21_parity.md` sections I and J (33 dialogs, 37 ribbon commands). Summary here:

| Feature | Status | Evidence | Revival file |
|---|---|---|---|
| Ribbon File / Edit / Play test / Options / Etc / Tools / Lock / Hide / Stage (main and Sub1-4) | Done for 25 of 37 | [C] `docs/demo21_parity.md` section J | `game/editor/Editor.cpp:612-653` |
| Lock and Hide for Semi Solids, Liquids, PixelArts (6 commands) | Missing | [C] F19 | — |
| About box (dialog 100, ribbon About) | Missing | [C] demo21_parity I/J | — |
| Pick a stage to move through this pipe (dialog 327) | Partial | [I] | `game/editor/Editor.cpp:73` |
| Select characters to join this stage (352) | Missing | [I] | — |
| Objects - double click to jump (402) | Missing | [I] | — |
| Cloning GameTheme (415) | Missing | [C] F41 "Clone selected theme" | — |
| Theme Definition Editor (388), Manage ThemeSettings (350), Select theme (363, 386) | Partial | [I] property grid not complete (F41) | `game/editor/EditorTheme.cpp` |
| Manage PixelArt v0.8 (367), Create new PixelArt (369) | Partial | [C] F30 upgrades missing | `game/editor/PixelArtEditor.cpp` |
| PixelArt Favorites (373), Import PixelArt from file (375) | Missing | [C] F30 | — |
| Choose Frames for PixelArt Animation (398) | Partial | [I] | `game/editor/PixelArtEditor.cpp` |
| Manage CustomEnemy Template (417), Custom Enemy Favorites (428), Gallery (432) | Partial / Missing | [C] template manager exists; favourites and gallery missing | `game/editor/EnemyTemplateEditor.h` |
| Music Block Helper (420), Music Block Tuner dialog (426), Select Voice Type (423) | Partial | [C] F27 | `game/editor/PaletteData.cpp:24` |
| Select BGM (404) | Done | [C] | `game/editor/MusicPicker.cpp` |
| Select Costume (325) | Done | [C] | `game/editor/EditorCostumes.cpp` |
| Live Text Editor (410), Edit Text (400) | Partial | [C] F40 aliases and symbol grid missing | `game/editor/Editor.cpp:1256` |
| Supported type management (406) | Partial | [I] | `game/states/LevelViewer.h:196` |
| Ability flags picker (331) | Missing | [C] F36 | — |
| Custom Blocks v0.1 and TileSet import (F39) | Missing | [C] devlog section 6 | — |
| Auto-save | Partial | [C] silent `.AutoSave` every 60 s; no recovery screen | `game/editor/Editor.cpp:39` |
| Backup / restore (7.8 strings) | Missing | [C] 7.8 "Backup map", "Restore failed" | — |
| Copy between levels; Copy from Slot | Missing | [C] docs/editor.md | — |
| Config for MapEditor (365) | Partial | [C] F16 options missing | `game/states/GameConfig.cpp` |

## 6. Game flow

| Feature | Status | Evidence | Revival file |
|---|---|---|---|
| Title screen, mode row, Credits link | Done | [C] `game/states/MenuScreens.h:56-71` | `game/states/MenuScreens.cpp:501` |
| Stage select / world map | Done | [C] `game/states/LevelsHub.cpp`, `WorldMapScreen.cpp` | `game/states/WorldMapScreen.cpp` |
| Options screen | Partial | [C] Missing #16 | `game/states/MenuScreens.h:331-357` |
| Options: AspectRatio, BorderlessWindow, SkipStageIntro, ZoomFactor, VSync, FrameRate, HudStyle, ReduceMotion, TextOutline, WallJump, UiScale, Stereo3D, Controls | Done | [C] `GameConfig.cpp` keys | `game/states/GameConfig.cpp` |
| Options: WindowPlacement, SpriteLoadMode, LightEngine quality, ObjectShadow, RenderEngine | Missing | [C] 7.8 keys (v78_findings) not in GameConfig | `game/states/GameConfig.cpp` |
| Options: volumes (BGM, SE) | Done | [C] `VolumeBGM`, `VolumeSE` | `game/states/GameConfig.cpp` |
| Pause menu (Continue, Restart, Give up 1 life, Sound, Go to title) | Done | [C] Demo 2.1 pause strings | `game/states/MenuScreens.h:296-308` |
| Stage intro card | Done | [C] | `game/states/MenuScreens.h:573` |
| Clear screen / stage clear | Partial | [C] `GameStateSingleStageClear` not built (demo21_parity A) | `game/states/LevelViewer.cpp` |
| Death, game over, time up | Done | [C] `GameStateDie`, `GameStateGameOver`, `GameStateTimeUp` | `game/states/MenuScreens.cpp:1690` |
| Saves (save slots, Continue) | Done | [C] `game/levels/Adventure.cpp` | `game/levels/Adventure.cpp` |
| Save slot copy (7.8 "Copy from Slot") | Missing | [C] | — |
| Achievements and trophies | Dropped-on-purpose [C] | No class, string or function in any of the three builds (parity_beta5 section 5) | — |
| Cheat codes | Dropped-on-purpose [C] | None in originals (hidden_content.md section 3) | — |
| Mini game | Dropped-on-purpose [C] | Demo shell only; nothing creates it | — |
| Overworld map (original) | Dropped-on-purpose [C] | Art only in originals; Revival adds its own world map | `game/states/WorldMapScreen.cpp` |
| Credits screen | Partial | [C] built from Demo strings; 7.8 list longer (about 100 names) | `game/states/MenuScreens.h:537` |
| Post-game credits trigger | Partial [U] | original trigger unknown | — |
| Title screen attract mode | Done | [C] project rule: peaceful camera pan | `app/main.cpp` |
| Localisation / language | Missing | [C] Config F16 "Language code" | — |
| Accessibility options (reduce motion) | Partial | [C] `ReduceMotion` key exists; colour hints missing | `game/states/GameConfig.cpp` |

## 7. Online (7.8 online layer)

Revival has a local mock service and a server screen; the original server (`neoarc` RPC, port 50000/50001) is not in this checkout. Per `docs/v78_findings.md`, the 7.8 online list is:

| 7.8 online feature | Status | Decision / evidence | Revival file |
|---|---|---|---|
| Accounts: login, register, device activation code, change user name | Partial | Replaced by the Revival server (`tools/server_mock`) and the local profile; no real accounts [C] | `game/levels/OnlineStageService.cpp`, `game/states/ServerScreen.cpp` |
| Profiles: country, avatar, stats, comments | Partial | Local profile and 16x16 avatar painter built; extended avatars and stats missing [C] | `game/profile/Profile.cpp` |
| Likes and ratings (LikeStage, RateStage) | Partial | `game/levels/OnlineStageService.cpp:21` has `rate()`; likes not confirmed [U] | `game/levels/OnlineStageService.cpp:21` |
| Stage list filters (hide rated, cleared) | Missing | [C] sort only (`StageService.cpp:17`) | `game/levels/StageService.cpp` |
| Report stage / report cheater | Missing | [C] ReportStage, ReportCheater RPCs in 7.8 | — |
| Challenge mode (7.7) with leaderboard | Partial | Revival has `game/screens/Challenge.cpp`; leaderboard RPC not built [C] | `game/screens/Challenge.cpp` |
| Shop, inventory, inbox (7.3) | Dropped-on-purpose [C] | Needs the original server; `docs/parity_beta5.md` section 5 says online only | — |
| Discord integration (`discord_game_sdk.dll` in 7.8) | Replaced by Discord tab [I] | Revival Discord tab (server list) — not verified in this sweep [U] | `game/levels/ServerList.cpp` |
| Box2D online user list (7.8 only) | Dropped-on-purpose [C] | Visual only; no gameplay | — |
| Update checker (`checkUpdate`, `getUpdateBaseUrl`) | Replaced [I] | Revival has its own update screen | `game/states/UpdateScreen.cpp` |
| Offline message ("Server is offline") | Done [U] | Revival online tab talks to mock | `game/states/ServerScreen.cpp` |
| Stage protected by server due to ratings | Dropped-on-purpose [I] | Requires the original server | — |

## Counts

Counted from the status column of the tables above (159 rows). Replaced = online only, where our server or Discord tab takes the 7.8 feature's place.

| Section | Done | Partial | Missing | Dropped-on-purpose | Replaced |
|---|---|---|---|---|---|
| 1. Objects | 15 | 19 | 5 | 0 | 0 |
| 2. Power-ups and forms | 8 | 12 | 2 | 1 | 0 |
| 3. Styles, themes, music | 5 | 7 | 6 | 0 | 0 |
| 4. Level format | 11 | 2 | 10 | 0 | 0 |
| 5. Editor (dialog and ribbon summary rows) | 3 | 10 | 10 | 0 | 0 |
| 6. Game flow | 9 | 5 | 3 | 4 | 0 |
| 7. Online | 1 | 4 | 2 | 3 | 2 |
| **Total** | **52** | **59** | **38** | **8** | **2** |

Rows marked [U] (unverified: no run, no per-theme check) are counted under their stated status. Counts are a first pass from this document, not an audit line by line.
