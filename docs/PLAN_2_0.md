# Revival 2.0: everything from SFMB 8.3.2 + Restored Mod 0.6

Anthony, 2026-12-26: all of this content goes into a 2.0 update, including the unfinished parts.

Source: `SFMB (v8.3.2) + Restored Mod (v0.6).zip` (his Downloads). Unpacked for reading only in `C:\mvr_restored832`;
the programs there end in `.bin` so nobody starts them. Defender found nothing. The game itself has not been run.

## Name and shout-out (Anthony, 2026-12-26)

- **2.0: The Restored Update.** It brings in the missing content: the themes, the newer sprites, the unused things and what
  Revival still lacks from 8.3.2 (list below). It ships when those are in; there is no 1.5 with the themes alone.
- The release notes, the site post and the video point people to the SFMB Restored Mod and its makers, with a link to their page
  (github.com/Nintendp-SFMB). The game's credits do so already.
- Write "partnered with" only after the Restored Team has said yes. Until then: "with themes from the SFMB Restored team".

## What it is

- `Mario.exe` and `MarioMapEditor.exe` are the Demo 2.1 build we already decompiled (8.3.2.101, linked 2025-08-31, same
  809 / 1002 classes) with 116 and 43 bytes changed. `MarioConfig.exe` is identical. **No new decompile is needed.**
- The changed bytes: `DiscordManager::Init` returns at once, one hidden 25-character string differs (not decoded; the
  welcome level says the mod has its own Stage World, so it may be that address), and the names "DEMO2" / "by neoarc" on
  screen. Do not contact that server.
- New content: 10 themes, 4 updated themes, one welcome level by Vini, `Sprite/Etc.png`, `Text/pt.txt`.
- The other levels, sounds, music and sprites match our Demo 2.1 copy by name and size.

## Themes (all 14 opened in Revival 1.0.1 unchanged, exit 0)

"New files" = not in our folders by name and size.

| Folder | Name | Areas | New files | Made by (manager; contributors) |
|---|---|---|---|---|
| MarioAltern | Mario Altern & The Magic Orb | 23 | 337 | Nintendp; Bel2004 |
| SMA4Atlantis | Super Mario Advance 4 | 31 | 289 | Nintendp; NachoRED274, elpepe_6543 |
| SMB3Reborn | Super Mario Bros. 3 | 42 | 205 | Vini; Keira S, Nintendp, NachoRED274, Elpepe |
| SMASDeconstructed | Super Mario Bros. AllStars | 37 | 170 | Vini, Nintendp; NachoRED274 |
| SMBLLUnleashed | The Lost Levels | 42 | 163 | Nintendp; MylesWS, elpepe_6543 |
| SMOReforged | Super Mario Odyssey | 11 | 115 | Gonza; ElPepe, Nintendp, Keira |
| SML2Renewed | Super Mario Land 2 | 45 | 106 | Nintendp; elpepe_6543 |
| SMBSpecial | Super Mario Bros. Special | 39 | 95 | Nintendp; elpepe_6543 |
| SMB2Restored | Super Mario Bros. 2 | 39 | 90 | Vini; Keira S, Nintendp, ElPepe (more in its Credits.txt) |
| NSMBReloaded | New Super Mario Bros. Retro | 20 | 80 | Elpepe; Nintendp |
| SMWVanilla (update) | Super Mario World | 50 | 64 | Vini; Keira S, Nintendp, NachoRED274, bel.2004, christian035255 |
| NSMB DS, NSMBUNext, NSMBW (updates) | | 38, 26, 19 | settings only | Keira S.; see each theme file |

Rules for adding them:
- New themes are new entries next to the styles we have. Nothing is replaced. Updates only add; no area may disappear.
- Original theme files stay byte-identical (they must still load in the original game). Extras go in add-on files.
- Credits from each theme file show in the game and on the packs page.
- **Before publishing: the Restored Team's OK** (Vini, Nintendp, Keira S., Elpepe, Gonza). Building and testing do not wait.
- Art stays out of git. It ships as packs like the others.

## Test results (2026-12-26)

- All 379 areas of the 10 new themes and SMWVanilla opened in the 1.0.1 program (sample stage, 60 ticks): exit 0, picture
  drawn. Only three sheets were looked at closely (Mario Altern, SMA4, SMB2); no fault seen there.
- 15 areas have a plain backdrop (Underground, Underwater, Ghost House and similar). They look deliberate; compare SMO `Beach`
  and SMB Special `Castle` with the original game. SML2 `Space` and `StarMaze` draw the same picture.
- The Lost Levels logs "Texture not found: E_Goomba": the theme only has a Goomba sheet for Overworld Night, so the shared one
  draws everywhere else. Harmless.
- The 10 new themes are in Anthony's play copy (`Data/Styles`), and each opened there with all his styles present. The four
  updates are not applied yet: compare their areas and settings with ours first.
- Not tested yet: real levels, every object and power-up per theme, music, the editor's style picker, 3DS, Wii U, Android,
  browser.

## Unfinished and unused things

In the new themes (background art that no area uses): SMA4 `BowserWorld`, `InsideAirship`, `InsidePyramid`, `Night`;
SMW `Athletic2`, `DarkForest`, `ForestTop`, `SnowLand`; SMB2 `InsideLog`, `Warehouse`; SMO `OverworldNight`,
`SeasideKingdom`; NSMB Retro `VolcanoCave`, `Graya`. Look at each picture first; a usable one becomes a real area.

Done on 2026-12-26 (test copy `C:\mvr_sweep\r2data`): SMW `DarkForest`, `ForestTop`, `SnowLand`, `AthleticAlt` (its picture is
`Athletic2`) and `UnderwaterNight` (ours; their update drops it); SMA4 `BowserWorld`, `OverworldNight`, `InsidePyramid`, each with
the theme's own unused ground tiles. They live in `ThemeAddOns/Revival20.json`; the makers' theme files are untouched. SMA4
`InsideAirship` stays out: its picture has a stray mark and the theme has a finished airship room. To do: SMB2, SMO, NSMB Retro.

## Newer sprites

Anthony, 2026-12-26: a better or newer version of a sprite comes over too. Every same-named file was compared.
- NSMB DS, NSMBUNext, NSMBW: all pictures are the same; only the description differs.
- SMWVanilla: 31 newer files and 42 new ones. Dry Bowser, ice blocks and ice chunks, faces on hearts and clouds, RotoDisc
  colours, more block faces in Snow Night, right sky colours in Ghost Yard, Castle Outside and Sky Land.
- Dry Bowser: Revival drew him as normal Bowser in every style, though each style's sheets hold his own art. He now has his
  own body, flame, thrown bones and three-piece burst (FUN_004731e0, FUN_00472c50).
- His sheet was still Bowser's until 88551891 (seen in the pictures, not by the tests). In Super Mario World his three pieces
  are drawn in Effect's picture, but frames 152-154 look at an empty spot, in 8.3.2 too: `ThemeAddOns/Sprite/Effect.json` puts
  them right. NSMB U and Wii have no pieces of their own and use the shared 8-bit ones.
- The shared sprites match Demo 2.1. The one that differs, `Sprite/Etc.png`, is their "Restored Mod" logo: ours stays.

## Theme settings

- Done: `GradationLightInDarkStage` (soft light edge), `BoomBoomSpriteShouldFlip`, `WarningForPlayer` (1 not finished, 2 can
  hurt the eyes; the editor says both, a player is told about 2 only; no reader was found in the original game).
- Done: `UseChainSpriteSizeForBallNChainGap` (FUN_0049b700).
- To do: `DisableHelmetWobble`. The rule is read [C]: while the wearer moves on the ground (vx not 0, vy 0) the helmet is drawn
  +0x1d0 px lower; FUN_005d21b0 (vtable slot 0x5c0) sets that to rand % 2n - n, n = (int)(|vx| * 3). Still open: how often the
  slot is called. Without that the shake would be a guess, so it is not in yet.
- No theme needs them: `LuigiDoesFlutterJump` (never used), `VehicleSpriteVersion` (always 2).

## What Demo 2.1 / 8.3.2 has and Revival lacks (rechecked in the code, 2026-12-26)

Full recheck on 2026-12-26: `CHANGELOG_2_0.md` has the complete list in order of importance (coverage_21.py: 1124 of 1307, 86.0%).
The keys real levels set and our play code ignored are done (2026-12-26): ActionAfterEvent, ItemAfterEvent, VoiceType, VoiceOctave,
BonusType, IsEmptyShell, ThrowType, FasterProjectile, ShinyColor, MaxFireCount, BetterProjectile, IsHomingMode, BallAliveTime,
AxeVersion, GateIndex. Open: VoiceType's instrument (the original plays MIDI from Resources/Soundfont; ours tunes the talk sound).

Stages from neoarc's showcase video of 2025-02-03 (Anthony, 2026-12-26: neoarc and the makers said yes): eight stages by SanS1m0n and
TheLBcats are being rebuilt from the video. Method, tools and rules: tools/showcase/README.md.

- Editor batch tools: done on 2026-12-26 (`game/editor/StageTools.cpp`, Stage > Stage tools; test `mvr_editor_tools_tests`). The names are
  the original's [C]; what each does exactly is ours, because MarioMapEditor.exe was never decompiled.
- Done on 2026-12-26: level tags and comment, new-level defaults, pictures window, style settings window, locks and hide switches one by one,
  level options, Peach's physics, alternative music, enemy numbers / pictures / facing, effects, top 3 times, 7 languages, NEW tag
  (`game/editor/NewThings.h`), unused areas (`tools/packs/restored_areas.py`), unfinished enemies (`tools/packs/rom_creatures.py`).
- Teleporter 6058 and Environment Switcher 6055: done on 2026-12-26 (`game/objects/StageAreas.h`, our own rules).
- Card game (`game/objects/PictureMatch.h`, `LevelViewerCardGame.cpp`): 8.3.2 has only its screen, picture and two sounds, no game inside; the
  rules are SMB3's Spade Panel. Offered by a character (`MVRCardGame`).
- Wind leaves (`updateWindLeaves`, FUN_004f1ef0 / FUN_004cb370 [C]).
- Left out: Track 6049 and Custom Object 6051 are names only (no class in any decompile, 0 uses in the 537 old levels). Track is now our own design (`game/objects/TrackRail.h`). No official art: Cooligan, Thunder Flower, Mini / Wide
  mushroom, Item Block helmet, NyleLuigi big.

Before the style packs are built (never in git, all from Anthony's own files):

    python tools/packs/rom_creatures.py --smb3 <smb3.nes> --smw <smw.sfc> "<play>/Data/v7.25/Resources/GameThemes"
    python tools/packs/restored_areas.py install "<play>/Data/.../GameThemes"
    python tools/showcase/kit/library.py <stages> data/ours        # the Creatures shelf; MarioCore packs it from the play copy's Ours

- `FEATURE_ATLAS.md` (2026-12-14) lists the partly done editor features. Recheck each row before starting it.

## Order

1. Themes in as test packs; fix what the all-areas test finds; proof pictures.
2. The two theme settings still to do, then the list of what Revival lacks.
3. Unused areas.
4. Unfinished objects, one at a time, each with real sprites, a test and a picture.
5. Release work on PC, Android, 3DS, Wii U and the browser; ask before publishing.
