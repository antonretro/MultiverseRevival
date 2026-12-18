# What Revival still lacks from Demo 2.1, plus the unused content from every version (2026-12-14)

Anthony's rule: everything in Demo 2.1 must be in the game, and so must every piece of unused content from any
version that isn't completely broken. This chart lists only what is **missing or partial**, most important first.
It is an audit: no game code was changed. Fixes come later as small separate jobs.

- Counted proof: `docs/demo21_coverage.md` (made by `tools/coverage_21.py`; re-run it after fixes).
- Everything mapped, version by version: `docs/FEATURE_ATLAS.md`.
- Base: branch `claude/int51` as of 2026-12-14 (commit 4a654592). The Beta 6.5 fix branches (`claude/b65-play`,
  `b65-ui`, `b65-draw`) were not merged yet; where they already close a row, the row says so.
- Labels: **[C]** seen in code or data; **[I]** inferred. "Broken in original" = no code, no art, or nothing creates it.
- Importance: **H** = a shipped level uses it, or core play shows it. **M** = players see it, but rarely. **L** = cosmetic or dev-only.
- The decomp was never lost. `recovery/export` in the C: checkout is a junction to `E:\mvr_decomp\export`
  (a git repo, commit 6ae8e3c). It looks empty only while the USB drive sleeps. All three exports are there:
  Demo 2.1 has 36,296 functions, 2019 has 21,779 and 7.8 has 24,911. The Ghidra projects are in `recovery/ghidra_proj`.

## Counts

| Area | Demo 2.1 total | Revival has | % | Source |
|---|---:|---:|---:|---|
| Object ids the 2.1 palette offers or its 94 maps use | 169 | 169 | 100% | coverage_21 cat. 1 |
| All object ids in 2.1's 6 placeable factories | 196 | 188 | 95.9% | coverage_21 cat. 1 |
| Editor palette entries | 210 | 210 | 100% | coverage_21 cat. 3 |
| Sprite sheets | 123 | 115 | 93.5% | coverage_21 cat. 4 |
| Level JSON keys used by the 94 maps | 198 | 180 | 90.9% | coverage_21 cat. 7 |
| Sounds + music files | 180 | 114 | 63.3% | coverage_21 cat. 5 (editor-picker-only names not counted) |
| Game states / screens | 43 | 35 | 81.4% | coverage_21 cat. 6 (4 of the 8 missing are dev-only in 2.1: SelfSpeech, MiniGame, Test, UIDesign) |
| Gameplay classes (RTTI names) | 292 | 178 | 61.0% | coverage_21 cat. 2 (mostly effects named differently) |
| Game options (MarioConfig, not editor/online/system) | 29 | 14 | 48.3% | coverage_21 cat. 8 |
| All config keys incl. editor, sprite editor, online browser | 65 | 15 | 23.1% | coverage_21 cat. 8 |
| **All counted rows** | **1307** | **1035** | **79.2%** | |
| Physics constants (mapped to a Revival constant) | 71 | 68 | 95.8% | docs/demo21_physics.md (camera excluded on purpose) |

Behaviour depth (from the objects worker, reading the code): of 265 ids across every 2.1 factory (incl. bullets and
effects), 154 are fully built, 77 partial (mostly guessed numbers) and 34 missing (22 of them small effects). [C]/[I]

Every one of the 97 shipped 2.1 files (94 maps + 3 stage packs) loads and plays with 0 failures (level_results.csv). [C]

## The chart (missing or partial, most important first)

| # | Item | Kind | Version | In Revival | Where (Revival) | Broken in original | Evidence | Imp |
|---|---|---|---|---|---|---|---|---|
| 1 | Pixel Art 6040: Brightness glow (F11) | gizmo | 2.1 | partial | game/objects (pixel art draws, no glow) | no | [C] objects worker; 33 demo maps | H |
| 2 | Goombrat 3060: walk speed, stomp | enemy | 2.1 | partial | ExtendedEnemies.h (numbers guessed) | no | [C] 12 demo maps | H |
| 3 | Aggressive Piranha 3051: out time, sink, retreat | enemy | 2.1 | partial | ExtendedEnemies.h (guessed) | no | [C] 10 demo maps | H |
| 4 | Boom Boom 3042: stomp limit, charge, leap, winged phase | boss | 2.1 | partial | Bosses.h | no | [C] 9 demo maps | H |
| 5 | Rex 3083: all numbers | enemy | 2.1 only | partial | ExtendedEnemies.h (guessed) | no | [C] 8 demo maps | H |
| 6 | Key 2025 / KeyCoin 2024 door flow | item | 2.1 | partial | LevelViewer keys + doors | no | [C] 8 + 4 demo maps | H |
| 7 | Custom Enemy 3068: flyers, lifts, shells, item reactions | enemy | 2.1 | partial | game/objects/CustomEnemy.h (walker only) | no | [C] 5 demo maps | H |
| 8 | Bowser Jr. 3032: timing, fireballs 0xfa1/0xfa3 | boss | 2.1 | partial | Bosses.h | no | [C] 5 demo maps | H |
| 9 | On/Off Button 6062: press-on-landing rule, frame | gizmo | 2.1 | partial | LevelViewerOnOff.cpp (guessed rule, placeholder frame) | no | [C] 5 demo maps | H |
| 10 | Red Cheep Cheep Fly 3014 (and 3013) | enemy | 2.1, 7.8, 2019 | no | EnemyGenerator.h builds 3000+EnemyType, no 3013/3014 class | no (full code) | [C] 3 demo maps spawn 3014 via generators | H |
| 11 | Yoshi 8001/8005-8007: mount, tongue, eat list, colour powers | vehicle | 2.1 | partial | Vehicles.h (guessed) | no | [C] 1 demo map, 23 Classic 2019 maps | M |
| 12 | ~31 sound files never played: stage intro curtain + title, scene cut/fade, helmet guard/wear, Goomba shoe steps, propeller, Weird jump, bumper long jump, Combo4-7 chain, ThunderStorm1-3, DoorKeyAppear/Coin, YoshiEggBreak, PassGate, MarioLetsGo | audio | 2.1 | no | coverage_21 cat. 5 list | no (all named in Mario.exe) | [C] | M |
| 13 | CharacterSelect music at the character select | music | 2.1, 2019 | no | no play site (b65 character select is silent) | no | [C] | M |
| 14 | Snow weather 6046 | gizmo | 2.1, 7.8 | partial | game/objects/Snow.h, game/states/LevelViewerObjects.cpp:128; no palette tile | no (coded, unreachable in 2.1) | [C] | M |
| 15 | River 1014 | map object | 2019, 7.8 | partial | LevelViewerBatch2.cpp:43; no palette tile | no | [C] 23 Classic 2019 maps | M |
| 16 | Enemy Generator 6012 | gizmo | 2019, 2.1 | partial | EnemyGenerator.h; no palette tile | no | [C] 8 demo + 18 Classic maps | M |
| 17 | Stage settings not editable: EntranceType, SkyStageName, CanGoDown, RandomSeed, InitialHP, Tags, InitialShape | editor | 2.1 | partial | play reads them; Editor settingsFields has none | no | [C] | M |
| 18 | Editor: Manage ThemeSettings, Theme Definition, Character Definition, Supported types, Clone GameTheme dialogs | editor | 2.1 | no | EditorTheme.cpp is a picker only | no | [C] dialogs 350/388/412/406/415 | M |
| 19 | Editor: Select Tags (30 fixed tags) | editor | 2.1 | no | - | no | [C] dialog 378 | M |
| 20 | Editor: Lock/Hide Semi Solids, Liquids, PixelArts (6 ribbon commands) | editor | 2.1 | no | ribbon has Tiles/Items/Objects only | no | [C] | M |
| 21 | Editor right-click batch tools: add/delete sub stage, insert page, balanced lift, piranha on all pipes, mushrooms to flowers, clear stage/ground, auto building, check valid | editor | 2.1 | no | EditorContext.cpp has block/enemy items only | no | [C] menu 119 | M |
| 22 | Pixel art: import from file, favourites, animation frames, token budget | editor | 2.1 | no | PixelArtEditor.cpp draws/fills/undoes only | no | [C] dialogs 373/375/398/369 | M |
| 23 | Peach's own physics (PeachCharacterDefine) | character | 2.1 | partial | Physics.h has Luigi + Toad only | no | [I] numbers not recovered yet | M |
| 24 | Demo `Resources/Text`: 7 languages (et, fi, hu, pl, ru, sr, uk) + ~320 tooltip/menu strings | text | 2.1 | partial | engine/ui/Lang.h (own 11 languages) | no | [C] | M |
| 25 | Level keys never read: ActionAfterEvent, AxeVersion, BallAliveTime, BetterProjectile, BonusType, FasterProjectile, GateIndex, InitialDirection, IsHomingMode, MaxFireCount, ShinyColor, ThrowType, VoiceOctave, VoiceType | level data | 2.1 | no | coverage_21 cat. 7 | no | [C] in demo maps, [I] effect | M |
| 26 | Game options: ContinueBGMIfDifficultLevel, EnableAltBgms, ShowInputs (+ position, type), SimpleTitleText, LowerFrameRate (no Revival code reads it), RoughMovement, LimitSpriteCount, LightEngineQuality, spin/air-spin key type | config | 2.1 | no | GameConfig.cpp has none of these keys | no | [C] MarioConfig.exe | M |
| 27 | v7.25 themes (SML2 Casino, GearWorks, ToyLand, Beehive, ...; SMO CityNight; SMB3 Tower) shown in the theme picker | theme | v7.25 | partial | StyleCatalog.cpp:258-300 keeps a theme only with its own Tile picture | no | [C] each not verified | M |
| 28 | Challenge mode: ChallengeSummary2 music, 7 challenge BGMs played | mode | 7.8 | partial | game/screens/Challenge.cpp, game/levels/PlayModes.h:45 | no | [C] | M |
| 29 | Shop / Inventory / Inbox (7.8 online) | online | 7.8 | no | own coin Shop planned 1.1 | needs neoarc's server | [C] | M |
| 30 | Stage clear: top-3 times, comments, rating | screen | 2.1 | partial | StageRecords.h (local best only) | needs a rating service | [C] | M |
| 31 | SMBLL "Dream" and YoshiIsland "Mountain" themes | theme | 2.1 maps | no | falls back to another theme | yes (no files in any package) | [C] | L |
| 32 | Santa helmet 9501 | helmet | 2.1 | yes on int51 | PaletteData.cpp (commit 4a654592) | no | [C] | done |
| 33 | CloudItem 2020, FollowingCloud 2035 (class exists, nothing creates it) | item | 2.1, 7.8, 2019 | no / partial | game/objects/FollowingCloud.h | no | [C] 0 maps | L |
| 34 | Vortex 6011, CraftedCloud 6037, ShoeSmoke 6027, event 6064 | runtime object | 2.1 | no | - | no | [C]; 6064's class name [I] | L |
| 35 | Bullets BaseBall 4016, ClawShot 4021; 22 small effects (splashes, debris, leaf, mega ring, curtain wipe...) | bullet/effect | 2.1 | no | Effects.h has its own set | no | [I] | L |
| 36 | NyleLuigi 7006 | character | 2.1, 2019 | partial | game/physics/Physics.h:38 (name only), not selectable | partly (Small art only) | [C] | L |
| 37 | Luigi flutter jump, GradationLightInDarkStage, BoomBoomSpriteShouldFlip theme flags | style flag | 2.1 | no | 0 code hits | no | [C] | L |
| 38 | Costume #153 Shaun the Sheep in the random roll | costume | 2.1 | partial | game/player/Costume.cpp:173 (off, like 2.1) | hidden by design | [C] | L |
| 39 | Pumpkin helmet 9500 own palette icon | helmet | 2.1 | partial | PaletteData.cpp (reuses Buzzy's) | no | [C] | L |
| 40 | Avatar painter's 23 named templates + AvatarPaint music; updater AppUpdate music | profile | 2019 | partial | Avatar.cpp:44 plays title music | no | [C] | L |
| 41 | Showcase mode (free camera from pause) | screen | 2019, 7.8 | no | - | upload part dead | [C] | L |
| 42 | GameStatePreview sprite viewer (all Mario/Luigi/Toad forms) | dev tool | 2019, 7.8 | partial | object gallery only | no | [C] | L |
| 43 | Unused art: WorldMapMario / WorldMapTileOverworld, Statistic cards, StageTag, MiniGame1, NPCSnowNight, E_Bobomb_Castle/Underground, SMA4 IceMario, MarioArcade Paleta/EnemyModeTroll, NSMBWii E_Waffle/E_Wing, PeachFrog/PeachTanooki, v7.25 dark Yoshi/helmet/enemy sheets | art | 2019, 2.1, v7.25 | no | 0 code hits | art only (no code anywhere) | [C] | L |
| 44 | Unused sounds CutScene, LineUpStop (DieShort, DoorClose only in the template list) | audio | 2.1 | no | - | yes (unused in 2.1 too) | [C] | L |
| 45 | GameStateLogo boot logo + disclaimer; ErrorMessage / SystemAlert boxes; PageScroll | state | 2.1 | partial / no | Intro.cpp, MessageBox.cpp | no | [C] | L |
| 46 | Sonic style (Data\Styles.disabled), Sonic moves (SpinDash, DropDash, Glide, Roll) | style | 2.1 names + data | no | disabled 2026-11-30 | partly (rough art) | [C] | L |
| 47 | Dev-only: GameStateTest, UIDesign, SelfSpeech, MiniGame shell, debug command-line bits, Shift+F1 signature, frame step | dev | 2.1 | no | - | unreachable in 2.1 | [C] | L |

## Not unused content (no code in any version)

These were checked across every build: Demo 2.1, v7.8, v7.8-2023 and 2019. None of them has code; most have only a
name in the editor's table. That makes them new work, not restoration [C]:
- Enemies: 3038 Bloober Baby, 3040 Anger, 3050 SpikeTopGuide, 3052 Cooligan, 3053 Red Bullet Bill (art in v7.25 NSMB),
  3055 Sumo Bro, 3057 Spike, 3058 Spike Ball, 3062 Blue Koopa, 3063 Yellow Koopa, 3065 Mecha Koopa, 3066 Fire Snake, 3067 Object Holder.
  Revival already built 3061 Angry Sun (its art comes from v7.25 SML2).
- Items 2043 Thunder Flower, 2044 Mini shroom, 2045 Wide shroom.
- Events 6049 Track, 6055 Environment Switcher, 6057 Dummy SolidBox, 6058 Teleporter.
- Helmet 9003 ItemBlock. Bullets 4013/4014 Clown Car fire and 4015 Baby Yoshi tongue. Helmet 9004 now works with inferred controls.
- Correction to `docs/hidden_content.md`: no Classic 2019 or v7.8 level uses 2043-2046 or 6049 (grep of every text map). [C]

## Top 10 for Anthony

1. Pixel Art glow (33 demo levels).
2. Goombrat numbers (12 levels).
3. Aggressive Piranha numbers (10 levels).
4. Boom Boom's full fight (9 levels).
5. Rex numbers (8 levels).
6. Key and key-coin door flow (12 levels).
7. Custom Enemy beyond walkers (5 levels).
8. Bowser Jr.'s timing and fireballs (5 levels).
9. Red Cheep Cheep Fly from generators (3 levels).
10. The ~31 silent sound effects plus CharacterSelect music.

Next in line are the palette tiles for Snow, River and Enemy Generator, and the editor gaps in rows 17-22.
