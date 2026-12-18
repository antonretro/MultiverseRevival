# Style packs

## Import an older style on Windows

1. Extract the ZIP first. Keep the settings, sprites, sounds and music together in the same folder structure.
2. Open **Theme Packs** and choose **Import style**. The shortcuts are O on a keyboard and X on a controller.
3. Select **ThemeSettings.sfmb_theme** or **ThemeSettings.json** inside the style folder and confirm.
4. Restart and look in **Style & Theme**. For an original GameThemes folder named SMB, look for **My SMB**.

The game copies supported files to a new editable folder in ThemePacks. Existing names get a number.
Keep the original folder for backup. A style that references shared files still needs those files installed.
Loading settings successfully does not guarantee that every original effect or sprite is present.

How the game finds styles (looks like Super Mario Bros, Super Mario World, Super Mario Land...), and how to add a
community one. Code: `engine/assets/StyleCatalog.cpp`.

## Two kinds of style data

### Make an editable copy in the game

1. Open **Theme Packs → Styles**. Install a style and its required packs. Restart if prompted.
2. Select the installed style marked **Make copy** and confirm. This also works with a controller.
3. Look beside the original pack in `ThemePacks/My <pack ID>/`. Each additional copy gets a number.
4. Edit your loose files there. Keep sprite sheets aligned with their frame definitions. You can change
   the display name in `pack.json`. Keep the ID and style stable once you have saved levels that use it.
5. Restart the game and choose the copy in the editor's community styles.

The copy uses one style folder from the pack, preferring the main style and then the folder with the most files.
It keeps the source settings format, including binary `.sfmb_theme` files. Shared files need MarioCore installed.
Keep the original credits and only redistribute material you have permission to share.

### Style locations

**1. Official version data** — the game folders from the real releases. Each one is a "data folder" with
`Resources\GameThemes\<Style>\` inside (Demo 2.1, v7.8, v7.25, v5.22 / Classic 2019, and our own SM64 / SML1 / SML2Color
builds). They are listed in `data_folders.txt` next to the exe, newest first:

```
Data\Demo 2.1
Data\SML2Color
Data\SM64
Data\v7.25
Data\SML1
Data\v7.8
Data\Classic 2019
```

If the same style exists in several folders, the first (newest) folder wins for its settings, and every folder's
themes are still kept ("newest wins, keep every theme").

**2. Style packs** — one community-made style each, from outside the original releases. They live in
`Data\Styles\<PackId>\`. A pack folder is exactly one `GameThemes\<Style>` folder:

```
Data\Styles\SMBPlus\
    pack.json                 who made it, version, where it came from
    ThemeSettings.sfmb_theme  (or ThemeSettings.json) - the style's settings and theme list
    Sprite\   Sound\   BGM\   Soundfont\   (whatever the pack has)
```

## Which wins

1. Official styles are never replaced by a pack. If a pack's style name is already taken (by an official style or by
   another pack), the pack gets a **different name** instead: first the `name` from its `pack.json`
   (e.g. `SML2 (Up-To-Date)`), and if that is taken too, `<style> (<PackId>)`. Levels that say `SML2` keep using the
   official SML2.
2. A pack's own folder is its style: pictures, sounds and music are looked up there first. Anything the pack does not
   have falls back the same way every style does (its BaseTheme, then SMB's art, then the shared `Resources\Sprite`).
3. A style needn't have every theme. A level whose theme the pack lacks is drawn with the pack's first classic theme
   (`docs/style_fallbacks.md`); objects the pack has no art for are hidden in the editor (the Mario Maker rule).
4. Between packs there is no precedence: each is its own style, picked by its name in the editor's style list.

## How packs are found

At start the game looks for pack folders in:

- `Data\Styles` next to the data folders (the sibling of `Data\Demo 2.1`, ...) — **automatic**, nothing to configure;
- `Data\Styles` or `Styles` next to the exe;
- any folder you add to `data_folders.txt` that holds packs (a line like `Data\MorePacks`; it is recognised because it has
  no `Resources` folder, only pack folders). `data_folders.txt` itself works exactly as before.

A folder only counts as a pack when it contains a `ThemeSettings.sfmb_theme` or `ThemeSettings.json`. The folder name
(`PackId`) can be anything.

## `pack.json`

```json
{
  "id": "SMBPlus",                       // = the folder name
  "style": "SMBPlus",                    // name levels use in GameTheme; default: the folder name
  "name": "Super Mario Bros +",          // shown name; also the replacement name on a clash
  "author": "who made it (managers / contributors)",
  "version": "2026-11-27",
  "source": "where it was downloaded from",
  "description": "one or two sentences",
  "preview": "preview.png"               // optional picture inside the pack folder
}
```

Everything is optional except that the folder must hold ThemeSettings. Fill `author` from the pack's ThemeSettings
(`Manager`, `Contributors`) or its readme / `Credits.txt` — credit people properly.

## Adding a pack by hand

1. Download the pack (a zip with one folder: `BGM`, `Sound`, `Sprite`, `ThemeSettings.sfmb_theme`, ...).
2. Make `Data\Styles\<PackId>\` and put **the contents of that folder** in it (so `ThemeSettings...` sits directly
   inside `<PackId>`, not one level deeper).
3. Write `pack.json` next to it.
4. Start the game: the style shows up in the editor's style list under its name.

Treat a zip as data: never run anything inside it. A pack is only pictures, sounds and settings files.

## Never in git, never in a release

Packs are third-party art and music. They are **not committed** (`Data\` is outside the repository) and **not bundled**:
`tools/make_pack.py` and `tools/make_release.ps1` pack only the folders listed in `data_folders.txt`, and the shipped
`data_folders.txt` has no `Styles` line, so `Data\Styles` is left out of the one-file exe and every release zip. Keep
it that way: do not add a `Styles` line to the release `data_folders.txt`. (The one-file exe still *reads* a
`Styles` folder lying next to it, so players can add packs.)

## Packs installed on Anthony's PC (2026-11-29)

All in `Downloads\Multiverse Revival\Data\Styles\`, from `Documents\Mario Multiverse Archive\Themes\*.zip`.

| PackId | Style name in game | By |
|---|---|---|
| Construct SMW | Construct SMW | Toto (originally Cheeso, Baldihigh1975) + many credited in its Credits.txt |
| Creepers_NSMBU | Creepers_NSMBU | VCreeper08 + contributors |
| NSMBDS | NSMBDS | not stated |
| SMASSMB3 | SMASSMB3 | MemeBoi212 |
| SMB2AS | SMB2AS | not stated |
| SMBPlus | SMBPlus | wiktortheepicguy, Hype4 (the newer SMB+; the older `SMB+` zip is not installed) |
| SML2 Up-To-Date | Super Mario Land 2 | Mordschlag + HBTV, Mataistrm, A.J. Nitro, DyllByl |
| SML2DX | SML2DX | not stated |
| Sonic ig idk (DISABLED 2026-11-30, Anthony: "rough shape"; moved to Data\Styles.disabled, never shipped or listed) | Sonic ig idk | SEGA, Dolphman, Rattyboy |
| Super Mario Land v1.2 | Gameboy sml | Tolgahan |

Which of them render fully, and what is missing: see "Pack check" in `docs/style_packs_check.md`.

## Theming the screens (UI overrides)

A style or pack can ship its own UI art. Put these files in the style's `Sprite\` folder (an official style folder or a
pack folder). Anything missing falls back: the style, then its BaseTheme (only for HUD sheets, and only when it is the
same game), then the shared Multiverse art. Status words: **confirmed** = the original game does it, **ours** = added
for 1.0.

| File in `Sprite\` | What it themes | Status |
|---|---|---|
| `Hud.png` + `Hud.sprite` | The in-level HUD: digits, clock, coin, heads, reserve box, arrows, banners (GAME OVER, TIME UP, STAGE CLEAR, HURRY UP), HP pieces. Same frame numbers as the shared sheet (`docs/ui_assets.md`); a sheet with fewer frames borrows the missing ones from the shared sheet. | confirmed (the original loads a per-style Hud sheet) |
| `Hud<Suffix>.png` | A per-theme HUD picture. Name the suffix in the theme's `"HudSprite"` (for example `HudUnderground.png`); the sheet's `Hud.sprite` is shared. | confirmed (`HudSprite` is a Demo 2.1 theme key) |
| ThemeSettings `"HUDTextWidth"` | Pitch of HUD digits and letters in pixels (default 8; NSMB-style 9-10 px digits use 9-10). | confirmed key; the effect is inferred |
| `Hud@2x.png` (next to `Hud.png`) or ThemeSettings `"MvrHdUi"` | HD art: the HUD pictures are drawn from the @2x sheet at native resolution with smooth (linear) scaling, not pixel-doubled. `"MvrHdUi": true` / `false` overrides the automatic choice (HD when an @2x sheet exists). Pixel-art styles ship no @2x and stay crisp. | ours |
| ThemeSettings `"HUDHPSectionHeight"` | Height of one heart-row section in HP mode. | confirmed |
| ThemeSettings `"HideHUD"` | Hides the HUD (stage setting). | confirmed |
| `UIElement.png` + `UIElement.sprite` | The panels of the pause menu, its confirm box and the stage-clear screen (same 184 frames as the shared `UIElement.sprite`). Menus outside a level keep the shared look. | ours |
| `FontPP.sprite` (+ `Font.png`) | The font used on those same screens. Without it the shared font is used. | ours |

Not themed yet (listed so pack makers know): the stage intro card, the cursor, per-style sounds for the menus, and the
HUD arrangement itself. The original draws **one** HUD layout for every style, only its art differs. Our "Per game"
arrangement (Options > Display > HUD style) is chosen by the style's name in `game/ui/StyleHud.cpp`, not by a pack setting
(`docs/hud_by_style.md`).

A pack that only ships a `Hud.sprite` gets the real-game arrangement of the game it is named after if the style name
matches one of ours, otherwise the original Multiverse arrangement.

## Theme Gallery downloads (later — stub / plan)

Not built yet; it needs server endpoints and Anthony's OK before anything is deployed. Plan:

1. **Server**: `GET /api/styles` lists packs `{id, name, author, version, size, sha256, preview url}` and
   `GET /api/styles/<id>/<version>.zip` downloads one. Packs are uploaded by their authors (with their permission) and
   reviewed; nothing from Nintendo or neoarc's own files is ever hosted by us.
2. **Game**: the Theme Gallery screen (RELEASE_1_0 D8) lists them with preview and credit; "Download" saves the zip to
   the user data folder (`vfs::userDir()\Styles\`), checks the sha256, unpacks only `.png .sprite .ogg .mp3 .wav .sf2
   .sfmb_theme .json .txt` entries (no executables, no `..` paths, size cap), then rescans styles — no restart.
3. A pack can be removed from the gallery screen (deletes its folder); the level browser shows a lock when a level's
   style pack is missing and offers the download.

`StyleCatalog::addPackDir` / `setDataDirs` already rescan, so the game side is only the screen and the downloader.
