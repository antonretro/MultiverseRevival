# The original level editor (SFMB MapEditor v8.3, Demo 2.1) and the rebuild

Source: `MarioMapEditor.exe` from SFMB-DEMO2.1. Method: PE resources (ribbon XML, dialogs, menus, accelerators, string tables),
strings, RTTI, and disassembly of the palette builder and two data tables. [C] = confirmed, [I] = inferred.
Data extracted from the exe: `docs/data/editor_palette.json` (every palette button), `docs/data/editor_enums.txt`
(every enum label list, in index order), `docs/data/tile_names.txt` (internal names of tile ids 0–256).

## Architecture [C]

An MFC MDI app with a ribbon. It links the whole game engine (all factories and enemy classes) plus editor-only classes:
`DesignStage`, `GameStateDesign`, `GameStateDesignPlay`, `PaletteCtrl`, `CPropertiesWnd`. Neither `Mario.exe` build has a
level editor of its own (only GameStateDesignPlay / GameStateUIDesign). The rebuild puts the editor inside the game,
as the user asked, drawn in the game's own UI style.

## Ribbon [C]

- **Home**
  - File: New, Open, Save as, Save.
  - Edit: Undo, Redo, Manage PixelArt, Manage CustomEnemy Template, Manage GameThemes.
  - Play test: Start test, Stop test, From StartPoint, In game.
  - Options: Show inputs, Show trail, Show boundary, Config.
  - Etc: About.
- **General**
  - Tools: Selection Tool, Eraser.
  - Lock from selection: Tiles, Items, Objects, Semi Solids, Liquids, PixelArts.
  - Hide from screen: the same six.
  - Stage: Main Stage, Sub1–Sub4.
- **Palette tabs:** Blocks/Platforms, Items, Enemy, Gizmos, Events, Etc (below).
- **Property grid** (dockable) and a **status bar** showing mode, object name, GAME xy, TILE xy, Main/Sub1–4 and Camera.
- No real layers (only the six lock/hide groups) and no minimap [I].

## Tools and keys [C]

- **Drawing and tools**
  - Clicking a palette button arms "Draw".
  - Other modes: Select, DragMove, Resize, PlayBot (where a test starts), Pick.
  - Eraser: E.
  - Fill is a right-click command, "Fill here with selected Tile".
- **Editing**
  - Undo/redo use a snapshot buffer.
  - Cut, copy and paste use a private clipboard format.
  - Ctrl+F opens the object list.
  - Auto-save goes to `Resources\Map\.AutoSave`.
- **Keys**
  - Play-test: F5 play, Shift+F5 stop; Space or a double-click also plays.
  - Editing: Esc cancel, Del delete, F2 live text edit, arrows scroll.
  - Stages: `` ` `` main stage, 1–4 sub stages.
  - Object toggles: + or P PowerUp, * or W Winged, - or O quick property.
  - Usual Ctrl keys: C/X/V, Z/Y, N/O/S/P.
- **Play-test**
  - "Start test" runs in the editor (GameStateDesignPlay); "From StartPoint" starts from the level's start point.
  - "In game" saves, then starts `Mario.exe -t "<path>"`. The level must be under `Resources\Map\`.

## Palette [C]

The layout is hard-coded in the editor. Icons are slots in `DesignPalette.png` (16×16 slots of 32×32 px), taken from the
style's folder first, then `Resources/Sprite`. A button can hold several types (shown as `/`). Full list with names and
icons: `docs/data/editor_palette.json`.

- **Blocks, Platforms**
  - Blocks: tiles 1, 2, 6, 121, 5, 3, 102, 64, 152, 120, 66, 4, 168/6061, 136, 138, 256.
  - Platforms: 1027; 1021/1013/1019; 6003; 6010; 1016; 6005.
  - Etc: 145; 1026.
- **Items**
  - Coins and classic power-ups.
  - Keys, suits and "or Mushroom" (progressive) variants.
  - Modern and uncommon power-ups.
  - POW / P-Switch / Spring / Light Block, and harmful mushrooms.
- **Enemy:** Classics, Water squads, Extends, Bosses, Custom Enemy (3068).
- **Gizmos:** For movement (pipes, vine, door, …), Hazards, Blocks (message, on/off), Decorations (liquids, signs, text, pixel art, …).
- **Events:** Start & End, NPC, Environments (wind, rain), Camera/Stop points, Etc (generators, BGM area, warps).
- **Etc:** Vehicles (Cloud, Clown Car, Yoshi ×4, Shoe), Helmets (Buzzy and Spiny shells).

Types not on the palette include 6014/6015 (Loop Gate/Correct-Way), 6058, 6060 and 3049. The style's
`UnsupportedTypes` (SMB: 3049) blocks use [C]; hiding them from the palette is [I]. The rebuild's palette hides a style's
unsupported types and the suits missing from its `SupportedPowerUps` (Mario's entries; `game/states/StyleRules`). Item -> power-up
names follow the palette names (Super Leaf = Raccoon, ...) [I]; the names are the v5.22 power-state table `FUN_00408790` [C].

`Design.sprite` frames are canvas overlays, not palette icons: the GO! start marker, STOP signs, arrows, resize
corners, selection dashes, wind/rain, teleporter rings.

## Stored data [C]

- **Groups by type id:** tiles < 1000 (and 256); MapObject 1xxx (int tile X/Y); Item 2xxx (only `Type` and
  `Index` = row × width + col); Enemy 3xxx, EventObject 6xxx and Vehicle 8xxx (float pixel X/Y); Helmet 9xxx.
- **Enemy keys:** `PowerUp`, `Winged`, `IsEmptyShell`, `Direction`, `MoveDistance`, `Speed`, `Length`, `InitialAngle`,
  `MoveMode`, `RealType`, `CanFire`, `CanThrowHammer`, `ThrowType`, `IsHomingMode`, `ChainedToStake`, `Ignited`,
  `CirclingBuddies`, `IsAnger`, `SubType`, `InitialDirection`, `MoveType`, …
- **Pipe 1001:**
  - `Length`; `Direction` (1 ↓, 2 →, 4 ↑, 5 ←); `Color` 0–3;
  - `PipeType` 0–6: None/Bonus/InStage/WarpZone/SubStage/End/Cannon;
  - `StageName`, `ExitIndex`, `UseAsExitIndex`.
- **Door:** `PairIndex`, `Locked`, `StageName`, `ResetStage`, `PSwitchDoor`, `IsEndOfStage`.
- **Lift:** `BridgeType` 0–14, `Length`, `MoveDistance`, `MoveDuration`, `AnchorHeight`, `IsShortSize`.
- **Stage settings:**
  - Size and time: `MaxPage` (default 16), `MaxVerticalPage` (1), `Time` (-1 = unlimited), `Gravity`.
  - Scrolling: `AutoScroll` 0–15 (Horz/Vert speeds, Custom with X/YSpeed, Dynamic).
  - Liquid: `LiquidLayer` 0–4, `LiquidLayerHeight`.
  - Environment and flow: `Environment` 0–6, `EntranceType` 0–3, `RestartBGMMethod` 0–2.
  - Links: `NextStageName`, `SkyStageName`, `CanGoBack`.
  - Players: `AbilityFlag`, `PlayableCharacters`, `InitialLifeCount`, `MaxHP`, `HideHUD`.
  - Look: `BackgroundColor`, `Theme`, `GameTheme`.
  - Info: `Tags` (30 fixed), `Title`, `Creator`, `RandomSeed`.

## Saving [C]

- **Format:** bJson + MessagePack; `Version` = "Neoarc's Mario Map v2.4".
- **TileData:** base64(zlib(uint16 LE)), row-major.
- **Encoding:** keys sorted at every level; floats are float64.
- **Always written:**
  - `Design{Camera{X,Y}, PlayBot{X,Y}}`;
  - Enemy, EventObject, Helmet, Item, MapObject, SubStage, Vehicle, TileData and Version, written as null when empty;
  - the main stage also always has Title, Texture and CustomEnemyTemplate.
- **Rebuild:** `engine/assets/LevelWriter` writes this. All 94 Demo 2.1 levels re-encode byte for byte.

## Rebuild status

See `game/editor/Editor.h`. In the game's UI style at 416×240. Tabs and panels follow the original ribbon; keys follow the
original where they don't clash with play controls.

## Pixel art editor (ours, R5)

Manage dialog (Home > Manage, or Edit > Manage) > pixel art row, or **N** / "New pixel art..." row. Code:
`game/editor/PixelArtEditor.cpp` / `.h`; hook in `Editor.cpp` (`openPixelArt`, `commitPixelArt`, `Mode::PixelArt`).

- **New:** size chooser, width and height 1..64 (Up/Down row, Left/Right +/-1, Shift +/-8, Enter create, Esc cancel).
  The 64 px limit is the largest picture in the shipped levels; the original editor's own cap is not in the decomp [I].
- **Edit:** a zoomed pixel grid with a checker behind transparent pixels. Tools: Pen (1), Erase (2), Fill (3), Pick (4).
  Right mouse button erases. Arrows move the cursor, Space paints, Shift+arrows paints while moving.
  Colour: 16-colour palette strip (click, or `[` / `]`), R G B A bars (drag or click; Tab then Up/Down picks a channel,
  Left/Right changes it, Shift for 16). Hex value shown. HSV bars are not built [ours, not done].
- **Actions:** Undo / Redo (Ctrl+Z / Ctrl+Y or Ctrl+Shift+Z, or the buttons), Flip H (H), Flip V (V), Clear (Backspace / Delete),
  Save (Enter or Ctrl+S, or the button), Cancel (Esc or the button; the picture is not saved).
  One stroke, fill, flip or clear is one undo step. Undo history is kept for the open picture only.
- **Save:** writes the `Texture` entry `{ID, Width, Height, DataType "ZippedBase64", Data}`. Data = base64(zlib(RGBA rows
  top to bottom)), the encoding `game/objects/PixelArt.cpp` reads [C, checked against all 400 shipped pictures].
  A new picture gets ID `ArtN` (first free N); IDs cannot be renamed here yet.
- **Not done:** no palette import from the original, no picture gallery, no per-pixel alpha slider beyond the A bar,
  no touch / gamepad (keyboard and mouse only, as asked).
- **Tests:** `build/mvr_pixelart_editor_tests <data folder>`: encode / decode, the game's loader reads the editor's entry,
  pencil / fill / flip / clear / undo / redo, keys, and a save-and-reload round trip of a level with a new picture.
  The on-screen layout has not been looked at in a window; check it with a screenshot before calling it finished.
