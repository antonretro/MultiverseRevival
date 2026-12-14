# Beta 7: modular themes (plan)

Status: **draft for Anthony's review** (2026-12-14). Step 1 of the code (pack manifest + ThemePacks scan) is in
`game/packs/ThemePack.{h,cpp}` with `tests/theme_pack_test.cpp`.

Beta 7 is the last beta. Its one goal: the base game ships with **no Nintendo-derived files at all**. It contains only the
original **Candy** look (the default and the showcase) and **Stickman**. Every Mario style is its own add-on **theme pack**.
Packs download in game from Google Drive / antonretro.com, or you drop them into a `ThemePacks` folder by hand, like a
Minecraft resource pack.

Sizes below come from Anthony's play copy (`Downloads\Multiverse Revival`) on 2026-12-14. The scripts are in the notes
folder (`measure.py`, `packsizes.py`, `dupes.py`). "MB" = 10^6 bytes.

---

## 0. The blocker found while measuring: Candy is not Nintendo-free yet

`Data\Styles\Candy` (YH2014_FR's Demo 2.1 community pack, 60 MB) was compared byte for byte with `Data\Demo 2.1\Resources`:

| Candy folder | Files | MB | Byte-identical to Demo 2.1 |
|---|---|---|---|
| BGM | 62 | 18.5 | **all 62** (the Mario songs) |
| Sound | 136 | 12.3 | **all 136** (Mario sound effects) |
| Soundfont | 1 | 28.9 | **yes** (`default.SF2`, Demo 2.1's) |
| Sprite | 329 | 3.4 | **292**: players (Mario/Luigi), enemies, items, HUD, effects, fonts |

Only **37 sprite files are Candy's own art**: tiles (Overworld, Underground, Castle, Desert, Forest, Snow, Sky), the
Layer* backgrounds, MapObject*, the Enemy*/Item* sheets per theme, DesignPalette and ThemeIcon.

Stickman (`data/ours`, in git) is original. But its music is `.bgm` files that need a soundfont, and the only soundfont
today is Demo 2.1's. The engine's last fallback for any missing picture is also Demo 2.1's shared `Resources\Sprite`,
which is SMB art.

So before the base game can be "Candy, no Mario", it needs **original replacements** for:

1. **The player.** A Candy hero (and Luigi / Toad slots), or Stickman as Candy's player. *Anthony decides.* Per the
   character-roster rule, never make Toad or Peach from Mario art.
2. **Sound effects** (~136 names the engine plays): a free set (CC0 / own), mapped by name.
3. **Music**: a few original Candy tracks, or a free GM soundfont so the `.bgm` / MIDI songs play. **GeneralUser GS**
   (free to redistribute, ~30 MB) or a small CC0 SF2 (~1-5 MB). *Anthony picks.*
4. **Shared UI / HUD / effects / items / enemies** that Candy borrows from Demo 2.1: Candy-styled sheets, or our own
   kit art. Ours already has Hud, Font, UIElement and Costumes, so this is mostly enemies, items and effects.
5. **Engine fallbacks**: the last fallback must become `Ours` (neutral art), not Demo 2.1's `Resources\Sprite`, in
   `StyleCatalog::familyDirs`, `TextureCache` and the sound and music libraries. A missing picture then shows our own
   placeholder, never SMB art.

This is the biggest piece of Beta 7. It is art and audio work, not engine work, so it should start **first**, in
parallel
with the code steps below. Credit YH2014_FR for Candy's tiles (per the bundled-fan-themes rule, the authors OK'd
shipping).

---

## 1. Pack format and manifest

A theme pack is **one file**, `<id>.pak`. It uses the existing MVRPACK1 format (`tools/make_pack.py`, `engine/platform/Vfs.cpp`),
so the 3DS, Wii and Wii U keep their one-file, index-in-RAM rule (CLAUDE.md #1). The paths inside are relative to the
game folder, exactly like today's `MultiverseRevival.Wonder.pak`, so mounting a pack lays its folders over the base data
with no new loader:

```
SMB3.pak
  ThemePacks/SMB3/pack.json                       the manifest (unique folder per pack: never collides when mounted)
  ThemePacks/SMB3/icon.png                        optional; generated when missing (section 6)
  Data/v7.8/Resources/GameThemes/SMB3/...         the style's real folders, as in the full install
  Data/Classic 2019/Resources/GameThemes/SMB3/...
  Data/Styles/SMB3 DEMO2/...                      its Demo 2.1 twin, E add-on, Peach sprites (MylesWS)...
```

An **unpacked folder** pack (`ThemePacks/<folder>/pack.json` plus the same `Data/...` tree) works too, for modders and
dev builds. An **old community pack** (a `Data\Styles` folder with `ThemeSettings`, with or without the old pack.json)
dropped into ThemePacks is listed as kind `legacy` and handed to `StyleCatalog::addPackDir`, so every pack already on
Discord keeps working.

### pack.json (format 1)

```json
{
  "format": 1,
  "id": "SMB3",                          // [A-Za-z0-9 ._+-], 1-48 chars; = the ThemePacks/<id> folder inside the pak
  "kind": "style",                       // style | core | music | language
  "name": "Super Mario Bros. 3",
  "version": "1.0",                      // the pack's own version
  "gameVersion": "1.0 Beta 7",           // oldest game that can use it (update::compareVersions)
  "styles": ["SMB3"],                    // style ids it adds (the GameTheme name levels store)
  "requires": ["MarioCore"],             // packs it needs
  "features": ["PhysicsMode", "Endings"],// engine features it switches on (data only, see below)
  "size": 81234567,                      // informational; packs.json is the source of truth
  "icon": "icon.png",
  "credits": ["neoarc", {"name": "MylesWS", "role": "Peach sprites"}],
  "description": "Grass Land to Dark Land."
}
```

**Features = data only, never code.** A pack's settings switch on features that are compiled into the engine on every
platform: physics mode, power-up rules, characters, abilities, HUD, endings, HD UI and so on. The list is
`packs::knownFeatures()`. There are no scripts or DLLs in packs. A pack that asks for a feature this build lacks (for
example Super Paper Mario's `Flip`) shows **"Needs a newer version of the game (Flip)"** and is not mounted. It is never
"run anyway". A newer `format` or `gameVersion` gets the same message.

Statuses (shown on the Theme Packs screen): `ok`, `needs-newer-game`, `missing-requirement`, `duplicate` (the same id
installed twice: the higher version wins), `broken` (bad JSON, a truncated download, no manifest). This is all done in step 1.

---

## 2. packs.json on the server

One small file lists every downloadable pack. The game fetches it with the existing `net::httpRequest` (WinHTTP, Android
JNI, 3DS httpc, Wii U NSSL) on a worker thread, with the same allow-list and fail-silently rules as the update check
(`game/update/UpdateCheck`). Hosted at `https://antonretro.com/mvr/packs.json`, with a mirror copy on Drive.

```json
{
  "format": 1,
  "updated": "2026-12-20",
  "packs": [
    {
      "id": "SMB3", "kind": "style", "name": "Super Mario Bros. 3", "version": "1.0", "gameVersion": "1.0 Beta 7",
      "requires": ["MarioCore"], "styles": ["SMB3"],
      "size": 81234567, "sha256": "…64 hex…",
      "icon": "https://antonretro.com/mvr/packs/SMB3.png",
      "urls": ["https://antonretro.com/mvr/packs/SMB3.pak",
               "https://drive.usercontent.google.com/download?id=…&export=download&confirm=t"],
      "platforms": {"3ds": {"size": 50123456, "sha256": "…", "urls": ["…/3ds/SMB3.pak"]}},
      "credits": ["neoarc"], "description": "…"
    }
  ]
}
```

- **urls** are tried in order: antonretro.com first (when the pack fits his hosting), then Drive. Big packs (NSMBWii,
  Creepers_NSMBU) are on Drive only. Drive's direct link needs `confirm=t` for files over ~100 MB. The downloader
  follows redirects and checks `Content-Length`. Drive's download host `drive.usercontent.google.com` is **not** on
  the update allow list today (`kHosts` in `UpdateCheck.cpp` has `drive.google.com`, and only subdomains of a listed host
  pass): it gets added, in the game and in `server/mvr_server/version.py`.
- **platforms** gives a smaller per-console build where the data differs. The 3DS / Wii packs are shrunk by
  `make_3ds_data.py` (no @2x files, big layers halved). PC, Android and Wii U share one file.
- `tools/make_theme_packs.py` (step 3) writes every `.pak`, its icon and `packs.json` from the play copy, with the sizes
  and sha256 filled in. Anthony uploads the folder. The game never needs a server of ours.

---

## 3. The per-style split (measured)

Every picker entry becomes one pack holding all its copies: the style folder from Demo 2.1, v7.25, v7.8 and
Classic 2019, its E add-on, its `<Style> DEMO2` twin pack, and folded fan copies (`SML2 Up-To-Date`, `SMM`). Duplicate
bytes are stored once. That way the pack draws exactly as the full install does today (StyleCatalog's "newest wins,
keep every theme" still runs over the same folders). The v3 copies are hidden, so they are dropped.

**MarioCore** is the shared pack every Mario style needs. It holds SMB plus everything outside `GameThemes` in each data
folder: Demo 2.1's Sprite (SMB art), Sound, BGM and Soundfont, v7.8's BGM and Sound, the Maps, and so on. Without it, 30+
packs would each carry 60+ MB of the same files.

| Pack | Kind | pak~ MB | Files | Hosting |
|---|---|---|---|---|
| Creepers_NSMBU | fan pack | 1055.9 | 923 | Drive only |
| NSMBW | fan pack | 276.4 | 795 | Drive only |
| NSMBUNext | fan pack | 239.3 | 903 | Drive only |
| Construct SMW | fan pack | 238.5 | 1335 | Drive only |
| NSMBWii | official style | 233.0 | 1767 | Drive only |
| Music library | music | 232.7 | 337 | Drive only |
| NSMBU | official style | 159.0 | 1599 | antonretro.com + Drive |
| Canvas | fan pack | 152.9 | 1319 | antonretro.com + Drive |
| MarioArcade | official style | 122.3 | 1347 | antonretro.com + Drive |
| Wonder | official style | 106.0 | 282 | antonretro.com + Drive |
| MarioCore(SMB + shared) | core | 98.1 | 2639 | antonretro.com + Drive |
| NSMB | official style | 96.3 | 1937 | antonretro.com + Drive |
| SMO | official style | 85.1 | 1428 | antonretro.com + Drive |
| SMW | official style | 74.0 | 1891 | antonretro.com + Drive |
| SML2 | official style | 72.6 | 1483 | antonretro.com + Drive |
| Super Mario Land v1.2 | fan pack | 71.7 | 905 | antonretro.com + Drive |
| SMBS | official style | 66.9 | 1353 | antonretro.com + Drive |
| NSMB DS | fan pack | 66.9 | 629 | antonretro.com + Drive |
| SMBPlus | fan pack | 65.0 | 583 | antonretro.com + Drive |
| SMASSMB3 | fan pack | 64.3 | 601 | antonretro.com + Drive |
| SMAS | official style | 64.0 | 1612 | antonretro.com + Drive |
| SMB2AS | fan pack | 60.3 | 606 | antonretro.com + Drive |
| SMB2 | official style | 58.9 | 1378 | antonretro.com + Drive |
| SMEW | official style | 57.6 | 1009 | antonretro.com + Drive |
| YoshiIsland | official style | 56.3 | 1311 | antonretro.com + Drive |
| DELTARUNE | fan pack | 56.1 | 403 | antonretro.com + Drive |
| SMWVanilla | fan pack | 54.8 | 663 | antonretro.com + Drive |
| SMB1 Reimagined | fan pack | 54.7 | 571 | antonretro.com + Drive |
| SMB Expanded Themes | fan pack | 54.7 | 551 | antonretro.com + Drive |
| SMB3 | official style | 54.6 | 1497 | antonretro.com + Drive |
| MegaSMM | official style | 54.6 | 786 | antonretro.com + Drive |
| SMBLL | official style | 54.5 | 603 | antonretro.com + Drive |
| City | official style | 53.9 | 679 | antonretro.com + Drive |
| Candy (fan pack today: becomes BASE after section 0; only ~1 MB is its own art) | fan pack | 53.5 | 530 | base game |
| SML2DX | fan pack | 52.4 | 488 | antonretro.com + Drive |
| NSMBR | official style | 44.7 | 1053 | antonretro.com + Drive |
| SMA4 | official style | 42.8 | 1194 | antonretro.com + Drive |
| MarioInKA | official style | 41.8 | 1344 | antonretro.com + Drive |
| CandyArcade | official style | 35.7 | 776 | antonretro.com + Drive |
| WL2 | official style | 33.8 | 606 | antonretro.com + Drive |
| WarioLand | official style | 33.5 | 889 | antonretro.com + Drive |
| SM64 | official style | 27.9 | 298 | antonretro.com + Drive |
| SML1 | official style | 13.7 | 116 | antonretro.com + Drive |
| ASMB | official style | 0.6 | 48 | antonretro.com + Drive |
| SML2Color | official style | 0.4 | 95 | antonretro.com + Drive |
| **All packs** | | **4693** | | (raw unique 5123 MB) |

Notes:
- `pak~` = the bytes in the .pak: pictures and ogg stored, wav/sf2/json zlib'd, identical files stored once. A download
  is that size. Zipping won't shrink it further, since it is mostly PNG/OGG.
- Packs over 200 MB (Creepers_NSMBU at 1.06 GB, NSMBW, NSMBUNext, Construct SMW, NSMBWii, the Music library) are Drive-only. Everything official + fan + music is ~4.7 GB; MarioCore + the official styles (incl. Wonder, SM64) alone are ~1.84 GB. Every pack gets its own 3DS / Wii build (shrunk, and packs that
  can't fit the Wii's ~88 MB are marked `platforms.wii: null`, hidden there).
- The Music library (`Music\`) becomes its own optional `music` pack. Languages with big fonts (Noto CJK, 39 MB) become
  `language` packs (section 4).
- Anthony's later packs (SMW Vanilla by the SFMB Restored team: its own pack; Peach sprites inside SMB2 / SMB3) slot in
  as rows; the table is regenerated by `packsizes.py`.

---

## 4. The base game

**Contents**: the exe, `Ours` (Stickman, fonts for Latin / Cyrillic / Greek, icons, the UI kit art, Tutorial, WorldMap,
lang files, changelog), **Candy** (its 37 own tiles and backgrounds plus the replacement art and audio from section 0), a
small free soundfont, the free SFX set, and a `data_folders.txt` that lists every data folder. Missing folders are
already skipped quietly (`LaunchArgs.cpp`), so a pack that adds `Data/v7.8/...` just appears. Nothing from Demo 2.1,
v7.x, 2019 or the community packs.

Estimated size (Candy's replacement audio is a guess: ~10 MB):

| Platform | Code | Data | Base download |
|---|---|---|---|
| Windows | exe ~19 MB (measured, today's play exe) | Ours ~14 MB (no Noto CJK) + Candy ~1 MB + audio ~10 MB | **~45 MB** (zip ~35 MB) |
| Android (phone, both ABIs) | ~2 x 10 MB .so (guess) | same pak | **~45 MB APK** |
| Android TV box (v7a only) | ~10 MB .so | same pak, @2x dropped | **~30-35 MB APK** (section 9) |
| Wii U | rpx/wuhb ~15 MB (guess) | same pak | **~40 MB** |
| 3DS | 3dsx/cia ~8 MB (guess) | shrunk pak ~12 MB | **~20 MB** (was 1.7 GB for Beta 3) |
| Wii | boot.dol ~8 MB (guess) | shrunk pak ~12 MB | **~20 MB** |

Language packs: Japanese, Chinese and Korean need Noto CJK (39 MB). That becomes a `language` pack, offered
automatically when one of those languages is picked. Everything else stays in the base.

---

## 5. Download and install flow

One downloader for all platforms (`game/packs/PackDownloader`, step 4). It runs on a worker thread through `net::httpRequest`,
with a new ranged / streamed variant: `httpDownload(url, file, fromByte, progress)`. Per platform that is WinHTTP, Android
HttpURLConnection, 3DS httpc and Wii U NSSL. The Wii has no TLS (plain-HTTP sockets only), so it gets an http mirror
or manual install (below).

1. **Get packs.json** (cached in `userDir()/ThemePacks/packs.json`, so the list shows offline with the last data).
2. **Pick**: one pack, or **Download all** (in order: MarioCore first, then whatever `requires` needs, then the rest
   smallest-first so something is playable fast).
3. **Space check** before starting: free space ≥ size × 1.1. This uses `GetDiskFreeSpaceEx`, `statvfs`, and the 3DS/Wii U
   FS calls. Not enough space shows a friendly message with the number.
4. **Download** to `ThemePacks/<id>.pak.part`, with a small `<id>.pak.part.json` holding the url, sha256, size and bytes
   done.
   - **Resume**: on restart, or a retry after a dropped connection, it sends `Range: bytes=<done>-`. A `206` appends; a
     `200` (the server ignored Range, as Drive sometimes does) starts over. A different sha256 in packs.json (the pack was
     updated) drops the .part.
   - It retries 3 times with back-off and then tries the next url.
   - Progress: bytes / size, a speed figure and time left, drawn by the kit's progress bar. It can be cancelled any time
     (the .part stays for resume).
5. **Verify**: sha256 of the whole file, streamed in 1 MB chunks (a small built-in SHA-256, no new library). It also
   checks the pak footer and index (`packs::pakEntries`) and that its manifest id matches. A failure deletes the .part and
   shows "Download damaged, try again".
6. **Install**: rename `.part` → `<id>.pak` (atomic on the same folder), then rescan. Mounting is **at next start**
   (Vfs mounts only on the boot thread before loaders start; see `Vfs.h`). The screen says **"Installed: restart to
   use"** with a Restart button (`engine/platform/Relaunch` on PC and Android). The consoles show "Restart the game".
   *A live mount without restart is a later nice-to-have: it needs the texture cache, StyleCatalog and sound library
   reloaded.*
7. **Update**: packs.json has a newer `version` → the pack shows **Update**. It is the same flow; the old pak is
   replaced only after the new one verifies.
8. **Remove**: deletes the .pak after a Yes/No confirm (it's the player's own downloaded file, and it can be fetched
   again). Takes effect on restart.

**Where ThemePacks lives**

| Platform | Folder | Open folder button |
|---|---|---|
| Windows | `<exe folder>\ThemePacks` (or `%APPDATA%\MultiverseRevival\ThemePacks` when the exe folder is read-only, same rule as `userDir()`) | yes (Explorer) |
| Android | `getExternalFilesDir()/ThemePacks` (`Android/data/<pkg>/files/ThemePacks`: reachable over USB / file managers on Android 7-10, no storage permission) | shows the path; "Import pack" uses the SAF file picker |
| 3DS | `sdmc:/3ds/MultiverseRevival/ThemePacks/` | shows the path |
| Wii U | `sd:/wiiu/apps/multiverse/ThemePacks/` | shows the path |
| Wii | `sd:/apps/MultiverseRevival/ThemePacks/` | shows the path |

**Mounting** (step 3): `vfs::mountSelf()` gains `mountThemePacks(dir, base)`. It runs `packs::scan`, then mounts every
`usable()` pak over the base in dependency order (core before style), by name, and hands legacy folders to StyleCatalog.
This replaces the hard-coded `addonNames()` list (`Wonder` becomes just another pack, and the old
`MultiverseRevival.Wonder.pak` next to the exe stays mounted for one beta as migration). Each mounted pak costs only its
index in RAM (~50-150 bytes per file: a 1,000-file style is ~100 KB).

**Wii**: no https. Two options, *Anthony decides*: (a) a plain-http mirror on antonretro.com for the Wii only
(checksummed, so tampering is caught), or (b) Wii = manual install only (copy packs to the SD card). Recommendation:
**(b) for Beta 7**, (a) later if wanted.

---

## 6. The in-game Theme Packs screen

On every platform it's under **Options → Theme Packs**, and also reachable from the style picker ("Get more styles…").
It is built from the existing kit (`engine/ui/Kit`, pill buttons, area colours, one shared Back, per the approved menu
design pass). Every action is a real button; keys and pad buttons show only as badges (the no-key-only rule).

```
┌ Theme Packs ─────────────────────────────────────────────────────┐
│ [ Available (24) ]  [ Installed (6) ]           [Download all 2.1 GB]│
│ ┌────┐ Super Mario Bros. 3          81 MB   [ Download ]          │
│ │icon│ neoarc · needs MarioCore                                   │
│ └────┘                                                            │
│ ┌────┐ Super Mario World           100 MB   [ ▓▓▓▓░░ 62% ✕ ]      │
│ ┌────┐ Super Paper Mario            40 MB   Needs a newer game    │
│                                                                   │
│ [Open folder]  [Refresh]                         (B) Back         │
└───────────────────────────────────────────────────────────────────┘
```

- **Two tabs**: *Available to download* (packs.json minus installed) and *Installed* (`packs::scan`: status, size,
  version, Update / Remove, credits). A selected row shows a bigger icon, the description and the full credits.
- **Icons**: a 64×64 mini scene per pack (Anthony's design): the pack's sky colour (ThemeSettings ColorSky), a row of its
  ground tiles, its default player's idle frame and a ? block. `tools/make_pack_icons.py` builds them from each pack's
  real sprites, so fan packs get one too; a pack's own `icon.png` overrides it. In packs.json they are separate small PNGs,
  so the Available list shows icons before anything is downloaded.
- **Remote / controller first** (the MXQ box): the D-pad moves through rows and buttons, Left/Right switch tabs, A acts,
  B goes back, X downloads all, Y opens a pack's details. Focus is always visible (kit focus ring). Rows are 48 px at 720p,
  readable from the sofa. It also works by touch and mouse. Long operations never block input: Back during a download
  asks "Keep downloading in the background?".
- **Offline**: Available shows the cached list with "Offline: showing the last list", and Installed always works.
- **Manual install hint** at the bottom of Installed: "Drop a .pak (or a pack folder) into ThemePacks and press
  Refresh." On consoles the path is shown.

---

## 7. A level needs a missing pack

Today a level naming a style that isn't installed is drawn with the nearest built-in style (`StyleCatalog::missing` /
`canonical`). Beta 7 keeps that fallback and adds a prompt.

- **Opening a level** (Levels hub, online, Adventure) whose `GameTheme` is not installed: packs.json maps style →
  pack (`styles`). The prompt reads *"This level uses Super Mario World. Download it (100 MB)?"* with **[Download &
  play] [Play in Candy] [Cancel]**. "Play in Candy" uses the existing fallback; the level file keeps its own style name.
- **Online levels** (the auto-download-style-packs idea): the same prompt, plus a "Always download needed packs"
  option (off by default, Wi-Fi only on Android).
- **Editor**: missing styles are listed in the style picker under *Not installed* with a download badge, never hidden.
- **Offline / unknown style**: "This level uses <name>, which isn't installed." Then it plays in the fallback.

---

## 8. Migrating from Beta 6.5 (full-data installs)

Beta 6.5 players have a full `Data\` (Demo 2.1, v7.x, 2019, Styles) next to the exe.

- **Nothing is deleted.** Beta 7 still reads every folder `data_folders.txt` lists, and still reads `Data\Styles`. A
  6.5 install updated with the Beta 7 exe plays exactly as before, every style included.
- In the Theme Packs screen those styles show as **"Installed (from your old full install)"**. The scan builds that from
  data_folders.txt plus the packs.json `styles` map. They can't be removed from the screen, but there's a hint: "You can
  switch to packs to save space."
- **Optional "Convert to packs"** button (PC / Android): it builds `.pak`s from the old folders with the same packer
  (the sha256s match packs.json when the data is the same), then offers to delete the old `Data` folders. That's a
  confirmed, permanent delete, with the MB freed shown first. *Later step; not needed for Beta 7 to ship.*
- `MultiverseRevival.Wonder.pak` next to the exe keeps mounting (Beta 5 add-on) until 1.0. New downloads go to ThemePacks.
- Saves, MyLevels, config and profiles are untouched: they live in `userDir()`, never in Data.
- CLAUDE.md rule 3 ("releases include live play data") and the bundled-fan-themes rule end with Beta 7.
  `make_release.ps1` gets `-Base` (base-only zips) and the full-data path stays for 6.5 hot-fixes only. **CLAUDE.md gets
  updated in the same change that switches the release script**, not before.

---

## 9. Anthony's Android TV box (the RAM floor)

MXQ Pro: **armeabi-v7a (32-bit), Android 7.1.2 (API 25), OpenGL ES 2.0, 1 GB RAM with little free, 720p or lower,
Xbox-style pad, launched from AntonOS → Games → Ports.**

- **APK**: a `-TV` build of `tools/build_android.ps1` with only `armeabi-v7a`, the base pak, and @2x pictures dropped (as
  `make_3ds_data.py` does). Estimate **~30-35 MB**. `minSdk` is 21 today (`platform/android/app/build.gradle`), fine for
  API 25; it must stay ≤ 25. The phone APK keeps both ABIs (the v7a rule in memory: never drop 32-bit).
- **RAM budget** (target ≤ ~250 MB resident on the box): the base game with Candy is far lighter than today's full data.
  Each pack mounted costs only its index (~100 KB). Textures load per level through the existing cache. Rules to check
  on the box: render at 720p (or 540p) with the existing scale, the texture cache capped (a new "low memory" cap from
  `ActivityManager.getMemoryClass()`; a 1 GB device usually reports 96-128 MB heap but native allocations count against
  the process), and the music decoded streaming, not whole. Wonder's live 3D backgrounds use the 2D fallback on GLES 2.0.
- **Downloads on the box**: packs go to `Android/data/<pkg>/files/ThemePacks` (no permission prompt on 7.1). The
  downloader streams to disk in 256 KB chunks, so a 300 MB pack never sits in RAM; sha256 runs on the same chunks.
- **Controls**: the Theme Packs screen is fully D-pad + A/B (section 6). The TV remote's OK = A and Back = B. That gets
  tested on the box itself.
- **Proof before calling it done**: install over ADB (android-tv-box skill), launch from AntonOS → Games → Ports, download
  MarioCore + SMB3 on the box, play a level, `dumpsys meminfo` numbers and screenshots. Remind Anthony once Beta 7 is
  ready.
- **AntonOS Ports catalog** (later): the game is a good fit for a downloadable Ports entry. It needs a stable APK URL,
  the version from `version.json`, an icon and the size. The same `packs.json` idea could even list theme packs there.
  Nothing in this plan blocks it.

---

## 10. Steps (each small and testable)

| # | Step | Proof |
|---|---|---|
| 1 | **Pack manifest + ThemePacks scan** (`game/packs/ThemePack`), tests | `mvr_theme_pack_tests` *(written, syntax-checked; runs at its build slot)* |
| 2 | Candy clean-up audit tool: lists every base file with no free/own source (hash vs Demo 2.1 / v7.x / 2019) | report = 0 rows before release |
| 3 | `make_theme_packs.py` (per-style paks + icons + packs.json) + `mountThemePacks` in Vfs (replaces addonNames) | vfs test: base + 2 paks mount, StyleCatalog lists them; a snapshot of an SMB3 level from a pak |
| 4 | Downloader: streamed/ranged `httpDownload`, .part + resume, sha256, space check | test against a local http server: cut mid-way, resume, bad hash |
| 5 | Theme Packs screen (two tabs, icons, D-pad) | shots at 720p + 400×240, pad-only walkthrough |
| 6 | Missing-pack prompt (levels, online, editor picker) | test + shot |
| 7 | Base release in `make_release.ps1 -Base` for all platforms; CLAUDE.md rule 3 updated | zip sizes vs section 4 |
| 8 | Android TV build + box test | meminfo + photos from the box |
| — | Candy replacement art / audio (section 0) | runs alongside 2-8, Anthony's picks first |

## Decisions for Anthony

1. **Candy's player**: a new Candy hero, or Stickman as Candy's player?
2. **Base music**: a free soundfont (GeneralUser GS ~30 MB, or a small CC0 one) for the `.bgm` songs, or a few original
   Candy tracks as ogg?
3. **Wii downloads**: manual install only for Beta 7 (recommended), or a plain-http mirror?
4. **MarioCore** as one shared pack every Mario style needs (recommended: without it each of ~30 Mario packs carries its own ~98 MB copy, ~3 GB of repeats), or self-contained
   packs?
