# Phase 1 — Binary triage and toolchain identification

Inputs (original zips in Downloads are untouched; working copies live in `recovery/bin/`):

| File | v0.1.1 package | v5.22 package |
|---|---|---|
| Mario.exe (5,011,968 B) | `601CBD1B…` | **identical** |
| MarioConfig.exe (5,732,352 B) | `E8F224CF…` | **identical** |
| MarioMapEditor.exe (9,732,608 B) | `2D77796D…` | `270C57BA…`, differs by 38 bytes in 9 spots |
| Patch/MarioMultiversePatcher.exe | — | .NET (NAudio, DarkUI), from a third party ("Impatient") |

Both packages ship the **same 2019-11-17 build** of the game. It is v5.22 as shipped. The README says to
run the third-party patcher on both Mario.exe and MarioMapEditor.exe, but the patcher targets 7.8 (R6818) and refuses this Mario.exe.
The 38 differing editor bytes are the patcher's own editor edits, already applied. See "The patcher" in `v78_findings.md`.

## PE headers (all three game exes)

- x86 (i386), PE32, Windows GUI subsystem, image base 0x400000, ASLR+NX, not large-address-aware.
- Linker 14.16 → **Visual Studio 2017 v15.9** (Rich header: linker/C++ build 27030).
- Timestamps: Config 16:25:34, Mario 16:25:43, MapEditor 16:26:50 (2019-11-17 UTC). One solution, one batch build.
- PDB paths: `C:\MyProjects\Game\MarioV3\Output\Release\{Mario,MarioMapEditor,MarioConfig}.pdb`. No PDBs shipped.
- No packer: normal section layout, `.text` entropy around 6.4–6.5.
- Mario.exe sections: .text 3.5 MB, .rdata 0.97 MB, .data 0.33 MB, .rsrc tiny, .reloc 0.24 MB.

## Confirmed (direct evidence)

| Area | Finding | Evidence |
|---|---|---|
| Language | C++ | MSVC RTTI (`.?AV…@@`, 495 classes in Mario.exe), `std::function`, `shared_ptr`, `std::thread` launch-pads, ConcRT |
| Compiler | MSVC 2017 (v141 toolset), static CRT | Linker 14.16, Rich IDs; no MSVCP/VCRUNTIME imports |
| Engine | **Custom in-house engine.** No commercial engine found | Engine classes: `RenderManager`, `SpriteManager`, `Sprite/SpriteFrame/SpriteAnimation`, `InputManager`, `SoundManager`, `UIManager`, `ThemeManager`, `ResourceHolder`, `Collider`, `PhysicalProperties`. No Unity, GameMaker, Clickteam, SDL or Allegro signatures in the 2019 exe |
| Utility lib | Author's own "Na*" library | `NaString`, `NaException`, `NaCurl`, `NaCurlDownloader`, `NaCustomTexture`, `NaPropertyObjectBase`, `NaProgramProtector` |
| Graphics | **Two renderers:** Direct3D 9 + D3DX9 (June 2010 SDK, `d3dx9_42`) **and** legacy fixed-function OpenGL 1.x | Imports `Direct3DCreate9`, `D3DXCreateSprite/Texture/Font`; `glBegin/glEnd/glOrtho/wglCreateContext`; classes `DirectXManager`, `DirectXHDManager`, `OpenGLManager` |
| Input | DirectInput 8 | `DirectInput8Create`, `DirectInputManager`, `ControllerBase` |
| Audio | FMOD Ex (C++ API) | 21 `FMOD::System/Sound/Channel` imports, `FModManager` |
| Networking | libcurl 7.54.0-DEV + OpenSSL 1.0.1t (static, "vs2015" build), Winsock, LDAP via curl | Version strings; `Server*`, `TransactionManager`, `Updater/UpdaterV2` |
| Compression/images | zlib 1.2.8, libpng 1.6.35 (static) | Copyright/version strings |
| Other | Discord integration (`DiscordManager`), crash dumps (`MiniDumpWriteDump`) | Classes and imports |
| Editor/Config UI | **MFC** (Feature Pack: Ribbon, PropertyGrid, docking) + GDI+ | `CMFCRibbon*`, `CMFCPropertyGrid*`, gdiplus/uxtheme imports |
| Game architecture | GameState state machine + GameObject class hierarchy | `GameStateBase` → ~45 states; `GameObjectBase` → `EnemyObjectBase`, `ItemObjectBase`, `MapObjectBase`, `EffectObjectBase`, `BackgroundObjectBase`, `VehicleObjectBase`… |

## Educated guesses (likely but not proven)

- **The game code is all one developer's or one team's own codebase, shared by all three exes.** The PDB root and build times match, and the game classes also appear in the editor's RTTI.
- **Renderers can be swapped at runtime (D3D9 / D3D9-HD / OpenGL).** That would explain why both APIs are imported. MarioConfig probably picks one. `glut.dll`/`glut32.dll` are shipped but **not imported** and may be leftovers.
- **"MarioV3" is the engine/project generation.** The itch.io archive lists a "V3" release.
- **The 9 MapEditor byte edits look like branch-flips/NOPs (`74`/`75`/`E9` = jz/jnz/jmp).** **Resolved:** they are the patcher's table for the 7.8 (R6818) editor. In this 5.22 editor they land mid-instruction.
- **Unused DLLs.** The 5.22 package ships `SDL2.dll`, `libpng16.dll`, `zlib1.dll` and `discord_game_sdk.dll`, but **none of the shipped exes import them**. The patcher does not explain them: it only writes its byte edits. They probably came from a newer build's folder.

## What this means for source recovery

- Native, unpacked, unobfuscated MSVC x86 with **full RTTI** is close to the best case for Ghidra. Class names, vtables
  and inheritance can be recovered from RTTI (Ghidra's RecoverClassesFromRTTIScript). Function names cannot. Those must be inferred.
- Large chunks are known third-party code: CRT, STL, MFC, curl, OpenSSL, zlib and libpng. They should be identified (FID/signatures)
  and **excluded** from the rebuild. They can then be linked as real libraries, which shrinks the game-specific code a lot.
- Next steps:
  1. ~~Inspect the .NET patcher statically.~~ Done, see `v78_findings.md`.
  2. Run Ghidra headless (JDK 21 from Android Studio) on Mario.exe, with RTTI class recovery.
  3. Export functions by class or subsystem, keeping the original addresses.
