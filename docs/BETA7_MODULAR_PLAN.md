# Beta 7: modular themes (plan)

Status: **draft for Anthony's review** (2026-12-14). Step 1 of the code (pack manifest + ThemePacks scan) is in
`game/packs/ThemePack.{h,cpp}` with `tests/theme_pack_test.cpp`.

Beta 7 is the last beta. Its one goal: the base game ships with **no Nintendo-derived files at all**. It contains only the
**CandyArcade** look (Gato's blue cat in a purple world: the default and the look we push) and **Stickman** (a side extra). Every Mario style is its own add-on **theme pack**.
Packs download in game from Google Drive / antonretro.com, or you drop them into a `ThemePacks` folder by hand, like a
Minecraft resource pack.

Sizes below come from Anthony's play copy (`Downloads\Multiverse Revival`) on 2026-12-14. The scripts are in the notes
folder (`measure.py`, `packsizes.py`, `dupes.py`). "MB" = 10^6 bytes.

---

## 0. The default look: CandyArcade (decided Dec 14)

**Anthony, Dec 14: CandyArcade is the default and the main look we push. Stickman is an extra on the side.** (When he
said "Candy" he meant CandyArcade.)

### CandyArcade: the blue cat with purple tiles

CandyArcade is the style **by Gato** (ThemeSettings `Manager`). It shipped in v7.8, v7.25 and the 2019 game
(`GameThemes\CandyArcade`), and YH2014_FR made a Demo 2.1 port (`CandyArcade DEMO2`). It is almost all its own files:

| Copy | Its own files | Same as a Mario style |
|---|---|---|
| v7.8 | 179 sprites (blue cat player, purple tiles), 10 songs, 7 sounds: 6.6 MB | 4 small sprites |
| v7.25 | the same set, smaller ogg files | - |
| Classic 2019 | 179 sprites, loop files only (no songs): 1.2 MB | 4 small sprites |
| Demo 2.1 port | 133 sprites, 10 songs, 7 sounds: 6.3 MB | Demo 2.1's soundfont (28.9 MB) + 3 sprites |

- **9 themes**: Overworld (the default), Underground, Underwater, Castle, Ship, Snow, Factory, Outskirts of the Castle,
  and Waterfall (which reuses the Snow song).
- **Players**: `SupportedCharacters = Mario,Costume`. The cat takes the Mario slot; there is no Luigi / Toad of its own.

**Its music**: yes, every theme has its own song, as `.ogg` (the `.bgm` files beside them are only loop points). That's
9 theme songs plus Game Over. No soundfont is needed, because nothing in it is MIDI. Where the songs originally came from
can't be told from the files: *ask Gato / check the credits before release*.

### What CandyArcade still borrows from the Mario files

When a file is missing, the game falls back to the shared `Resources` folders, which are Nintendo-derived. For
CandyArcade that means:

1. **Sound effects**: it has 7 of its own (Coin, Jump big/small, Die, Pressed, Throw fireball, Bowser fire). The other
   ~129 names come from the Mario sounds. Fix: a free set (CC0 / own), mapped by name.
2. **Jingles and menu music** it has no song for: Starman, P-Switch, Level Complete, Castle Complete, Death, Hurry Up,
   Hit Goal, plus the title / stage list / character select / credits music. Fix: a handful of short original or CC0
   tracks.
3. **Objects and enemies it didn't redraw** (it has its own Enemy*/Item* sheets for its themes; anything else falls back
   to SMB art). The audit tool in step 2 lists exactly which pictures.
4. **Engine fallbacks**: the last fallback must become `Ours` (neutral art and sounds), not Demo 2.1's `Resources`, in
   `StyleCatalog::familyDirs`, `TextureCache` and the sound and music libraries. A missing file then shows our own
   placeholder, never Mario.

**Stickman** (`data/ours`, in git) is the only look that is 100% ours. It's the side extra. Its `.bgm` songs need a
soundfont: a small free one (CC0, ~1-5 MB) or GeneralUser GS (~30 MB, free to redistribute).

### Not the base: the "Candy" fan pack (YH2014_FR)

`Data\Styles\Candy` was compared byte for byte with `Data\Demo 2.1\Resources`. It's really "SMB with new tiles for
7 themes":

| Candy folder | Files | MB | Byte-identical to Demo 2.1 |
|---|---|---|---|
| BGM | 62 | 18.5 | **all 62** (the Mario songs) |
| Sound | 136 | 12.3 | **all 136** (Mario sound effects) |
| Soundfont | 1 | 28.9 | **yes** (`default.SF2`) |
| Sprite | 329 | 3.4 | **292**: Mario/Luigi/Toad/Peach (all forms), 4 Yoshis, Bob-omb, Boom Boom, Chargin' Chuck, HUD, font, effects, and the tiles of every theme it didn't redraw |

Only 37 sprite files (0.4 MB) are its own. It stays a normal downloadable fan pack (with MarioCore), credited to
YH2014_FR.

This clean-up is art and audio work, not engine work, so it starts **first**, alongside the code steps below. Credit
Gato for CandyArcade (fan authors OK'd shipping, per the bundled-fan-themes rule).

---

## 1. Pack format and manifest

A theme pack is **one file**, `<id>.mvrpack` (its own file type, section 1b; `.pak` also works). It uses the existing MVRPACK1 format (`tools/make_pack.py`, `engine/platform/Vfs.cpp`),
so the 3DS, Wii and Wii U keep their one-file, index-in-RAM rule (CLAUDE.md #1). The paths inside are relative to the
game folder, exactly like today's `MultiverseRevival.Wonder.pak`, so mounting a pack lays its folders over the base data
with no new loader:

```
SMB3.mvrpack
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

## 1b. Importing any theme pack (Anthony, Dec 14: "everything should be importable")

### Its own file type: `.mvrpack`

An installed pack is one file with its own extension, **`.mvrpack`**. The bytes are the same as a `.pak` (MVRPACK1), and
`.pak` is still read. Why a separate file type:

- **Windows**: double-clicking a `.mvrpack` opens the game's import screen. The association is per user (HKCU, no admin),
  set by an **"Open .mvrpack files with Multiverse Revival"** button in Options. The game never registers it silently.
- **Android**: "Open with Multiverse Revival" from Downloads, Files or Discord (intent filter for `.mvrpack` and `.zip`).
- **Sharing**: one file you can post on Discord or Drive, recognisable at a glance, and a stray `MultiverseRevival.pak`
  never gets mistaken for a theme.

### What can be imported (every format in Anthony's archive and the original games)

All 11 theme zips in `Documents\Mario Multiverse Archive\Themes` (checked 2026-12-14) share one shape: a `.zip` with
**one folder** that holds `ThemeSettings.sfmb_theme`, `Sprite\`, `Sound\`, `BGM\` and usually a `.sf2`. That is the
`Resources\GameThemes\<Style>` folder of Demo 2.1, v7.8 and the 2019 game. The table below is everything the importer takes:

| What you have | Where it comes from | What import does |
|---|---|---|
| **Community theme zip** (`SMBPlus.zip` → `SMBPlus/ThemeSettings.sfmb_theme`) | Discord, Demo 2.1 / 7.x era (all 11 in the archive) | turns it into `<id>.mvrpack` (below) |
| The same, **unzipped folder** | someone extracted it | works as-is in ThemePacks (shown as *legacy*); "Convert" makes a .mvrpack |
| `ThemeSettings.json` instead of `.sfmb_theme` | Demo 2.1 packs | same as above |
| A zip with **extra nesting** or **several themes** | e.g. `Construct SMW/Cool Stuff To Read/...` | every folder with a ThemeSettings becomes its own pack |
| A **whole Mario Multiverse install** (`Resources\GameThemes\*` inside: Demo 2.1, v7.8, v7.25, v5.22/2019) | an old game folder or its zip | **"Import from an old Mario Multiverse"**: one pack per style plus MarioCore, with the same ids as the download list, so they count as installed |
| **`.mvrpack` / `.pak`** | the download list, other players | copied into ThemePacks after checking it |
| **`.rar` / `.7z`** (e.g. MylesWS's `Peach Sprites!.rar`) | Discord | PC: unpacked with Windows 11's built-in `tar.exe` (libarchive reads rar/7z, *to be checked on his PC*). Consoles / Android: "Extract it first" |
| **Sprite add-ons** that patch a style (Peach sprites for SMB2/SMB3) | Discord | kind `patch` with `"extends": "SMB3"`: its files lay over that style. *Later step* |

### How importing works (one importer, every platform)

1. **Find it**:
   - The **Import** button: a file picker on PC (`engine/platform/FileDialog`) and the system picker (SAF) on Android.
   - Double-click or "Open with".
   - Anything dropped into ThemePacks: the next scan finds a `.zip` there and asks *"Found 2 theme zips: Import?"*. This
     is how it works on 3DS, Wii and Wii U: copy the zip to the SD card.
2. **Check it** (miniz's zip reader, the same library the game already has):
   - Paths must stay inside the pack (no `..`, no drive letters).
   - Only file types the game reads go in (`.png .sprite .ogg .wav .mp3 .bgm .sf2 .sfmb_theme .json .mid`). Everything
     else is left out: `.psd .ase .aseprite .rar .szs .msbt .txt` and reference folders.
   - Never runs anything.
3. **Make the manifest**:
   - `id` comes from the folder name, made safe.
   - `name` and credits come from ThemeSettings (`Manager`, `Contributors`) and any `Credits.txt` / readme, so credit is
     kept automatically.
   - `requires: ["MarioCore"]` is added when the pack leans on SMB files.
   - A name clash with an official style uses StyleCatalog's existing rename rule (`docs/style_packs.md`).
4. **Shrink it**: drop every file that is a byte copy of one in MarioCore (section 3b). MarioCore carries a hash list for
   this (`ThemePacks/MarioCore/hashes.bin`, sha1 per file, ~40 KB). Without MarioCore installed, nothing is dropped.
5. **Write it** to `ThemePacks/<id>.mvrpack.part` one file at a time, so a 30 MB `.sf2` is the most that's ever in RAM
   (fine on the Wii and the TV box). Then rename it and rescan.
6. **Keep or delete the original zip?** Ask once, defaulting to *Keep*.

On a console a 70 MB zip takes about a minute (3DS SD speed, a guess), with the kit's progress bar.

---

## 2. packs.json on the server: themes.antonretro.com (decided Dec 14)

**Live Dec 14**: DNS + Let's Encrypt, static files from `/var/www/themes` (icons/, packs/, packs/3ds/, wii/), http→https
everywhere but `/wii/`, Range requests work, `.mvrpack` = application/octet-stream (branch claude/themes-site,
`server/themes_web/`, `server/deploy/nginx-themes.conf`). Nothing uploaded yet: packs.json and packs need Anthony's OK.
The Wii's list at `/wii/packs.json` uses urls relative to `/wii/`, so `/wii/packs/3ds/…` must reach the same files
(done: nginx aliases `/wii/packs/` to `/var/www/themes/packs/`, so the Wii list uses the same relative urls).

Theme packs are served from **`https://themes.antonretro.com/`**, on Anthony's AntonRetro server, separate from the levels
server. It holds `packs.json` and the pack files. The biggest packs (over ~200 MB) can sit on Google Drive and be
linked from packs.json. The game reads the base URL from **one config value**, `ThemePacksUrl` in config.json (default
`https://themes.antonretro.com/packs.json`), so the server can move later without a game update.

The game fetches packs.json with the existing `net::httpRequest` (WinHTTP, Android JNI, 3DS httpc, Wii U NSSL) on a worker
thread, with the same allow-list and fail-silently rules as the update check (`game/update/UpdateCheck`).
`antonretro.com` is already on the allow list, and its subdomains pass.

### Folder layout on the server

```
themes.antonretro.com/
  packs.json                     the list (a few KB; short cache time, e.g. 5 minutes)
  icons/<id>.png                 64x64 pack icons (section 6), so the Available list has pictures before any download
  packs/<id>-<version>.mvrpack   PC / Android / Wii U builds (versioned names: an update never breaks a half-done download)
  packs/3ds/<id>-<version>.mvrpack   shrunk 3DS / Wii builds
```

The files are static, and any web server works. It needs: HTTPS, `Range` requests (for resume; Apache and nginx do this by
default for static files), `Content-Length`, and the MIME type `application/octet-stream` for `.mvrpack`.

### packs.json

```json
{
  "format": 1,
  "updated": "2026-12-20",
  "packs": [
    {
      "id": "SMB3", "kind": "style", "name": "Super Mario Bros. 3", "version": "1.0", "gameVersion": "1.0 Beta 7",
      "requires": ["MarioCore"], "styles": ["SMB3"],
      "size": 28812345, "sha256": "…64 hex…",
      "icon": "icons/SMB3.png",
      "urls": ["packs/SMB3-1.0.mvrpack",
               "https://drive.usercontent.google.com/download?id=…&export=download&confirm=t"],
      "platforms": {"3ds": {"size": 15123456, "sha256": "…", "urls": ["packs/3ds/SMB3-1.0.mvrpack"]},
                    "wii": null},
      "credits": ["neoarc", "YH2014_FR"], "description": "…"
    }
  ]
}
```

- **Relative urls** resolve against packs.json's own address, so moving the whole folder means changing only the config
  value.
- **urls** are tried in order: themes.antonretro.com first, then Drive. Packs over ~200 MB list a Drive url only.
  Drive's direct link needs `confirm=t` for files over ~100 MB. The downloader follows redirects and checks
  `Content-Length`. Drive's download host `drive.usercontent.google.com` is **not** on the allow list today (`kHosts` in
  `UpdateCheck.cpp` has `drive.google.com`, and only subdomains of a listed host pass): it gets added, in the game and
  in `server/mvr_server/version.py`.
- **platforms** gives a smaller per-console build where the data differs. The 3DS / Wii packs are shrunk by
  `make_3ds_data.py` (no @2x files, big layers halved). `null` = not offered on that platform. PC, Android and Wii U
  share one file.

### packs.json is signed (every platform; Dec 14, needed for the Wii's plain-http download)
The server also serves `packs.json.sig`: an **ed25519** signature of the exact packs.json bytes. The public key is built
into the game (`game/packs/PackKey.h`, 32 bytes); the private key stays on Anthony's PC (`E:\mvr_keys\packs_ed25519.key`,
never in git, never uploaded), and `make_theme_packs.py --sign <key>` writes the .sig next to packs.json.
- The game verifies the signature before it trusts the list, on **every** platform, https or not. A bad or missing
  signature means "list unavailable"; packs already installed keep working.
- Each pack's sha256 comes from that signed list, so a pack fetched over plain http (Wii) or from a Drive mirror can't be
  swapped: a changed byte fails the hash and the file is deleted.
- Library: Monocypher (`crypto_eddsa_check`, one .c file, BSD-2/CC0, ~2k lines, no OS calls), so it builds the same
  on PC, Android, 3DS, Wii, Wii U. Fetched like json/miniz (FetchContent, pinned commit). The hash is SHA-512 inside
  Monocypher; pack hashes stay SHA-256 (our small built-in one).
- Key rotation: the game holds a list of public keys (one now); a new key ships in a game update before it is used.

### Setup steps (Anthony does the account side; nothing is uploaded without his OK)

1. In his host's DNS: a `themes` record (A or CNAME) pointing at the AntonRetro server.
2. On the server: a site / virtual host for `themes.antonretro.com` with an HTTPS certificate (Let's Encrypt).
   Static files only.
3. Run `python -I tools/make_theme_packs.py --play "<play copy>" --out E:\mvr_theme_packs` (step 3). It writes the folder
   above, with every size and sha256 filled in.
4. Upload `packs.json`, `icons/` and `packs/` to the site (FTP / SFTP / the host's file manager). The giant packs go to
   Drive: share them as "Anyone with the link", put the file id into packs.json, and re-run the tool with `--drive-ids`.
5. Check it: open `https://themes.antonretro.com/packs.json` in a browser, then press Refresh on the in-game Theme Packs
   screen.

---

## 3. The per-style split (measured)

Every picker entry becomes one pack holding all its copies: the style folder from Demo 2.1, v7.25, v7.8 and
Classic 2019, its E add-on, its `<Style> DEMO2` twin pack, and folded fan copies (`SML2 Up-To-Date`, `SMM`). Duplicate
bytes are stored once. That way the pack draws exactly as the full install does today (StyleCatalog's "newest wins,
keep every theme" still runs over the same folders). The v3 copies are hidden, so they are dropped.

**The best version wins (the fan pack authors' advice, Dec 14).** When a fan pack is basically a better version of an
official style, the style's pack is **upgraded to the fan version** instead of carrying both. Examples: a `<Style> DEMO2`
port, SML2 Up-To-Date for SML2, SMM for MegaSMM. The game already decides this per picker entry with
`StyleCatalog::winnerOf` (a fan pack wins when it has every sprite and theme the official one has). `make_theme_packs.py`
uses the same rule, so the download *is* the best version. The official files stay in only where the fan version lacks
something. The fan authors are credited in the pack's `credits` and the picker's "Based on X". Fan packs that are new
styles (Canvas, DELTARUNE, Construct SMW...) stay their own packs.

**MarioCore** is the shared pack every Mario style needs. It holds SMB plus everything outside `GameThemes` in each data
folder: Demo 2.1's Sprite (SMB art), Sound, BGM and Soundfont, v7.8's BGM and Sound, the Maps, and so on. Without it, 30+
packs would each carry 60+ MB of the same files.

| Pack | Kind | Before MB | **After MB** | Hosting |
|---|---|---|---|---|
| NSMBW | fan pack | 276.4 | **275.1** | Drive only |
| Construct SMW | fan pack | 238.5 | **234.2** | Drive only |
| Music library | music | 232.7 | **232.7** | Drive only |
| NSMBUNext | fan pack | 239.3 | **213.6** | Drive only |
| NSMBWii | official style | 233.0 | **206.1** | Drive only |
| NSMBU | official style | 159.0 | **133.3** | antonretro.com + Drive |
| Canvas | fan pack | 152.9 | **120.4** | antonretro.com + Drive |
| MarioCore (SMB + shared sounds/music/sprites) | core | 98.1 | **96.7** | antonretro.com + Drive |
| MarioArcade | official style | 122.3 | **96.5** | antonretro.com + Drive |
| Creepers_NSMBU | fan pack | 1055.9 | **78.7** | antonretro.com + Drive |
| NSMB | official style | 96.3 | **70.5** | antonretro.com + Drive |
| NSMB DS | fan pack | 66.9 | **66.9** | antonretro.com + Drive |
| Wonder | official style | 106.0 | **61.3** | antonretro.com + Drive |
| DELTARUNE | fan pack | 56.1 | **56.1** | antonretro.com + Drive |
| SMO | official style | 85.1 | **52.5** | antonretro.com + Drive |
| SMWVanilla | fan pack | 54.8 | **51.6** | antonretro.com + Drive |
| SMW | official style | 74.0 | **47.6** | antonretro.com + Drive |
| SMAS | official style | 64.0 | **38.2** | antonretro.com + Drive |
| SMB2 | official style | 58.9 | **33.1** | antonretro.com + Drive |
| SMEW | official style | 57.6 | **31.9** | antonretro.com + Drive |
| YoshiIsland | official style | 56.3 | **30.6** | antonretro.com + Drive |
| SMB3 | official style | 54.6 | **28.8** | antonretro.com + Drive |
| SMBS | official style | 66.9 | **28.6** | antonretro.com + Drive |
| SM64 | official style | 27.9 | **27.9** | antonretro.com + Drive |
| SML2DX | fan pack | 52.4 | **21.2** | antonretro.com + Drive |
| Super Mario Land v1.2 | fan pack | 71.7 | **21.0** | antonretro.com + Drive |
| SML2 | official style | 72.6 | **20.5** | antonretro.com + Drive |
| SMA4 | official style | 42.8 | **17.1** | antonretro.com + Drive |
| MarioInKA | official style | 41.8 | **16.1** | antonretro.com + Drive |
| SMASSMB3 | fan pack | 64.3 | **15.1** | antonretro.com + Drive |
| SML1 | official style | 13.7 | **13.7** | antonretro.com + Drive |
| NSMBR | official style | 44.7 | **12.2** | antonretro.com + Drive |
| SMBPlus | fan pack | 65.0 | **12.2** | antonretro.com + Drive |
| CandyArcade (BASE GAME, section 0) | official style | 35.7 | **10.0** | in the base game |
| SMB2AS | fan pack | 60.3 | **9.2** | antonretro.com + Drive |
| WL2 | official style | 33.8 | **8.1** | antonretro.com + Drive |
| WarioLand | official style | 33.5 | **7.8** | antonretro.com + Drive |
| City | official style | 53.9 | **2.7** | antonretro.com + Drive |
| SMBLL | official style | 54.5 | **2.3** | antonretro.com + Drive |
| ASMB | official style | 0.6 | **0.6** | antonretro.com + Drive |
| SMB1 Reimagined | fan pack | 54.7 | **0.4** | antonretro.com + Drive |
| SML2Color | official style | 0.4 | **0.4** | antonretro.com + Drive |
| Candy (YH2014_FR; its own art is 0.4 MB) | fan pack | 53.5 | **0.4** | antonretro.com + Drive |
| MegaSMM | official style | 54.6 | **0.3** | antonretro.com + Drive |
| SMB Expanded Themes | fan pack | 54.7 | **0.2** | antonretro.com + Drive |
| **All packs** | | **4693** | **2504** | MarioCore + official styles: 1095 MB |

Notes:
- MB = the bytes in the .mvrpack, which is also the download size. Pictures and ogg are stored as they are; wav, sf2 and
  json are zlib'd; identical files are stored once.
  - **Before**: every file the pack's folders hold today.
  - **After**: files that are byte copies of a MarioCore file are left out (they come from MarioCore), and so are files the
    game never reads (section 3b).
  - Measured with `packsizes.py` / `packsizes2.py`.
- **All packs: 4.7 GB → 2.5 GB. MarioCore + every official style: 1.1 GB.** The packs that shrink most are fan packs that
  copied SMB's art and sounds into every slot: SMB1 Reimagined 54.7 → 0.4 MB, SMBPlus 65 → 12 MB, and Creepers_NSMBU
  1,056 → 79 MB (1 GB of it was Wii U reference files, `.szs` / `.rar` / `.aseprite`).
- Packs still over 200 MB (NSMBW, Construct SMW, NSMBUNext, NSMBWii, the Music library) are Drive-only. Every pack also
  gets its own 3DS / Wii build: shrunk, and packs that can't fit the Wii's ~88 MB are marked `platforms.wii: null`, which
  hides them there.
- The Music library (`Music\`) becomes its own optional `music` pack. Languages with big fonts (Noto CJK, 39 MB) become
  `language` packs (section 4).
- Anthony's later packs (SMW Vanilla by the SFMB Restored team: its own pack; Peach sprites inside SMB2 / SMB3) slot in
  as rows; the table is regenerated by `packsizes2.py`.

## 3b. Making packs smaller (Anthony, Dec 14: "could compression make things smaller?")

Measured on every fan pack plus SMB3, SMW and NSMBWii (`shrink.py` in the notes folder):

| Trick | Saves | Verdict |
|---|---|---|
| **Leave out files that are byte copies of MarioCore** (every fan pack ships SMB's 136 wavs, `default.sf2` and SMB sprites) | **huge**: 60 MB per typical fan pack; official SMB3/SMW 29 MB each | **Do it**: `make_theme_packs.py` and the importer (1b) both do it |
| **Leave out files the game never reads** (`.psd .ase .aseprite .rar .szs .msbt`, `ref\` folders, txt) | Creepers_NSMBU **1,032 MB**; a few MB elsewhere | **Do it**: an allow-list of game file types |
| Identical files stored once inside a pack | already done by `make_pack.py` | keep |
| Lossless PNG optimizing (Pillow, already in `make_pack.py`) | 1-6 % (NSMBWii 11.6 MB, NSMBW 6 MB, most packs < 1 MB) | **Do it**: free, the pixels are unchanged |
| Stronger compression (LZMA/xz instead of zlib) | ~1 % (packs are mostly PNG/OGG, already compressed) | **Skip**: slower to unpack on 3DS/Wii for nothing |
| Server gzip / zip on top of the .mvrpack | ~0 % (same reason) | **Skip** |
| WAV sound effects → OGG | maybe 5-15 MB per pack with many wavs | **Not now**: lossy, and levels name sounds by `.wav`. Possible later behind a name map |

**Updates**: when a pack's new version changes a few files, a later step can download only the changed files. That needs
a per-file hash list in packs.json, so it's a *later step*. For Beta 7 an update is the whole (now much smaller) pack.

---

## 4. The base game

**Contents**: the exe, `Ours` (Stickman, fonts for Latin / Cyrillic / Greek, icons, the UI kit art, Tutorial, WorldMap,
lang files, changelog), **CandyArcade** (~10 MB: its own sprites and songs, plus the replacement sounds and jingles from section 0), a
small free soundfont, the free SFX set, and a `data_folders.txt` that lists every data folder. Missing folders are
already skipped quietly (`LaunchArgs.cpp`), so a pack that adds `Data/v7.8/...` just appears. Nothing from Demo 2.1,
v7.x, 2019 or the community packs.

Estimated size (the replacement sound effects + jingles are a guess: ~5 MB):

| Platform | Code | Data | Base download |
|---|---|---|---|
| Windows | exe ~19 MB (measured, today's play exe) | Ours ~14 MB (no Noto CJK) + CandyArcade ~10 MB + audio ~5 MB | **~48 MB** (zip ~40 MB) |
| Android (phone, both ABIs) | ~2 x 10 MB .so (guess) | same pak | **~45 MB APK** |
| Android TV box (v7a only) | ~10 MB .so | same pak, @2x dropped | **~30-35 MB APK** (section 9) |
| Wii U | rpx/wuhb ~15 MB (guess) | same pak | **~40 MB** |
| 3DS | 3dsx/cia ~8 MB (guess) | shrunk pak ~12 MB | **~20 MB** (was 1.7 GB for Beta 3) |
| Wii | boot.dol ~8 MB (guess) | shrunk pak ~12 MB | **~20 MB** |

Language packs: Japanese, Chinese and Korean need Noto CJK (39 MB). That becomes a `language` pack, offered
automatically when one of those languages is picked. Everything else stays in the base.

**Measured Dec 16 (first real -Base build):** Windows zip 97 MB (99 MB packed data, 49 MB of it fonts, mostly Noto CJK; exe
code 20 MB). **Decided (coordinator, Dec 16):** Beta 7 keeps Noto CJK in the base, so every language works offline at first
start (97 MB is fine next to Beta 6's 1.34 GB). Moving CJK to a `language` pack is a **1.1 item**.

---

## 5. Download and install flow

One downloader for all platforms (`game/packs/PackDownloader`, step 4). It runs on a worker thread through `net::httpRequest`,
with a new ranged / streamed variant: `httpDownload(url, file, fromByte, progress)`. Per platform that is WinHTTP, Android
HttpURLConnection, 3DS httpc and Wii U NSSL. The Wii has no TLS (plain-HTTP sockets only): it downloads over plain
http, made safe by the signed packs.json (section 2), and manual install stays as the fallback (below).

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
6. **Install**: rename `.part` → `<id>.mvrpack` (atomic on the same folder), then rescan. **Nothing is unpacked**: the
   game reads straight out of the .mvrpack, the same way the 3DS reads `MultiverseRevival.pak` today. Installing takes no
   extra space and stays one file per pack (fast on SD cards). Mounting is **at next start**
   (Vfs mounts only on the boot thread before loaders start; see `Vfs.h`). The screen says **"Installed: restart to
   use"** with a Restart button (`engine/platform/Relaunch` on PC and Android). The consoles show "Restart the game".
   *A live mount without restart is a later nice-to-have: it needs the texture cache, StyleCatalog and sound library
   reloaded.*
   **Downloaded in a browser instead?** The `.mvrpack` files on antonretro.com and Drive are the exact same files the
   game downloads. Save one anywhere and then double-click it (PC, once the Options button is on), open it with the
   game (Android), press **Import** and pick it, or drop it into ThemePacks. It's checked the same way (step 5), so it
   ends up identical to an in-game download.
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

**Wii: online download over plain http, plus manual install** (Anthony, Dec 14: "I'd like to make it also online").
- **Server**: `http://themes.antonretro.com/wii/` serves the same `packs.json`, `packs.json.sig` and `packs/3ds/…`
  files (the shrunk console builds) with **no http→https redirect** on that path (one rule in the host's config; every
  other path keeps forcing https). The Wii reads `ThemePacksUrlWii` (default that address); every other platform uses https.
- **Safety**: http can be tampered with, so the Wii trusts only what the signed list says: signature checked with the
  built-in ed25519 key, then each pack's sha256 from that list. A tampered list or pack is refused, never mounted.
- **Network stack (checked)**: the Wii has no BSD sockets in our build today (`HttpSockets.cpp` skips `__WII__`, so
  `net::httpRequest` answers "not available"). libogc has a full IOS socket API in `network.h` (installed:
  `net_init`, `net_gethostbyname`, `net_socket`, `net_connect`, `net_send`, `net_recv`, `net_poll`, `net_fcntl`,
  `net_close`). The plan: `HttpWii.cpp` = the same `PlainSocket` Transport as `HttpSockets.cpp` with those calls (and
  `net_poll` for the capped waits), on top of the shared `HttpWire` (request/headers/chunked parsing). `net_init()` runs
  once on a worker thread at the first network use (it can take a few seconds while IOS brings the Wi-Fi up; DHCP from
  the Wii's own connection settings).
- **Streamed to SD + resume**: the same `httpDownload` as the other platforms: 32 KB receive buffer, written straight
  to `sd:/apps/MultiverseRevival/ThemePacks/<id>.mvrpack.part`, `Range: bytes=N-` resume, sha256 on the same chunks.
  RAM use is ~100 KB whatever the pack size (the Wii has 24 MB MEM1 + 64 MB MEM2; the game already uses most of it, so
  nothing is ever held whole). SD writes go in 256 KB batches (FAT32 + the SD driver are slow on small writes).
- **Speed (guess)**: the Wii's Wi-Fi through IOS gives roughly 0.3-1 MB/s: MarioCore's shrunk 3DS/Wii build (~50 MB)
  in 1-3 minutes, a style pack in under a minute. The screen shows MB/s and time left.
- **If it doesn't work** (IOS sockets too slow or flaky on real hardware), the Wii keeps manual install only and the
  screen shows the SD path instead of the Download buttons. Proof: a real-Wii (or Dolphin with networking) download of
  one pack, cut mid-way and resumed.

---

## 6. The in-game Theme Packs screen

On every platform it's under **Options → Theme Packs**, and also reachable from the style picker ("Get more styles…").
It is built from the existing kit (`engine/ui/Kit`, pill buttons, area colours, one shared Back, per the approved menu
design pass). Every action is a real button; keys and pad buttons show only as badges (the no-key-only rule).

```
┌ Theme Packs ─────────────────────────────────────────────────────┐
│ [ Available (24) ]  [ Installed (6) ]           [Download all 1.1 GB]│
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
  play] [Play in CandyArcade] [Cancel]**. "Play in CandyArcade" uses the existing fallback; the level file keeps its own style name.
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
- **RAM budget** (target ≤ ~250 MB resident on the box): the base game with CandyArcade is far lighter than today's full data.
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
| 2 | Base clean-up audit tool: lists every base file with no free/own source (hash vs Demo 2.1 / v7.x / 2019) | report = 0 rows before release |
| 3 | `make_theme_packs.py` (per-style .mvrpacks with MarioCore copies + junk left out, icons, packs.json) + `mountThemePacks` in Vfs (replaces addonNames) | vfs test: base + 2 paks mount, StyleCatalog lists them; a snapshot of an SMB3 level from a pak |
| 3b | Importer (1b): community zip / folder / old Mario Multiverse install → .mvrpack; `.mvrpack` file type (Windows button, Android intent) | test: import all 11 archive zips, sizes match section 3, a zip-slip zip refused |
| 4 | Downloader: streamed/ranged `httpDownload`, .part + resume, sha256, space check; signed packs.json (ed25519, Monocypher) | test against a local http server: cut mid-way, resume, bad hash, bad/missing signature |
| 4w | Wii: `HttpWii.cpp` (libogc net_* sockets) + plain-http `ThemePacksUrlWii` | Dolphin/real Wii: one pack downloaded, cut and resumed; fallback = manual install |
| 5 | Theme Packs screen (two tabs, icons, D-pad) | shots at 720p + 400×240, pad-only walkthrough |
| 6 | Missing-pack prompt (levels, online, editor picker) | test + shot |
| 7 | Base release in `make_release.ps1 -Base` for all platforms; CLAUDE.md rule 3 updated | zip sizes vs section 4 |
| 8 | Android TV build + box test | meminfo + photos from the box |
| — | CandyArcade replacement sounds / jingles + fallbacks to Ours (section 0) | runs alongside 2-8, Anthony's picks first |

## Decisions for Anthony

1. ~~The default look~~ **Decided Dec 14: CandyArcade is the default, Stickman a side extra.**
2. **Jingles, menu music and sound effects** CandyArcade lacks (Starman, P-Switch, clear, death, title...; ~129 SFX):
   CC0 / free sets, or new original ones? And Stickman's soundfont: a small CC0 one or GeneralUser GS (~30 MB)?
3. ~~Wii downloads~~ **Decided Dec 14: online over plain http (signed packs.json) + manual install as fallback.**
4. **MarioCore** *(going ahead with one shared pack unless Anthony says otherwise, Dec 14)* as one shared pack every Mario style needs (recommended: without it each of ~30 Mario packs re-ships the shared files: measured, all packs are 4.7 GB with copies vs 2.5 GB without), or self-contained
   packs?
