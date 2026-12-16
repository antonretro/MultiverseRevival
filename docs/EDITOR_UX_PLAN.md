# Editor UX pass: one place per job (Anthony, 2026-12-16)

Anthony: "I just want to make the editor better ... not redundant buttons ... nice and easy to use", on PC, mobile, 3DS
and controller. References: Mario Maker 3DS (touch: parts strip on top, one character per tool: Mr. Eraser, Undodog,
Reset Rocket, Coursebot; L = eraser) and Mario Maker 2 docked (Y parts wheel, X menu, B undo, L/R erase / switch wheel,
stick = cursor; reviewers found it "acceptable, not ideal", so take the wheel, smooth the rest).

## The rule
- **The menu bar is the complete list.** Every command is in exactly one menu (no command in two menus).
- **Each command gets at most ONE other visible place**, chosen for the layout (ribbon, hotbar, panel, button).
- One name per command everywhere (menu, button, tooltip, F1 sheet).

## What the audit found (game/editor, Dec 16)
- One layout for every platform: the desktop shell is drawn as-is on Android (taps = mouse) and on the 3DS bottom
  screen (320x240, stylus = mouse). Pad mode only changes prompt text.
- Save/Open/New, Undo, Play test, Replay, Theme, Stage 0-4, Lock/Hide, Zoom are each in 3-4 visible places.
- Home / General / View ribbon tabs copy the menu bar. Themes has 4 labels ("Themes", "Game themes", "Style and
  theme...", the style chip). "Test start" (tool) vs "Start test" vs "From StartPoint" read alike.
- Dead code: Classic layout, Simple/Pro presets, "Find anything".

## PC (piece 1)
- Ribbon: Home / General / View stay (Anthony, Dec 16: "Keep, reorganize"), each with one job and no button in two
  tabs. **Home** = File (New, Open, Save, Save as, Import, Export 2.1), Edit (Undo, Redo, Find object), Play test (Play
  test, From cursor, From start point, In game, Replay, Set start point). **General** = the level: Style and theme +
  Stage settings, Stage (Main, Sub 1-4), Stage size, Level's own (Custom blocks, Pixel art, Enemy templates), Level bot.
  **View** = Zoom, Show (grid, boundary, trail, inputs), Hide, Lock, Editor size, Help (Shortcuts, About). Then the
  **parts palette** tabs (Blocks, Slopes, Items, Enemy, Gizmos, Events, Etc), each led by a fixed **Tools** group
  (Select, Eraser, Draw, Fill, Eyedropper, Hand).
- Title bar keeps Home (title screen), menus, level name, Undo / Redo, Play test. Status bar keeps Main/Sub, style
  chip, zoom. Right dock keeps Properties / Objects / Layers (lock, hide, grid) / History / Minimap.
- Menus lose their own duplicates (Replay only in Play; Preferences only in File). Missing from menus before:
  Custom blocks, About: added to File. Manage... is named "Pixel art and enemy templates...".
- **Done in piece 1** (branch claude/beta7-editor-ux1): the above. Still open for a later piece: Lock (Stage menu) and
  Hide (View menu) into one View > Layers place; the classic-layout dead code.
- Names: "Play test" (F5), "Play from cursor", "Play from start point" (F6), "Set test start point" (tool).
  "Style and theme..." is the only theme label; the UI look stays "Colour theme..." in Preferences.

## Touch / Android (piece 2)
- Anthony, Dec 16: make it like the 3DS version. **The same places as the 3DS bottom screen** (one layout to learn,
  one to build): parts strip on top (Parts / Edit), Style / Theme / hide-arrow on the left, Menu / Save / Eraser /
  Undo / Props down the right, Play at bottom-left. The 3DS top screen (whole-level overview) folds into the
  bottom bar: a tiny whole-level strip with a yellow camera box to drag, S / G to jump. Buttons >= 44 pt.
  Tap = place, drag = move, long-press = properties, pinch = zoom, two fingers = scroll. No ribbon, no menu bar on
  screen (Menu opens them as a sheet). Tablet: wider bar, optional docked Properties panel.
  Mockup: E:\mvr_tmp\b7base\mock_mobile_editor.png. Build order: 3DS and mobile share one "touch layout" code path.

## 3DS (piece 3)
- Like Mario Maker 3DS (Anthony's correction, Dec 16: "Shouldn't we also see the level on the bottom?"): the
  **editable level is on the bottom touch screen**, so the stylus places parts directly on it; the parts strip runs
  along its top edge and Eraser / Undo / Play sit on its side edges, sized for the stylus (no desktop menus at
  320x240). The **top screen shows a wider overview** of the level (or the play preview during a test).
  L = eraser (like SMM3DS), R = parts, Start = menu.
- Checked against the SMM 3DS manual (Nintendo EU e-manual, section 6 "Create a Course", p.13-14): touch screen =
  palette strip on top (set switch + pencil to rearrange), Style / Theme on the left, Main menu / Save-Load / Mr. Eraser
  / Undodog / Reset Rocket down the right, a course length bar at the bottom (slide to scroll, S / G jump to start /
  goal), play at bottom-left; arrows hide the side icons for room (section 7). Ours: the same places, Reset Rocket left
  to the menu (no hold-to-wipe button next to Undo), Props (the selected object's properties) in its slot.
  Mockup: E:\mvr_tmp\b7base\mock_3ds_editor.png (boxes only, no Nintendo art; the manual is never copied into git).

## Which layout (all platforms)
- Picked by the input in use, switching live: mouse -> PC layout; touch -> touch layout (3DS / phone / tablet);
  gamepad or TV remote -> controller layout. A setting can pin one.
- **Android TV box = the controller layout** (Anthony asked, Dec 16; not the PC one: no mouse, read from the couch),
  drawn TV-sized, and it must work with a **remote alone** (MXQ-style: D-pad, OK, Back, Menu): D-pad = cursor, OK =
  place, Back = undo / close, Menu = big on-screen menu with the parts wheel and Eraser in it. A mouse plugged in
  switches that box to the PC layout.

## Wii U and Wii (Anthony, Dec 16: "like the 3DS ... we don't want it too complicated")
- **Wii U:** the GamePad (854x480 touch) = the editable level with the touch layout (phone-sized version); the TV = the
  3DS top screen (whole-level overview / the game during a play test).
- **Wii:** the touch layout on the TV, driven by the Wii Remote pointer: point + A = tap, hold B + move = scroll,
  Minus = undo, Plus = play test, 1 = eraser, 2 = parts. Classic Controller / GameCube pad (no pointer) = controller layout.

## Simple mode (Anthony, Dec 16)
- "Simple" = the touch layout (3DS / mobile) on ANY platform, PC included (clicks = taps, wheel = zoom); "Full" =
  the cleaned PC layout. Same code path as touch, so nothing goes stale (the Classic lesson). Replaces the dead
  Simple / Pro presets (EditorShell setShellPreset).
- A real "Simple / Full" button in Menu everywhere, saved per player; first editor open asks ("Just want to have
  fun? Simple. Want every tool? Full."). Defaults: phone / tablet / 3DS = Simple; PC = asks; TV box = controller.
- Same level file either way; sub-stages, events, custom enemies stay reachable from Simple's Menu, not on screen.

## Controller (piece 4)
- A place, B undo, Y parts wheel (the inventory as a wheel / grid per category, L/R switch category), X menu,
  LB/RB hotbar slots (the hotbar shows itself while a pad is in use), LT/RT zoom, Plus play test, Minus box select.
  Every menu item reachable from X; nothing needs the stick-cursor on small text.

Each piece: small branch, build, shots, review, then the next.
