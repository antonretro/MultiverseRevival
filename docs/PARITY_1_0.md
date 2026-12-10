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

0. **[DONE, ship 61, objects-b2] Angry Sun 3061 (was missing, first on the list at Anthony's request).** Palette id 3061 is named in the demo editor but has no class or factory case; props (sprites 196-197, CanRespawn, CirclingCount/Radius, DelayAfterDive/BeforeDive, DiveDepth, DiveDuration, DelayUntilFirstDive, StartFromLeft, StartMovement) are in `docs/parity_beta5.md` section 6 (F42). Revival has only avatar icon 196 [C] (`grep 3061` in `game/`: no palette or object). Also in 7.6 as "pending".
1. **[DONE, claude/objects-b6 up to f9aef15 (carry), reported by coordinator #3] Carrying: the Demo 2.1 shell-carry ability flag, carryable objects, holding and throwing items.** Missing. Found by the d7 editor session. Very visible in play. Not in any row above before this.
1a. **[DONE, claude/objects-b6 up to f9aef15; all 7 in AbilityFlag.h as inRevival = true; code only, not built] 7 of the 14 ability-card moves did not exist in Revival.** `engine/assets/AbilityFlag.h` has `inRevival = false` for: Carry, Spin jump, Ground pound, Item box, Air spin, Super jump, Items from shells. Ability flags are read only as the HP bit, so these cards do nothing in play [C]. Ranked above the lift and enemy-fidelity rows (coordinator #3).
1. **[DONE, claude/objects-b6 a00216a, parity worker local_44f1af9f] Lift riders are not carried.** Enemies and items on a lift fall off. Lifts are in 268 levels. [I] `game/objects/Lift.h`
2. **[DONE, claude/objects-b6 a00216a, parity worker local_44f1af9f: type 10, types 11-14 per FUN_004d7b50] Lift types 10-14 stand still** (5 of 15). Editor names them "Fall (after once)", "D->U", "R->L", "U->D", "L->R". [C] `Editor.cpp:76-79`, `Lift.h` default branch.
3. **[DONE, claude/parity-rows 3bccfbb] `BackgroundTheme`.** The value is the background-decoration CLASS of FUN_00542ab0 (`backgroundSetName`: 0 Mountain, 1 Cloud, 2 none, 3 UnderWater, 4 Fence, 5 SnowFence, 9 Underground, 10 Castle, 11 GhostHouse, 12 AirShip), not a Theme index: the level pairs prove it (Theme 2 Castle -> 10, 1 Underground -> 9, 9 AirShip -> 12, 11 Athletic -> 2). Revival already used it for 2019 int-Theme maps; it now applies to any Theme form (decoder scan: 1 of 94 Demo 2.1 maps sets it, int Theme 0 -> 0, so Demo levels look the same). Editor Stage settings > Theme: "Background" (Theme's own + the 13 classes). [C] v5.22 Stage +0x180, v7.8 Stage.c:1820-1832.
4. **[DONE, reported by contact-fixes; ship 61, objects-b4 36cc560] Cannon: Chance / FireType / Ignited.** Were already handled (row was stale). Default Chance fixed to 30 (v5.22 ctor). `Ignited` is not a Cannon key in v5.22 (only the v7.8 3047 shot uses it). [C] `LevelViewerBatch3.cpp:257`.
5. **[DONE, objects-b5 08743a1] Object Generator.** Range and the GenerateType table were done in objects-b4 36cc560; every GenerateType target now spawns, including 2018 / 2021 / 3008 / 3021 / 6020 / 8002.
6. **[not used by any level (draw-time keys only), reported by contact-fixes] Conveyor Belt Design.** Draw-time key; values not in the decomp; used by 0 of 479 decoded shipped levels. [C] `LevelViewerBatch3.cpp:254`.
7. **[Yoshi egg hatch DONE, objects-b5 08743a1: hatches into a green Yoshi, FUN_0048c4d0(x, y, 0x1f41)] Yoshi (23 levels):** mounted Yoshi does not raise Mario; colours have no art and no original colour abilities; Fire Mario fires and the tongue on one press. Mount trigger and tongue length are guesses. [C] `docs/parity_beta5.md` section 2.
8. **[DONE for Bowser Jr. throws, Boom Boom phases and enemy numbers, reported by coordinator #3 (claude/objects-b6; f6d2f48 earlier)] Enemy fidelity.** Still open: Bowser Jr. fireball attacks (0xfa1 / 0xfa3); Boom Boom faster phases and winged jump; Goombrat (only in Demo 2.1, not read); Monty Mole pop-out wait (not found in the decomp). Boo (10 levels), Magikoopa (7) still carry guessed numbers. Rex, Eerie and Rugby Ball cannot be checked with the current decomp. [C] `docs/parity_beta5.md` section 3.
9. **[DONE per contact-fixes, claude/objects-b6 15a9d9b + 925db7a (key 3 = Down fix); code only, not built. ShoeType 1 = Stiletto is stored but nothing reads it, so it rides like a normal shoe] Goomba Shoe (10 levels):** riding rules are guesses; `ShoeType`, `Winged`, `PowerUp` keys ignored. [C] `LevelViewerBatch3.cpp:171-186`.
10. **[DONE, reported by contact-fixes; already in code: Physics.h PhysicalProperties::forCharacter, set at LevelViewer.cpp:1765; not re-verified here] Luigi and Toad play like Mario.** Was: Luigi slides about 3x longer (decel 0.025 vs 0.075) and jumps about 15 px higher (-4.5); Toad walks 1.75 (Revival 1.5), runs 3.15 / 3.75, jumps -3.5, hitbox 24 (duck) vs 31. [C] `docs/parity_beta5.md` section 1.
11. **[DONE, reported by contact-fixes; already in code: DonutLiftState and FlipBlockState used in LevelViewerBlockTiles.cpp; not re-verified here] Donut, flip, ice, P, on/off blocks** were solid only. [C] `TileCollision.cpp:15-17`, `docs/AUDIT.md:30`.
12. **[not used by any level (draw-time keys only), reported by contact-fixes] Burner Action and Bullet.** Draw-time keys; values not in the decomp; used by 0 of 479 decoded shipped levels. [C] `GizmosBatch4.h:39-44`.
13. **[DONE in code, claude/objects-b6 @ 8420dc9, not built yet; sky stages DONE, claude/objects-b6 9d51e6a: vine out of the top -> EnterSky -> the SkyStageName level, falling out returns to the Sky Exit, v7.8 [C]] Level `EntranceType`** was not read (8-9 levels per set). Values: 1 = CommonEntrance walk-in, 2 = pipe exit 0, 3 and 0 = plain start [C] GameStateStageIntro.c:415. **Sky stages** (`SkyStageName`, sky enter, sky intro) not built (about 5 levels per set). [C] `docs/parity_beta5.md` section 5.
14. **[DONE, reported by contact-fixes; already in code: read at LevelViewer.cpp:146-154; not re-verified here] `HideHUD` and `InitialLifeCount`** were editable but never read by `LevelViewer` (`lives_` was hard-coded to 3). [C] `Editor.cpp:1162-1163`, F12/F13 in section 6.
15. **[DONE, claude/parity-rows ffb1a6c / 7d89a14] Ability flags picker (F36) and per-stage Playable Characters (F37).** F36 was already built (Editor settingsFields: "Ability preset" enum with the 6 v7.8 presets + one "Card:" bit per ability). F37: the Demo 2.1 Stage key "PlayableCharacters" (exe strings; 15 of 94 Demo maps set it: "Luigi" x2, "Toad" x3, "Peach" x1, "Mario,Luigi,Toad,Peach" x6, ...) is now read: the chosen character when listed, else the first listed one the style allows and that has its own sheets (Toad / Peach never from Mario's art), else Mario; editor field "Playable characters". The Demo's select screen for 2+ names: 1.x (the Options choice stands in).
16. **Config v2 options.** [DONE, claude/parity-rows 7d89a14] Show realtime timer (HUD play time) and Screen shake strength (Off/Weak/Normal/Strong/Double = 0/25/50/75/100; POW, Yoshi shock and Sledge landings now shake the world view; the HUD never shakes; 0 = no offset). [1.x, evidence] Lower FrameRate, Rough movement and Limit Sprite count only act through per-style keys: all 33 ThemeSettings.sfmb_theme files we have (Demo 2.1 + every style pack, decoded) have `FlickerSafeSpriteCount` 0 and `ForceRoughMovement` False and no frame-rate key, so with every shipped style they do nothing. LightEngine quality (Best / Half light texture) is a performance knob only. All six keys and their help texts are in the Demo 2.1 MarioConfig.exe [C strings]. Original list: Lower FrameRate, Rough movement, Limit Sprite count, LightEngine quality, Screen shake strength, Show realtime timer, Language code. **i18n groundwork (1.0):** the Language code key and string lookup go into 1.0 as groundwork only; full translations are 1.x (coordinator #3). [C] `GameConfig.cpp` keys list.
17. **[DONE, already built in B5 batch 2, reported by coordinator #3] Safe Block 138** (enemy-only instant-kill) was solid only. [C] `LevelViewer` / `TileCollision.cpp:16`.
18. **Gradation / lighting cycle, Lighthouse and other environments (ThunderStorm, Silhouette)** not built. 0 shipped levels use 3, 4, 5; Lighthouse is in 3 levels. [C] `docs/parity_beta5.md` section 5.
19. **[DONE as is, coordinator #3] Auto-save recovery and cross-level copy.** The Demo 2.1 editor (CMarioMapEditorView::OnTimer strings) auto-saves to `Resources\Map\.AutoSave\YYYYMMDD_HHMM_<name>.sfmb_map`, skips when nothing changed, and has no restore prompt of its own (the "recover auto-saved documents" text is MFC's stock string); a map that fails to load says to look in `.AutoSave`. Ours: every 60 s when dirty to `MyLevels/.AutoSave/<world>.sfmb_map`, a "Restore unsaved changes?" offer, `.bak` on a corrupt load: a superset. Cross-level copy works (the clipboard survives opening another level). 1.x: timestamped history files like the original.
20. **[POST-1.0 (1.x), per the freeze rule "no decomp = 1.x": neither string exists in any exe we have (Demo 2.1, v5.22, v7.8); devlog-only; coordinator #3] Custom Enemy `WeaponPosition` and Baseball** (F38) missing. [C] `CustomEnemy.h`.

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
| Red / Yellow POW 6047 / 6048 | Done (POW physics fixed, claude/objects-b6 9d51e6a) | [C] Yellow in-play effect not verified (parity_beta5) | `game/objects/PowBlock.h:13-18, 66-76` |
| Message Block 1022 | Done | [C] built (GizmosBatch4.h:14-20); popup look not compared | `game/objects/GizmosBatch4.h:11-20` |
| Animated Pixel Art 6044 (frame loop and Behavior guessed) | Partial | [C] parity_beta5 section 4 | `game/objects/GizmosBatch4.h:204-209` |
| Pixel Art `6040` Brightness glow (F11) | Missing | [C] devlog section 6 | `LevelViewerBatch3.cpp:1466` |
| Snow 6046 (class exists; 0 palette entry, 0 levels) | Missing (palette) | [C] `game/editor/PaletteData.cpp` has no 6046 | `game/objects/Snow.h` |
| Lift types 0-9 | Done | [C] Lift.h setSpeed | `game/objects/Lift.h`, `LevelViewerPlatforms.cpp` |
| Lift types 10-14 | Done (claude/objects-b6 a00216a) | [C] see Missing #2 | `game/objects/Lift.h` |
| Lift riders (enemies and items) | Done (claude/objects-b6 a00216a) | [I] see Missing #1 | `game/objects/Lift.h` |
| Sky Lift 6010 | Done | [C] SkyBridge.c keys Length, Design | `game/objects/Lift.h` |
| Cannon 6024 | Done (Chance default 30; objects-b4 36cc560, ship 61) | [C] Missing #4 (contact-fixes, claude/objects-b4) | `game/states/LevelViewerBatch3.cpp:257` |
| Conveyor Belt 6030 | not used by any level (draw keys only) | [C] Missing #6 (contact-fixes) | `LevelViewerBatch3.cpp:254` |
| Burner 6033 | not used by any level (draw keys only) | [C] Missing #12 (contact-fixes) | `GizmosBatch4.h:39-44` |
| Object Generator 6035 | Done (Range, GenerateType; all targets spawn, objects-b5 08743a1) | [C] Missing #5 (contact-fixes, claude/objects-b4) | `LevelViewerBatch3.cpp:218` |
| Enemy Generator 6012 | Done (loads from levels) | [C] not in palette of either original build | `game/objects/EnemyGenerator.h` |
| NPC 6032 | Done | [C] 40 / 40 / 20 levels | `game/states/LevelViewerBatch3.cpp` |
| Message / Speech / NPC talk states | Done | [C] GameStateSpeech, NPC (parity_demo21 section A) | `game/objects/SpeechPoint.cpp` |
| Solid, semi-solid, island, mushroom island, river bridge, wall, boss bridge | Done | [C] AUDIT | `game/states/LevelViewerPlatforms.cpp`, `LevelViewerBatch2.cpp` |
| Slopes 768-772 (Revival) | Done | [C] AUDIT | `game/physics/TileCollision.cpp:6` |
| Donut 64, flip 152, ice 120, P 80/81, on/off 176/178/183 | Done per contact-fixes (not re-verified) | [C] Missing #11 | `TileCollision.cpp:15-17` |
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
| Luigi (slide, jump, flutter) | Done per contact-fixes (forCharacter, not re-verified); flutter not built | [C] Missing #10; flutter only in SMB2, not built (low impact) | `game/player/Costume.cpp:15` |
| Toad (walk, run, jump, hitbox, jump-same-height in WL2) | Done per contact-fixes (not re-verified) | [C] Missing #10 | `game/player/Costume.cpp:15` |
| Peach (demo factory = Mario numbers; float unknown) | Partial | [C] parity_beta5 section 1 | `game/player/Costume.cpp` |
| Peach sprites (v5.22 has none; demo only) | Partial | [C] Mario sheets used | `game/player/Character.h` |
| Wario, Yoshi as playable | Dropped-on-purpose | [C] not original playable characters; Revival roadmap characters | `game/states/RoadmapHub.cpp` |
| Yoshi mount (23 levels) | Partial | [C] Missing #7 | `game/states/LevelViewerBatch3.cpp:332-368` |
| Yoshi colours (4) | Partial | [C] no original colour abilities; no tint art | `LevelViewerBatch3.cpp:1336-1341` |
| Yoshi egg hatch | Done (objects-b5 08743a1, green Yoshi) | [C] Missing #7 | `game/states/LevelViewerFinal.cpp:45-56` |
| Goomba Shoe (riding rules) | Done per contact-fixes (15a9d9b, 925db7a; not built) | [C] Missing #9 | `LevelViewerBatch3.cpp:447-486` |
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
| `AutoScrollX/YSpeed` in editor | Done (ship 61, objects-b2; reported by contact-fixes: 14 Dynamic matches the original, a no-op in Demo 2.1) | [C] rows show when AutoScroll = 13; 14 Dynamic matches the original (no-op in Demo 2.1, FUN_00587a80) | `game/editor/Editor.cpp` settings |
| `BackgroundTheme` | Missing | [C] Missing #3 | — |
| `InitialX` / `InitialY` (7.8, 2 levels) | Missing | [C] parity_beta5 section 5 | — |
| `InitialShape` (7.8 `GameStateShapeChange`) | Missing | [C] no shipped level sets a real shape | — |
| `EntranceType` | Done in code (claude/objects-b6 @ 8420dc9, not built yet) | [C] Missing #13; values from GameStateStageIntro.c:415 | — |
| `HideHUD`, `InitialLifeCount` | Done per contact-fixes (LevelViewer.cpp:146-154) | [C] Missing #14 | `game/editor/Editor.cpp:1162-1163` |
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
| Manage PixelArt v0.8 (367), Create new PixelArt (369) | Partial | [C] token budget DONE (claude/pixelart-tokens): Manage title "Token used n/257 (m available)", rows "tokens (WxH)", create dialog Token required / available, 8 px size steps, refusal message; favorites / import still F30. Demo 2.1 MarioMapEditor.exe (recovery/bin/demo2.1; not in the Ghidra export, read with capstone): cost (W/8)*(H/8) @0061f120, budget 0x101 = 257 @004b4440 / @00660170, create refused when required > available @004a99ac "There are not enough available token so you can't create this.", title " | Token used %d/%d (%d available)" @004b4450, sizes 8..64 step 8 @004a9b79; game Mario.exe Stage::AddCustomTexture _global.c l.301151-301157 (same cost and 0x101; over budget or side not a multiple of 8 throws "Invalid PixelArt", ours keeps loading). Stage text "128 tokens" (BeginnerBrothers 3) predates 2.1's 257. | `game/editor/PixelArtEditor.cpp` |
| PixelArt Favorites (373), Import PixelArt from file (375) | Missing | [C] F30 | — |
| Choose Frames for PixelArt Animation (398) | Partial | [I] | `game/editor/PixelArtEditor.cpp` |
| Manage CustomEnemy Template (417), Custom Enemy Favorites (428), Gallery (432) | Partial / Missing | [C] template manager exists; favourites and gallery missing | `game/editor/EnemyTemplateEditor.h` |
| Music Block Helper (420), Music Block Tuner dialog (426), Select Voice Type (423) | Partial | [C] F27 | `game/editor/PaletteData.cpp:24` |
| Select BGM (404) | Done | [C] | `game/editor/MusicPicker.cpp` |
| Select Costume (325) | Done | [C] | `game/editor/EditorCostumes.cpp` |
| Live Text Editor (410), Edit Text (400) | Partial | [C] F40 aliases and symbol grid missing | `game/editor/Editor.cpp:1256` |
| Supported type management (406) | Partial | [I] | `game/states/LevelViewer.h:196` |
| Ability flags picker (331) | Missing | [C] F36 | — |
| Custom Blocks v0.1 and TileSet import (F39) | Done (ship 61, objects-b3 / p2 / p3) | [C] devlog section 6 | — |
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

## 8. Changelog gaps (`docs/changelog_gaps.md`, F1-F57)

Anthony ruled (QUEUE.md 2d): **all 43 open changelog items are 1.0; none is After-1.0.** Status below is the doc's own status, mapped as: have / done = Done, partial = Partial, missing = Missing, check = Partial [U] (not verified). Items the doc corrected (F1, F12, F13, F14, F35, F54) are shown as the corrected status. F-items that are not open (done) are listed as Done for completeness.

| Item | Status | Evidence | Revival file |
|---|---|---|---|
| F1 Safe Block (enemy-only kill, star-dust puffs) | Done | [C] changelog_gaps: B5 batch 2 | `game/states/LevelViewerBlockTiles.cpp` |
| F2 Goomba variants (Galoomba, Goombrat, Goombud) | Done | [C] changelog_gaps | `game/editor/PaletteData.cpp:84`, `ExtendedEnemies.h` |
| F3 Toad playable: own physics, hitbox, flags | Partial | [C] parity_beta5 section 1 | `game/player/Costume.cpp:15` |
| F4 Object Generator spawners (Range, count) | Done | [C] changelog_gaps: B5 batch 2; on/off stop and item 2018 not built | `game/states/LevelViewerBatch3.cpp:218` |
| F5 NPC after-event, look-at | Partial | [C] ItemAfterEvent read; ActionAfterEvent, LookAt not re-checked | `game/states/LevelViewerBatch3.cpp:293` |
| F6 NPC text options (font sizes, proportional, word wrap) | Missing | [C] one bitmap font | `game/ui/MessageBox.h` |
| F7 NPC voice (General MIDI voice + octave) | Missing | [C] flat "Text" SE | `game/states/LevelViewerBatch3.cpp:1067` |
| F8 Message block (long text box) | Done | [C] | `game/objects/GizmosBatch4.h:14` |
| F9 Themed solid blocks (pink, pumpkin, grate, glass, crate kinds) | Partial | [C] only 1027 Solid, 120 Ice | `game/physics/TileCollision.cpp` |
| F10 Dark cave environment | Done | [C] | `game/states/LevelViewerBatch3.cpp:1458-1475` |
| F11 Pixel Art 6040 Brightness glow in dark caves | Done | [C] changelog_gaps: B5 batch 2 | `LevelViewerBatch3.cpp` drawDarkness |
| F12 HideHUD stage setting | Done | [C] corrected: read at `LevelViewer.cpp:122`, HUD skipped `:2706` | `game/states/LevelViewer.cpp` |
| F13 InitialLifeCount (-1 = infinite) | Done | [C] corrected: `LevelViewer.cpp:131-132`; editor range lacks -1 check | `game/states/LevelViewer.cpp` |
| F14 RestartBGMMethod stage setting | Done | [C] corrected: `LevelViewer.cpp:123-126`, `Editor.cpp:1175` | `game/states/LevelViewer.cpp` |
| F15 Config: continue BGM on difficult levels | Missing | [C] not in `GameConfig.h` | `game/states/GameConfig.h` |
| F16 Config "For Game" options (skip intro, warnings, timer, shake, Discord) | Partial | [C] SkipStageIntro, ReduceMotion only | `game/states/GameConfig.h:33,38` |
| F17 Game theme gallery (metadata, download, info) | Partial | [I] from FEATURES.md | `game/states/RoadmapHub.cpp` |
| F18 Title top-bar buttons (gallery, music, mail, profile, shop, help, exit) | Partial | [C] title icon row being built (QUEUE 2e) | `game/states/MenuScreens.h:54-66` |
| F19 Manage ThemeSettings: list, properties, clone | Missing | [C] read-only ThemeSettings; clone missing | `game/editor/EditorTheme.cpp:194` |
| F20 Stage World online browser (difficulty, W/L, likes, tags) | Partial | [C] ONLINE tab + mock service | `game/states/LevelsHub.h`, `game/levels/StageService.h` |
| F21 Stage filter toggles and hide filters | Partial | [C] sorts and search only | `game/levels/StageService.cpp:16-59` |
| F22 Locked stage (missing theme shows a lock) | Missing | [C] missing themes fall back to SMB | `game/states/LevelViewer.cpp:125` |
| F23 Mixed-theme stages, "updated by creator (rN)" comment, stage download | Partial | [C] download and revision exist; no multi-theme stages | `game/levels/OnlineStageService.cpp` |
| F24 Magic Orb item (sprite 76-79, HitGoalOrb.ogg) | Done | [C] changelog_gaps: B5 batch 2; styles without the ogg use HitGoalBox [guess] | `game/objects/Item.cpp` |
| F25 3UP Moon (sprite 80, Effect 151, 1UP sound x3) | Partial | [C] +3 lives at `LevelViewer.cpp:495`; no effect 151 | `game/states/LevelViewer.cpp:495` |
| F26 P-Block (tiles 80/81, 720 ticks) | Done | [C] | `game/objects/StageTiles.h:127-154` |
| F27 Music Block Tuner dialog (per-instrument octave) | Partial | [C] one Instrument property | `game/objects/NoteBlock.h:23-69` |
| F28 Pixel Art Wall tiles Width x Height; Animated Pixel Art | Partial | [C] 6063 draws one image | `game/objects/GizmosBatch4.h:202-280` |
| F29 AutoScroll Custom X/Y speed; mode 14 Dynamic | Partial | [C] mode 13 runs; 14 unimplemented; editor fields missing | `game/states/StageCamera.h:51-73` |
| F30 PixelArt manager, favorites, file import, 32-colour quantiser | Partial | [C] basic 16-colour editor; token budget done (257, (W/8)*(H/8), see row 177); favorites, import, quantiser missing | `game/editor/PixelArtEditor.h` |
| F31 Custom Enemy patrol (FlyStyle 7) | Done | [C] | `game/objects/CustomEnemy.h:41,100-103` |
| F32 Config v2 retro display (Lower FrameRate, Rough movement, Limit Sprite count, LightEngine quality) | Partial | [C] four options missing | `game/states/GameConfig.h:36,51-55` |
| F33 Localised tile names 272-277 | Partial | [C] 138/168/256 exist; 272-277 absent | `docs/data/tile_names.txt` |
| F34 Upload validation, CustomEnemy Gallery, Music Block helper, PlayableCharacters | Partial | [C] template manager only | `game/editor/EnemyTemplateEditor.h` |
| F35 FlagPole PlayerCanJumpOver + red X barrier | Done | [C] corrected: `LevelViewer.cpp:938-941`, barrier `:1253` | `game/states/LevelViewer.cpp` |
| F36 Ability flags picker (checkboxes, presets) | Missing | [C] only HP bit 0x1000 read; no picker | `game/states/LevelViewerObjects.cpp:70` |
| F37 Per-stage playable characters picker | Missing | [C] global 4-character select only | `game/player/Character.h:15` |
| F38 Custom Enemy WeaponPosition and 9 Baseball | POST-1.0 (1.x): devlog-only, no decomp string | [C] 7 conditions, Weapon, Chance, Interval work | `game/objects/CustomEnemy.h:45-125` |
| F39 Custom Blocks 900-907 and TileSet import / tile sprite overrides | Done (ship 61, objects-b3 / p2 / p3) | [C] no code before ship 61 | — |
| F40 Live Text Editor aliases and symbol picker | Partial | [C] F2 live text exists | `game/editor/Editor.cpp:1260` |
| F41 Editor dark mode; Show and Lock per layer | Partial | [C] lock for semi solids, liquids, pixel arts missing | `game/editor/EditorDock.cpp:55` |
| F42 Angry Sun 3061 with swoop / circling config | Done (ship 61, objects-b2) | [C] see item 0 | — |
| F43 Resource Committer tool | Dropped-on-purpose | [C] changelog_gaps says out of scope for 1.0; **conflicts with QUEUE 2d ("all 43 are 1.0") — needs Anthony's ruling** | — |
| F44 Pixel-shader effects (super jump charge, SuperStar) | Missing | [C] check star flash path first | — |
| F45 Property description footer | Missing | [C] hover tooltips only | `game/editor/EditorDock.cpp:894` |
| F46 SMW-styled SMB1 tilesets | Partial [U] | [C] check: assets not compared | style packs |
| F47 Game Boy green background set | Partial [U] | [C] check | style packs |
| F48 SMW background tile grid and enemy overworld sheet | Partial [U] | [C] check | style packs |
| F49 Player profile / stats screen | Partial [U] | [C] profile exists; layout not compared | `game/profile/` |
| F50 Title top-bar redesign (profile chip, icon row, credit line) | Partial [U] | [C] profile chip exists | `game/states/MenuScreens.cpp` |
| F51 In-play HUD of the new SMB1 theme (hearts, reserve box, ms timer) | Partial [U] | [C] check against `game/ui/Hud.*` | `game/ui/Hud.cpp` |
| F52 Translucent panel gizmo with cloud handles | Partial [U] | [C] purpose unclear | — |
| F53 Halloween costumes (pumpkin Mario, Boo, blue Toads) | Missing | [C] check costume list | `game/player/Costume.cpp` |
| F54 Enemy PowerUp / Winged common properties | Done | [C] corrected: `Editor.cpp:1106-1107` | `game/editor/Editor.cpp` |
| F55 Stage intro screen (creator, tags, characters, ability card) | Missing | [C] | — |
| F56 Stage clear screen (top-3 times, NEW!, comments, rating) | Missing | [C] | — |
| F57 Pause screen (ability card row, toolbar) | Missing | [C] | `game/states/MenuScreens.h:296` |

## 9. neoarc wiki notes (`docs/official_wiki_notes.md`)

| Item | Status | Evidence | Revival file |
|---|---|---|---|
| Version history dates (section 11 has the per-version rows) | Partial | see section 11 | — |
| Technologies: HD `@2x` textures drawn at 50% (todo for us) | Missing | [C] `docs/v78_findings.md`: `@2x.png` not loaded | `engine/render/TextureCache.cpp` |
| Technologies: pixel shaders (colour conversion) | Missing [U] | wiki note | — |
| Technologies: separate SFX channels | Missing [U] | wiki roadmap | `engine/audio` |
| Technologies: sprites drawn sorted by Z-order | Done | [C] layer order work (`docs/layer_order`, 2026-11-30 merge) | `game/states/LevelViewer.cpp` |
| Roadmap: world maps (SMB1 / SMB3 / SMW style + editor) | Partial | [C] Revival world map and presets (roadmap_features) | `game/states/WorldMapScreen.cpp` |
| Roadmap: online stage packs | Partial | [C] mock service only | `game/levels/OnlineStageService.cpp` |
| Roadmap: ghost-run mode | Partial | [C] local ghost runs (roadmap) | `game/levels/ClearReplay.cpp` |
| Roadmap: galleries (themes, enemies, users, PixelArt) | Partial | [C] RoadmapHub gallery | `game/states/RoadmapHub.cpp` |
| Roadmap: Spike Top | Done | [C] Revival addition (`game/objects/SpikeTop.h`) | `game/objects/SpikeTop.h` |
| Roadmap: frozen objects | Partial | [C] FrozenIce | `game/objects/FrozenIce.h` |
| Roadmap: tracks | Partial [U] | [C] Track name only in 51 hits (BGM tracks, not the 6049 object) | — |
| Roadmap: shop / avatar extras | Missing | [C] AUDIT: shop missing | — |
| Roadmap: mini games | Missing | [C] see section 10 | — |
| Roadmap: PixelArt-based custom objects, enemies, blocks, costumes | Partial | [C] CustomEnemy, PixelArt object | `game/objects/CustomEnemy.h` |
| Roadmap: playable Peach | Partial | [C] parity_beta5 section 1 | `game/player/Costume.cpp` |
| Roadmap: playable Wario, Yoshi | Dropped-on-purpose | [C] not original playable; Revival roadmap characters | `game/states/RoadmapHub.cpp` |
| Roadmap: aspect-ratio and borderless display | Done | [C] AspectRatio, BorderlessWindow keys | `game/states/GameConfig.cpp` |

## 10. Hidden and named-but-uncoded content (`docs/hidden_content.md`)

All rows here are named in the demo editor with no code, unless marked otherwise. Anthony's 1.0 scope applies: these are missing unless the doc says he excluded them.

| Item | Status | Evidence | Revival file |
|---|---|---|---|
| Enemy 3038 Bloober Baby | Missing | [C] name only | — |
| Enemy 3040 Anger | Missing | [C] name only | — |
| Enemy 3050 SpikeTopGuide (Collision) | Missing | [C] compiled out in demo | — |
| Enemy 3052 Cooligan | Missing | [C] 0 hits | — |
| Enemy 3053 Red Bullet Bill | Missing | [C] | — |
| Enemy 3055 Sumo Bro | Missing | [C] 0 hits | — |
| Enemy 3057 Spike | Missing | [C] | — |
| Enemy 3058 Spike Ball | Missing | [C] 0 hits | — |
| Enemy 3061 Angry Sun | Done (ship 61, objects-b2) | [C] item 0 at top | — |
| Enemy 3062 Blue Koopa, 3063 Yellow Koopa | Missing | [C] 0 hits | — |
| Enemy 3065 Mecha Koopa | Missing | [C] 0 hits | — |
| Enemy 3066 Fire Snake, 3067 Object Holder | Missing | [C] 0 hits | — |
| Enemy 3059 "UNUSED_3059" | Dropped-on-purpose | [C] marked unused in demo | — |
| Item 2043 Thunder Flower | Missing | [C] 0 hits | — |
| Item 2044 Mini shroom, 2045 Wide shroom | Missing | [C] 0 hits | — |
| Item 2046 Unknown shroom | Dropped-on-purpose | [C] no name in 7.8 either | — |
| Event 6049 Track | Missing | [C] object not placeable (the word "track" is BGM only) | — |
| Event 6051 Custom Object | Partial | [I] covered by CustomEnemy 3068 | `game/objects/CustomEnemy.h` |
| Event 6055 Environment Switcher | Missing | [C] | — |
| Event 6057 Dummy SolidBox | Missing | [C] | — |
| Event 6058 Teleporter | Missing | [C] 0 hits | — |
| Helmet 9003 ItemBlock, 9004 PropellerBlock | Missing | [C] | — |
| Bullet 4013 ClownCarFire, 4014 ClownCarBigFire | Missing | [C] Clown Car fire variant not built | `game/objects/Vehicles.h` |
| Bullet 4015 YoshiBabyTongue | Missing | [C] | — |
| Snow 6046 (class coded, no palette entry, 0 levels) | Missing | [C] parity_beta5 section 5 | `game/objects/Snow.h` |
| CloudItem 2020 (coded in 2019, dropped from demo palette) | Missing | [C] 0 hits | — |
| CheepCheepFly 3013 (coded; reached only by hand-edited levels) | Partial | [C] | `game/objects/CheepCheep.h:8` |
| MapObjectRiver 1014 (coded; not in demo palette) | Partial | [C] | `game/objects/MapObjectTiles.h:56` |
| Helmet Pumpkin 9500 (coded) | Done | [C] Revival palette Etc > Helmets | `game/objects/Vehicles.h` |
| Helmet Santa 9501 (coded) | Missing | [C] no palette entry | — |
| EnemyGenerator 6012 (coded; not in palette) | Done | [C] loads from levels | `game/objects/EnemyGenerator.h` |
| Pre-1.0 coloured objects, MiniGame1 picture | Missing | [C] MiniGame shell unreachable; see 7.13 | — |
| `GameStateMiniGame` (line-up mini game, 7.13) | Missing | [C] shell only in demo; nothing creates it | — |
| `GameStateSelfSpeech` | Partial | [C] only reachable via GameStateTest; Revival speech exists | `game/objects/SpeechPoint.h` |
| `GameStateShowcase` (2019 online showcase) | Dropped-on-purpose | [C] online only; demo has no class | — |
| Costume #153 "Shaun the Sheep" (random roll always skips) | Missing [U] | [C] check costume table | `game/player/Costume.cpp` |
| NyleLuigi (costume 6, only small sprites) | Partial | [C] | `game/player/Character.h:10` |
| Peach frog / tanooki sprites | Partial | [C] Mario sheets used | `game/player/Costume.cpp` |
| Boomerang item 2042 | Done | [C] BoomerangFlower | `game/objects/Item.cpp:34` |
| Bubble item 2052 (sprites for all four characters) | Partial | [C] BubbleFlower | `game/player/PowerUp.h:15` |
| HP mode (hearts, GameStateLoseHP) | Done | [C] | `game/player/HealthPoint.h` |
| Challenge mode (states, profile keys, Challenge music) | Partial | [C] `game/screens/Challenge.cpp`; leaderboard missing | `game/screens/Challenge.cpp` |
| Overworld map (art only in originals) | Partial | [C] Revival adds its own world map | `game/states/WorldMapScreen.cpp` |
| Sonic style (character moves, no folder) | Missing | [C] Sonic has 1 hit (name only) | — |
| GOOBERTOWN style (8.0 theme) | Missing | [C] 0 hits | — |
| SML, MarioBros styles (no folder in any package) | Missing | [C] Mario Bros theme 7.27 also missing | — |
| Theme names SMBLL "Dream", YoshiIsland "Mountain" | Missing | [C] no folder in packages | — |
| Demo cut online layer (online stages, profile, avatar painter, auto-updater) | Dropped-on-purpose | [C] see section 7 | — |
| Editor-only groups "Alpha testing", "Developer only" | Dropped-on-purpose | [C] contents not listed | — |
| Debug switches (`-19820315` etc.), Shift+F1 signature | Dropped-on-purpose | [C] developer paths, not player content | — |

## 11. neoarc version history (https://neoarc.github.io/wiki/sfmb_version_history/, read-only, fetched 2026-12-01)

Source: one read-only fetch of the page; it runs through 9.7 and reads complete. Entries with no feature bullets are omitted. Status is about what a player meets in Revival.

| Version / feature | Status | Evidence | Revival file |
|---|---|---|---|
| 2.0 Custom Game Theme system | Done | [C] themes | `engine/assets/Theme.cpp` |
| 3.0 Stage World stage sharing | Partial | [C] mock service only | `game/levels/OnlineStageService.cpp` |
| 3.2 Far-background | Done | [C] | `game/render/Backdrop.cpp` |
| 3.2.0.610 Show death marks | Missing | [I] no code found | — |
| 3.3 In-game updater | Partial | [C] update screen; server offline | `game/states/UpdateScreen.cpp` |
| 3.4 Login and auth | Partial | [C] mock | `game/levels/ServerList.cpp` |
| 3.5 Search in StageWorld | Done | [C] search | `game/states/LevelsHub.cpp` |
| 3.6 Raccoon, Weird, Propeller | Partial | [C] Weird partial (AUDIT); Raccoon and Propeller Done | `game/player/PowerUp.cpp` |
| 3.7 Helmet | Done | [C] | `game/objects/Vehicles.h` |
| 4.0 Enemies carry items | Partial [U] | [I] | `game/objects/Enemy.cpp` |
| 4.1 StageWorld UI button | Done | [C] | `game/states/MenuScreens.cpp` |
| 4.2 New physics engine | Done | [C] | `game/objects/Physics.h` |
| 4.2 Moderator's rating | Dropped-on-purpose | [C] online moderation | — |
| 4.2 Bob-omb sliding | Partial [U] | [I] | `game/objects/Bobomb.h` |
| 4.6 Direct play without relaunch; draw enemies by drag | Partial [U] | [I] | `game/editor/Editor.cpp` |
| 4.7 Gamepad (DirectInput) | Done | [C] SDL gamepad | `engine/platform/GamePad.h` |
| 4.7 Tooltips on UI | Partial | [I] | `engine/ui/UiKit.h` |
| 4.7 Galoomba, Boo Buddies, Ignited Bob-omb, Stretch, Burner, Skewer, Bumper | Partial | Galoomba and Skewer and Bumper Done; Boo Buddies Missing; Ignited Bob-omb Missing (3047); Stretch and Burner Partial | `game/objects/ExtendedEnemies.h` |
| 4.8 ThemeSetting manager | Partial | [C] view and remove only | `game/editor/EditorTheme.cpp` |
| 4.9 AbilityFlag icon in stage intro | Partial | [I] | `game/states/MenuScreens.h:573` |
| 4.9 Object shadow config | Missing | [C] ObjectShadow not in GameConfig | `game/states/GameConfig.cpp` |
| 4.10 StageClear and GameOver UI | Partial | [C] clear screen missing (F56) | `game/states/MenuScreens.cpp:1690` |
| 4.10 Pink coin HUD (over 6) | Missing [U] | [I] | `game/ui/Hud.cpp` |
| 4.10 PSwitch timer in editor | Partial | [I] | `game/editor/Editor.cpp` |
| 4.10 ResetDoor | Partial [U] | [I] | `game/states/LevelViewerDoors.cpp` |
| 4.10 IceBlock | Done | [C] ice tile 120 | `game/states/LevelViewer.cpp:2536` |
| 4.11 CharacterSelection | Done | [C] four-character select | `game/player/Character.h` |
| 4.11 Luigi, Toad, CostumeCharacter | Partial | [C] Mario physics for Luigi and Toad | `game/player/Costume.cpp` |
| 4.12 Caching StageWorld | Partial [U] | [I] | `game/levels/StageService.cpp` |
| 4.13 Click to toggle property | Partial [U] | [I] | `game/editor/Editor.cpp` |
| 4.15 PSwitchDoor | Done | [C] | `game/objects/Door.h:20` |
| 4.15 FireClownCar | Missing | [C] IsFireClownCar not built | `game/objects/Vehicles.h` |
| 4.15 Vine Head | Partial [U] | [I] | `game/objects/GrowingVine.h` |
| 4.15 PaintBucket (editor fill) | Done | [C] Fill tool | `game/editor/Editor.cpp:55` |
| 4.15 Undo and redo | Done | [C] | `game/editor/Editor.cpp:625-626` |
| 4.15 AirShip autoscroll background | Missing [U] | [I] | — |
| 4.15 Image UI for GAME OVER, TIME UP, STAGE, CLEAR, HURRY UP | Partial | [C] GAME OVER and TIME UP drawn; HURRY UP Partial | `game/states/MenuScreens.cpp:1690` |
| 4.15 Extra time from Baby Yoshi | Missing | [C] 0 hits | — |
| 5.0 Named animation | Done | [C] Sprite v2 | `engine/assets/Sprite.cpp` |
| 5.0 GroundPound and AirSpin | Partial | [I] animation names only (`PlayerAnim.h:60`) | `game/player/PlayerAnim.h` |
| 5.1 PNG support | Done | [C] | `engine/render/TextureCache.cpp` |
| 5.2 Discord rich presence | Missing | [C] 0 hits | — |
| 5.3 Profile menu (country) | Done | [C] local profile | `game/profile/Profile.cpp` |
| 5.4 Discord login | Missing | [C] 0 hits; Discord tab replaces it if built | — |
| 5.5 Separated servers | Partial | [C] server list | `game/levels/ServerList.cpp` |
| 5.6 Joypad config | Done | [C] | `engine/platform/GamePad.h` |
| 5.7 Cache server integration | Dropped-on-purpose | [I] online only | — |
| 5.8 Ice / Cloud flower, Penguin suit | Done | [C] | `game/player/PowerUp.cpp` |
| 5.9 Security (NaPP) | Dropped-on-purpose | anti-tamper | — |
| 5.10 New pause menu | Done | [C] | `game/states/MenuScreens.h:296` |
| 5.11 New stage filters | Partial | [C] sorts only | `game/levels/StageService.cpp` |
| 5.12 Performance (mem-pool) | Dropped-on-purpose [I] | engine internal | — |
| 5.13 Custom BGM | Partial | [I] music library | `game/editor/MusicPicker.cpp` |
| 5.14 PixelArt object | Done | [C] | `game/objects/PixelArt.h` |
| 5.15 Light engine | Missing | [C] Missing #18 | — |
| 5.16 On/off block | Partial | [C] | `game/states/LevelViewerOnOff.cpp` |
| 5.17 DirectX HD | Dropped-on-purpose | SDL2 renderer | — |
| 5.18 Tags | Partial | [C] tag picker | `game/editor/MusicPicker.cpp:143` |
| 5.19 Stage list cache | Partial [U] | [I] | `game/levels/StageService.cpp` |
| 5.20 Flip block | Partial | [C] `LevelViewerBlockTiles.cpp:30` | `game/states/LevelViewerBlockTiles.cpp` |
| 5.20 Big coins | Done | [C] 2039/2038 | `game/objects/Item.cpp:39-40` |
| 5.20 NSMB-Wii style | Partial [U] | [I] style packs | `engine/assets/StyleCatalog.cpp` |
| 5.21 Updater improvement | Partial | [I] | `game/states/UpdateScreen.cpp` |
| 5.22 Avatar painter | Done | [C] profile avatar painter | `game/profile/Profile.cpp` |
| 5.23 Extended enemy sprite | Partial [U] | [I] | `game/objects/CustomEnemy.h` |
| 5.24 DirectInput handling | Done | [C] SDL input | `engine/platform/GamePad.h` |
| 6.0 New MapEditor UI (ribbon) | Partial | [C] 25 of 37 ribbon commands | `game/editor/Editor.cpp:612-653` |
| 6.0 Multi-selection | Partial [U] | [I] | `game/editor/Editor.cpp` |
| 6.1 Speech point | Done | [C] | `game/objects/SpeechPoint.cpp` |
| 6.2 HP system | Done | [C] | `game/player/HealthPoint.h` |
| 6.3 Theme setting improvements | Partial | [C] ThemeSettings read-only editor | `game/editor/EditorTheme.cpp` |
| 7.0 Network code rework | Partial | [C] mock | `game/levels/OnlineStageService.cpp` |
| 7.1 PixelArtX (8 count limit, 32 colours, scale 1-4) | Partial | [C] F30 | `game/editor/PixelArtEditor.h` |
| 7.1 Do-nothing behaviour option | Partial [U] | [I] | `game/objects/PixelArt.h` |
| 7.2 Liquid drawable, LavaSink, Podoboo movement | Done | [C] AUDIT | `game/states/LevelViewer.cpp:317` |
| 7.3 Shop and inventory | Missing | [C] AUDIT | — |
| 7.4 Avatar extended | Missing | [C] | — |
| 7.5 Sideways and upside-down plants | Missing [U] | [I] | — |
| 7.5 Semi-solids with custom height | Partial [U] | [I] | `game/objects/Platforms.h` |
| 7.5 IceBro(s) | Done | [C] | `game/objects/IceBrothers.h` |
| 7.5 Spinning waffle | Missing | [C] 0 hits | — |
| 7.5 Ball and chain | Done | [C] | `game/objects/BallNChain.cpp` |
| 7.5 Boomerang Mario | Partial | [C] 3 hits | `game/player/PowerUp.h` |
| 7.5 Liquid layers, SubStage door | Done | [C] | `game/states/LevelViewerStages.cpp` |
| 7.6 BGM Area | Done | [C] | `game/objects/BgmArea.cpp` |
| 7.6 Poison and Rotten Mushroom, Rotten + Wing | Done | [C] Poison/Rotten items; Rotten + Wing Partial | `game/objects/Item.cpp:35-36` |
| 7.6 Magic Ball (pending) | Partial [U] | [I] Magic Orb exists | `game/objects/GizmosBatch4.h:171` |
| 7.6 Angry Sun (pending) | Done (ship 61, objects-b2) | [C] item 0 | — |
| 7.7 Challenge Mode | Partial | [C] screen exists; leaderboard missing | `game/screens/Challenge.cpp` |
| 7.8 Aspect ratio, borderless, fullscreen | Done | [C] keys | `game/states/GameConfig.cpp` |
| 7.8 Sprite load mode, WindowPlacement | Missing | [C] | — |
| 7.9 Environments: Thunderstorm, Silhouette | Missing | [C] Missing #18 | — |
| 7.10 Camera improvement, camera boundary | Done | [C] | `game/states/StageCamera.h` |
| 7.11 PixelArt NPC | Missing | [C] 0 hits | — |
| 7.12 Quick resize (anchor, resize many objects) | Missing | [C] 0 hits | — |
| 7.13 Mini game (line-up) | Missing | [C] section 10 | — |
| 7.14 Memory handling | Dropped-on-purpose | engine internal | — |
| 7.15 Alternative menu BGM | Missing | [C] 0 hits | — |
| 7.16 Joypad improvement | Done | [C] | `engine/platform/GamePad.h` |
| 7.17 Banzai Bill and Blaster | Partial | [C] Revival-only, no original class (parity_beta5) | `game/objects/GizmosBatch4.h:137-142` |
| 7.18 Super Jump (ability flag) | Missing | [C] 0 hits | — |
| 7.19 Bill Blaster and Bullet Bill improvements | Partial | [C] | `game/objects/BillBlaster.h` |
| 7.20 Coloured variants (pipe, Blue/Red/Yellow Yoshi, blue lift, Yellow and Red POW) | Partial | [C] POW colours partial; Yoshi colours no art; blue lift partial | `game/objects/PowBlock.h` |
| 7.21 Live Text Editor | Partial | [C] F40 | `game/editor/Editor.cpp:1260` |
| 7.22 Multiple key and joypad bindings, playtest button | Partial [U] | [I] | `game/states/GameConfig.cpp` |
| 7.23 Death block | Partial | [C] instant death; safe block Missing | `game/states/LevelViewerBlockTiles.cpp:81` |
| 7.24 Chargin' Chuck | Partial | [C] parity_beta5 E4 | `game/objects/ExtendedEnemies.h:740` |
| 7.25 Boundary warp | Done | [C] | `game/objects/WarpZone.h:51` |
| 7.26 Stage Intro V4 | Partial [U] | [I] intro card exists | `game/states/MenuScreens.h:573` |
| 7.27 Mega Mario | Missing | [C] 0 hits | — |
| 7.27 WarioLand update | Partial | [C] WL2 styles partial | `engine/assets/StyleCatalog.cpp` |
| 7.27 Mario Bros theme | Missing | [C] no folder | — |
| 7.28 Engine internal (remove raw pointers) | Dropped-on-purpose | engine internal | — |
| 7.29 Marimba blocks | Done | [C] | `game/states/LevelViewerNotes.cpp:43` |
| 7.29 Pokey | Partial | [C] parity_beta5 E6 | `game/objects/ExtendedEnemies.h:838` |
| 7.29 Heavy Bros | Partial | [C] tick and draw only for two | `game/objects/HeavyBrothers.h` |
| 7.30 Protected StagePack | Partial [U] | [I] | `game/states/LevelViewer.h:91` |
| 7.30 Sonic theme | Missing | [C] see section 10 | — |
| 7.31 MusicBlock | Done | [C] | `game/states/LevelViewerNotes.cpp:43` |
| 7.31 NPC voice | Missing | [C] F7 | — |
| 7.32 Magnet | Done | [C] Revival object (no original class) | `game/objects/GizmosBatch4.h:281` |
| 8.0 CustomEnemy | Partial | [C] walker only | `game/objects/CustomEnemy.h` |
| 8.0 PixelArt token system | Done (claude/pixelart-tokens) | [C] 257 tokens a stage, (W/8)*(H/8) a picture; editor @0061f120, @004b4440, @004a99ac; game _global.c l.301151-301157 (row 177) | `game/editor/PixelArtEditor.h` |
| 8.0 Custom scroll | Done | [C] AutoScroll 13 | `game/states/StageCamera.h:51-73` |
| 8.0 GOOBERTOWN theme | Missing | [C] 0 hits | — |
| 8.1 Physics improvements | Partial [U] | [I] | `game/objects/Physics.h` |
| 8.2 Eerie | Partial | [C] parity_beta5 E5 | `game/objects/CustomEnemy.h:104` |
| 8.2 JumpingPiranhaPlant | Partial | [C] launch confirmed, gravity guessed | `game/objects/ExtendedEnemies.h:915` |
| 8.2 FlagPole barrier | Done | [C] F35 | `game/states/LevelViewer.cpp:1253` |
| 8.2 Breakable Crate | Partial | [C] stand-in | `game/objects/GizmosBatch4.h:290` |
| 8.2 Bubble power-up | Partial | [C] | `game/player/PowerUp.h:15` |
| 8.2 Peach | Partial | [C] | `game/player/Costume.cpp` |
| 8.2 Toad buff | Partial | [C] | `game/player/Costume.cpp` |
| 8.3 Performance improvement | Partial [U] | [I] | — |
| 9.0 GameTheme separation (core and default theme updated separately) | Missing | [C] no separation | — |
| 9.0 GameTheme Gallery, re-download removed themes | Partial | [C] RoadmapHub gallery; re-download missing | `game/states/RoadmapHub.cpp` |
| 9.1 Tile customisation (PixelArtBlock, CustomBlock) | Done (ship 61, objects-b3 / p2 / p3) | [C] F39 | — |
| 9.2 Movable background objects | Missing | [C] 1 name hit only | `game/render/Backdrop.cpp` |
| 9.3 CustomEnemy SFX | Partial [U] | [I] | `game/objects/CustomEnemy.h` |
| 9.4 SuperBall, TurnAround, BG IsFront | Missing | [C] 0 hits | — |
| 9.5 New PixelArt Editor (zoom, pan, region, clipboard) | Partial | [C] 16-colour basic editor | `game/editor/PixelArtEditor.cpp` |
| 9.6 Slopes | Done | [C] 768-772 | `game/physics/TileCollision.cpp:6` |
| 9.6 Wiggler redeveloped for slopes | Partial [U] | [I] | `game/objects/Bosses.h:9` |
| 9.7 Sidestepper enemy | Missing | [C] only a costume name (`Costume.cpp:38`) | — |
| 9.7 Optional front-facing sprite when entering pipes | Missing | [C] | — |
| 9.7 Run button acts as back in menus | Partial [U] | [I] | `game/states/MenuScreens.cpp` |
| 9.7 Blue lifts not triggered by projectiles | Partial [U] | [I] | `game/objects/Lift.h` |
| 9.7 CustomEnemy OnSlide, SpriteEditor SD from HD and ping-pong | Missing | [C] | — |

## Counts

Counted from the status column of the tables above (432 rows across sections 1-11). Replaced = online only, where our server or Discord tab takes the 7.8 feature's place. Section 8 F-items are the 57 devlog rows; QUEUE 2d says the 43 open ones are all 1.0.

| Section | Done | Partial | Missing | Dropped-on-purpose | Replaced |
|---|---|---|---|---|---|
| 1. Objects | 15 | 19 | 5 | 0 | 0 |
| 2. Power-ups and forms | 8 | 12 | 2 | 1 | 0 |
| 3. Styles, themes, music | 5 | 7 | 6 | 0 | 0 |
| 4. Level format | 11 | 2 | 10 | 0 | 0 |
| 5. Editor (summary rows) | 3 | 10 | 10 | 0 | 0 |
| 6. Game flow | 9 | 5 | 3 | 4 | 0 |
| 7. Online | 1 | 4 | 2 | 3 | 2 |
| 8. Changelog gaps (F1-F57) | 14 | 27 | 15 | 1 | 0 |
| 9. neoarc wiki notes | 3 | 9 | 5 | 1 | 0 |
| 10. Hidden and named-but-uncoded content | 4 | 9 | 31 | 6 | 0 |
| 11. neoarc version history | 40 | 68 | 33 | 7 | 0 |
| **Total** | **113** | **172** | **122** | **23** | **2** |

Rows marked [U] (unverified: no run, no per-theme check) are counted under their stated status. Counts are a first pass from this document, not an audit line by line.
