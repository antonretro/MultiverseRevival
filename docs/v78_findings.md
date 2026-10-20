# v7.8 (2021) — the missing build between 2019 and 2025

Mario Multiverse by **neoarc**. Until now v7.8 was known only from log files. The archive "Mario Multiverse 7.8 And Patcher"
finally holds a real 7.8 exe and its data. Nothing was run (no exe, no patcher) and no server was contacted.
Labels: **[C]** read from code, data or headers. **[I]** inferred.

## The build

| | v5.22 (2019) | **v7.8** | Demo 2.1 (v8.3) |
|---|---|---|---|
| FileVersion | 5.22.0.4422 | **7.8.0.6818** [C] | 8.3.2.101 |
| Linked | 2019-11-17 | **2021-08-21 18:49 UTC** [C] | 2025-08-31 |
| Linker / VS | 14.16 (VS2017) | **14.29 (VS2019 16.10/16.11)** [C] | 14.44 (VS2022) |
| PDB | `C:\MyProjects\Game\MarioV3\…\Mario.pdb` age 6 | same path, **age 103** [C] | `C:\MyProjects\SFMB-Demo\…` age 1 |
| Mario.exe size | 5,011,968 | 5,647,360 | 9,647,616 |
| RTTI classes | 495 | **534** | 932 |
| Functions (Ghidra 12.1.4) | 21,691 | **24,831** | 36,194 |

- The exe is from **August 2021**. The file dates (2023-01-20) and data dates (2022-12-30) are when it was repacked. [C]
- PDB age 103 against 6: the MarioV3 project was rebuilt about 100 times between the two releases. [I]
- MarioMapEditor.exe 7.8 was linked 21 s after Mario.exe (age 107). MarioConfig.exe is "MarioConfig2" 1.0.0.1. [C]
- The archive's `BEFORE YOU RUN ANYTHING READ ME.txt` (by "Impatient") says to run the bundled patcher on both exes first. The
  patcher is a .NET app (`MarioMultiversePatcher.exe`, DarkUI, NAudio). We did not run it. What it changes is still unknown.
- The official wiki says "7.8 more display options". This build confirms it: `AspectRatio`, `BorderlessWindow`, `WindowPlacement`,
  `SpriteLoadMode` and `SkipStageIntro` are new config keys that 2019 lacks and the demo keeps. [C]

Decompile: `recovery/export/Mario78/` (git-ignored). RTTI recovery took 4.5 min, so it ran in full this time.
Data: `recovery/data/v7.8/` (git-ignored). Reports: `recovery/reports/v78/` (not committed).

## Code: what changed from 2019

### Object factories (`factory_map.py --blocks`, all [C])

7.8 is the first build with factory **classes**: `EnemyFactory` @00464610, `EventObjectFactory` @00444200, `EffectFactory` @0043d760,
`BulletFactory` @00431a30. The item factory is FUN_00527e80 and the map-object factory is FUN_00653170.
Totals: 196 ids (2019: 183, demo: 250).

| Family | New since 2019 |
|---|---|
| Items | 2040 Heart, 2041 HeartContainer, 2042 BoomerangFlower, 2047 PoisonMushroom, 2048/2049 RottenMushroom |
| Enemies | 3048 Grinder (new; 3027 becomes GrinderV1), 3054 **IceBrothers**, 3056 BallNChain, 3064 RotoDisc |
| Events | 6043 SpeechPoint, 6044 PixelArtAnimation, 6045 Bumper (6034 becomes BumperV1), 6046 Snow, 6050 BgmArea |
| Effects | 5063 EffectSnow, 5065 EffectPoisonSkull |
| Map objects, bullets | no change (20 and 12 ids) |

- Nothing was removed. No id is unique to 7.8: the demo has every one of them.
- These are exactly the ids that **33 of the 290 "2019" levels** use but v5.22 cannot build (2040-2047, 3048, 3054, 3056, 3064,
  6043-6050). Those levels were made with a 7.x editor. 7.8 now builds all of them. [C]
- The demo strips RTTI, so it only shows base classes for these ids. 7.8 gives the real names, for example
  3054 = `IceBrothers` (the demo builds it as HammerBro). [C]
- Power-up items are gated: each case builds a FireFlower fallback first, then the real item if that power-up is allowed
  (`FUN_0058a300(index)`). Example: 2042 → BoomerangFlower or FireFlower. [C]

### Game states

New since 2019 (8): `GameStateChallengeMode`, `GameStateChallengeModeBase`, `GameStateChallengeSummary`, `GameStateLoseHP`,
`GameStateSpeech`, `GameStateSelfSpeech`, `GameStateManageDevice`, `GameStateShowUserList`. None removed. [C]
The HP system (6.2) and speech points (6.1) are in. The demo keeps LoseHP and the two Speech states. [C]

### Only in 7.8 (neither 2019 nor the demo)

- **Challenge mode** (wiki: 7.7): the three ChallengeMode states, `ChallengeModeLeaderBoardData`, Debris/Effect helpers, and
  difficulty strings Easy / Normal / Hard / Hell. RPCs `StartChallengeMode`, `UpdateChallengeModeProgress`, `GetChallengeModeLeaderBoard`.
  Config `ChallengeExcludeHDGameTheme`. Seven new BGM tracks (`Challenge*.ogg`). [C]
- **Shop, inventory and inbox** (wiki: 7.3): `ShopItemData`, `InventoryData`, `InboxData`, `UserItemBase`; RPCs `GetShopItemList`,
  `BuyShopItem`, `UpdateShopItemList`. [C]
- **User profiles online**: `UserInfo`, `UserInfoDetail`, `UserStatistics`, `UserComment`, `UICommentDollEdit`, `UIUserAvatarButton`,
  `UserAvatarBaseData` / `SpriteData` / `CustomTextureData` (wiki 7.4: avatar extended). [C]
- **Box2D**: 14 `b2*` shape and contact classes (41 functions). The only user is `GameStateShowUserList` (FUN_005fe020): online
  players' avatars as physics circles with a random start angle. Not in 2019 or the demo. [C, how it looks: I]
- **Own HTTP stack**: `NaHttp` (WinINet), `NaUpdater`, `UpdaterV3`, `UpdateVisualizerV1`, `AppUpdateBox`. The 2019 updater
  (`Updater`, `UpdaterV2`, `NaCurlDownloader`) is gone. [C]
- `ReferenceSprite`. [C]

### Removed since 2019

- The class-per-background renderer: `BackgroundBase`, `BackgroundObjectBase` and 12 `Background*` classes. Replaced by the data-driven
  `Theme`, `BgLayer`, `BgObject`, `BgColorDefine`, `BgLayerDefine`, `BgObjectDefine`, `BgObjectSetDefine`, `BgLiquidBase`, `BgWater`,
  `BgLava`, `BgPoison`, `BgUnderWater` (wiki 6.3/7.2). The demo keeps this design. [C]
- The 2019 server classes: `ServerInfo`, `ServerRequest`, `ServerAuthInfo`, `ServerRegisterTicket`, `ServerUserInfo`, `PCInfo`,
  `DiscordMember`, `StageCommentInfo`, `StageModeratorRating`, `StageRecordInfo`. [C]

### Online layer (documented only; nothing was contacted)

- **No URL or host name is stored in plain text.** 2019 has the Firebase, glitch.me and rhasya.iptime.org URLs in clear. 7.8 has none.
  `FUN_004ec1b0` calls `InternetConnectW` with a host and port read from object fields (+0x54, +0x68), so the host is set at runtime. The
  new `NaEncryptedString` class probably hides it. [C for no plain host; I for where it comes from]
- Transport: WinINet (`HttpOpenRequestW` / `HttpSendRequestW`, flag 0x4000000 = no cache). libcurl remains for other uses. [C]
- 36 RPC names, `ServerRpc::*` [C]: Ping, CheckUpdate, DownloadUpdateFiles(V2), IsAllowedProgram, Login, **LoginWithWINE**,
  RegisterUser, AssignUserUID, AssignNewUserUID, RegisterDevice, RequestDeviceActivationCode, RequestAccountConfirmCode,
  AddDiscordId, GetUserList, GetUserDetail, UpdateUserProperty, SendEncryptedData, Get/Download/Upload/Update/DeleteOnlineSingleStage,
  GetOnlineSingleStageList, LikeStage, RateStage, ReportStage, DiedStage, the three ChallengeMode calls and the three Shop calls.
- Device and account flow: an activation code "will be delivered via DM in Discord". `GameStateManageDevice` lists devices. [C]
- PC fingerprint: MAC address (skips Bluetooth, VMware, VirtualBox, RNDIS and "Evolve" adapters; FUN_004d42d0) and the C: volume
  serial (FUN_004d3c60). Same idea as 2019. [C]
- `discord_game_sdk.dll` is linked now (2019 did not link it). [C]
- Offline message: "1. Server is offline / 2. Your PC can't reach the server / 3. Nintendo killed game server". A stage can be
  "protected by server due to good rating & people's likes". [C]

### HD rendering and the light overlay

- The renderer backends match 2019: `RenderManager` → `DirectXManager`, `DirectXHDManager`, `OpenGLManager`. 7.8 adds
  `OpenGLManager::OpenGLLoadTextureInfo` (a texture-load job) and imports `glScissor` / `gluBuild2DMipmaps`. [C]
- `RenderManager::InitLightOverlay` (vfunction7 @00657490; demo @0060db10) builds a `LightOverlay` sprite with an RGBA buffer of
  w×h×4 / ratio². The ratio is 1 or 2, taken from a quality flag. The overlay is skipped when the size is 256×256. [C]
  2019 already had the LightOverlay texture, but without this logged init. [C]
- Config keys `LightEngineQuality`, `ObjectShadow`, `RenderEngine` (OpenGL / DirectX), `RenderEngineForMapEditor`, `ZoomFactor` and
  `SoftwareFrameSkip` were already in 2019. The new ones are the display options listed above. [C]
- HD textures: `SpriteEditor.LoadHDTexture` / `loadHDTexture` (sprite-editor option, also in the demo). The package ships no HD texture files. [C]

### Map editor 7.8

The MFC ribbon UI (wiki 6.0) is in: `CMFCRibbonBar`, the VS2019-dark and Windows 10 visual managers. New dialogs: `ThemeDefinitionEditorDlg`,
`SelectThemeDlg`, `SelectBGMDlg`, `SelectColorDlg`, `SelectPixelArtAnimationFrameDlg`, `ObjectListDlg`, `SupportedTypeDlg`, `QuestionDlg`,
plus `PixelArtListCtrl`, `PaletteCtrl`, `CanvasCtrl`. 277 classes are new against the 2019 editor. [C]

## Content (`content_diff.py`, `sprite_diff.py`, `level_keys.py`)

6,937 files (2019: 5,806; demo: 809). 1,197 are in neither, 291 changed, 213 gone. [C]

### The big one: sound

**1,142 of the 1,197 new files are audio**: 697 WAV + 445 OGG (+19 MP3). The 2019 package had **no audio at all**: only
`.bgm` loop-point stubs (`{"LoopBegin", "LoopEnd"}`). 7.8 ships every style's `Sound/` and `BGM/` folder (SMW 109, SMAS 102,
NSMB 101, NSMBU 100, SMA4 100, SMEW 99, NSMBWii 83, SMB3 75, YoshiIsland 75, …) and a global `Resources/Sound` with 109 effects. [C]
This is the first full sound set we have for the 2019-era styles. The rebuild has no audio yet.

13 new global BGM tracks [C]: `Challenge`, `ChallengeEasy`, `ChallengeNormal`, `ChallengeHard`, `ChallengeHell`, `ChallengeSummary`,
`ChallengeSummary2`, `AvatarPaint`, `AvatarPaint2`, `ProfileMenu`, `AppUpdate`, `10MarioMap`, `100MarioMap`.

### Art: no new pictures, but upgraded sheets

- **0 new PNGs.** The "new art" from the first pass is sound. [C]
- 136 PNGs were redrawn or re-laid-out, mostly at the same size: all Mario / Luigi / Toad forms plus their masks, tiles, items, enemies and far backgrounds. [C]
- Style sprite tables moved from the 2019 **text table** to Sprite v2 JSON with named animations, for SMW, SMB3, SMB2, SML2, SMAS and MegaSMM. Frame counts went up, for example SMB3 enemy 155 → 198 and item 29 → 76. [C]
- Global sheets: Enemy 179 → 198 frames, Item 67 → 76, HUD 33 → 37, UIElement 119 → 151, Design 33 → 53.
  `Background.sprite` 49 → 142 frames with named animations per theme (Airship, Athletic, Autumn, Beach, Castle, …). [C]
- `WorldFlag.sprite` 45 → 197 frames: one flag per country (Afghanistan … ). [C]
- Mario forms lose `ClimbBackIdle`. Cloud, Frog and Penguin gain `Swim` / `CarrySwim`. Raccoon and Tanooki gain `RaccoonCarryCrouchFloat`. [C]

### Themes

- 16 styles now have explicit theme lists (2019: 11). That makes **350 themes** (2019: 273). [C]
- New theme lists: **NSMBU 21** (Night variants, "NewSuperLuigiU", "SMM2 Overworld"), **NSMBWii 18** (Beach, DesertCave, InsideVolcano,
  Volcano, WaterFall, …), **MarioInKA 15** (ButterBuilding, MetaKnight, RainbowResort2, …), **WarioLand 14** (InsideAirShip, River,
  WarioCastle, …) and **CandyArcade 9** (Factory, OutSkirtsOfTheCastle, Ship, Waterfall, …). [C]
- SMA4 and SMEW gain ThemeVersion 1 settings: `UnsupportedTypes`, `ColorPoisonDust`, `DefaultTheme`. [C]
- Six 2019 style folders are gone: the BMP-era `SMB2v3`, `SMB3v3`, `SMASv3`, `SML2v3`, `SMWv3` and `MegaSMMv3`. Also gone are `FarBackground.sprite`
  and the FarBackground Airship, SnowNight and Space PNGs. 7.8 has 28 style folders (2019: 34). [C]
- New text files: readmes and credits per style (NSMBU `advances.txt`, MarioArcade FAQ and "things missing in MA"). These are not in the game code.

### Levels

- 247 level files (2019: 290). 7 are new: MarioArcade `level`, `lol`, `nsmb and smb1`, `weegeepies level` and `error …`; NSMBWiiSuperWorld
  `mariohjfhjh`; Renamed `Abacta's Collection`. [C]
- **8 Renamed levels are encrypted** ("Neoarc's Json Encrypted v0.3", same key as ThemeSettings). These are the first encrypted maps we have. [C]
- 44 levels changed. The 43 Classic stages are the same stages re-saved in map format v1.1–v1.8 (2019: v0.9), with Title, Creator,
  Revision and UniqueId filled in. [C]
- Gone: the 42 `Map/Download` community levels and 7 `DevelopmentShowcase` levels. [C]
- Level keys only 7.8 uses: `InitialX` / `InitialY`, `MapObject[].LeftToRight`. Type ids only 7.8 levels use: items 2103, 2110
  ("X or Mushroom" block contents) and 2800 (Mystery Mushroom). [C]

### In the rebuild

`Data\v7.8` is the 3rd data folder in both play copies (`dist\` and Downloads). A snapshot with all three folders loads **631/631**
levels (94 demo + 290 2019 + 247 7.8) with no errors. That includes the 8 encrypted ones. [C]

## Credits (7.8 `GameStateCredits`)

Headings: Project Name "Super fanmade Mario Bros." · Code Name **MarioV3** · since 2016.06.17 · Development neoarc · Project
Management (Clients / Servers / Bots) · Special Thanks (including the developer's wife) · Legendary Contributors · Contributors · Sprites ·
Musics · Beta Testers. The list is longer than the demo's (Sprites and Musics sections, about 100 names). `rhasya` (the 2019 updater host name)
is listed as a contributor. [C]

## Tools added

`recovery/tools/build_compare.py` (RTTI, imports, strings across exes), `content_diff.py` (Resources trees), `sprite_diff.py`
(sprite / ThemeSettings changes, reads the 2019 text table), `level_keys.py` (level JSON keys and type ids, reads encrypted maps),
and `factory_map.py --blocks` (inlined ctors, gated items).
