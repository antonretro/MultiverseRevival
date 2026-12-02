# Character coverage per style (audit)

Generated from the data folders on 2026-12-01 (`Downloads\Multiverse Revival\Data`: Demo 2.1, v7.8, v7.25, Classic 2019, SM64, SML1, SML2Color, Wonder, and the Styles / Styles.disabled packs).
Rule in the game (`LevelViewer::loadCharacterSheet`, `game/player/Character.h`): a character wears `<Name>Small` / `<Name>Big` from the **style folder** first, then the style's BaseTheme, then the shared `Resources/Sprite`; a character with no sheet anywhere wears **Mario's** sheet (so "Peach" and "Toad" can end up as the style's Mario, or as the shared SMB1 Mario).

## Shared sheets (the fallback)

| Data folder | Mario | Luigi | Toad | Peach |
|---|---|---|---|---|
| Classic 2019 | shared sheet | shared sheet | shared sheet | **none** |
| Demo 2.1 | shared sheet | shared sheet | shared sheet | shared sheet |
| v7.8 | shared sheet | shared sheet | shared sheet | **none** |

The shared sheets are the **SMB1 heroes** (Resources/Sprite/MarioSmall etc.). Only Demo 2.1 ships a shared Peach; v7.8 and Classic 2019 have none, so Peach wears Mario there.

## Per style

`own` = the style (or a data folder's copy of it) has its own `<Name>Small.sprite`. `shared` = falls back to the shared SMB1 hero. `Mario` = no sheet for that character anywhere: wears Mario.

| Style | kind | Mario | Luigi | Toad | Peach |
|---|---|---|---|---|---|
| ASMB | official | shared (SMB1) | shared (SMB1) | shared (SMB1) | shared (SMB1) |
| CandyArcade | official | own | shared (SMB1) | shared (SMB1) | shared (SMB1) |
| City | official | own | own | shared (SMB1) | shared (SMB1) |
| Construct SMW | pack | own | own | own | shared (SMB1) |
| Creepers_NSMBU | pack | own | own | own | own |
| MarioArcade | official | own | own | own | shared (SMB1) |
| MarioInKA | official | own | own | own | shared (SMB1) |
| MegaSMM | official | shared (SMB1) | shared (SMB1) | shared (SMB1) | shared (SMB1) |
| MegaSMMv3 | official | shared (SMB1) | shared (SMB1) | shared (SMB1) | shared (SMB1) |
| NSMB | official | own | own | own | shared (SMB1) |
| NSMBDS | pack (disabled) | own | own | own | own |
| NSMBR | official | own | own | shared (SMB1) | shared (SMB1) |
| NSMBU | official | own | own | shared (SMB1) | shared (SMB1) |
| NSMBWii | official | own | own | shared (SMB1) | shared (SMB1) |
| SM64 | official | own | shared (SMB1) | shared (SMB1) | shared (SMB1) |
| SMA4 | official | own | own | own | shared (SMB1) |
| SMAS | official | own | own | own | shared (SMB1) |
| SMASSMB3 | pack | own | own | own | own |
| SMASv3 | official | own | shared (SMB1) | shared (SMB1) | shared (SMB1) |
| SMB | official | shared (SMB1) | shared (SMB1) | shared (SMB1) | shared (SMB1) |
| SMB1 Reimagined | pack | own | own | own | own |
| SMB2 | official | own | own | own | shared (SMB1) |
| SMB2AS | pack | own | own | own | own |
| SMB2v3 | official | own | shared (SMB1) | shared (SMB1) | shared (SMB1) |
| SMB3 | official | own | own | own | shared (SMB1) |
| SMB3v3 | official | own | shared (SMB1) | shared (SMB1) | shared (SMB1) |
| SMBLL | official | shared (SMB1) | shared (SMB1) | shared (SMB1) | shared (SMB1) |
| SMBPlus | pack | own | own | own | own |
| SMBS | official | own | own | own | own |
| SMEW | official | own | own | own | shared (SMB1) |
| SML1 | official | own | shared (SMB1) | shared (SMB1) | shared (SMB1) |
| SML1GB | official | own | shared (SMB1) | shared (SMB1) | shared (SMB1) |
| SML2 | official | own | own | own | shared (SMB1) |
| SML2 Up-To-Date | pack | own | own | own | own |
| SML2Color | official | own | shared (SMB1) | shared (SMB1) | shared (SMB1) |
| SML2DX | pack | own | shared (SMB1) | shared (SMB1) | shared (SMB1) |
| SML2v3 | official | own | shared (SMB1) | shared (SMB1) | shared (SMB1) |
| SMO | official | own | own | own | shared (SMB1) |
| SMW | official | own | own | own | shared (SMB1) |
| SMWE | official | shared (SMB1) | shared (SMB1) | shared (SMB1) | shared (SMB1) |
| SMWv3 | official | own | shared (SMB1) | shared (SMB1) | shared (SMB1) |
| Sonic ig idk | pack (disabled) | own | own | own | own |
| Super Mario Land v1.2 | pack | own | own | own | own |
| WarioLand | official | own | own | own | shared (SMB1) |
| WL2 | official | own | own | own | shared (SMB1) |
| Wonder | official | own | own | own | own |
| YoshiIsland | official | own | own | own | shared (SMB1) |

## Gaps

- **Mario**: 6 of 47 styles have no own sheet: ASMB, MegaSMM, MegaSMMv3, SMB, SMBLL, SMWE.
- **Luigi**: 17 of 47 styles have no own sheet: ASMB, CandyArcade, MegaSMM, MegaSMMv3, SM64, SMASv3, SMB, SMB2v3, SMB3v3, SMBLL, SML1, SML1GB, SML2Color, SML2DX, SML2v3, SMWE, SMWv3.
- **Toad**: 21 of 47 styles have no own sheet: ASMB, CandyArcade, City, MegaSMM, MegaSMMv3, NSMBR, NSMBU, NSMBWii, SM64, SMASv3, SMB, SMB2v3, SMB3v3, SMBLL, SML1, SML1GB, SML2Color, SML2DX, SML2v3, SMWE, SMWv3.
- **Peach**: 36 of 47 styles have no own sheet: ASMB, CandyArcade, City, Construct SMW, MarioArcade, MarioInKA, MegaSMM, MegaSMMv3, NSMB, NSMBR, NSMBU, NSMBWii, SM64, SMA4, SMAS, SMASv3, SMB, SMB2, SMB2v3, SMB3, SMB3v3, SMBLL, SMEW, SML1, SML1GB, SML2, SML2Color, SML2DX, SML2v3, SMO, SMW, SMWE, SMWv3, WarioLand, WL2, YoshiIsland.

Note: a style listed `own` here has the sheet in its own folder; whether the sheet is wired into play / the intro row is checked separately (the intro row uses `LevelViewer::characterHead`, the same lookup as play).

## Fill plan (Anthony, 2026-12-01)

1. Wire any existing but unused sheets (a sheet in another data folder / costume).
2. The matching original game, from his own ROMs (Downloads\Anton Retro PicoDS\SD_ROOT), extracted into the data folders only, never git.
3. Luigi: the style's Mario with the game-accurate Luigi palette swap (taller where the series did that).
4. Toad / Peach: **no palette recolours** (tried, rejected: they do not read as Toad or Peach). Gaps are filled with the nearest REAL art: `tools/fill_character_sheets.py` copies the same-family Toad (NSMB -> NSMBR / NSMBU / NSMBWii / City, SML2 -> SML2Color, MarioArcade -> CandyArcade), scaled by the Mario height ratio; everything else keeps the shared Demo 2.1 SMB1 Toad / Peach fallback.

### Later art task: true per-style redraws
Hand-drawn Toad (and every Peach) in the style's own look and pixel size, for: Toad: ASMB, MegaSMM(v3), SM64, SMB, SMBLL, SMWE, SML1, SML1GB (these also need a Mario-sized sheet at 2x), SML2DX; Peach: every style except the packs (SMBS, SMB1 Reimagined, SMB2AS, SMBPlus, SMASSMB3, SML2 Up-To-Date, Super Mario Land v1.2, Creepers_NSMBU) and Wonder. Not part of Beta 5.
5. Before / after contact sheet: all styles x 4 characters.

## Per-style letter fonts (extracted from Anthony's own ROMs)

`Font.png` in the style's Sprite folder, the Demo 2.1 layout (128x128, 16x16 grid of 8x8 cells by character code, white on transparent;
a character the game has no tile for stays empty and falls back to the Demo font). Derived art: data folders only, never git.

| Style | Source | Tool | Status |
|---|---|---|---|
| SMB, SMBLL | Super Mario Bros. (JU) PRG 1 (NES), CHR pattern table 2: digits, A-Z, `-`, `x` | `tools/build_nes_fonts.py --game smb1` | written into Demo 2.1 / SMB and v7.25 / SMBLL |
| SMW | Super Mario World (USA) (SNES): LC_LZ2 graphics, GFX $2A message font (letters, a-z, punctuation) + GFX $28 digits | `tools/build_smw_font.py` | written into v7.25 / SMW |
| SMB2 (Peach sheet) | Super Mario Bros. 2 (U) (NES), MMC3, 128 KB CHR | skipped | The CHR is uncompressed but banked (MMC3) and the player sprites are 8x16 metasprites: assembling frames needs the bank / metasprite tables from the disassembly (a CHR dump shows the font and digits cleanly but the hero tiles are not laid out as a sheet). More than half a day for one character, and the SMB2 style already ships its own Toad (Classic 2019 / v7.8 / v7.25): only Peach is missing there, so she gets the style-palette redraw (step d) instead. |
| SMB3 font | Super Mario Bros. 3 (U) (NES) [a1], MMC3, 128 KB CHR | skipped | The SMB3 text tiles are spread over several 1 KB CHR banks (A-F, G-I, J-P, S-V, Y-Z in separate runs, mixed with other tiles): a map needs the bank layout from the disassembly. Not worth more than half a day: SMB3 falls back to the Demo font (the SMB1 NES font is close). SMB3 already ships its own Luigi. |
| SML1, SML1GB | Super Mario Land (World) (GB): BG font run at ROM $9032 (digits, A-I, K-W, Y, Z, `. : , ! - x`) | `tools/build_gb_fonts.py --game sml1` | written into Data\SML1 / SML1 and SML1GB; J and X are stored elsewhere (their cells stay empty: Demo fallback) |
| SML2 | Super Mario Land 2 (GB) | not started | todo (the same tool, a new char map) |
