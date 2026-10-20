---
name: multiverse-editor-feature
description: Add to the Multiverse Revival level editor - palette entry, object property field, tool, ribbon command, stage settings row - plus an editor_test check.
---

# Editor feature (game/editor/Editor.cpp, docs/editor.md)

Layout: world pass `renderWorld` (416x240: level, grid, markers in `drawOverlays`); UI pass `renderUi` (UI units:
`uiW()/uiH()`, ribbon `drawRibbon`, `drawStatus`, property panel, pop-ups in the 416x240 menu area). Mouse is in UI units;
`worldAt(sx, sy, wx, wy)` converts to world pixels.

- **Palette entry:** data comes from `docs/data/editor_palette.json` -> `python recovery/tools/gen_editor_palette.py` ->
  `game/editor/PaletteData.cpp` (generated; don't hand-edit). Icon = DesignPalette slot. Style hiding: `shownVariants`.
- **Property field:** `Editor::objectFields(o)` - `add({"Key", "Label", Field::Int|Float|Bool|Text|Enum|Choice, options, values, step, min, max})`
  under the type's `if`. Key = the original's level JSON key (docs/editor.md "Stored data"). Changes call `viewer_.objectsChanged()`.
- **Stage settings row:** `settingsFields()`; side effects in `settingsChanged(key)` (`viewer_.applySettings()` for Theme/GameTheme).
- **Ribbon command:** add `{"id", "Label"}` to `kHome` or `kGeneral`, handle it in `command(id)`, toggle look in `drawRibbon`'s `isOn`.
- **Tool:** `enum class Tool` + `toolNames[]` in `drawStatus` + mouse handling in `handleEditEvent` + cursor in `drawOverlays`.
- **Keys:** `handleEvent` (Edit mode block); keep the original's keys (Editor.h comment lists them).

**Test** (`tests/editor_test.cpp`, runs with the data folders): helpers `mouse()`, `keyDown()`, `click(ed, x, y)`, `count(raw, group, type)`.
Screen is 416x240 there (identity layout). Drive the editor, then CHECK the level JSON (`viewer.levelData()`).
Then `multiverse-ship`.
