# Phase 1b — Demo 2.1 (2025) vs 2019 build

Source: `Downloads\SFMB-DEMO2.1` (left untouched). Working copies are in `recovery/bin/demo2.1/`.
Raw data: `pe_triage_demo2.json`, `strings_*.txt`, `funcnames_*.txt`.

## 1. PE / compiler / layout

| | 2019 (`MarioV3`) | Demo 2.1 (`SFMB-Demo`) |
|---|---|---|
| Link time | 2019-11-17 | **2025-08-31** (all 3 exes linked within 30 s) |
| Toolchain | VS2017 15.9 (linker 14.16, build 27030) | **VS2022 17.14** (linker 14.44, build 35214) |
| Arch | x86 PE32, base 0x400000, ASLR/NX | same |
| PDB root | `C:\MyProjects\Game\MarioV3\…` | `C:\MyProjects\SFMB-Demo\…` |
| Mario.exe size / .text | 5.0 MB / 3.5 MB | **9.6 MB / 7.0 MB** |
| MarioMapEditor.exe .text | 5.3 MB | 6.6 MB |
| MarioConfig.exe .text | 2.7 MB | 4.5 MB |

"SFMB" = *Super Fan-made Mario Bros*. The 2019 binary's Firebase URL is `superfanmademariobros-…firebaseio.com`.
The demo is the same author's codebase ("Made by neoarc", `Na*` library) in a new, separate project/output folder.

## 2. Code size and function counts

- `.text` almost doubled (3.5 → 7.0 MB). About 1.5–2 MB of that is MFC/GDI+/OLE, which is **now linked into the game exe**.
  That is confirmed: 143 `CMFC*` RTTI classes plus UxTheme/OLEACC/WINSPOOL imports. The rest is new game code.
- Exact function counts: 2019 is being exported by Ghidra now. Demo 2.1 needs its own Ghidra pass (queued next).

## 3. RTTI / classes (game-specific, with STL/MFC/ConcRT filtered out)

- 2019: 351 · Demo: 463 · **shared: 296**. 55 gone, 167 new.
- **Gone (compiled out, not hidden):** the whole online/community stack.
  `ServerRequest`, `ServerAuthInfo/Info/RegisterTicket/Transaction/UserInfo`, `TransactionManager`,
  `Updater`, `UpdaterV2`, `UpdateVisualizer*`, `NaCurlDownloader`, `StageMetaInfo`, `StageCommentInfo`, `StageModeratorRating`,
  `StageRecordInfo`, `StageTagInfo`, `GameStateWorldStage(+DirectPlay)`, `GameStateRegisterUser`, `GameStateProfile`,
  `GameStateAvatarPaint`, `GameStateShowcase`, `GameStateAppUpdate`, `UIWorldStageButton`, `PCInfo`, `DiscordMember`.
- **Renamed/refactored (same feature, new code):** `Background*` → `Bg*` (`BgLayer`, `BgObjectDefine`, …);
  `HammerBrothers` → `HammerBro`/`HammerBroBase`; `Bloober` → `Blooper`; `Turtle` → `Koopa`; `FrameSkipper` → `NaFrameSkipper`;
  `LoopFlag/LoopHandler` → `LoopGate/LoopResetter/LoopCorrectWay`.
- **Demo-specific replacements:** `GameStateWorldStageDemo`, `DemoStageMetaInfo`, `UIDemoWorldStageButton`, `DemoServerRpc`.
- **New engine architecture:** `GameObjectFactoryBase` + `EnemyFactory/ItemFactory/EffectFactory/MapObjectFactory/VehicleFactory/BulletFactory`,
  a standalone `Physics` class, `EventManager`, `Logger/NaLogger`, `InputConfig/JoypadConfig`, `NaEncryptedString`.
- **New content:** about 60 new object classes, e.g. `Peach`/`Toad`/`Luigi` `CharacterDefine`, `DryBowser`, `Rex`, `CharginChuck`, `Pokey`,
  `BanzaiBill`, `RotoDisc`, `OnOffButton`, `Heart/HeartContainer`, `GameStateLoseHP`, `GameStateMiniGame`, `GameStateSpeech`.

## 4. Subsystems

| Subsystem | Present in Demo 2.1? | Evidence |
|---|---|---|
| Rendering | **Yes, extended.** D3D9 + D3DX9 + **D3DCompiler (HLSL shaders)** + OpenGL 1.x + GLU mipmaps | Imports `D3DCompile`, `gluBuild2DMipmaps`, `glScissor` |
| Physics/collision | **Yes, refactored** into a `Physics` class; `Collider`, `PhysicalProperties` kept | RTTI |
| Audio | FMOD Ex **plus BASS/BASSMIDI** (MIDI BGM with soundfonts) | `bass*.dll` imports, `BassManager`, `Resources/Soundfont`, "alternative BGM mode" string |
| Input | DirectInput 8, new rebindable config | `InputConfig`, `JoypadConfig`, `NaInputCommand` |
| Level editor | **Separate full MFC editor exe shipped** (larger than 2019), plus `MapEditorConfig`/`SpriteEditorConfig` | MarioMapEditor.exe 11.8 MB, RTTI |
| Networking | **Reduced.** curl+OpenSSL still statically linked, but all SFMB server/Firebase/glitch endpoints are gone. Only Discord API URLs remain, plus one RPC: `DemoServerRpc::GetDemoStageList` | URL diff: 9 → 5, none game-server |
| Discord | Yes, now via official `discord_game_sdk.dll` (`NaDiscordBuddy`) | Import `DiscordCreate` |

## 5. Strings referencing restricted features

- Explicit: **"This build is DEMO2 and has limited features."**, version tag `DEMO2 (r%s)`, `DEMO2 Testers`, `Demo User`,
  `Demo Stage World (%d)`, `DemoPlay`, `\Mario Multiverse DEMO`.
- No strings were found for the removed online features (`ServerRequest::*`, `UpdaterV2::*`, `GameStateRegisterUser::*`, upload/comment/rating).
  In 2019 these appear as `__FUNCTION__` log strings (75 of them). Their absence means the **code is not in the binary**. It was not just switched off.
- `ENGINE_UNLOCKED_FINISH`, `UnlockCondition`, `Locked`/`Unlock` look like **in-game** door/unlock mechanics. They are not demo gating. (Educated guess.)

## 6. Shared structure

- 296 shared game classes. Base hierarchy is unchanged: `GameObjectBase`, `EnemyObjectBase`, `MapObjectBase`, `GameStateBase`, `UIBase`, managers.
- About 50 shared `Class::Method` log strings (e.g. `GameStateWorldStageDemo::LoadWorldStageList` mirrors `GameStateWorldStage::LoadWorldStageList`).
- Byte-level function matching is **not useful**. Two compilers (14.16 vs 14.44) produce different code for identical source.
  Matching has to go through RTTI vtables, strings and call graphs (BinDiff/Ghidra Version Tracking) once both Ghidra databases exist.

## Verdict

**Demo 2.1 is a separately compiled demo target of a much newer (2025) engine revision. It is not the 2019 game with features switched off, and not a cut-down engine subset.**

- *Confirmed:* the core engine (rendering, physics, objects, audio, input, editor) is **present and larger/newer** than 2019.
- *Confirmed:* the online/community layer (accounts, stage upload/download/browse, comments, ratings, auto-updater)
  is **absent from the code**. It was compiled out, probably via a DEMO build configuration, and replaced with demo-specific classes.
  That code is not recoverable from Demo 2.1. The 2019 build is the only source for it.
- *Confirmed:* content is also trimmed at the data level. About 809 resource files ship, against about 7,000 entries in the full packages.
- *Not yet determined (existence ≠ accessibility):* whether the demo exe has **reachable gates** on features whose code exists.
  Examples: editor save/upload, test play, world count, characters.
  The class existing proves the code is there. It does not prove the player can reach it.
  Next step: use Ghidra to find xrefs to the "limited features" string and to `GameStateWorldStageDemo`/`DemoStageMetaInfo`, and read the branch conditions.

## Implication for recovery

- Use **Demo 2.1 as the primary base** for gameplay, engine and editor. It is newer, has more content, and the cleaner factory architecture is easier to reconstruct.
- Use **2019 Mario.exe** only for the online/updater layer and for the classes that changed (Background*, Turtle, …).
- Demo 2.1 needs its own Ghidra pass. Afterwards, port names from one database to the other with Ghidra Version Tracking.
