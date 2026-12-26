# Revival 2.0: everything from SFMB 8.3.2 + Restored Mod 0.6

Anthony, 2026-12-26: all of this content goes into a 2.0 update, including the unfinished parts.

Source: `SFMB (v8.3.2) + Restored Mod (v0.6).zip` (his Downloads). Unpacked for reading only in `C:\mvr_restored832`;
the programs there end in `.bin` so nobody starts them. Defender found nothing. The game itself has not been run.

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
- The Lost Levels logs "Texture not found: E_Goomba" in every area, yet the Goomba draws. Find out why.
- The 10 new themes are in Anthony's play copy (`Data/Styles`), and each opened there with all his styles present. The four
  updates are not applied yet: compare their areas and settings with ours first.
- Not tested yet: real levels, every object and power-up per theme, music, the editor's style picker, 3DS, Wii U, Android,
  browser.

## Unfinished and unused things

In the new themes (background art that no area uses): SMA4 `BowserWorld`, `InsideAirship`, `InsidePyramid`, `Night`;
SMW `Athletic2`, `DarkForest`, `ForestTop`, `SnowLand`; SMB2 `InsideLog`, `Warehouse`; SMO `OverworldNight`,
`SeasideKingdom`; NSMB Retro `VolcanoCave`, `Graya`. Look at each picture first; a usable one becomes a real area.

Theme settings Revival does not read yet: `LuigiDoesFlutterJump`, `GradationLightInDarkStage`, `BoomBoomSpriteShouldFlip`,
`DisableHelmetWobble`, `WarningForPlayer`, `UseChainSpriteSizeForBallNChainGap`, `VehicleSpriteVersion`.

In the game program (from `hidden_content.md`; checked against the code on 2026-12-26):
- Already in Revival: Snow, Cloud Item, both leaping Cheep Cheeps, River, Enemy Generator, Pumpkin and Santa hats, Spike
  Top, Angry Sun, Goombud.
- Still open: NyleLuigi as a character (only small art exists), the mini-game (one picture, no rules), Track, Teleporter,
  Environment Switcher, Custom Object, Thunder Flower, Mini and Wide mushroom, Cooligan, Sumo Bro, Spike, Blue and Yellow
  Koopa. Most are only a name in the editor: they need our own code, and real sprites before they ship.
- `FEATURE_ATLAS.md` (2026-12-14) lists the partly done editor features. Recheck each row before starting it.

## Order

1. Themes in as test packs; fix what the all-areas test finds; proof pictures.
2. The seven theme settings above.
3. Unused areas.
4. Unfinished objects, one at a time, each with real sprites, a test and a picture.
5. Release work on PC, Android, 3DS, Wii U and the browser; ask before publishing.
