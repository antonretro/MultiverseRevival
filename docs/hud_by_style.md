# HUD by game style (Beta 5)

Every game style draws its own HUD. **Options > Display > HUD style** chooses between two modes:

- **Per game** (default, ours): the HUD is laid out like that style's real game, using the style's own art.
  The arrangements are **ours [guess]**: placed by eye from the real games. Demo 2.1 has one HUD layout for every style (its
  only per-theme HUD data is the Hud sheet, `HudSprite`, `HUDTextWidth`, `HUDHPSectionHeight`, `HideHUD`), so there is
  no decomp layout to copy. Decision (Anthony, 2026-11-30): Per game stays the default; the faithful layout is the option.
- **Multiverse** (the option, confirmed): the original Multiverse layout (`FUN_00480900`), also using the style's own art. This is what the
  original game itself draws.

Code: `game/ui/StyleHud.{h,cpp}`. Option: GameConfig `"HudStyle"` (`"PerGame"` / `"Multiverse"`).
Test and contact sheets: `build/mvr_hud_style_tests <data folders> --out <dir>`.

Status words follow docs/CONVENTIONS.md: **confirmed**, **inferred**, **ours** (placed by eye).

## What the original data gives (evidence)

- **Most styles ship their own HUD art.** `Resources/GameThemes/<Style>/Sprite/Hud.png` + `Hud.sprite` exist for 23
  styles. Each uses the **same frame numbering** as the shared `Resources/Sprite/Hud.sprite` (see docs/ui_assets.md),
  drawn in that game's art:
  - frames 0–9 are digits, 10 is '-', 11 the clock, 12–14 the coin spin;
  - 23 and 24 are the arrows, 25 the head, 26 'x', 27 the reserve box, 28 '/';
  - 29–32 are the banners and 33–36 the HP pieces.

  2019 and v7.8 packs have 37 frames. v7.25 packs have 40–43, adding ':', '.', the stopwatch and the other heads.
  NSMBU has 33 frames (no HP pieces).
  **Confirmed** from the sheets (`recovery/tools/ui_sheets.py`, contact sheet below).
- **Per-theme HUD pictures.** A ThemeDefinition can set `"HudSprite"`: SMAS and SMB2 "Underground", SMBLL "Castle" /
  "UnderGround", MarioInKA "Dark", SMO "City". The style folder then holds `Hud<suffix>.png` with the same frames, for
  example `HudUnderground.png` or `HudBeach.png`. These go through the same "Hud" sprite inheritance list as the other
  sheets (`ResolvedTheme::suffixes("Hud")`: the theme name, then HudSprite). **Inferred** (Demo `FUN_00612790` builds
  the "Hud" list; the key and files are confirmed).
- **Pitch.** ThemeSettings `"HUDTextWidth"` is the HUD character pitch: 8 for most styles, 9 for NSMBR, and 10 for
  NSMBWii and NSMBU, whose digits are 9–10 px wide. **Inferred:** the key name matches, and it fills the per-stage pitch
  `Stage+0x2A8` that ui_assets.md left open.
- **The rebuild used to ignore all of this.** Before Beta 5, only SM64 (marked `"MvrOwnHud"`, ours) drew its own
  sheet. An old comment said other styles' sheets "have other layouts": the PNGs are packed differently, but the frame
  numbers mean the same thing, so they work as they are.

## Fallback rules (ours)

1. **The style's own `Hud.sprite`.** Use the theme's `Hud<suffix>.png` when the folder has it, else `Hud.png`.
2. **The BaseTheme's sheet**, only when the base is the **same game**, i.e. the same row in the table below. For
   example, SMB3E → SMB3 and SMASE → SMAS. Never another game's sheet: SMWv3's base is SMB, so it does not borrow it.
3. **Otherwise the shared Multiverse sheet** (`Resources/Sprite/Hud.sprite`), which is the current HUD. That sheet
   also fills any single frame a style's sheet lacks, such as the Luigi / Toad / Peach heads (40–43) in 37-frame
   sheets and the HP pieces in NSMBU.
4. **Letters** (MARIO, WORLD, TIME, P) use the shared fixed `Font`: no style ships a HUD font.
5. **Game Boy styles without a sheet** (SML1, SML1GB) get the shared pieces and letters tinted with the darkest
   colour of the style's own 3–4 colour art. SML1 is blue-grey (`#3C4969`) and SML1GB is green (`#306230`).

## Per style

"Own sheet" lists the packs whose style folder has `Hud.sprite`. "Pitch" is the `HUDTextWidth` value. "Layout" is the
Per game arrangement.

| Style | Own sheet (packs) | Theme variants | Pitch | Layout (Per game) |
|---|---|---|---|---|
| SMB | — (shared sheet is SMB art) | | 8 | SMB |
| SMB1E | — (base SMB, shared) | | 8 | SMB |
| SMBLL | 2019, 7.8, 7.25 | Castle, UnderGround | 8 | SMB |
| SMAS | 2019, 7.8, 7.25 | Underground | 8 | SMB |
| SMASE | — → SMAS sheet (same game) | | 8 | SMB |
| SMASv3 | — (shared) | | 8 | SMB |
| SMBS | 2019, 7.8, 7.25 | | 8 | SMB |
| SML1 | — (shared, tinted blue-grey) | | 8 | SMB (SML1 uses SMB's top row) |
| SML1GB | — (shared, tinted green) | | 8 | SMB |
| SMB2 | 2019, 7.8, 7.25 | Underground | 8 | SMB2 |
| SMB2E | — → SMB2 sheet | | 8 | SMB2 |
| SMB2v3 | — (shared) | | 8 | SMB2 |
| SMB3 | 2019, 7.8, 7.25 | | 8 | SMB3 status bar |
| SMB3E | — → SMB3 sheet | | 8 | SMB3 status bar |
| SMB3v3 | — (shared) | | 8 | SMB3 status bar |
| SMA4 | 2019, 7.8, 7.25 | | 8 | SMB3 status bar |
| SMW | 2019, 7.8, 7.25 | | 8 | SMW |
| SMWE | — → SMW sheet | | 8 | SMW |
| SMWv3 | — (base is SMB: not borrowed; shared) | | 8 | SMW |
| NSMB | 2019, 7.8, 7.25 | | 8 | New SMB |
| NSMBR | 2019, 7.8, 7.25 | | 9 | New SMB |
| NSMBWii | 2019, 7.8 (+ @2x) | | 10 | New SMB |
| NSMBU | 2019, 7.8 (+ @2x), 33 frames | | 10 | New SMB |
| SML2 | 2019, 7.8, 7.25 | GhostHouse, PumpkinZone, Space, UnderGround (files) | 8 | SML2 |
| SML2v3 | — (shared) | | 8 | SML2 |
| SML2Color | — (shared; base SMB not borrowed) | | 8 | SML2 |
| YoshiIsland | 2019, 7.8, 7.25 | | 8 | Yoshi's Island |
| WarioLand | 2019, 7.8, 7.25 | | 8 | Wario Land |
| WL2 | 2019, 7.8, 7.25 | | 8 | Wario Land |
| SM64 | SM64 pack (ours, 44 frames) + PowerMeter0–8 | | 8 | SM64 |
| SMO | 2019, 7.8, 7.25 | Beach, CapKingdom, City, Desert, Forest, LuncheonKingdom, UnderWater | 8 | Odyssey |
| CandyArcade | 2019, 7.8, 7.25 | | 8 | Multiverse (fan style) |
| City | 2019, 7.8, 7.25 | | 8 | Multiverse |
| MarioArcade | 2019, 7.8, 7.25 | | 8 | Multiverse |
| MarioInKA | 2019, 7.8, 7.25 | Dark | 8 | Multiverse |
| SMEW | 2019, 7.8, 7.25 | | 8 | Multiverse |
| MegaSMM, MegaSMMv3, ASMB | — (shared) | | 8 | Multiverse |

Pitch values come from 2019 / v7.8 ThemeSettings. v7.25 ThemeSettings did not decode with the current tool, so those
packs use the same style's value when another pack has it.

## Per game layouts (ours, placed by eye from the real games)

Each layout uses only the pieces listed above.

- **SMB** (SMB, Lost Levels, All-Stars, SML1): a top row of labels over values: name / score, coins, WORLD / name,
  TIME / time. No lives on screen. The positions are the original classic HUD's (`FUN_00480030`, **confirmed**); the
  pieces and digits are the style's.
- **SMB2**: lives and coins small at the top-left, time at the top-right, and the life meter as a column of hearts on
  the left. No score.
- **SMB3 status bar** (SMB3, SMA4): a black bar along the bottom with a white-rimmed panel.
  - First row: WORLD n, the 6-arrow P-meter with "P", then $ coins.
  - Second row: M x lives, a 7-digit score, then clock + time.
  - Three item-card boxes on the right, drawn with the style's reserve box picture.
- **SMW**:
  - Left: name, and x lives under it.
  - Middle: the item box (always shown), with TIME / time beside it.
  - Right: coins, and a 7-digit score under them.
- **New SMB** (NSMB, NSMBR, NSMBWii, NSMBU):
  - Top-left: head x lives, with coins under it.
  - Top-right: an 8-digit score, with clock + time under it.
  - Middle: the star-coin bar (the collectible bar) when a level has one.
- **SML2**: one row along the top: head x lives, coins in the middle, clock + time at the right.
- **Yoshi's Island**: an almost empty screen. Lives and coins are small at the top-left, time at the top-right.
- **Wario Land**: one row along the top: head x lives, coins, hearts (HP mode), clock + time.
- **SM64**:
  - Top-left: head x lives.
  - Middle: the power meter (`PowerMeter<hp>.png`), with coins to its right.
  - Time only when the level has a limit. No score.
- **Odyssey**:
  - Top-left: coins, with small lives under them.
  - Top-right: the life gauge (HP hearts), and time when the level has a limit.
- **Multiverse**: fan / arcade styles with no real game to copy keep the original layout in their own art.

Banners (GAME OVER / TIME UP / STAGE CLEAR / HURRY UP) always come from the style's own sheet in both modes.

## The WORLD name (trace of the original, 2026-11-30)

Classic HUD `FUN_00480030` (2019 build) draws the text under WORLD from a player-side string, not from the level's file
name: it walks the chain from Stage+0xAC through the +0x460 links to the last object and reads a string at +0x408 from it
(**inferred**: the string's meaning is not decoded). A short string is padded with '&' (length 4) and a long one is split
over two lines. The HUD object's own slots at +0x54 / +0x74 / +0x94 / +0xB4 / +0xD4 (0x20 bytes each, filled by `FUN_0047ff00`) hold the
other lines' text.

**Decoded (2026-12-02, v7.8 Mario78 `_global.c` @00549c.. + Stage.c [C]; Demo 2.1 same shape [I])**: the object at the end of the chain is the
ROOT STAGE (chain = the stage's parent links, +0x3a4 in v7.8), and the string read is its NaString at +0x34c: the stage's *Name*, the same
field the engine logs as "Stage::EnsureReadyToPlay ... Name = %s" (a plain property table has Title at +0x360, Creator +0x250, NextStageName
+0x20c; +0x34c is not serialised, it is the name the stage was loaded under, i.e. what NextStageName refers to: the file name without the
extension). Short names are shown whole, long ones split over two lines at 5 characters (modes >= 5, "%s\n%s"); modes < 4 print " %s", mode 4
"&%s". So the WORLD text is the level's file name without the extension, not a parsed N-N number: `LevelViewer::hudWorldName` returns it (minus the
" [thread id]" our Discord download appends), cut to its slot with ".." (`Hud::fit`) instead of the original's two-line split.

## Text treatment: one per style (ours)

Every style draws ALL its HUD elements (letters, numbers, icons, the coin, the world label, the timer, the banners) with ONE
treatment, so a HUD never mixes a drop shadow on one element with a border on another. The treatments are None (flat),
Shadow (soft 1 px drop shadow), Outline (black 1 px border) and OutlineShadow. **Ours [guess]**: chosen by eye from how
each real game draws its HUD; Anthony checks this table. The rules, in order:

1. **Options > Display > Text outline**: On forces Outline for every style, Off forces None, Auto (default) continues below.
2. **The style's own setting**: ThemeSettings `"MvrHudText"`: `"None"`, `"Shadow"`, `"Outline"` or `"OutlineShadow"`.
3. **Art that already has an outline**: when most edge pixels of the style's own digits and head are dark
   (`StyleHud::sheetHasOutline`), nothing is added (None): never a second border or a shadow on top of baked art.
4. **The game's treatment**:

| Game (styles) | Treatment | Why (by eye) |
|---|---|---|
| SMB (SMB, SMB1E, SMBLL, SMAS, SMASE, SMASv3, SMBS, SML1, SML1GB) | None | flat white on the sky, like SMB1 |
| SMB2 (SMB2, SMB2E, SMB2v3) | None | flat |
| SMB3 (SMB3, SMB3E, SMB3v3, SMA4) | None | the status bar has its own black panel |
| Wario Land (WarioLand, WL2) | None | Game Boy flat |
| SML2 (SML2, SML2v3, SML2DX, SML2Color) | Outline | white art over white clouds vanished when flat, and a soft shadow was still too faint (SML2DX) |
| SMW (SMW, SMWE, SMWv3), Yoshi's Island, SM64 | Outline | black border round white numbers |
| New SMB (NSMB, NSMBR, NSMBWii, NSMBU) | OutlineShadow | border plus drop shadow |
| Odyssey (SMO) | Shadow | soft shadow, no border |
| Multiverse look (CandyArcade, City, MarioArcade, MarioInKA, SMEW, MegaSMM, MegaSMMv3, ASMB, packs) | Outline | the original look |

`mvr_hud_style_tests` prints the treatment and whether the art carries its own outline for every style, and writes the
contact sheets `hud_styles_pergame_<width>.png` / `hud_styles_multiverse_<width>.png` (`--outline 0|1|2`).

## Not done / open

- The Per game layouts show what our game tracks (lives, coins, score, time, P-meter, HP, keys). Things those games
  had and we don't are left out, e.g. SMW's dragon coins and bonus stars, SMB3's world map cards, and SMO's regional
  coins.
- The real games' HUD fonts are not in the data. Letters stay in the shared Multiverse font.
- v7.25 ThemeSettings (another encoding) are not read by the pitch lookup. A style found only in v7.25 uses pitch 8.
