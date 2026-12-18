# Feature atlas: everything in every Mario Multiverse build, and where Revival stands (2026-12-14)

This is the master map. It lists every feature, object, state, mode, option and online system found in Demo 2.1, 2019
(v5.22), 7.8 and the v5.22/7.8/v7.25 data, with its status in each build and in Revival.
- The counts behind the Demo 2.1 rows come from a script: `tools/coverage_21.py` writes `docs/demo21_coverage.md`
  (1307 counted rows, 79.2% handled). Rows here are grouped features, so the atlas counts groups, not files.
- The sorted list of gaps is in `docs/accuracy/demo21_missing.md`.
- Merged from these docs, which this file supersedes for status: `docs/hidden_content.md`, `docs/v78_findings.md`,
  `docs/demo21_parity.md` (stale, 11-30), `docs/gameflow_parity.md`, `docs/character_coverage.md`, and the four audit
  worker notes (objects, systems, 7.8/7.25, 5.22/hidden).
- Decomps used: `E:\mvr_decomp\export\{MarioDemo21,Mario2019,Mario78}`. `recovery/export` in the C: checkout is a junction to that folder.
- Revival base: `claude/int51` at 4a654592, before the Beta 6.5 fix branches were merged.

Build columns: **C** = code in that exe [C]. **D** = data/art only. **N** = name only (an editor table or a string). **-** = absent.
Build status: **reach** = reachable · **hidden** = coded but unreachable · **cut** = data or name only · **excl** = only in that build.
Revival: **done** · **partial** · **missing** · **n/a** (dropped on purpose or server-only). Every row carries [C] or [I].

## Summary

| Section | Groups | Revival done | partial | missing / n/a | Revival done % |
|---|---:|---:|---:|---:|---:|
| A. Reachable in 2.1 | 42 | 21 | 18 | 3 | 50% (93% done or partial) |
| B. Hidden in 2.1 (coded, unreachable) | 12 | 2 | 4 | 6 | 17% |
| C. Exclusive to 2019 (v5.22) | 10 | 4 | 3 | 3 | 40% |
| D. Exclusive to 7.8 | 9 | 1 | 3 | 5 | 11% |
| E. Art / data with no code | 9 | 2 | 2 | 5 | 22% |
| F. Names only (no code anywhere) | 7 | 1 | 0 | 6 | 14% (all new work) |
| **All** | **89** | **31** | **30** | **28** | **35% done, 69% done or partial** |

Groups are counted by `Revival` column (done / partial / missing or n/a), one row each; a group can hold many objects,
so read these with the finer script counts below.

Script-counted Demo 2.1 coverage (finer grain, `docs/demo21_coverage.md`): objects 188/196 (95.9%), with 100% of the
169 the palette offers or the maps use; palette 210/210; sprites 115/123; level keys 180/198; sounds+music 114/180;
states 35/43; gameplay classes 178/292; config keys 15/65 (game options 14/29). **Total 1035/1307 = 79.2%.**
Physics: 89 player constants found in Mario.exe (68 strong, 21 weak); 68 of the 71 that map to a Revival constant match; per-PhysicsMode (Classic/SMB3/SMW) rules measured and matching (`docs/demo21_physics.md`).

## A. Reachable in Demo 2.1

| Feature | 2.1 | 2019 | 7.8 | Revival | Evidence |
|---|---|---|---|---|---|
| Core enemies (Goomba, Koopas, Buzzy, Spiny, Piranhas, Bullet Bill, Hammer/Fire/Boomerang/Sledge Bros, Lakitu, Cheep Cheep, Blooper, Bob-omb, Thwomp, Podoboo, Chain Chomp, Fire Bar...) | C reach | C | C | done | [C] coverage_21 cat. 1; game/objects |
| Extended enemies (Boo, Stretch, Eerie, Monty Mole, Rocky Wrench, Magikoopa, Fish Bone, Chuck, Pokey, Wiggler, Galoomba, Dry Bones...) | C reach | partly | C | done | [C] |
| Enemies with guessed numbers: Goombrat 3060, Aggressive Piranha 3051, Rex 3083, Jumping Piranha 3084 | C reach | - | partly | partial | [C] objects worker; 12/10/8 demo maps |
| Bosses: Bowser 3008 | C reach | C | C | done | [C] Bowser.cpp |
| Bosses: Bowser Jr. 3032, Boom Boom 3042, Dry Bowser | C reach | - | C | partial | [C] Bosses.h, phases/fireballs missing |
| Items: coins, mushroom, 1UP/3UP, fire flower, star, keys, hearts (HP mode) | C reach | C | C | done | [C] |
| Key 2025 / KeyCoin 2024 door flow | C reach | C | C | partial | [C] Dec 2 sweep |
| Power-up suits: leaf, tanooki, frog, hammer, penguin, propeller, shell, ice, cloud, giant/mega, boomerang, bubble, weird | C reach | partly | C | done (Weird numbers guessed) | [C] PowerUp.cpp |
| Ability flags + cards (14 icons + presets) | C reach | - | C | done | [C] AbilityFlag.h, Editor.cpp |
| Characters Mario, Luigi, Toad, Peach (PlayableCharacters) | C reach | no Peach | C | done (Peach uses Mario physics) | [C] Character.h, Physics.h |
| Player physics (walk/run/skid, jump, air, water, wall, ice, P-meter, timer, goal timings): 89 constants | C reach | C | C | partial (68/71 mapped constants match; differs: wall slide 0.75 vs 1.25, timer 24 vs 60 frames per unit, firework spacing 30 vs 24; jump takeoff order makes every jump ~4 px higher [I]) | [C] docs/demo21_physics.md, tools/physics_parity_21.py |
| Camera (dead zone, easing, max delta, no-back start offset) | C reach | C | C | n/a: **excluded, Revival camera kept on purpose** | [C] docs/demo21_physics.md camera rows |
| Mystery Mushroom costumes (171) | C reach | C | C (165) | done | [C] Costume.cpp |
| Vehicles: Yoshi x4, Goomba Shoe, Clown Car, Lakitu cloud | C reach | C | C | partial (Yoshi numbers guessed) | [C] Vehicles.h |
| Helmets Buzzy 9001, Spiny 9002 | C reach | C | C | done | [C] |
| Blocks/tiles: brick, ?, hidden, note, music, marimba, donut, flip, ice, spike, death, safe, P, on/off, slopes | C reach | C | C | done | [C] TileCollision.cpp, LevelViewerBlockTiles.cpp |
| Platforms: lifts, sky lift, islands, semi solids, bridges, wall, solid | C reach | C | C | done | [C] LevelViewerPlatforms.cpp |
| Gizmos: springs, POW, P-switch, conveyors, wind, rain, magnet, crate, light block, bumper, grinder, ball'n'chain, roto disc, burner, claw | C reach | partly | C | done | [C] |
| On/Off Button 6062 | C reach | - | - | partial (rule guessed) | [C] |
| Pixel Art 6040 / Animated 6044 / Wall 6063 | C reach | - | partly | partial (no Brightness glow) | [C] 33 demo maps |
| Custom Enemy 3068 | C reach | - | C | partial (walker only) | [C] CustomEnemy.h |
| NPC + Speech Point + message block | C reach | partly | C | done | [C] NonPlayerCharacter.h, SpeechPoint.cpp |
| Goals: flagpole, goal box, goal post, magic orb, axe + boss bridge, princess | C reach | C | C | done | [C] GoalSequence.h |
| Pipes, doors, warps, sub stages, sky stages | C reach | C | C | done | [C] LevelViewerDoors.cpp, game/states/LevelViewerBatch1.cpp:180 |
| Liquids: water, lava, poison; environments dark/lighthouse/thunder/silhouette | C reach | C | C | done | [C] |
| Auto-scroll (1-13 + custom), HP mode, timer, lives, HideHUD, BGM area, RestartBGM | C reach | partly | C | done | [C] |
| Stage settings EntranceType, SkyStageName, CanGoDown, RandomSeed, InitialHP, Tags, InitialShape: editable | C reach | partly | C | partial (play reads them, editor can't set them) | [C] |
| Level keys the 94 maps use | C | | | partial (180/198 read) | [C] coverage_21 cat. 7 |
| Game states: title, pause, die, game over, time up, stage intro, clear, credits, transitions | C reach | C | C | done (35/43; 4 of the 8 missing are dev-only) | [C] coverage_21 cat. 6 |
| Stage clear screen: top-3 times, comments, rating | C reach | C | C | partial (local best only) | [C] StageRecords.h |
| Sound effects | C reach | | | partial (114/180 incl. music; 66 never played or only in an editor picker) | [C] coverage_21 cat. 5 |
| CharacterSelect music | C reach | C | C | missing | [C] |
| SMB style + Demo themes, 94 maps, 3 stage packs | D reach | | | done (0 load failures) | [C] level_results.csv |
| Editor: palette, ribbon, undo, playtest, ability picker, costume, BGM, theme picker | C reach | C | C | done | [C] palette 210/210 |
| Editor: theme/character definition, clone theme, supported-types dialogs | C reach | - | C | missing | [C] dialogs 350/388/412/406/415 |
| Editor: Select Tags, creator comment, welcome dialog | C reach | - | C | partial (comment shown, not editable) | [C] dialogs 378/342/338 |
| Editor: Lock/Hide semi solids, liquids, pixel arts | C reach | - | C | partial (tiles/items/objects only) | [C] |
| Editor: right-click batch tools (sub stages, pages, balanced lift, auto building, check valid...) | C reach | - | C | partial (block/enemy items only) | [C] menu 119 |
| Editor: pixel art import/favourites/animation frames | C reach | - | C | partial | [C] |
| Language files (17 in Resources/Text) | D reach | - | D | partial (11 own languages) | [C] Lang.h |
| MarioConfig game options (30) | C reach | partly | C | partial (17/30) | [C] coverage_21 cat. 8 |
| Gamepad, fullscreen, vsync, zoom, volumes, screen shake, realtime timer, skip intro | C reach | partly | C | done | [C] GameConfig.cpp |

## B. Hidden in Demo 2.1 (coded, not reachable)

| Feature | 2.1 | 2019 | 7.8 | Revival | Evidence |
|---|---|---|---|---|---|
| Snow weather 6046 + effect 5063 | C hidden | - | C | partial (plays from a level, no palette tile) | [C] Snow.h |
| CheepCheepFly 3013 / Red 3014 (generators only) | C hidden | C reach | C | missing | [C] 3 demo maps spawn 3014 |
| CloudItem 2020 | C hidden | C reach | C | missing | [C] |
| River 1014 | C hidden | C reach (23 maps) | C | partial (no palette tile) | [C] LevelViewerBatch2.cpp:43 |
| Enemy Generator 6012 (old maps only) | C hidden | C | C | partial (no palette tile) | [C] |
| Pumpkin 9500 / Santa 9501 helmets | C hidden | 9500 | 9500 | done (both in palette on int51) | [C] commit 4a654592 |
| NyleLuigi 7006 (Small art only) | C hidden | C | C | partial (not selectable) | [C] game/physics/Physics.h:38 |
| Costume #153 Shaun the Sheep (never rolled) | C hidden | - | C | done, same as 2.1 | [C] game/player/Costume.cpp:173 |
| GameStateMiniGame shell + MiniGame1.png | C hidden (nothing creates it) | - | - | missing (no rules exist) | [C] |
| GameStateSelfSpeech, GameStateTest, GameStateUIDesign | C hidden | C | C | missing (dev-only) | [C] |
| Debug command-line bits, Shift+F1 signature, frame step | C | C | C | missing (dev-only) | [C] |
| Theme flags LuigiDoesFlutterJump, GradationLightInDarkStage, BoomBoomSpriteShouldFlip | C (unused by SMB) | - | C | missing | [C] |

## C. Exclusive to 2019 (v5.22; cut from 2.1)

| Feature | 2019 | 2.1 | 7.8 | Revival | Evidence |
|---|---|---|---|---|---|
| Online stages: browse, upload, rate, comment | C excl | - | C | done (own server levels.antonretro.com) | [C] OnlineStageService.cpp |
| Registration / profile | C | - | C | done (local profile) | [C] Profile.cpp |
| Avatar painter (16x16, 23 templates, AvatarPaint music) | C | - | C | partial (painter yes; templates and music no) | [C] Avatar.cpp |
| Showcase mode (pause free camera + upload) | C | pause item does nothing | C | missing | [C] |
| Auto-updater + AppUpdate music | C | - | C | partial (own update notice, no AppUpdate music) | [C] UpdateCheck.cpp |
| GameStatePreview sprite viewer | C | - | C | partial (object gallery) | [C] |
| Item gating (special power-up -> Fire Flower when style disables it) | C | only 2052 | ? | done | [C] StyleRules.cpp |
| 26-34 game styles (SMB3, SMW, NSMB, YI...) | D | loader knows names | D | done (all style folders load; v3/E styles aliased) | [C] StyleCatalog.cpp:19-53 |
| Overworld map (WorldMapMario, WorldMapTileOverworld) | D only | - | D | n/a (Revival's map is the SMB Deluxe one) | [C] |
| Statistic cards art | D only | - | D | missing (own Stats screen) | [C] |

## D. Exclusive to 7.8

| Feature | 7.8 | 2.1 | 2019 | Revival | Evidence |
|---|---|---|---|---|---|
| Challenge mode (Easy/Normal/Hard/Hell, summary, leaderboard) | C excl | title button only | music only | partial (mode built; ChallengeSummary2 music unplayed) | [C] game/screens/Challenge.cpp, game/levels/PlayModes.h:45 |
| Shop / Inventory (GetShopItemList, BuyShopItem) | C (server) | - | - | missing (own Shop planned 1.1; world-map shop exists) | [C] |
| Inbox / messages | C (server) | - | - | partial (Mail screen, own) | [C] MailScreen.cpp |
| User statistics, comments, country flags | C (server) | - | partly | partial | [C] |
| GameStateShowUserList (Box2D avatar circles) | C | N | - | missing | [C] FUN_005fe020 |
| GameStateManageDevice (Discord device activation) | C | N | - | n/a (neoarc-server only) | [C] |
| Superjump1-4 / Jump1-4 tiles | N (tile names) | - | - | missing (meaning unknown) | [C] names, [I] meaning |
| Copy between levels / copy from slot | C | - | - | missing | [C] |
| 631 v7.8 + Classic maps | D | | | done (631/631 load) | [C] |

## E. Art / data with no code in any build

| Asset | Where | Revival | Evidence |
|---|---|---|---|
| v7.25 themes (603) incl. SML2 Casino/GearWorks/ToyLand/Beehive, SMO CityNight, SMB3 Tower | Data\v7.25 | done for themes with a Tile picture; others not verified | [C] StyleCatalog.cpp:258 |
| Angry Sun art (v7.25 SML2) | Data\v7.25 | done (3061 built, own behaviour) | [C] palette |
| Red Bullet Bill art (v7.25 NSMB, packs) | Data\v7.25 | missing | [C] |
| v7.25 dark Yoshi/vehicle/helmet sheets, E_*_Dark, underground Goomba/Galoomba, Costume005/006 | Data\v7.25 | missing (nothing loads them by name) | [C] |
| MiniGame1.png (card game) | 2.1, v7.25 SMBS | missing | [C] |
| StageTag, NPCSnowNight, E_Bobomb_Castle/Underground | 2.1, 2019 | missing | [C] |
| SMA4 IceMario/IceLuigi, MarioArcade Paleta/EnemyModeTroll, NSMBWii E_Waffle/E_Wing | 2019 data | missing | [C] |
| PeachFrog / PeachTanooki (2.1); Peach forms in SMB3/SMAS/SMA4 (2019) | 2.1, 2019 | partial | [C] |
| Sounds CutScene, LineUpStop, DieShort, DoorClose (unused in the exes too) | 2.1 | partial (2 in the template sound list) | [C] |

## F. Names only (no code in any build)

| Names | Where named | Revival | Evidence |
|---|---|---|---|
| Enemies 3038, 3040, 3050, 3052, 3053, 3055, 3057, 3058, 3062, 3063, 3065, 3066, 3067 | 2.1 / 7.8 editor tables | missing (new work) | [C] no factory case in any decomp |
| Angry Sun 3061 | 2.1 / 7.8 editor | done (own design) | [C] |
| Items 2043 Thunder Flower, 2044 Mini, 2045 Wide shroom | 2.1 editor | missing | [C] |
| Events 6049 Track, 6055 Environment Switcher, 6057 Dummy SolidBox, 6058 Teleporter | 2.1 editor | missing | [C] |
| Helmet 9003, bullets 4013-4015 | 2.1 editor | missing | [C] |
| Helmet 9004 | 2.1 editor | playable with inferred controls and custom rotor art | [I] |
| Styles Sonic (moves coded in 2.1: SpinDash, DropDash, Glide, Roll), SML, GOOBERTOWN, MarioBros | 2.1 style list | missing (Sonic pack disabled 11-30; SML covered by own SML1) | [C] |
| States ChallengeMode/ChallengeSummary (2.1 table), ShowUserList, ManageDevice (2.1 names) | 2.1 state table | see D | [C] |

## What Revival adds that no original build has (the "new version" features)

From `data/ours/changelog.json` (Beta 1 to Beta 6). These are Revival additions, not parity rows: [C]
- **Platforms:** Windows, Android (phones and TV boxes), Wii U, Wii and 3DS. Full gamepad support, touch controls and an on-screen keyboard.
- **Modes:** Classic Adventure (worlds 1-1 to 8-4 with 3 save slots and autosave), an SMB Deluxe world map with a coin Shop, a tutorial level, and Stage Pack and Challenge modes in one LEVELS hub.
- **Online:** levels.antonretro.com with browse, search, download, like, report and upload after a clear check, plus preview pictures, version filters, profiles with a player icon, and an update notice.
- **Styles:** Super Mario 64 (20 courses), SML2 DX colour, ASMB, Stickman, the v7.25 theme pack (603 themes), Wonder (experimental) and Mario Maker-style hiding of objects a style has no art for.
- **Play:** widescreen/fill view and a camera zoom slider, slopes, ability cards (carry, ground pound, spin, air spin, super jump, item box, double/long/triple jump, slope slide), carrying POW blocks and Bob-ombs, a real run meter, per-character hitboxes, and Luigi/Toad physics.
- **Editor:** level bot ("can this be beaten?"), custom blocks, generators, a custom enemy template editor and library, the music library (own OGG/MP3/WAV/MIDI with credits), editor themes, shortcuts and a cheat sheet, and 11 UI languages.
- **Presentation:** a live title screen, Mario Maker transitions, a new stage intro card, redone dialogue boxes with text effects, a performance mode, an FPS overlay, a UI size slider, Smooth/Retro pixel modes, and bug reports from the pause menu.
- **Content:** over 600 levels from Demo 2.1, Classic 2019 and v7.8 in one game, plus new costumes (the Noob, Yumetaro) with descriptions.
