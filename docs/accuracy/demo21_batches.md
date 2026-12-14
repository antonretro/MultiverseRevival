# Demo 2.1 completion batches: every missing or partial row, ready to hand out (2026-12-14)

Goal (Anthony): "everything from demo 2.1 is in this game, and everything is perfect". This turns the gaps in
`docs/demo21_coverage.md` (script-counted), `docs/FEATURE_ATLAS.md` and `docs/accuracy/demo21_missing.md` into
batches that one worker can each take.

How to use a row:
- **Evidence** is where the 2.1 behaviour lives. "case N" means the factory switch in
  `E:\mvr_decomp\export\MarioDemo21\decomp\_global.c` (enemy `FUN_00461130`, item `FUN_004b8b60`, map object `FUN_00511360`,
  event `FUN_004cdfc0`, vehicle `FUN_00505650`, helmet `FUN_0055e160`, character `FUN_0055d800`, bullet `FUN_0044ca60`,
  effect `FUN_004c47f0`). Find the class code with `grep -n "<Class>::vftable" _global.c` and read the vfunctions that
  vftable lists. Use the `multiverse-decomp-lookup` skill and `recovery/tools/read_consts.py` for constants.
- **Size:** S = under half a day (a few constants or a palette row) · M = a day (one object's behaviour) · L = several days or a new subsystem.
- **Depends on** names another row or system that must land first. "-" means it can start now.
- Rules for every batch: Demo 2.1 wins (7.8 only fills gaps); no per-level patches; numbers labelled [C]/[I]; one proof shot per fix
  from the installed build (`docs/ANTHONY_BUGS.md` gate); re-run `python -I tools/coverage_21.py` and commit the regenerated doc.
- Level counts are 2.1 maps (94) unless noted.

## Batch 1: enemy numbers from the decomp (S/M each, no new systems)

| Item | Evidence | Size | Depends on | Revival files | Levels |
|---|---|---|---|---|---|
| Goombrat 3060: walk speed, stomp kill, ledge turn | case 3060 (0xbf4) | S | - | game/objects/ExtendedEnemies.h | 12 |
| Aggressive Piranha 3051: out time, sink, retreat | case 3051 (0xbeb); PiranhaPlant vftable vf380 @0046c060 | M | - | ExtendedEnemies.h | 10 |
| Rex 3083: walk, squash, speed-up | case 3083 (0xc0b) | M | - | ExtendedEnemies.h | 8 |
| Goombud 3074: ledge turn, touch rule | case 3074 | S | - | ExtendedEnemies.h | 4 |
| Chargin' Chuck 3031: throw interval, Rugby Ball speed, `BallAliveTime` key | case 3031; CharginChuck vf319 @004a1c50 | M | - | ExtendedEnemies.h | 3 |
| Rocky Wrench 3036: pop stop, wrench | case 3036; vf160 @00488600 | S | - | ExtendedEnemies.h | 3 |
| Boo 3033: touch radius, dead path | case 3033 | S | - | ExtendedEnemies.h | 3 |
| Fish Bone 3034, Monty Mole 3035, Magikoopa 3041 (vf319 @0048dcf0), Stretch 3044 | cases 3034/3035/3041/3044 | M | - | ExtendedEnemies.h | 2 each |
| Jumping Piranha 3084 (vf380 @004ad860), Eerie 3085, Boulder 3075 (`InitialDirection`), Pokey 3080 (vf28 @004a54e0), Rugby Ball 3076 | cases | M | - | ExtendedEnemies.h | 1-4 |
| Lakitu 3016 `ThrowType` key | case 3016 | S | - | game/objects (Lakitu), LevelViewerBatch1.cpp | 10 |
| Bullet Bill 3019 `IsHomingMode` | case 3019; BulletBill vf55 @00479100 | S | - | game/objects/Enemy.cpp | 1 |

## Batch 2: bosses and heavy enemies (M/L)

| Item | Evidence | Size | Depends on | Revival files | Levels |
|---|---|---|---|---|---|
| Boom Boom 3042: stomp limit, charge, leap, winged phase | case 3042; BoomBoom vf114 @00490da0 | L | - | game/objects/Bosses.h | 9 |
| Bowser Jr. 3032: walk/charge/shell timing, fireballs 0xfa1/0xfa3 | case 3032; BowserJunior vf68 @00485570 | L | bullet factory cases 4001/4003 | Bosses.h | 5 |
| Dry Bowser 3082: HP (100 vs 10000), bone/breath timing | case 3082; bullets 4017/4018 | M | - | Bosses.h | 2 |
| Sledge Bro 3023, Heavy Fire/Ice/Hammer Bros 3077-3079: HP, stomp count, throw roll | cases | M | - | SledgeBrothers.cpp, HeavyBrothers.h | 5 / 4 |
| Banzai Bill 3069 + Blaster 6054 | cases | S | - | GizmosBatch4.h | 1 |

## Batch 3: gizmos and events

| Item | Evidence | Size | Depends on | Revival files | Levels |
|---|---|---|---|---|---|
| Pixel Art 6040: Brightness glow | case 6040 | M | - | LevelViewerBatch3.cpp, render | 33 |
| On/Off Button 6062: press-on-landing rule, real frame | case 6062; OnOffButton vf61 @005002d0 | S | - | LevelViewerOnOff.cpp | 5 |
| Burner 6033: `Action` and `Bullet` keys, period | case 6033; bullet 4012 | S | - | GizmosBatch4.h:39 | 3 |
| Lift 6003: `Design` key | case 6003 | S | - | Lift.h | 46 |
| Animated Pixel Art 6044: Behavior 2/4 | case 6044 | S | - | GizmosBatch4.h | 1 |
| NPC 6032 / NPC PixelArt 6052: `ActionAfterEvent`, `VoiceType`, `VoiceOctave` | case 6032/6052 | M | Batch 7 voice sounds | NonPlayerCharacter.h | 24 / 8 |
| Checkpoint 6018 `BonusType` | case 6018 | S | - | CheckPointFlag.h | 23 |
| Text 6009 `ShinyColor` | case 6009 | S | - | text object draw | 10 |
| Cannon 6024 `FasterProjectile`; Bill Blaster 1018 `BetterProjectile`, `MaxFireCount` | cases 6024 / 1018 | S | - | Cannon, BillBlaster.cpp | 5 / 1 |
| Axe 6006 `AxeVersion` | case 6006 | S | - | GoalSequence / BossBridge.h | 1 |
| Loop Handler 6015 `GateIndex` (old maps) | case 6015 | S | - | LoopHandler.h | 3 |
| Magnet 6059, Camera Boundary 6053, Pixel Art Wall 6063, Crate 6065: our numbers to 2.1's | cases; Crate vf61 @005019e0 | M | - | GizmosBatch4.h | 0-2 |
| Music Block Tuner 6061 + octave/voice | case 6061 | S | Batch 11 dialogs | LevelViewerNotes.cpp | 0 |

## Batch 4: hidden 2.1 objects (coded in 2.1, unreachable) + palette tiles

| Item | Evidence | Size | Depends on | Revival files | Levels |
|---|---|---|---|---|---|
| Red Cheep Cheep Fly 3014 + Cheep Cheep Fly 3013, spawned by Enemy Generator EnemyType 13/14 | cases 3013 (0xbc5) / 3014 (0xbc6); 2019 CheepCheepFly.c (16 overrides) | M | - | new game/objects/CheepCheepFly.h, EnemyGenerator.h:32 | 3 (via generators) |
| Palette tiles: Snow 6046, River 1014, Enemy Generator 6012 | Snow case 6046 + effect 5063; ANTHONY_BUGS #161/162 | S | - | game/editor/PaletteData.cpp (+ docs/data/editor_palette.json via gen_editor_palette.py) | 0 / 23 (2019) / 8 |
| Cloud Flower's CraftedCloud 6037 | case 6037 | M | - | new object, LevelViewerPowerUps.cpp | 0 |
| CloudItem 2020 | case 2020 | S | - | Item.cpp | 0 |
| FollowingCloud 2035 (class exists, nothing creates it) | case 2035 | S | find what spawns it in 2.1 (grep callers of its vftable) | game/objects/FollowingCloud.h | 0 |
| Vortex 6011 | case 6011 | S | - | new small object | 0 |
| Goomba Shoe smoke 6027 | case 6027 | S | - | Vehicles.h (GoombaShoe vf68 @0050ea10) | 0 |
| Event 6064: identify (class name [I]) | case 6064 | S | - | - | 0 |
| Pumpkin helmet 9500 own palette icon | helmet case 9500 | S | - | PaletteData.cpp | 0 |

## Batch 5: characters, vehicles, helmets

| Item | Evidence | Size | Depends on | Revival files | Levels |
|---|---|---|---|---|---|
| Yoshi 8001 + colours 8005-8007: mount, tongue length, eat list, colour powers | vehicle cases; bullets 4004/4005 | L | - | Vehicles.h, LevelViewerBatch3.cpp | 1 (23 in 2019) |
| Goomba Shoe 8004: Stiletto / Winged / PowerUp keys | case 8004; vf68 @0050ea10, vf149 @0050f690 | M | Batch 7 shoe sounds | Vehicles.h | 0 |
| Clown Car 8003 `IsFireClownCar` | case 8003 | M | (bullets 4013/4014 have no code in any build: new work) | LevelViewerBatch3.cpp | 0 |
| Buzzy/Spiny helmet 9001/9002 hit filter | helmet cases | S | - | LevelViewerBatch3.cpp:518 | 0 |
| Peach's own physics + float (PeachCharacterDefine) | RTTI PeachCharacterDefine; character case 7004 | M | - | game/physics/Physics.h, Player.cpp | many |
| Luigi flutter jump (theme flag LuigiDoesFlutterJump) | LuigiCharacterDefine; ThemeSettings flag | S | - | Player.cpp, Theme.cpp | style-dependent |
| NyleLuigi 7006 selectable (Small art only) | character case 7006 | S | Anthony's roster rule: ask first | Character.h | 0 |

## Batch 6: items

| Item | Evidence | Size | Depends on | Revival files | Levels |
|---|---|---|---|---|---|
| Key 2025 / KeyCoin 2024 door flow: verify vs 2.1 and shot-proof | cases 2024/2025 | S | - | DoorKey.h, Door.cpp | 8 / 4 |
| Weird Mushroom 2026: Player reads WeirdMarioForm; gravity/jump numbers | case 2026 | S | - | Player.cpp:182,319 | 1 |
| Yoshi Egg 2019: hatch the right colour | case 2019 | S | Batch 5 Yoshi | YoshiEgg.h | 0 |
| Turtle Shell 2021 ride rules; Giant Mushroom 2018 shot proof | cases | S | - | PowerUp.h | 1 / 1 |
| Magic Orb 2050, 3UP Moon 2051: sprite + SFX | cases | S | - | LevelViewerBatch3.cpp | 4 / 3 |

## Batch 7: sounds and music (S each, all named in Mario.exe)

| Item | Evidence | Size | Depends on | Revival files |
|---|---|---|---|---|
| StageIntroCurtainOpen, StageIntroTitle, CircleOut, FadeOut, SceneCut, MarioLetsGo | Resources/Sound | S | - | stage intro card (MenuScreens), SceneTransition.h |
| HelmetGuard2/3, HelmetWear, HelmetWearSpike, PowerDownMega | Resources/Sound | S | - | LevelViewerBatch3.cpp helmets, PowerUp.cpp |
| ShoeStep, ShoeStiletto1-3 | Resources/Sound | S | Batch 5 shoe | Vehicles.h |
| PropellerSpin, ReadyToFly, JumpWeirdTop, JumpBumperLong | Resources/Sound | S | - | Player.cpp, Bumper |
| Combo4-7 (stomp chain beyond 3) | Resources/Sound | S | - | game/player/Contact.h |
| ThunderStorm1-3 with the environment-3 flash | Resources/Sound | S | - | LevelViewer.cpp (environment flash) |
| DoorKeyAppear, DoorKeyCoin, PassGate, YoshiEggBreak, LineUpStop | Resources/Sound | S | Batch 6 keys | DoorKey.h, YoshiEgg.h |
| BGM CharacterSelect at the character select; FinalBoss check | Resources/BGM | S | - | AppContext.cpp:773, MenuScreens.h:615 |
| Challenge: ChallengeSummary2; AvatarPaint music; AppUpdate music | v7.8 / 2019 BGM | S | - | Challenge.cpp, Avatar.cpp:44, Update.cpp |

## Batch 8: editor, stage settings and tags

| Item | Evidence | Size | Depends on | Revival files |
|---|---|---|---|---|
| Stage settings fields: EntranceType, SkyStageName, CanGoDown, RandomSeed, InitialHP, Tags, InitialShape | 2.1 Stage keys; play already reads most | S | - | game/editor/Editor.cpp settingsFields (~1825) |
| Select Tags dialog (30 fixed tags) + creator comment + welcome name | dialogs 378 / 342 / 338 | M | - | new editor modal (modals kit) |
| PlayableCharacters picker (multi-select) | dialog 352 | S | - | Editor.cpp:1855 |
| Lock/Hide Semi Solids, Liquids, PixelArts | 6 ribbon commands | S | - | EditorRibbon.cpp, LevelViewer SceneLayer |
| Pipe stage picker with thumbnails | dialog 327 | M | - | Editor.cpp:73 |

## Batch 9: editor tools

| Item | Evidence | Size | Depends on | Revival files |
|---|---|---|---|---|
| Right-click batch tools: add/delete sub stage, insert empty page, balanced lift, piranha on all pipes, mushrooms to flowers, clear stage/ground, auto building, check valid | 2.1 MENU 119 | M | - | game/editor/EditorContext.cpp |
| Pixel art: import from file, favourites, animation frames, token budget | dialogs 375 / 373 / 398 / 369 | M | - | PixelArtEditor.cpp |
| Music Block Helper, Select Voice Type, Tuner dialogs | dialogs 420 / 423 / 426 | S | - | NoteBlock.cpp, editor modal |
| Live text aliases ({Name}, {UserName}) + symbol grid | dialogs 410 / 400 | S | - | Editor.cpp:1625 |

## Batch 10: theme and character authoring (L)

| Item | Evidence | Size | Depends on | Revival files |
|---|---|---|---|---|
| Manage ThemeSettings, Theme Definition editor, Supported types | dialogs 350 / 388 / 406 | L | backward-compatible themes rule (new themes must load in the original) | new game/editor/ThemeEditor*, engine/assets/Theme.cpp, LevelWriter |
| Character Definition editor | dialog 412 | M | - | same |
| Clone GameTheme | dialog 415 | M | Theme editor | same |

## Batch 11: options and text

| Item | Evidence | Size | Depends on | Revival files |
|---|---|---|---|---|
| ContinueBGMIfDifficultLevel, EnableAltBgms | MarioConfig.exe keys | S | - | game/states/GameConfig.cpp, OptionsScreen.cpp |
| ShowInputs + ShowInputsPosition + ShowInputsType (input display) | MarioConfig.exe keys | M | - | GameConfig.cpp, HUD overlay |
| SimpleTitleText | MarioConfig.exe key | S | - | TitleScreen.cpp |
| AirSpinKeyType, SpinJumpKeyType | MarioConfig.exe keys | S | - | input config |
| LowerFrameRate, RoughMovement, LimitSpriteCount, LightEngineQuality | MarioConfig.exe keys (do nothing with shipped styles: PARITY_1_0 #16) | S | - | GameConfig.cpp |
| Map editor defaults (DefaultGameTheme/Theme/ThemeSet/AbilityFlag, DisableSpacebar, DisableDoubleClick, ShowCameraBoundary, text-only theme lists) | MarioConfig.exe keys | S | - | editor config |
| Demo Text: 7 missing languages (et, fi, hu, pl, ru, sr, uk) and its ~320 tooltip/menu strings | Resources/Text/*.txt | M | - | engine/ui/Lang.h, data/ours/lang |

## Batch 12: effects and small bullets (S each, low importance)

22 effects with no Revival counterpart, all in the effect factory `FUN_004c47f0`, plus bullets:
EffectAirSpinSplash, EffectFireSplash, EffectSplash, EffectChainDebris, EffectCrateDebris, EffectDryBoneDebris, EffectDryBowserBones,
EffectIceDebris, EffectPipeDebris, EffectWingDebris, EffectEggDebris, EffectLeaf, EffectMegaTransformRing, EffectMegaTransformStar,
EffectMagicBubble, EffectMagicTeleport, EffectParalyze, EffectPoisonSkull, EffectDeathPosition, EffectAbilityFlagCard, EffectSnow,
EffectHurryUp, and the scene curtain wipe (full list: `docs/demo21_coverage.md` category 2). Bullets: BaseBall 4016, ClawShot 4021,
RaccoonTail 4007 as an object. Revival file: `game/objects/Effects.h`, `LevelViewerEffects.cpp`. Depends on: nothing.

## Batch 13: screens and modes (M/L)

| Item | Evidence | Size | Depends on | Revival files |
|---|---|---|---|---|
| Stage clear: top-3 times, comments, rating | GameStateSingleStageClear | M | level server support | StageClearScreen.cpp, server |
| Boot logo + disclaimer (GameStateLogo), PageScroll, ErrorMessage / SystemAlert look | RTTI states | S | - | game/screens/Intro.cpp, MessageBox.cpp |
| Showcase / photo mode (free camera from pause) | 2019 GameStateShowcase | M | - | MenuScreens.cpp pause, LevelViewer camera |
| Sprite viewer of every Mario/Luigi/Toad form (2019 GameStatePreview) | 2019 decomp | S | - | RoadmapHub gallery |
| Copy between levels / from slot (7.8) | 7.8 decomp | S | - | Editor clipboard |

## Batch P: player physics parity (from `docs/demo21_physics.md`)

Every 2.1 value below was re-read from Mario.exe bytes by `tools/physics_parity_21.py`; the Revival value is the
file:line it finds. **Camera is excluded: Revival's camera is kept on purpose, never change it for parity.** After each fix:
re-run `python -I tools/physics_parity_21.py` (and rebuild `tools/physics_trace_21.cpp` for jump changes), commit the
regenerated doc, and check `build/mvr_physics_tests` still passes (its jump-height asserts will move with P1).

| Item | Evidence (2.1) | Size | Depends on | Revival files |
|---|---|---|---|---|
| P1. Jump takeoff order: Revival moves before gravity on the takeoff tick, the 2.1 prediction applies gravity first, so every full jump is ~4 px higher (standing 66.66 vs 62.66 px) and lands 0-1 ticks later. Both orders are [I]: read the per-frame order first, then fix | jump enter `FUN_005d2b50`, jump state `FUN_005dbcb0`, fall `FUN_005ddbc0`; per-frame update order of ControllableObject | M | - | game/player/Player.cpp ("Move first, then gravity"), tests/physics_test.cpp |
| P2. Wall slide fall speed 0.75 (0.25 for form 8), Revival 1.25. Revival's clamp is marked (ours): ask Anthony whether it is a deliberate change before switching | f32 0.75 @0x00c325fc used by `FUN_005d2b50` (_global.c:348850) | S | - | game/player/Player.h:41 kWallSlideSpeed |
| P3. Stage timer: one unit every 24 frames, Revival every 60 (time runs 2.5x faster in 2.1; hurry-up at <101 already matches) | imm 0x18 @0x005b1747 in `FUN_005b15d0` (_global.c:322232) | S | - | game/states/LevelViewer.cpp:5116 |
| P4. Goal firework spacing 30 frames (2.1 [C], read by hand), Revival 24 [I] | imm 0x1e @0x0063ac0a in `FUN_0063a8c0` (_global.c:429394) | S | - | game/objects/GoalSequence.h:26 kFireworkInterval |
| P5. No named Revival constant, check each code path by hand: spin jump vy -4.0 and hold 10; wall kick vy -4.0; ice tile in ice stage 0.125, normal tile in ice stage 0.5; swim frog max 1.75 (matched by hand at Player.cpp:153); hitbox width 12, Mario/Luigi state 0xe height 31, Toad/Peach 24 (Peach currently uses Mario's box); land snap 4 px / 6 px on moving platforms; GameStateDie wait 300; goal post / goal orb hold 256; air max x0.33 (f32 @0x00c325c0) when the object at +0x110 answers vfunction +0x3bc (005e42d0, object not traced). Weak-proof 2.1 values (the `weak` rows in the doc) get a hand read first | addresses in `docs/demo21_physics.md` "All constants" (status unmapped) | M | - | game/player/Player.cpp, game/states/LevelViewer*.cpp, game/objects/GoalSequence.h |
| P6. PhysicsMode on objects: underwater gravity scale SMB3 0.45 / SMW 0.35 for the shared object fall (FireBall-type projectiles, hammers, Bowser fire/bones) and Goombud, Galoomba, Boulder, RugbyBall; Yoshi walk speed x0.6 in SMB3. Revival passes PhysicsMode to the player only | FUN_005661b0 _global.c:264037, FUN_00492de0 :102947, FUN_004a2c00 :114761, FUN_004a4150 :115703, FUN_00506dd0 :189342 (classes from Mario.exe vtables) | M | - | game/states/LevelViewer.cpp:429 (pass the mode on), game/objects/ (each class), Yoshi |
| P7. ThemeSettings keys Revival never reads: UseChainSpriteSizeForBallNChainGap (chain spacing, gameplay), FixBumpyGroundContactPoints (no 2.1 reader found: confirm first), ForceRoughMovement / RenderSkipDivisor / FlickerSafeSpriteCount (render paths + user options), WarningForPlayer | table "ThemeSettings keys" in docs/demo21_physics.md | S-M | - | game/states/StyleRules.cpp, game/objects/BallNChain |

## Not in these batches (decide first)

- **Names-only objects** with no code in any build (Cooligan, Sumo Bro, Mecha Koopa, Thunder Flower, Mini/Wide shroom, Track, Teleporter...):
  new designs, not restoration. They need Anthony's OK for each design (`docs/FEATURE_ATLAS.md` section F).
- **Unused art with no code** (v7.25 dark variants, Red Bullet Bill art, Statistic cards, overworld map sprites, MiniGame1): they need a
  design or a home first (section E).
- **neoarc-server-only 7.8 features** (Shop/Inventory/Inbox, ShowUserList, ManageDevice): they go through Revival's own server and shop plan (1.1).
- **Dev-only 2.1 states** (Test, UIDesign, SelfSpeech, MiniGame shell): no player value. Skip them unless Anthony asks.
