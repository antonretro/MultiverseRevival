# Multiverse Revival

A private preservation and reconstruction project for **Mario Multiverse** (internal name *SFMB*, by neoarc).
The goal: rebuild the game as clean, cross-platform C++ (Windows, **macOS**, Linux), recover what each released
build contains, and assemble an "ultimate" version with improvements, custom characters and a private revival server.

Original game © neoarc; Mario and related characters © Nintendo. This project is not affiliated with either.

## Ground rules

- **Never commit original or copyrighted files.** That covers exes, DLLs, Nintendo-based sprites/music/sounds, neoarc's levels and themes,
  Ghidra databases and decompiled output. `.gitignore` enforces this. The game loads assets from a user-supplied copy.
- Your own art (e.g. Paintra characters) may be force-added: `git add -f path`.
- Local git first. Back up to an external drive. No public uploads or download links.
- Mark every reconstructed function with its original address and how sure we are of it (`confirmed` / `inferred` / `guess`).

## Design decisions

- **One app, three modes** (Play / Editor / Settings) over one shared engine core. The original split into Mario.exe,
  MarioMapEditor.exe and MarioConfig.exe because the editor and config used Windows-only MFC. The rebuild drops MFC, so that reason is gone.
  Editor has instant test-play. A separate editor-only build stays possible from the same core.
- **Cross-platform from day one:** SDL2 + OpenGL platform layer; Windows, macOS (.app bundle), Linux.
- **Faithful mode first:** physics/movement must match the original. Improvements go behind options.

## Layout

```
recovery/
  bin/        original binaries, working copies (ignored)
  tools/      pe_triage.py, sfmb_map.py (level decoder), run_ghidra.ps1, ghidra_scripts/
  reports/    phase notes: toolchain, Demo 2.1 comparison, 2019 network layer
  export/     Ghidra function lists and pseudocode (ignored)
```

## Builds analysed

| Build | Game exe | Notes |
|---|---|---|
| 0.1.0 / 0.1.1 / 5.22 / 7.8 packages | same 2019-11-17 exe (VS2017) | 5.22/7.8 need a third-party patcher (not run) |
| Demo 2.1 | 2025-08-31 (VS2022) | newest engine; online layer compiled out; 30 levels, 1 theme |

## Tools needed

Python 3 (`pip install pefile capstone dnfile msgpack`), Ghidra 12.1.x with JDK 21.
