# Multiverse Revival — Build & Platform Rules (for Claude / Agents)

## 1. 3DS Releases MUST Use Single-File `MultiverseRevival.pak`
- **Never ship loose `Data/` / `Ours/` files for 3DS.** On real 3DS hardware, thousands of loose FAT32 files trigger FS IPC round-trips per `stat()`/`open()` and make even an empty stage take 1–2 minutes to load (Azahar hides this because it reads off PC SSD).
- `engine/platform/Vfs.cpp` (`mountSelf()` under `#ifdef __3DS__`) mounts `sdmc:/3ds/MultiverseRevival/MultiverseRevival.pak` automatically, keeping the full file index in RAM.
- `tools/make_release.ps1 -N3DS` already runs `make_3ds_data.py` → `make_pack.py` and packages only:
  - `3ds/MultiverseRevival/MultiverseRevival.3dsx`
  - `3ds/MultiverseRevival/MultiverseRevival.pak`
  - `cias/MultiverseRevival.cia`
- Keep the immediate boot loading screen + progress bar on `#ifdef __3DS__` in `app/main.cpp` (never gate `bootFrame(0)` behind a 100 ms delay on 3DS).

## 2. Title Screen Attract Mode (All Platforms)
- Do **not** let Mario auto-walk or die on the title screen (especially while the player is typing their name or editing their avatar). Keep `openAttract` in `app/main.cpp` as a peaceful camera pan (`viewer.setPlaying(false); viewer.setDemo(false);`).

## 3. Releases Include Live Play Data
- Keep Nintendo-derived assets (`Data/SM64`, `Data/SML1`, `Data/SML2Color`, original `Data/`) out of git, while release scripts (`tools/make_release.ps1`, `tools/ship.ps1`) pack them from `Downloads\Multiverse Revival\data_folders.txt`.
