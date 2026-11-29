# Style pack check (2026-11-29)

Run: `mvr_theme_sweep <out> <every Data folder> --only "<style>"` (tests/theme_sweep.cpp) renders one sample level per
theme. All 10 installed packs (see `docs/style_packs.md`) **load and render** their Overworld sample correctly (tiles,
background layers, blocks, pipe, enemies, items, ground decorations); looked at as images, none broken.

| Style (pack) | Themes drawn | Notes |
|---|---|---|
| Construct SMW | 170 | 14 themes without a BgColor definition use the default sky colour; 1 has no background |
| Creepers_NSMBU | 75 | 12 themes fall back to the Overworld tiles; 4 missing layer pictures (FarBackground8, GhostHouse, PipeAuto, SkyG(); 4 colour-only backgrounds |
| NSMBDS | 39 | Underwater has no background picture |
| SMASSMB3 | 40 | GhostHouse and Underwater have no background picture |
| SMB2AS | 54 | Castle, GhostHouse, Underwater have no background picture |
| SMBPlus | 12 | small pack (12 themes); some themes have no BGM and play Overworld |
| Super Mario Land 2 (SML2 Up-To-Date) | 38 | Castle, GhostHouse, Underground, Underwater have no background picture |
| SML2DX | 22 | complete |
| Sonic ig idk | 48 | 5 colour-only backgrounds; 4 missing background pictures |
| Gameboy sml (Super Mario Land v1.2) | 39 | 4 missing background pictures |

"No background picture" is a pack gap, not a loader bug: the pack's ThemeSettings names a layer whose PNG is not in
the pack, so the theme shows its sky colour (the style's missing-theme rules in `docs/style_fallbacks.md` apply).

## Not checked / known
- The clash rename (a pack whose style name is already an official style, e.g. `SML2` -> `SML2 (Up-To-Date)`) is
  implemented in `StyleCatalog::setDataDirs` but none of the 10 packs clashes, so it has no real test case yet.
- Playing a level in each pack (physics modes: SMW, SMB3, "sml", Classic) was not done; the sweep only renders.
- `mvr_theme_sweep` crashes at exit for some styles (SML2DX, and the official SML2Color too) *after* writing all
  pictures; it is not caused by packs (official SML2Color does the same). Not investigated.
- Pack `NSMBDS`, `SMB2AS`, `SML2DX`: the pack names no author (ThemeSettings Manager "YOU"), so `pack.json` says so.
