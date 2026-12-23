# .mmr — the Multiverse Revival level file (#122)

Status: implemented on branch `claude/mmr-format-774f72` (1.1 item, not in Beta 6). Code: `engine/assets/LevelFormat.h`
(kinds, names, list rules), `engine/assets/Level.cpp` (reader), `engine/assets/LevelWriter.cpp` (`encodeMmr`,
`encodeLevelFile`, `saveLevel`), `engine/assets/OriginalCompat.*` (classic export). Tests: `tests/mmr_format_test.cpp`
(`build/mvr_levels_mmr_tests <data folders...>`).

## Decision (Anthony, Dec 9 late)

- **Every new save is `.mmr`.** `.sfmb_map` is legacy: it still opens (official, old and Discord levels) but Revival
  never writes over one. Opening `X.sfmb_map` and saving writes `X.mmr` next to it.
- **Export for classic (2.1)** is the one place that writes the original's format for the player: a real button that
  strips the Revival-only data and says what it removed.

## Container

```
"Multiverse Revival Map|"            23 bytes, ASCII, no terminator
MessagePack(level JSON + "MMR")      the same encoder as .sfmb_map (sorted keys, smallest ints, float64)
```

The level JSON is exactly what a `.sfmb_map` holds (`levelToJson`: `Version` "Neoarc's Mario Map v2.4", 16-bit
`TileData`, object lists, `SubStage` list...). One extra top-level key:

```json
"MMR": { "Format": 1 }
```

- The reader (`parseLevelFile`) checks the header, decodes the MessagePack and **removes the `MMR` block** before the
  level sees it, so it is never an "unknown level field" and never reaches a classic export.
- A higher `Format` still loads: all level data is plain level JSON. Bump `Format` only when a later version changes
  what a key means; readers then decide per version.
- Revival-only data stays where it always was (in place, not a separate block): item `"Winged"` (#121), slope tiles
  0x300-0x305, custom blocks 900-907, new object types, the per-object `Layer`, `MVR*` / `Mvr*` fields, `CostumePool`,
  Revival styles (SM64, SML1, SML2Color, Wonder), ability-card bits above Super Jump, `Design.Bot`. This keeps one
  code path for play, edit, save, codes and upload, and an `.mmr` <-> `.sfmb_map` change never moves data around.

Why not just rename `.sfmb_map`? The own header keeps the original from ever mistaking an `.mmr` for its own file
(it would read Revival data it cannot play), and lets tools tell the two apart by content as well as name.

## Who writes what

| Action | Writes |
|---|---|
| Editor Save / Save as / auto-save (`MyLevels/.AutoSave/<name>.mmr`) | `.mmr` |
| New level, Duplicate, Edit a copy, Import level file, Neoarc "save as mine", level code -> MyLevels | `.mmr` |
| Editor File > Export level..., hub "Export level file" | `.mmr` (a copy, everything kept) |
| Editor File > **Export for classic (2.1)...**, the ribbon button, the save note's "Export classic" button, hub "Export for classic (2.1)" | `.sfmb_map`, stripped (`compat::exportClassic`) |
| Editor File > **Export for older versions (.map)...**, hub "Export as old .map" (GH-79) | `.map`, the plain JSON "Mario Map v1.6" of the releases before 2.1 (v5.22, v7.8), stripped further (`compat::exportOldMap`: newer objects, tiles above 255 and 2.1-only settings go, a style they lack becomes SMB); same `.classic` folder |
| Level codes (`MVR1-`/`MVR2-`), online upload | bJson inside the code (wire format, unchanged; see below) |
| Online / Discord downloads (`MyLevels/Downloaded/<Title> [<id>].sfmb_map`) | the server's bytes, as before |
| `mvr_level_compat --export` (tool) | `.sfmb_map`, only when it already works in the original |

Editor Import copies the picked file as it is (a legacy file stays legacy until it is saved). The classic export goes to
`MyLevels/.classic/` by default (the Windows picker opens there; without a dialog, on 3DS / Wii U / Android, it is
`MyLevels/.classic/<name>.sfmb_map`): never next to the player's levels, where `<name>.sfmb_map` may be their own 2.1
original. Dot folders are never listed as levels or packs.

Save pickers (`saveFileDialog(..., ext)`) **append** the extension: `World 1.5` -> `World 1.5.mmr`, `X.map` ->
`X.map.sfmb_map`, never a cut name. When the appended name already exists the game asks before replacing it (the
dialog's own overwrite prompt only saw the name as typed).

Save as onto a name another level already has (any kind, e.g. an unrelated `Foo.sfmb_map`) saves as `Foo (2).mmr` with a
toast saying so (`Editor::saveAsName`); the open level's own name is a plain save.

## Lists and names

Every list reads `.mmr`, `.sfmb_map` and `.map` (My levels, the Levels hub, the editor's Open list, stage packs,
built-in folders, Import old version, the open/save dialogs, sky / next-stage lookups: `.mmr` first).

A folder holding both `X.mmr` and `X.sfmb_map` (or `X.map`) shows **only `X.mmr`**: the old file stays on disk untouched
as the classic copy (`levelfile::dropLegacyTwins`, done on the listing in memory: no extra file stat, which matters on
3DS). Because of that rule, a level name counts as taken by a level of any kind: new names, copies, imports and renames
skip a stem that exists as `.mmr`, `.sfmb_map` or `.map` (`levelfile::stemTaken`).

Renaming or deleting `X.mmr` takes its hidden twin along (`Y.sfmb_map` beside `Y.mmr`, or both into the trash), so
the old file never reappears. Name matching follows the file system: case is ignored on Windows, 3DS (FAT32) and
macOS, not on Linux / Android (`levelfile::kNamesIgnoreCase`); the extension's case never matters (`X.MMR` is an .mmr,
and best times / upload records carry over for it too, `levelfile::legacyKeyOf`).

Known edge (by design): an auto-save made before `.mmr` (`.AutoSave/<name>.sfmb_map`) is still offered for restore.

## Save note

After a save the editor toasts `Saved X.mmr` (plus `(X.sfmb_map left as it was)` the first time a legacy level is
saved). When the level uses Revival-only features a second toast names them — `Revival only: wings on items, slopes,
SM64 style` — with an **Export classic** button that runs the classic export.

## Export for classic (2.1)

`compat::makeClassicExport` / `exportClassic` (on a copy; the open level is never touched):

| Revival data | In the classic file |
|---|---|
| slopes | converted: a staircase of ground blocks (`makeOriginalCopy`), main stage and sub-stages |
| ability cards above Super Jump (Double / Long / Triple jump, Slope slide...) | bit cleared, the original's bits stay |
| custom blocks, unknown tile ids | empty |
| objects of a type the original lacks | removed |
| `Layer`, `MVR*` object fields, item `Winged` | dropped |
| `MVR*` level fields, `CostumePool(Once)`, keys no original level has | dropped (sub-stages keep their own keys such as `Name`) |
| Revival style (SM64, SML1, SML2Color, Wonder) | `GameTheme` becomes `SMB` |
| `Design.Bot` | dropped |

The note: `Removed for 2.1: wings on items (3), Double jump card, slopes -> stairs (12 tiles)` or
`Nothing removed: it plays the same in 2.1`. The file is always the original's bJson (`Neoarc's bJson v0.1|`).
A level that already works in the original comes out key-for-key the same (checked over every shipped level).

## Online upload and level codes (checked, not guessed)

The upload sends a level code, and the server's parser (`server/mvr_server/levelcode.py`, `parse`) accepts only codes
whose body is the original's bJson (`MVR1`: `Neoarc's bJson` header required; `MVR2`: header-less MessagePack built
from it). Older Revival builds decode codes the same way. So codes and uploads **keep the bJson wire format**, made from
the same level JSON as the `.mmr` (nothing stripped: Revival players get wings, slopes...). A decoded code is saved into
MyLevels as `.mmr`. No server change is needed.

The upload record key is the level's file name in MyLevels (`X.mmr` once saved). `OnlineLevelStore::upload` also finds a
record made under the old name `X.sfmb_map`, and `saveUpload` moves it to the `.mmr` name, so "Update online" keeps
working for levels uploaded before `.mmr`.

## Not done here (follow-ups)

- Windows file association / icon for `.mmr` (#123).
- A server-side `.mmr`-native code version (`MVR3`) is not needed; only if the wire format ever has to carry something
  bJson cannot.
