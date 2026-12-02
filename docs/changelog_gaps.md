# Changelog gaps: Mario Multiverse features vs Revival (1.0 B5 input)

Read-only research, 2026-11-29. Branch `claude/changelog-gaps` (worktree `E:/mvr_changelog_gaps`, from `main`).
Sources: neoarc's devlog F1-F57 (`Mario Multiverse Archive/FEATURES.md`), the original in-game changelogs (section 1), and our code.

Labels: [C] read from code or data, [I] inferred, [guess] a number I estimated. "Re-checked" means I grepped our code today;
"from FEATURES.md" means I did not re-check it, so treat that status as stale until someone does.

Status key: **have** (works in play), **partial**, **missing**, **check** (not verified).
Size: S = under a day, M = a few days, L = a week or more [guess].
Priority: 1 = players notice at once, 2 = noticed in normal play, 3 = editor / rare, 4 = polish or content.

---

## 1. Original in-game changelogs (Demo 2.1, 7.8, 5.22)

**Result: no changelog text found.** Searched:

| Where | What I looked for | Found |
|---|---|---|
| `recovery/data/v5.22`, `recovery/data/v7.8` (all text / json / ini / csv) | "changelog", "what's new", "patch notes" | nothing |
| `recovery/export/Mario2019/decomp`, `recovery/export/MarioDemo21/decomp` | "changelog", wide strings with change / update / version / patch | only updater and version-key strings (`updater.cpp`, `LastUpdateResult`, `UpdateServer`, `Version %d`), no notes text |
| Demo 2.1 zip `Resources/Text/en.txt` | change / news / version / update | nothing relevant (property help only) |
| `Mario Multiverse Archive` (`*.md`, `*.txt`) | changelog wording | nothing (the Archive's `UI_LOOKS.md` only mentions Revival's own What's new) |
| Revival docs | 7.8 / 5.22 change notes | nothing; `docs/v78_findings.md` covers the 7.8 build, not its notes |

Likely source: the update notice (`GameStateAppUpdate`, `AppUpdate.bgm/.sprite`) pulls its notes from the neoarc server at
runtime, so the text is not in the files [I]. Recovering it needs the server copy (`docs/server_protocol.md`), and we
do not contact neoarc's servers, so this stays open. Do not guess the notes from this list.

What the **Revival** changelog (`data/ours/changelog.json`) covers is not a gap source; it is our own log.

---

## 2. Devlog features F1-F57

Columns: feature | version | Revival status | decomp location | size | priority | 1.0 item.
"Decomp" uses the class from `docs/demo21_parity.md` when it has one; otherwise "not looked up".

| # | Feature | Version | Revival status | Decomp | Size | Pri | 1.0 item |
|---|---|---|---|---|---|---|---|
| F1 | Safe Block (enemy-only kill, no coins) | devlog 2022 | **done (B5 batch 2)**: enemy-only kill in `LevelViewerBlockTiles.cpp`; two star-dust puffs (effect 5012, `game/objects/StarDust.h`, EffectStarDust v5.22 [C]); no Revival enemy drops coins, so none spawn | `FUN_004a5cf0` ProcessHurtByStarBlock, `FUN_005a91a0` (Demo 2.1) | S | 1 | B5 |
| F2 | Goomba variants (Galoomba, Goombrat, Goombud) | devlog | have (from FEATURES.md) `PaletteData.cpp:84`, `ExtendedEnemies.h:886-930` | - | - | - | done |
| F3 | Toad playable: own physics, 24 px hitbox, Toad flags | devlog 2023 | partial, from FEATURES.md; `docs/parity_beta5.md:49-56` says Toad uses Mario physics (`game/states/LevelViewer.cpp:1481`, re-checked) | parity: `Toad` | M | 2 | B5 (F3) / B3 physics |
| F4 | Object Generator spawners (count / reset / range) | devlog 2022 | **done (B5 batch 2)**: Range 1 rides the camera (already built); GenerateType items 2002-2005 now spawn as Items; enemy 3019 plays Cannon [C]. Not built: on/off-switch stop (tiles 0xb2/0xb6), item 2018 | `EnemyGenerator::vfunction49` @00598e40 (v5.22) | S | 2 | B5 (F4) |
| F5 | NPC object (message, trigger, look-at, after-event) | devlog | partial: message / trigger / bubble work; `ItemAfterEvent` now read (`game/states/LevelViewerBatch3.cpp:293`, re-checked); `ActionAfterEvent` and `LookAt` not re-checked | `NonPlayerCharacter` [not looked up] | M | 2 | B5 (F5) |
| F6 | NPC text options (font sizes, proportional, word wrap) | devlog | **done (objects-b1)**: TextFont 1/2/3 (text 1x / 0.75x / 1.25x), ProportionalPitch (fixed-width Classic font), WordWrap (NonPlayerCharacter.h, DialogueBox) [doc keys, I drawing] | - | M | 3 | B5 (F6) |
| F7 | NPC voice (General MIDI voice type + octave) | devlog | missing: flat "Text" SE (`LevelViewerBatch3.cpp:1067`, from FEATURES.md) | - | M | 3 | B5 (F7) |
| F8 | Message block (long text box) | devlog | have (`GizmosBatch4.h:14`, `MessageBox.h`) | - | - | - | done |
| F9 | Themed solid blocks (pink, pumpkin, grate, glass; crate kinds) | devlog | partial: 1027 Solid, 120 Ice, stand-in 6065 Crate; rest missing (from FEATURES.md) | not looked up | M | 2 | B5 (F9) |
| F10 | Dark cave environment | devlog | have (`LevelViewerBatch3.cpp:1458-1475`, `LightMask.h:9`, from FEATURES.md) | - | - | - | done |
| F11 | Light objects: Brightness glow in dark caves (6040) | devlog | **done (B5 batch 2)**: 6040 Brightness feeds `drawDarkness` (radius px); test added. No decomp has a Brightness key for Pixel Art, so it is devlog-sourced; Mario's disc radius is [guess] | none (devlog only) | S | 2 | B5 (F11) |
| F12 | Stage setting HideHUD | devlog | **have, corrected**: read at `game/states/LevelViewer.cpp:122`, HUD skipped at `:2706`. FEATURES.md was stale. Open: confirm the editor field matches the original | parity: HideHUD | S | 2 | B5 (F12) |
| F13 | Stage setting InitialLifeCount (-1 = infinite) | devlog | **have, corrected**: read at `LevelViewer.cpp:131-132` (-1 = infinite lives, 99 shown). Open: editor range 0..99 lacks -1 limit check; ignored in Challenge mode not checked | parity | S | 2 | B5 (F13) |
| F14 | Stage setting RestartBGMMethod (Default / Force restart / Force continue) | devlog | **have, corrected**: read at `LevelViewer.cpp:123-126`, editor field `Editor.cpp:1175`. FEATURES.md and `docs/editor.md:99` are stale | parity: RestartBGM | S | 2 | B5 (F14) |
| F15 | Config: continue BGM on difficult levels (Hell, Extreme tags) | devlog | missing (not in `GameConfig.h`, from FEATURES.md) | - | S | 3 | B5 (F15) |
| F16 | Config "For Game" options (skip intro, warnings, timer, shake, Discord) | devlog | partial: `SkipStageIntro`, `ReduceMotion` (`GameConfig.h:33,38`); rest missing (from FEATURES.md) | parity B7 | M | 3 | B7 |
| F17 | Game theme gallery (metadata, download / archive / info) | devlog | partial (from FEATURES.md) | - | L | 3 | D8 |
| F18 | Title top-bar buttons (Gallery, music, mail, profile, shop, help, exit) | devlog | partial: title menu only (`MenuScreens.h:54-66`) | - | M | 2 | D2 / B1 |
| F19 | Manage ThemeSettings (editor): list, properties, clone theme | devlog | missing: ThemeSettings read-only (`EditorTheme.cpp:194`, from FEATURES.md) | - | M | 3 | B5 (F19) |
| F20 | Stage World online browser (difficulty, W/L, likes, tags, icons) | devlog | partial: ONLINE tab + service (`LevelsHub.h`, `StageService.h`); difficulty badges and "my"/"#" missing | - | M | 2 | D8 |
| F21 | Stage filter (difficulty / theme toggles, hide undesired) | devlog | partial: sorts + search (`StageService.cpp:16-59`); toggles and hide filters missing | - | M | 3 | D8 |
| F22 | Locked stage (missing theme shows a lock) | devlog | **done (objects-b1)**: online stage page shows "You need '<style>' game theme to play this stage" with a lock instead of Play (LevelsHub::stageLockReason) | - | S | 2 | D8 (lock) / B5 (F22) |
| F23 | Mixed-theme stages; "updated by creator (rN)" comment; stage download | devlog | partial: download and revision exist; no multi-theme stages | - | M | 3 | D8 |
| F24 | Magic Orb item (sprite 76-79, HitGoalOrb.ogg) | devlog | **done (B5 batch 2)**: frames 76-79 and HitGoalOrb already in; styles without `HitGoalOrb.ogg` (only Demo 2.1 has it) play HitGoalBox [guess]; collect SE "Goal" has no decomp source | `MagicOrb` item case 0x802 (Demo 2.1) | S | 2 | B5 (F24) / B8 |
| F25 | 3UP Moon item (sprite 80, Effect 151, 1UP sound x3) | devlog | **done (objects-b1)**: +3 lives, sprite 80, "1UP" x3 (12 ticks apart [I]), Effect 151 rising [doc] | `Moon3UP` (parity: missing) | S | 2 | B5 (F25) |
| F26 | P-Block (tiles 80/81, 720 ticks) | devlog 2024 | have (`StageTiles.h:127-154`) | - | - | - | done |
| F27 | Music Block Tuner (per-instrument octave dialog) | devlog | partial: one Instrument property (`NoteBlock.h:23-69`); no dialog | `MusicBlockTuner` | M | 3 | B5 (F27) |
| F28 | Pixel Art Wall (6063 tiled Width x Height), Animated Pixel Art | devlog | **done**: tiles Width x Height (`LevelViewerBatch2.cpp`), solid over the area (test batch3 "3 x 2") | Demo 2.1 `PixelArtWall` (factory case 0x17af) | S | 3 | B5 (F28) |
| F29 | AutoScroll Custom X/Y speed; 14 Dynamic | devlog | **13 Custom done (objects-b2)**: runs (StageCamera) and the X/Y speed rows show in Stage settings once AutoScroll is 13, as in the original; test batch3. 14 Dynamic still unimplemented (no spec) | not looked up | S | 3 | B5 (F29) |
| F30 | PixelArt manager, favorites, file import, 32-colour quantiser | devlog | partial: basic 16-colour editor (`PixelArtEditor.h`) | - | L | 3 | B6 |
| F31 | Custom Enemy patrol (FlyStyle 7) | devlog | have (`CustomEnemy.h:41,100-103`) | - | - | - | done |
| F32 | Config v2 retro display (Lower FrameRate, Rough movement, Limit Sprite count, LightEngine quality) | devlog | partial: `hdTextures`, `pixelPerfect`, `frameRate` (`GameConfig.h:36,51-55`); four options missing | - | M | 3 | B7 / D8 |
| F33 | Localised tile names 272-277 (Unknown Tile) | devlog | partial: 138 / 168 / 256 exist; 272-277 absent (`tile_names.txt` ends at 256) | - | S | 4 | B5 (F33) |
| F34 | Upload validation, CustomEnemy Gallery, Music Block helper, PlayableCharacters | devlog | partial: template manager only | - | M | 3 | B5 (F34) / D8 |
| F35 | FlagPole PlayerCanJumpOver + red X barrier | devlog | **have, corrected**: read `game/states/LevelViewer.cpp:938-941`, barrier drawn `:1253`. FEATURES.md said missing | parity: FlagPole | S | 2 | B5 (F35) |
| F36 | Ability flags picker (checkboxes + presets) | devlog | partial: only HP bit `0x1000` read (`LevelViewerObjects.cpp:70`, `HealthPoint.h`); no picker | parity row 331 | L | 2 | B5 (F36) |
| F37 | Per-stage playable characters picker (common + costume, NyleLuigi) | devlog | partial: global 4-character select (`Character.h:15`); no per-stage picker | - | M | 2 | B5 (F37) |
| F38 | Custom Enemy transform conditions and WeaponPosition / 9 Baseball | devlog | partial: 7 conditions, Weapon, Chance, Interval work (`CustomEnemy.h:45-125`); WeaponPosition and Baseball missing | - | S | 3 | B5 (F38) |
| F39 | Custom Blocks 900-907 and TileSet import / tile sprite overrides | devlog | **phase 1 done (objects-b3)**: runtime + level keys MVRCustomBlocks / MVRTileOverrides, palette, TileSet cutter (game/objects/CustomBlock.h); phase 2 = the Manage Custom Blocks editor panel | - | L | 2 | **not in B5 list**: add it (see note) |
| F40 | Live Text Editor (aliases, symbol picker) | devlog | partial: F2 live text editor exists (`Editor.cpp:1260`, `Editor.h:61`); aliases and symbol grid not checked | parity row 400 | M | 3 | B5 (F40) |
| F41 | Editor dark mode and Show / Lock options per layer | devlog | partial: dark mode, Show inputs / trail / boundary, lock for tiles / items / objects (`EditorLook.cpp:14`, `EditorDock.cpp:55`); lock for semi solids, liquids, pixel arts missing | - | S | 3 | B6 |
| F42 | Angry Sun (3061) with swoop / circling config | devlog | **done (objects-b2), [I]**: game/objects/AngrySun.h (SMB3 rule: screen-fixed corner, warning shake, U-dive to the other corner; Starman / shell kill; timings in AngrySunTuning); palette Enemy tab; test batch3 | not looked up | M | 2 | B5 (F42) |
| F43 | Resource Committer tool | devlog | missing; out of scope for 1.0 | - | L | 4 | none: decide, probably skip |
| F44 | Pixel-shader effects (super jump charge, SuperStar) | devlog 2024 | missing [check star flash path first] | - | M | 3 | B5 (F44) |
| F45 | Property description footer | devlog 2024 | missing: hover tooltips only (`EditorDock.cpp:894`) | - | S | 3 | B5 (F45) |
| F46 | SMW-styled SMB1 tilesets (ground, underground, backdrops) | archive assets | **check**: assets in `Resources/Sprite Sheets`, not compared | - | M | 2 | style packs (B9) |
| F47 | Game Boy green background set | archive assets | **check** | - | S | 4 | style packs (B9) |
| F48 | SMW background tile grid and enemy overworld sheet | archive assets | **check** | - | S | 4 | style packs (B9) |
| F49 | Player profile / stats screen (under construction) | 2026 screens | **check**: Revival has a profile (`game/profile/`), layout not compared | - | M | 2 | D3 |
| F50 | Title top-bar redesign: profile chip, icon row, credit line | 2026 screens | **check**: Revival title has profile chip (from docs) | - | M | 2 | D2 |
| F51 | In-play HUD of new SMB1 theme (hearts, reserve box, ms timer, [-]) | 2026 screens | **check**: HUD in `game/ui/Hud.*` (from B2 plan) | - | M | 1 | B2 |
| F52 | Translucent panel gizmo with cloud handles (prize / counter?) | 2026 screens | **check**: purpose unclear | - | S | 4 | unassigned |
| F53 | Halloween costumes (pumpkin Mario, Boo, blue Toads) | 2026 screens | missing [check costumes list] | - | S | 4 | unassigned (costume, not B-list) |
| F54 | Enemy PowerUp / Winged common properties (Goomba 3001) | 2026 screens | **have, corrected**: `Editor.cpp:1106-1107` lists both; Winged / PowerUp are read by enemies (`Bosses.h`, `Bowser.h`). Check Goomba 3001 specifically | parity | S | 3 | B5 (F54) |
| F55 | Stage intro screen (creator, tags, characters, ability card) | 2026 chat video | missing | - | M | 1 | B1 |
| F56 | Stage clear screen (top-3 times, NEW!, comments, rating) | 2026 chat video | missing | - | M | 1 | B1 / B8 |
| F57 | Pause screen (ability card row, toolbar) | 2026 chat video | missing | - | M | 1 | B1 |

### Notes on the table

- **Corrections to FEATURES.md (stale):** F1 (enemy kill now exists), F12 and F13 (read at runtime), F14 (read at runtime),
  F35 (PlayerCanJumpOver read, barrier drawn). Re-check F4, F11, F5 before ranking them.
- **F29 AutoScroll 14 "Dynamic": matches the original (no-op in Demo 2.1).** Demo 2.1's auto-scroll speed function FUN_00587a80 has cases 1-13 only, so mode 14 gives speed 0 [C]; ours does the same (StageCamera::autoSpeed). No catch-up mode (coordinator decision 2026-12-01).
- **Not in the B5 list:** F39 (Custom Blocks). It is a real Demo 2.1 feature with its own editor panel. Suggest adding it to B5.
- **Not in any 1.0 item:** F43 (Resource Committer, probably out of scope), F52, F53 (costumes; check whether the B-list
  costume work covers it).
- **Overlap:** F55-F57 are already in B1 and B8; F49, F50 are in D2/D3, F51 in B2. Do not list them twice.

---

## 3. Top 20 by priority, in batches of ~4 for fix sessions

Priority 1 first, then 2. Within a priority, smaller items first.

**Batch 1 (priority 1, screens players see at once)**
1. F51 In-play HUD of the new SMB1 theme (B2)
2. F55 Stage intro screen (B1)
3. F56 Stage clear screen (B1 / B8)
4. F57 Pause screen with ability cards (B1)

**Batch 2 (priority 2, rules that change play)**
5. F1 Safe Block coin suppression and anim (B5), finish what is already there
6. F11 Light Brightness glow in dark caves (B5)
7. F4 Generator Range and count (B5)
8. F24 Magic Orb sprite and sound (B5 / B8)

**Batch 3 (priority 2, Toad and items)**
9. F3 Toad physics and hitbox (B5 / B3)
10. F25 3UP Moon sprite, effect 151, sound (B5)
11. F42 Angry Sun 3061 (B5)
12. F39 Custom Blocks 900-907 (add to B5)

**Batch 4 (priority 2, stage settings and characters)**
13. F36 Ability flags picker (B5)
14. F37 Per-stage playable characters (B5)
15. F22 Locked stage for a missing theme (B5 / D8)
16. F9 Themed solid blocks (B5)

**Batch 5 (priority 2, NPC, menus and profile)**
17. F5 NPC after-event actions and look-at (B5)
18. F18 Title top-bar buttons (B2 / D2)
19. F49 Profile / stats screen (D3)
20. F50 Title top-bar redesign (D2)

Already done or corrected, so not in the top 20: F12, F13, F14, F35, F54 (see notes). F12 / F13 / F14 are priority 2 and
small, so fold them into any batch with spare room.

---

## 4. Open questions

- The original changelog text (section 1) is not on disk. Decide whether it is worth the server-protocol work, or skip it
  for 1.0 (we do not contact neoarc's servers).
- F46-F48, F49-F53 are marked **check**. A later session should compare the Archive art and the 2026 screenshots with the
  Revival code before ranking them. Do not trust the rank above until then.
- Size and priority are my estimates [guess]. Anthony should confirm the top 20 before fix sessions start.
