# Credits, versions and trivia (from strings and version resources)

## Versions (confirmed, from VS_VERSION_INFO)

| Build | FileVersion | Product | Notes |
|---|---|---|---|
| 2019 exe (in every "0.1.x / 5.22 / 7.8" package) | **5.22.0.4422** | SFMB / SFMB MapEditor | Unpatched exe *is* v5.22. The packages' patcher does not upgrade it: it targets 7.8 (R6818) and refuses this `Mario.exe`. |
| v7.8 ("Mario Multiverse 7.8 And Patcher" archive, found 2026-10-20) | **7.8.0.6818** | SFMB / SFMB MapEditor | A real separate build, linked 2021-08-21 (VS2019 14.29, PDB age 103). Both exes in the archive are already patched. See `docs/v78_findings.md` |
| Demo 2.1 | **8.3.2.101** ("SFMB v8.3 (r101) by neoarc") | SFMB | Newest engine we have |

Version-resource language is **0x0412, Korean**. The updater host `rhasya.iptime.org` uses ipTIME, a Korean router brand's dynamic DNS.
Taken together, the developer is very likely based in Korea (educated guess).

## People (from the Demo 2.1 credits strings; in-game layout order unknown)

- **neoarc**: developer ("Hi, I'm neoarc. Developer of this game.", "Presented by neoarc", "(c) neoarc").
- Project started **2016.06.17** ("since 2016.06.17"). Code name **Super fanmade Mario Bros.** (SFMB).
- Credit headings: Development · Engine & Game · Project Management · Supporters · DEMO2 Testers.
- Names: Mad Nyle, hyron, Johanna, GlitchyPSI, ProneSlone, Idiwit, BatteryShark, Toonn, Cloudz :3, Abacta, Hooked, DeepInside,
  SharkyTheGamingShark aka. JDFRG, Paperou, Pikachu Gamer, OrangeBucketGamer_, C_cat, Arkium, "Gaco=MarioStormZ=Cake=Toadlie=Ali".
- **"Someone who made 5.22/7.8 patcher"** appears in the official credits. The developer knew about the patcher and acknowledged it.
- The 7.8 credits (`GameStateCredits`) give the code name **MarioV3** and add Legendary Contributors, Sprites, Musics and Beta Testers
  sections (about 100 names). `rhasya`, the name in the 2019 updater host, is listed as a contributor.
- 2019 package readme credits Minecraft Gamer 44 and Neoarcturus. `mine44` appears as a level creator.
- Inspired by: Super Mario Bros. 1/2/3, Super Mario World, Super Mario Maker 1/2.

## Hidden / developer-only content

| Finding | Build | Status |
|---|---|---|
| `--- TEST MENU ---`, `GameStateTest`, "0: Test stage" | both | Exists in code. How to open it is unknown. |
| "Horz God" / "Vert God" | both | Likely debug options (horizontal/vertical god/free-move). Unverified. |
| `GameStateUIDesign`, `GameStateShowcase`, `ThemeSettingForTestMode` | 2019 / demo | Developer tooling states |
| Anti-cheat: "[HACK] Hacking detected!", "User(%ls,%ls) tried hack memory", `NaProgramProtector` | 2019 | Memory-tamper detection reported to the server |
| `NyleLuigi` character (Luigi variant, with Raccoon form) | both | Probably a tribute to supporter **Mad Nyle** (guess) |
| `MarioSpriteEditor` | demo (referenced) | A 4th dev tool that is **not shipped** |
| Editor options marked "(Don't use)": "Special", "Top of screen", "Bottom of stage" | demo | Internal-only settings left visible in data |
| "Shaun the Sheep" | demo | Unexplained string. Context not checked yet. |
| Humour: "Crashed :P (But our developer is safe)", "Maybe successful! :P" | both | |
| Encrypted formats: "Neoarc's Json Encrypted", "Neoarc's Json LM Encrypted" | both / demo | Likely profile/cache files. Not decoded yet. |
| File format versions: Map v1.4 → **v2.4**, Sprite v1.3/2.0, UI v1.0, LocalCache v1.0 | 2019 → demo | |

## Character × power-up table (confirmed strings)

2019: Mario forms plus Luigi and Toad forms (Shell, Raccoon, Weird, Propeller, Frog, Hammer, Tanooki, Penguin, Ice, Cloud), and NyleLuigi:Raccoon.
Demo adds **Boomerang** and **Bubble** for everyone, and **Peach** (Shell, Raccoon, Hammer, Ice, Boomerang, Bubble).

## Theme count (from decrypted ThemeSettings.json, v5.22-era packages)

`tools/sfmb_json.py` decrypts "Neoarc's Json Encrypted v0.3" (8-byte XOR key + MD5 check). All 34 files decrypt, and all re-encrypt byte-identically.

- 34 game-style folders. 11 use the newer theme format (`ThemeVersion` 2) with an explicit `ThemeDefinition` list: **273 themes**
  (NSMB 35, SMB3 35, SMB2 36, SMAS 34, SMB 33, YoshiIsland 24, MarioArcade 23, NSMBR 17, SMBLL 16, SMO 12, SMASE 8).
- The other 23 styles use the older format (themes implied by their sprites/music). That's about **164 more** (estimated from music files).
- Total in our packages: about **430–440 themes**, against the "518 themes across 22 game styles" quoted for the current game.
- Some styles inherit from a `BaseTheme` (e.g. SMB1E, SMBLL, SMO, City, MegaSMM → SMB; SMB3E → SMB3; SMWE → SMW).
- Each file also credits its makers (`Contributors`, e.g. SMB3: "Amer1ciuM").
- **v7.8 data**: 16 styles have explicit theme lists, **350 themes** in total. New lists: NSMBU 21, NSMBWii 18, MarioInKA 15,
  WarioLand 14, CandyArcade 9. The six BMP-era `…v3` folders are gone (28 style folders).

## Surviving community levels (online service, v5.22 era)

43 levels downloaded from the dead stage-sharing service survive in the packages' `Resources/Map/Download/` folders.
File names are Firebase keys. Some are encrypted (`tools/sfmb_json.py`). There are 30 creators, among them JeromeBotang (7), EmaxCapoYT (4),
ReZniK (3), GateteVerde (2), daniarbor (2), JDFRG, Toadlie, Abacta, GltichyTSP, MisterBeanJeans and LukePlayz.
Titles include "Toad's Mountain Walk", "The Tower", "Watery Falls", "Metamorphinism", "Traveling For Visiting Neo", "Volcanic Inferno".
Map format v1.2–v1.6. The 7.8 package no longer has the Download folder. Planned: a "Classic Community Levels" collection in Multiverse Revival, keeping creator names.

## File formats: status

All data formats in the packages are now readable:
PNG, OGG, MP3, WAV, BMP, SF2 (soundfont), `.map` (JSON, some encrypted), `.sfmb_map` / `.sfmb_theme` (bJson = MessagePack),
`.sprite`, `.bgm` (loop points), `.ui`, `.workinfo`, `.sfmb_stagepack` (JSON), `ThemeSettings.json` (encrypted), and `Text/*.txt` (UTF-8 translations).
The 7.8 package adds the first encrypted levels (8 in `Map/Renamed`, same key) and the first full audio set for the 2019-era styles (697 WAV + 445 OGG; 2019 shipped only `.bgm` stubs).
Still unknown: replay files (none in the packages) and "Json LM Encrypted" (Windows DPAPI, readable only on the PC that wrote it).
