# UI kit from AntonCut (anton-ui) for Multiverse Revival

What we take from Anthony's AntonCut video editor and its shared kit, `anton-ui`
(`Documents/Projects/anton-ui/crates/anton-ui/src/theme.rs`, AntonCut's `toasts.rs`), and how it maps onto our C++
UI. **Ideas and look only, no code**: anton-ui is Rust/egui, Multiverse stays 100% C++/SDL2 for the console ports.

## 1. Colour tokens

anton-ui has near-black backgrounds in three steps, windows one step lighter so they read as floating, one accent
colour for everything that is "on", and two text tones. Our token table (`game/editor/EditorLook.h`) maps it like
this. It becomes a seventh theme, **AntonCut**, and the default.

| anton-ui | Value | Use there | Our token |
|---|---|---|---|
| `BG0` | `#0B0B0D` | viewer, timeline, page backgrounds | `bg` |
| `BG1` | `#151518` | panels | `panel` |
| `BG2` | `#1E1E22` | bars, headers, strips | `panelAlt` |
| `WINDOW` | `#222227` | floating windows, menus | `window` (new) |
| `LINE` | `#2C2C32` | dividers, panel edges | `border` |
| `TEXT` | `#E4E4E9` | text | `text` |
| `DIM` | `#8A8A94` | second text tone, hints | `textDim` |
| `ICON` / `ICON_OFF` | `#C4C4CC` / `#505058` | icons at rest / disabled | tool-icon tint (new `icon`, `iconOff`) |
| `accent()` | `#E60012` (AntonCut Red; user can pick 5) | selected, on, focus | `accent` |
| `FILL` / `FILL_HOVER` / `FILL_PRESS` | `#28282E` / `#35353C` / `#404048` | buttons at rest / hover / pressed | `button`, `hover`, `press` (new) |
| `OK` / `WARN` | `#48C778` / `#F0B232` | status | `ok` (new), `marker` |
| problem red | `#EB6058` | failed messages | `danger` |

Accent choices offered in Preferences there: AntonCut Red, Anton Blue `#4F8CFF`, SMW Gold `#F59E0B`, Arcade Orange
`#FF7A1A`, Studio Purple `#A855F7`. We offer the same list as View > Accent colour (on top of the theme).

## 2. Shape and spacing

- Corners: 4 px small controls (buttons, fields, chips), 6 px cards and panels, 8 px windows. SDL2 has no rounded
  rectangles: we draw them as horizontal spans (like SceneTransition's circle), in UI units, so they stay sharp.
- Toolbar controls 24 px tall, 8 px side padding; panel title strips 26 px; tab strips 26 px; folding section
  headers 30 px with 6 px between sections. In our UI units (about 3 px per unit at 1080p) that is roughly 8 / 9 / 10
  units: our 12-unit menu bar and 11-unit rows are already close.
- Item spacing 6 x 4, button padding 8 x 3, window margin 12.
- Windows: 1 px light rim, soft drop shadow (offset 0,8, blur 24, black 50%); menus and pop-ups a smaller one
  (0,4, blur 12). We fake the blur with 3 stacked translucent rectangles.

## 3. Type

- Segoe UI for body text (12 pt), semibold for titles (12.5 pt) and headings (14 pt), 10.5 pt for small text.
- Ours: the editor already has a smooth TTF UI font (`uiText`) besides the game's pixel font. Keep both: View >
  Smooth UI font picks; panel titles use the bold size, hints the small size. Text over the level stays outlined
  (BitmapFont::Style::Outline).

## 4. Widgets to port

| anton-ui piece | What it looks like | Our version |
|---|---|---|
| `header_strip` / `panel_title` | `BG2` strip, title left in semibold, dim hint right | dock panel titles (Objects, Props / Layers, Themes) |
| `segmented` | equal tabs on a `BG0` strip; chosen one a rounded accent pill that **slides** (0.16 s) to the new tab; hover fades in (0.14 s) | dock tabs (Props / Layers), palette category chips |
| `section_header` / `section_body` | folding band with a turning chevron, accent dot when values differ from defaults, reset button; body a slightly darker card | Props panel groups (Position, Behaviour, Contents) |
| `prop_row` | fixed 92 px name column, dim when default, bright when changed; control fills the rest | property rows: label dim unless the value differs from the default |
| `animated_switch` | pill switch, knob slides, track fades to accent | Bool fields (Winged, PowerUp, Hide HUD) instead of `<On>` text |
| buttons | `FILL` rest, lighter on hover, lighter again pressed, 1 px white-12% edge, bright focus edge | tool strip, dialog buttons, menu rows |
| toasts (`toasts.rs`) | bottom-right stack of up to 3 cards (`BG2`, `LINE` edge, 6 px corners, shadow), 3 px accent bar on the left, red bar for problems; 4 s life (8 s for problems), fade over the last 0.6 s; a "Deleted ..." note gets an Undo button | editor toasts move from the top centre to a bottom-right stack, same timing, Undo on deletes |
| `status_bar` | 24 px bottom bar, dim text | our status bar (already there) |
| `empty_hint` | centred dim one-liner in an empty panel | "No settings" / empty Favourites / empty search |

## 5. Motion

Everything eases over 0.12 to 0.16 s: hover washes fade in, the chosen tab pill slides, switches slide, section
chevrons turn. We do it per widget with a small `ease` value stored per hit id and moved toward its target each frame
(`v += (target - v) * 0.35`), and keep Options > Reduce motion (no slides, instant changes).

## 6. Keyboard focus

anton-ui uses egui's focus with a bright edge (`FOCUS`, light grey 67%) on the focused control. Ours: the pad cursor
and arrow keys already move between rows; add the same 1 px light focus rim on the focused dock row, menu row and
dialog button, so keyboard and controller users see where they are.

## 7. Order of work (Beta 4.1)

1. Tokens: the **AntonCut** theme (default) plus the new `window`, `button`, `press`, `icon`, `iconOff`, `ok`
   tokens and View > Accent colour.
2. Shapes: rounded fills and frames plus the soft window shadow in `EditorLook` (`edlook::roundFill`,
   `edlook::window` with corners and shadow).
3. Widgets: header strips, the segmented sliding tabs, the switch for Bool fields, dim / bright property labels,
   and bottom-right toasts with Undo.
4. Then the other screens (title menus, options, pause) through the same helpers, so the whole game shares one look.
   The pixel-font option stays for the retro look.
