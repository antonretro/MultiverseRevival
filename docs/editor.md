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
  - `AbilityFlag` (ability cards, int bit set, `engine/assets/AbilityFlag.h`): the remake's stage settings show the
    original's "Select ability flags" dialog as rows - an "Ability preset" row (SMB1 Classic 0, SMB3 0x11, SMW 0xb3,
    NSMB 0x6f1, Mario Run 0x4e8, SFMB 0x2b3 [C]) and one "Card: ..." Yes/No row per bit. Rows marked `*` are moves
    the remake does not have yet (the bit is kept and its card shows). A stage without the key shows and plays the
    default (1747, minus wall jump outside the NSMB family / Odyssey) [guess]; the first toggle writes the key.
    Long panels scroll with the focused row (arrows, wheel).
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

## Custom Enemy template editor (ours, B2)

Manage dialog > an "Enemy template X" row (Enter), the "New enemy template..." row or **T**. Right-click a placed Custom Enemy (3068)
> "Save as template" copies its template keys into a new template and sets the object's `TemplateID` (the original has "Save this
CustomEnemy as template" [C string]; a property-panel button is not built, only the right-click row). Code:
`game/editor/EditorEnemyTemplate.cpp` (data helpers `enemytpl::`, the screen `EnemyTemplateEditor`, the Editor glue),
`EnemyTemplateEditor.h`; `Mode::EnemyTemplate`. The keys and option lists are the original's (docs/object_index.md "C1"); the screen
layout is ours (the original's dialog is not decompiled).

- **Fields** (left, sections as in the original: Base, Appearance, Attack, Interaction, Transformation, plus "Sounds (ours)"): enums
  are written as ints, flags as bool, numbers as int / float. Unset keys show greyed with the game's default; only keys you change
  (plus `ID`) are written; keys the editor does not know stay in the template. New template: first free `Enemy1`, `Enemy2`...,
  BehaviorPreset 0, Behavior 2 (Walk), OnStomp 3 (Squashed), PixelArtID = the level's first picture.
- **Keys:** Up/Down row (PgUp/PgDn/Home/End), Left/Right change (Shift: x10), Enter types a number / the ID / a picture list (or steps
  an option), Del unsets the key, Ctrl+S saves, Esc cancels (nothing is written). Mouse: click a row's value (left half down, right
  half up, right-click reverses), click the label of a number / text row to type, wheel scrolls, click the buttons.
- **Pictures** (PixelArtID, -Walk, -Jump, -Throw: comma lists): Left/Right picks a single picture from the level's Texture list,
  **A** / "Next pic +" appends the next picture (animation frames), Backspace drops the last one, **D** / "Draw picture" opens the pixel
  art editor on the row's first picture (or a new one: Save adds its ID to the row) and comes back here. A picture saved there is in
  the level at once even if you then cancel the template.
- **Sounds:** MVR_SoundStomp / Hit / Die / Jump / Shoot pick from the demo's sound-effect names (empty = the game's default for the
  event); **P** / "Play" plays the selected row (its default when empty).
- **Preview** (right, 160x96 px room: floor, two walls, 16 px tiles): a real `CustomEnemy` built from the template being edited,
  ticking at 60 Hz, the current picture frame scaled to the hit box (flip, rolling rotation, frozen tint, hit blink), the hit box
  outline, HP bar, shots as orange dots; transforms switch to the template named by TransformID (read from the level list). Drag Mario
  (or `[` `]`) to test chasing, standing on and touching (Mario flashes red when hurt). Buttons / keys: **1** Stomp (Mario falls on it),
  **2** Fire, **3** Ice, **4** Shell (the result is printed), **R** Reset, **M** sound on / off (muted by default). The preview restarts
  whenever a field changes and after the enemy is gone. Mario always faces the enemy there [guess].
- **Save:** the working copy replaces the template's entry (or is appended) as one undo step, then `objectsChanged()`. A changed ID
  renames every `TemplateID` (all enemy lists, sub-stages) and `TransformID` that named it; an ID another template has is refused.
- **Tests:** `build/mvr_enemy_template_editor_tests <data folder>`: a template built field by field saves through LevelWriter and
  reloads equal, `resolveCustomTemplate` reads the same values, rename updates references, keys drive the screen, the preview moves
  and transforms.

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
