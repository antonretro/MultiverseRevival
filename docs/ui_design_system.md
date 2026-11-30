# Multiverse Revival UI design system (D0)

The one source of truth for how every screen in Multiverse Revival looks, moves, sounds and answers input.
Design it here, mock it in `site/mockups/`, then code it once in `edlook` (D1) and draw every screen with it (D2-D10).

- **Layouts** come from neoarc (Demo 2.1 is the base; 7.8 / 5.22 fill gaps; the 2026 screenshots only where no decomp
  has it). See `docs/ui_redesign_plan.md`.
- **Look and feel** comes from Anthony's AntonCut / AntonSuite kit (`anton-ui/src/theme.rs`): near-black layers,
  one accent, thin light rims, soft shadows, 0.12-0.16 s easing. See `docs/ui_kit_from_antoncut.md`.
- **Colour accents** come from the current game style and theme (section 1.3).
- The game stays 100% C++/SDL2. Nothing here needs a GPU feature SDL2's renderer lacks: rounded shapes are spans,
  blur is 3 stacked translucent rects, gradients are 2-4 bands.
- Mockups: `site/mockups/index.html` (11 screens at 1280x720, including the custom enemy editor). Placeholder art is CSS boxes only: no Nintendo or
  neoarc pictures.

Status: D1 coded. The tokens, components and motion below live in `engine/ui/Kit.h` (`mvr::kit`) and
`engine/ui/Anim.h` (`mvr::anim`); the Options screen is the first screen drawn with them (F7 / `--kit-demo` shows every
component). Token names match `game/editor/EditorLook.h` where a token exists; new ones are marked *(new)*.

---

## 0. The UI unit and the grid

The game's world screen is **416 x 240** (`Screen.h` `kWorldW/kWorldH`). One **UI unit (u)** is one world pixel.
Every size in this document is in u unless it says px. Pixel art is drawn at whole multiples only.

| Target | Canvas | px per u | Notes |
|---|---|---|---|
| 400x240 (3DS top, Wii U GamePad min) | 400 x 240 | 1 | 8 u lost left/right: keep a **12 u safe margin** on every side |
| New 3DS bottom screen | 320 x 240 | 1 | touch screen: toolbars, pause and editor palette move here (section 9.11) |
| 720p (Android, Wii U TV) | 1248 x 720 (letterbox 16 px) | 3 | the mockup scale |
| 1080p | 1872 x 1080 | 4.5 | pixel art at x4, UI shapes at 4.5 (smooth font only) |
| 4K | 3744 x 2160 | 9 | pixel art at x9 |

- **Base grid: 4 u.** Every gap, padding and size snaps to 4 u; 2 u is allowed for tight inner gaps (icon to label,
  chip padding).
- **Spacing scale** (`sp`): `sp1 = 2`, `sp2 = 4`, `sp3 = 8`, `sp4 = 12`, `sp5 = 16`, `sp6 = 24`, `sp7 = 32`.
- **Safe area:** 12 u on 400x240 and 3DS; 16 u at 720p and above (TV overscan on Wii U). Nothing focusable or
  readable sits outside it. Backdrops and dims run full-bleed.
- **Columns:** game menus use a 12-column grid inside the safe area with 4 u gutters
  (416 - 32 = 384 u wide; a column is 28.7 u). Panels snap to column edges.
- **Editor** is a desktop tool: it uses **device px** (not u) at 1x, 1.25x, 1.5x, 2x scales, with the AntonCut
  sizes (24 px tool rows, 26 px header strips, 30 px section headers).

## 1. Colour

### 1.1 Base tokens (the "AntonCut" theme, default, dark)

| Token | Hex | Use |
|---|---|---|
| `bg` | `#0B0B0D` | full-screen backdrops behind panels, dark wells, status bar |
| `panel` | `#151518` | panels, the dock, menu cards |
| `panelAlt` | `#1E1E22` | header strips, chips, toolbars |
| `window` *(new)* | `#222227` | floating windows, pop-ups, menus, tooltips (dark kind) |
| `border` | `#2C2C32` | dividers, panel edges |
| `rim` *(new)* | white 8% | the 1 u light "glass" rim on windows and cards |
| `button` *(new)* | `#28282E` | button at rest |
| `hover` | `#35353C` | button hovered / focused wash |
| `press` *(new)* | `#404048` | button pressed |
| `text` | `#E4E4E9` | body text |
| `textDim` | `#8A8A94` | labels, hints, default values, disabled text |
| `textBright` *(new)* | `#FFFFFF` | titles over art, numbers on stat cards |
| `icon` *(new)* / `iconOff` *(new)* | `#C4C4CC` / `#505058` | glyphs at rest / disabled |
| `accent` | per style (1.3); fallback `#E60012` AntonCut Red | selected, on, focus rim, progress |
| `accentText` | computed: `#FFFFFF` or `#111114` (1.4) | text on the accent |
| `focus` | `#F2F2F5` | 1 u keyboard focus rim (in addition to the accent) |
| `ok` *(new)* | `#48C778` | success, "on" ticks, cleared |
| `warn` (`marker`) | `#F0B232` | warnings, NEW!, changed-value dots in the editor |
| `danger` | `#EB6058` | errors, delete, Report, missing theme |
| `scrim` *(new)* | `#000000` at 60% | dim behind modals; 45% for pause over gameplay |

**Light theme** (option, editor only by default): `bg #F3F3F5`, `panel #FFFFFF`, `panelAlt #EDEDF0`,
`window #FFFFFF`, `border #D9D9DE`, `text #17171A`, `textDim #5E5E68`, `button #EEEEF1`, `hover #E3E3E8`,
`press #D6D6DC`. Accent is darkened until it passes 1.4.

**In-game pixel family** (neoarc's look kept for play screens): `navy #10183A` at 88% panel, `navyRim #FFFFFF`
2 u double rim on modals, bubble `#FFFFFF` with `#111114` text, focus brackets `#E8242C`. These are drawn with the
same helpers; they are a *skin* of the tokens above, not a second system (section 8.2).

### 1.2 Difficulty and status badges (fixed, never tinted by the style)

| Badge | Fill | Text |
|---|---|---|
| EASY | `#F08A24` | `#111114` |
| NORMAL | `#3DBA5A` | `#111114` |
| HARD | `#5A6B86` | `#FFFFFF` |
| EXPERT | `#8E4FD8` | `#FFFFFF` |
| HELL | `#D3262E` | `#FFFFFF` |
| HELL+ | `#6E0F16` | `#FFFFFF` + 1 u `#FF5A5A` rim |
| Theme missing (lock) | `#2C2C32` | `danger` glyph |

Never rely on colour alone: every badge also has its word, and lock / tick / cross glyphs.

### 1.3 Per-style accent rules (dynamic look #1)

The accent and the backdrop tint come from the current style's ThemeSettings (Color of Sky / UnderGround /
UnderWater / PoisonDust). Recipe, run once when the style or theme changes:

1. **Seed** = the style's own accent from the table below (designer-picked, it reads as "that game"). A custom
   theme with no entry uses its *Color of Sky* converted to OKLCH, chroma raised to at least 0.12.
2. **Theme tint** (`tint`, *new*): the current theme's sky / underground / underwater / poison colour, mixed 8%
   into `bg` and 12% into `panel` (so the panels lean blue in water, green in poison, brown in underground).
   Text tokens are never tinted.
3. **Clamp** the accent in OKLCH: lightness 0.55-0.75, chroma 0.10-0.25, then nudge lightness until 1.4 passes.
4. **accentText** = whichever of `#FFFFFF` / `#111114` gives the higher contrast on the accent.
5. Ease the change: tokens cross-fade over 240 ms when the style changes in the gallery or editor (instant with
   Reduce motion).

| Style family | Seed accent | Feel | Panel tint | Clear banner | HUD skin |
|---|---|---|---|---|---|
| SMB / SMBLL / SMAS / ASMB (8-bit) | `#E4472C` brick red | NES | sky blue | "STAGE CLEAR" white pixel | plain text row |
| SMB2 / SMBS | `#3E7BE8` | NES | sky | same | plain text row |
| SMB3 / SMA4 | `#F2A81D` gold | NES + bar | sky | "COURSE CLEAR" | bottom black bar with cards |
| SMW / SMEW | `#E8B020` SMW gold | SNES | sky | "COURSE CLEAR!" rainbow | reserve box top centre |
| Yoshi's Island / SMW2 | `#58B848` crayon green | pastel | cream | "GOAL!" | flower and star counters |
| SML1 / SML1GB / SML2 / SML2Color | `#8BAC0F` GB green | 4-shade | olive | "STAGE CLEAR" | GB-style 2 rows |
| NSMB (DS) | `#E25A1C` DS orange | glossy | sky | "COURSE CLEAR!" orange | teal brush banner + bubble |
| NSMBWii / NSMBU | `#2D9CDB` U blue | soft 3D | sky | "COURSE CLEAR!" orange logo | head x lives, clock, no banner |
| SM64 / SMO | `#F0C419` star gold | N64 | grey-blue | "COURSE CLEAR" | power meter |
| Wario Land / WL2 | `#C88A1A` wario mustard | chunky | brown | "GOAL" | hearts + coin |
| MarioArcade / MarioInKA | `#D23CA8` arcade magenta | arcade | black | "PHASE CLEAR" | score row |
| MegaSMM | `#FFCF3D` maker yellow | maker | sky | "COURSE CLEAR" | maker strip |
| CandyArcade / City / custom | from Color of Sky (step 1) | as theme | theme | style default | style default |

The user can override with Options > Look > Accent: **Follow style** (default), AntonCut Red, Anton Blue `#4F8CFF`,
SMW Gold `#F59E0B`, Arcade Orange `#FF7A1A`, Studio Purple `#A855F7`.

### 1.4 Contrast minimums (WCAG 2.2, checked by `edlook::contrast` in a unit test for every style x theme)

| Pair | Minimum |
|---|---|
| `text` on `panel` / `window` / `panelAlt` | 7 : 1 |
| `textDim` on `panel` | 4.5 : 1 |
| pixel-font text at 1 u size (6 px) on anything | 7 : 1 (small bitmap text blurs on TVs) |
| `accentText` on `accent` | 4.5 : 1 |
| `accent` (focus rim, selected tab) against `panel` and `bg` | 3 : 1 |
| Text over level art | always outlined (1 u `#000000` outline, `BitmapFont::Style::Outline`) or on a 60% scrim |
| Badges | 4.5 : 1 (table 1.2 is pre-checked) |

`tests/editor_test.cpp` gets a loop: every style seed through the clamp must meet every row above.

## 2. Type

Two families, one scale. **Pixel** is the game's own BitmapFont (the default in game screens); **Smooth** is the
UI TTF (Segoe UI on Windows; the bundled open font on consoles). Options > Look > Font: Pixel / Smooth. The editor
always uses Smooth.

| Role | Pixel (u, cap height) | Smooth (u / px at 720p) | Weight | Case | Use |
|---|---|---|---|---|---|
| `display` | 16 u (x2 big font) | 20 u / 60 px | bold | as written | stage title on intro, clear banner |
| `title` | 12 u (x2) | 12 u / 36 px | bold | as written | screen titles, stage name band |
| `heading` | 8 u (x1 big) | 8 u / 24 px | semibold | as written | panel titles, card numbers small |
| `body` | 7 u (x1) | 6 u / 18 px | regular | sentence | rows, comments, descriptions |
| `label` | 6 u (small) | 5 u / 15 px | semibold | UPPER for badges, sentence else | tags, badges, captions |
| `micro` | 5 u (tiny) | 4.33 u / 13 px | regular | sentence | hints, legal, key prompts |
| `number` | 16 u tabular | 16 u tabular | bold | - | stat cards, scores, times (mono digits, ms in 70% size) |

- Line height: pixel = cap + 3 u; smooth = 1.35 x size.
- Max line length: 52 characters in dialogs, 40 in bubbles.
- Text over art or the level: always the outline style.
- Numbers: tabular digits, thin space thousands separator in smooth, none in pixel ("24475").
- Times: `2m 11.483s` in records, `00:04:16.38` on the clear screen (neoarc's two formats, kept).
- Languages: every caption from `Text/<lang>.txt`; layouts allow +35% text length (German) and CJK in the smooth
  font (pixel font falls back to smooth for glyphs it lacks).

## 3. Shape

| Token | 720p px | u | Use |
|---|---|---|---|
| `r0` | 0 | 0 | pixel-art frames (cards, portraits): never rounded, art stays square |
| `rSmall` | 4 | ~1.33 -> 1 u | buttons, fields, chips, badges |
| `rCard` | 6 | 2 u | cards, panels, list rows |
| `rWindow` | 8 | ~2.67 -> 3 u | windows, modals, the bottom toolbar plate |
| `rPill` | full | - | switches, segmented pill, tag chips, avatar circles |

At 400x240 corners snap to 1 / 2 / 3 u spans so they stay crisp. Avatars are **circles** everywhere (profile,
title chip, online lists, comments).

**Strokes:** 1 u rim (`rim`, white 8%) on windows and cards; 1 u `border` divider; focus rim 1 u `focus` outside +
accent 2 u ring (section 5).

## 4. Elevation and shadow

| Level | What | Shadow (720p px) | SDL2 fake |
|---|---|---|---|
| e0 | backdrop, level | none | - |
| e1 | panels, cards, rows | 0 2 6 black 30% | 1 rect offset 1 u, 30% |
| e2 | toolbars, chips, tooltips | 0 4 12 black 45% | 2 rects (2 u, 1 u), 25% + 20% |
| e3 | windows, modals, pop-up grids | 0 8 24 black 50% | 3 rects (4, 2, 1 u), 18% + 16% + 16% |
| glow | selected tile / focused card | 0 0 16 accent 45% | 2 accent rects at 25% / 15% |

Pixel-art bubbles (tooltips, comments) keep neoarc's hard 1 u black drop instead of a soft shadow.

## 5. Focus and selection (pad / keyboard / mouse / touch)

One focused thing per screen, always visible, never only colour.

| State | Look |
|---|---|
| rest | `button` fill, `icon` glyph |
| hover (mouse only) | fill eases to `hover` in 140 ms; glyph to white; cursor changes to the mushroom pointer |
| focused (pad / keys) | **neoarc's red corner brackets** (4 L-shapes, 3 u arms, 1 u thick, accent) that **breathe** 1 u in/out on a 1.2 s loop, + fill `hover`; on smooth / editor screens the brackets become a 2 u accent ring + 1 u `focus` outline |
| selected (chosen tile, current tab) | accent fill or accent rim + glow, scale 1.08 on title tiles |
| pressed | fill `press`, content moves down 1 u, scale 0.96 for 80 ms |
| disabled | 40% opacity, glyph `iconOff`; still focusable when it can explain why (tooltip "Needs the YoshiIsland theme") |
| locked | lock glyph replaces the action glyph, `danger` tint on the glyph only |

- **Pad:** D-pad / left stick moves focus spatially (nearest in direction, wrap within a row). A = confirm,
  B = back, X = secondary (e.g. Like), Y = tertiary (Comments), L/R = tabs, ZL/ZR = page, Start = pause / close,
  Select = profile. Hold-to-repeat after 300 ms at 90 ms steps.
- **Keyboard:** arrows / WASD move, Enter / Space confirm, Esc / Backspace back, Tab / Shift+Tab next field,
  Q / E tabs, PgUp / PgDn page. The last device used decides which button prompts show (glyph swap is instant).
- **Mouse:** hover shows tooltip after 350 ms; click = confirm; wheel scrolls lists and moves the title row;
  right-click = back on game screens, context menu in the editor. Mouse movement hides the brackets until a key
  or pad press.
- **Touch:** targets at least **16 u** (48 px at 720p) with 4 u spacing; tap = confirm (no hover state, tooltips
  on long-press 400 ms); swipe moves rows and pages; a back button is always on screen. 3DS bottom screen: 24 u
  targets.
- **Restore focus:** returning to a screen focuses what opened it. Modals trap focus; B closes.

## 6. Motion

The tokens below are the basics. The full motion and "juice" spec (springs, the `anim` helper, sound + rumble
pairing, frame budgets) is section 17.

The kit's rule: everything that changes state eases; nothing waits on an animation (input is live during motion).

| Token | Duration | Curve (CSS / C++) | Use |
|---|---|---|---|
| `tFast` | 90 ms | `ease-out` cubic(0.2,0,0,1) | press, glyph swap |
| `tHover` | 140 ms | `ease-out` | hover wash, tooltip fade |
| `tMove` | 160 ms | `emphasized` cubic(0.2,0,0,1) | tab pill slide, switch knob, focus brackets jump, row slide |
| `tPanel` | 240 ms | `decelerate` cubic(0,0,0,1) in / `accelerate` cubic(0.3,0,1,1) out at 180 ms | panels, modals, toolbar slide-up, toasts |
| `tScreen` | 320 ms | `emphasized` | screen to screen (fade through `bg` 120 ms + 200 ms content rise 8 u) |
| `tSpring` | 420 ms | overshoot cubic(0.34,1.56,0.64,1) | title drop on stage intro, NEW! badge pop, rating sign |
| `tBreath` | 1200 ms loop | sine | focus brackets breathe, "Press any button" pulse |
| `tSpin` | 900 ms per face | linear on angle, cosine on width | ability-card coin spin |
| `tCount` | 600-1200 ms | ease-out | time counts into score, stat numbers count up |
| `stagger` | 30 ms per item, max 8 | - | grids and lists ease in |

C++: per widget `ease` value stored per hit id: `v += (target - v) * (1 - exp(-dt / tau))` with `tau = duration / 3`
(frame-rate independent; replaces the fixed 0.35 factor).

**What animates:** hover washes, focus brackets (jump + breathe), selected title tile (scale 1.08 + slide), tab
pills, switches, chevrons (90 deg), tooltips (fade + 2 u rise), toasts (slide 8 u from the right + fade), modals
(scale 0.96 -> 1 + fade, scrim fade), toolbars (slide up 12 u), stage-intro title (drop + settle), ability cards
(coin spin), comment portrait mouth (2 frames at 8 fps while text types at 40 chars/s), stat numbers (count up),
clear time -> score count, records panel slide-in, rating sign (pop + 4 deg wobble).

**Never animates:** text content while being read, the level (except the pause dim), layout reflow, colours of
badges.

**Reduce motion** (Options > Accessibility): slides and scales become 0 ms cross-fades (max 90 ms), no breathing
(brackets static), no coin spin (cards show side by side, faces change on a 2 s cross-fade instead), no parallax on
backdrops, counts jump to the final number. Also honoured: the OS "reduce motion" setting on Windows/Android as the
default.

## 7. Sound feedback

Short, quiet, pitched to the style where the style has its own SFX (NES square blips on SMB, SNES on SMW...). One
sound per action; never two at once. Volume follows S.E.; UI sounds sit 6 dB under gameplay SFX.

| Action | Sound | Notes |
|---|---|---|
| focus move | `ui_move` soft tick 20 ms | rate-limited to one per 60 ms when holding |
| hover (mouse) | none | hover is silent; only focus moves tick |
| confirm | `ui_ok` style coin-ish blip | |
| back / close | `ui_back` lower blip | |
| tab switch (L/R) | `ui_tab` swish 60 ms | |
| toggle on / off | `ui_on` up-pitch / `ui_off` down-pitch | |
| slider step | `ui_move` pitched by value | |
| error / blocked / locked | `ui_deny` bump (style's bump sound) | with a 2 u shake (none with Reduce motion) |
| modal open | `ui_pop` | |
| toast | `ui_note` | problems use `ui_deny` |
| NEW! record | `ui_fanfare` short | |
| count up (score / stats) | `ui_count` ticks, every 3rd frame | ends on `ui_ok` |
| ability card flip | `ui_flip` per face | muted with Reduce motion |
| comment text typing | style "talk" voice (VoiceType), every 2nd char | |
| like | `ui_like` | |
| delete (editor) | `ui_back` + toast with Undo | |

## 8. Iconography

### 8.1 Glyph icons (UI functions)

- Frames: **12 u** (toolbar small), **16 u** (title top bar, list actions), **24 u** (toolbar main, `kUiIconSize`).
- Drawn on a **1 u pixel grid**, 1 u keyline padding inside the frame (live area 10 / 14 / 22 u).
- Stroke style: **2 u outline** glyphs, square ends, no anti-aliasing, white (`icon`) at rest; filled variant for
  the selected / on state. Optical centre, not box centre (play triangles move 1 u right).
- Pixel icon buttons: 24 u square, `rCard`, `button` fill, 1 u `rim`, e1 shadow, glyph 16 u centred.
- One metaphor per action across the game (Back = curved arrow, Retry = circular arrow, Like = thumb, Comments =
  speech bubble, More = "MORE" word plate, Report = bubble with red !, Lock = padlock, Gallery = picture frame).
- Every icon button has a tooltip bubble (section 9.0) and a text label in `Text/<lang>.txt`.

### 8.2 Art icons (game content)

- Palette, ribbon and card icons are drawn from the **active style's sprites** (dynamic look #2), at x1 or x2,
  centred on a checker-free `panelAlt` cell; hidden when the style has no art (Mario Maker rule).
- Ability cards: 40 x 52 u portrait frame, 8 u header band (blue + run glyph = movement, orange + coin/! = rule),
  1 u black outline, 2 u light bevel, art 36 x 36 u.
- Theme logos (filters, gallery): each style's own small logo plate 32 x 12 u.

## 9. States

| State | Pattern |
|---|---|
| **Empty** | centred `empty_hint`: 24 u line icon at `textDim`, one `body` line ("No stages yet"), optional one action button ("Make a stage"). Never a blank panel. |
| **Loading** | skeleton rows/cards: `panelAlt` blocks with a 1.2 s shimmer (white 4% band sliding); a 12 u spinner only for <1 s waits or blocking modals; progress bar (4 u, accent on `bg`) when the total is known (3DS pak boot). Show skeletons after 150 ms, never flash. |
| **Error** | inline: `danger` 3 u left bar card with title + reason + Retry; modal (neoarc's "Oops!"): title, body, one or two actions; never a raw error code without words (code in `micro` under it). Offline: a banner chip "Offline - showing saved stages". |
| **Locked** | lock glyph + tooltip saying exactly what is missing and the action ("Get the YoshiIsland theme" -> opens gallery). |
| **Partial** | stale data shown with a "Refreshing..." chip; never clear a list to reload it. |

## 10. Components (shared by every screen)

- **Panel** (`panel`, `rCard`, `rim`, e1); **Window** (`window`, `rWindow`, header strip 10 u, e3, OK/Cancel bottom right).
- **Icon button** (8.1). **Text button**: 16 u tall, 8 u side padding, `rSmall`; primary = accent fill.
- **Toolbar plate**: bottom of play screens, 32 u tall, `bg` at 85% full-bleed, buttons 24 u with 4 u gaps, left aligned
  in the safe area (neoarc order).
- **Tooltip bubble**: white, `rSmall`, 1 u black outline, 4 u tail pointing at the target, `body` text `#111114`,
  4 u padding, 1 u hard drop shadow; fades + rises 2 u in `tHover`.
- **Segmented tabs**: `bg` track, accent pill slides in `tMove`.
- **Switch**: 16 x 9 u pill, knob slides, track fades to accent.
- **Chip / tag**: 10 u tall, `rPill`, `panelAlt`, 12 u icon + `label`.
- **Badge**: 9 u tall, `rSmall`, table 1.2.
- **Toast**: bottom-right stack of 3, `panelAlt`, 3 u accent bar (danger for problems), 4 s life (8 s problems),
  fade over the last 0.6 s, Undo on deletes.
- **Avatar**: circle 12 / 16 / 24 / 40 u with 1 u white ring; flag plate 12 x 8 u next to the name.
- **Stat card**, **ability card**, **mode tile**, **record row**, **comment bubble**: per screen below.

---

## 11. Per-screen specs (mockup in `site/mockups/<file>`)

All screens: `tScreen` transition in/out; B goes back to where you came from; the backdrop is the current style's
level or tiled pattern, dimmed.

### 11.1 Title (`title.html`) - D2
- **Backdrop:** a real stage of the current style, peaceful camera pan (CLAUDE.md rule 2: no auto-walk, no death),
  12% `scrim`, a soft vignette.
- **Top bar** (16 u from top): left, the **profile chip**: 16 u circle avatar + name + 12 x 8 flag on a
  `window`-at-80% pill; tooltip "Check your profile / Online: name / Local: name". Right, **8 icon buttons**
  (16 u): Gallery, Music, Mail, Messages, Shop, Help, Friends, Exit, 4 u apart.
- **Logo** centred, top third.
- **Mode row:** the 5 modes (Adventure, Levels, Stage Pack, Challenge, Editor) in **one centred horizontal row**,
  tiles 64 x 80 u (framed pixel art, `r0` art inside a `rCard` frame), 8 u gaps. The selected tile scales to 1.08,
  gets the accent rim + glow, and its name appears under it in `title` with a one-line hint in `micro`. The row
  **slides** so the selected tile stays centred (`tMove`); edge tiles fade to 70%.
- **Input:** left/right/wheel/swipe move; A opens; Up goes to the top bar (focus remembers the last icon); Down
  returns. Start = Adventure quick-continue.
- **Footer** (micro, dim): "Made by neoarc. Revival by Anthony (AntonRetro)." and the version.
- 400x240: tiles 56 x 70, 3 visible + half of 2 more; top-bar icons become 12 u.

### 11.2 Profile / stats (`profile.html`) - D3
- **Backdrop:** tiled pattern from the style's items (stars, flowers, ? blocks), scrolling diagonally 6 u/s (off
  with Reduce motion), `tint`ed.
- **Header:** 40 u circle avatar, name (`title`), flag, then right-aligned coin count and EXP (`heading` numbers).
  Under the name: `micro` "ID 1 - Local: name". A "Change name" chip shows the coupon count.
- **10 stat cards** in two rows of 5: top 5 neoarc's (doors entered, enemies stomped, deaths, fireballs, total
  coins) as tall art cards (64 x 84 u), bottom 5 ours (stages cleared, Yoshi rides, stages liked, comments, stages
  made) as short sketch cards (64 x 48 u). Number top-right in `number`, count up on enter (stagger).
- **Focus:** brackets + tooltip bubble "Stages liked: 22 / Press A for details". A opens the details panel
  (slides from the right, 50% width: history list + "best" line).
- **Bottom:** toolbar plate: Back, Avatar painter, Flag, Change name.

### 11.3 Stage intro (`intro.html`) - D4
- **Backdrop:** black, or the level's own background dimmed to 35% (when the stage sets it, as in Sugar Siek).
- Title (`display`) **drops in** (`tSpring`), then creator line: 12 u circle avatar + name + flag.
- **Tags row:** chips with 8 u icons (Traditional, Short, Custom enemy, Custom life...).
- **Characters:** playable characters standing in a row centred; the chosen one has a bouncing red heart / arrow
  marker above it; left/right picks (stage's PlayableCharacters). One-character variant: the style's own art + "x 5"
  lives.
- **Ability cards** at the bottom: each **spins like a coin** (`tSpin`, width = |cos|), showing a new face each
  turn; all spin together in the row variant. Reduce motion: cards side by side.
- "Press any button" pulse in `micro` bottom right. Any button starts.

### 11.4 Pause (`pause.html`) - D5
- Level dims to 45% scrim (fade 160 ms) and stays visible; music ducks 50%.
- **Top band** (32 u, `bg` 85%): stage title (`title`) + "by creator" (`body`).
- **Ability card row** centred under it (cards flip in with stagger). Header blue + run glyph for movement, orange
  + coin glyph for rules.
- **Bottom toolbar** (neoarc order): Back, Sound, Screenshot, Camera, Character, **Continue** (default focus),
  Ability flags / World records toggle, MORE, Report (red !). Bubble tooltip above the focused button.
- The records toggle swaps the card row for the top-3 records list (same panel, cross-fade).

### 11.5 Stage clear (`clear.html`) - D6 (+ B1 base)
- **Phase 1 (Demo 2.1 base):** the per-style banner ("STAGE CLEAR" / "COURSE CLEAR!") centred over the undimmed
  level; clear time, best time with yellow NEW! (pop `tSpring`), best score; time counts into the score (`tCount`).
- **Phase 2 (online, 2026):** a title band slides down (stage title + "by creator"); the results fade to 25%
  behind; the **records panel** (top 3: rank, name, time `2m 11.483s`) slides in; **comments** bottom-left: a
  pixel commenter portrait (40 x 48 u, generic, talks while typing) + white bubble growing to fit + "(5/7) name";
  long comments scroll inside the bubble with older lines fading on a dim strip. **Rating** bottom-right: a figure
  holding a score sign with the number, name under it.
- **Toolbar:** Back, Retry, Like, Comments (left/right on Comments steps through them).
- **Phase 0, before all of this (B8):** the style's own ending sequence plays first, with its own music, timing,
  score countdown and fireworks rules from the Demo 2.1 GameStates: SMB flagpole (score by height) + walk into the
  castle + fireworks, SMB3 roulette card, SMW goal tape, the magic orb, axe + bridge cut + rescue, NSMB flag +
  "COURSE CLEAR!", the SML bell / gate. Only then does the clear screen above start. Any button speeds the
  sequence up but never skips the score count.
- **The two characters are ours and stay** (original pixel characters, not neoarc's art; F1 makes them):
  - **Commenter** (left, 40 x 48 u): *idle* (2-frame breathe at 2 fps + a blink every 3-5 s), *talk* (mouth 2 frames
    at 8 fps while the bubble types, a spit-dot particle every ~10 chars), *react* (a hop when the player Likes).
  - **Rater** (right, 40 x 56 u with the sign): *idle* (sign lowered, breathe), *sign-raise* (the sign lifts with
    `spring.wobbly`, 640 ms, then holds with a 1-frame wiggle every 2 s), *flip* (the number flips when stepping
    through ratings). The same two characters for every commenter; only the names change.

### 11.6 Options (`options.html`) - D8 / D12
Full spec in section 18.1. Summary: a wide kit window over the **live game** (the current stage keeps running
behind, dimmed only behind the window), 6 category tabs on top, search, rows with animated controls, a preview
strip that shows the change happening, Reset per section, and a description footer.

### 11.7 Online browser (`online.html`) - D8
- Header: "Stage World", a search field, segmented sort (New / Popular / Hard / Liked), filter button with count.
- **List** (left 60%): rows 28 u: title, creator (avatar circle + flag), date (`danger` red when < 24 h, as
  neoarc), tag chips, stats (downloads, clear %, likes, rating), difficulty badge, theme logo, character icons.
  Selected row = brackets + `hover` fill.
- **Detail** (right 40%): big preview of the stage (placeholder), description, tags, comments preview, actions:
  Play (or **Lock** + "Needs YoshiIsland theme" when the theme is missing), Download, Like, Comments.
- Skeleton rows while loading; "Oops!" modal on errors; offline chip.

### 11.8 Theme gallery (`gallery.html`) - D8 / F17
- Backdrop: tiled checker of the style's pattern, slowly scrolling.
- Left: style list (logo + name + completeness bar); Center: big preview of the selected theme (placeholder) with
  theme sub-tabs (Overworld, Underground, Underwater, Castle...); Right: info panel (Status, Completeness, Manager,
  Description). Bottom: Back, Download, Archive, Info.
- Selecting a style cross-fades the whole UI accent to that style (dynamic look demo).

### 11.9 Editor main window (`editor.html`) - D7 / D7b
**Rebuilt from scratch, not a reskin** (Anthony, 2026-11-29: "right now it's really bad"). The editor gets a new
shell in the AntonCut kit with dockable panels (section 15) and the interaction model in section 14. neoarc's
*content* stays the same (every ribbon command, every property, every dialog). The *shell and the feel* are new.
- Device px (desktop tool). Title bar 36 px: app menu, stage name, Undo / Redo, the **Play from here** button
  (accent), layout picker (Simple / Pro), search (Ctrl+K).
- **Tool rail** (left, 44 px): Select (V), Paint (B), Erase (E), Fill (G), Eyedropper (I), Hand (H), Region (R). The
  active tool has an accent pill that glides between them.
- **Palette** panel (dockable): a category segmented strip (Blocks, Platforms, Items, Enemy, Gizmos, Events, Etc;
  neoarc's ribbon tabs), search field at the top ("goomba"), a **Recent** row of the last 8 brushes, and a grid of
  48 px cells using the style's sprites. Variants (Goomba > Galoomba / Goombrat) open as a pop-out strip on hover-hold.
- **Canvas:** the level with the grid. It shows a hover outline, a snap / size readout chip by the cursor, and a
  `tint`ed edge.
- **Properties** panel (dockable): the section headers and prop rows as in the plan, plus a description footer.
- **Layers / Objects list / Minimap** panels (dockable, tabbed together in Pro).
- **Status bar** 24 px: MainStage / Sub1-4 tabs, tool, cursor tile, selection size, zoom %, GAME size.
- Toasts bottom-right of the canvas ("Deleted 12 blocks - Undo").
- The classic ribbon stays available as a layout ("Classic") for people used to neoarc's editor.

### 11.10 Editor dialog: Select ability flags (`dialog.html`) - D7
- Kit window 640 x 460 px, header strip with title "Select ability flags v0.2", close X.
- Presets drop-down at the top; **card grid** 4 x 4: each card the in-game ability card art with a state chip:
  blue = on, orange = changed from the style default, red = off, pink = hearts.
- Footer: description of the focused flag + Cancel / OK (OK primary accent).
- All 45 dialogs use the same shell: list + big preview + info; cost/token readouts as a meter; invalid cells as
  a red hatch; transparent as a checker.

---

## 12. Platform notes

- **Wii U:** TV = 720p layout; GamePad mirrors or shows the toolbar + editor palette (touch).
- **New 3DS:** top screen 400x240 = the screen; bottom 320x240 = toolbar, pause card list, editor palette. Smooth
  font off by default (pixel font is sharper at 1x).
- **Android:** touch targets 16 u minimum, back gesture = B, on-screen pad hides on menus.
- **Windows:** mouse + keyboard + pad; the editor is here only (and Android tablets later).

## 13. Implementation map (for D1)

- Tokens -> `EditorLook` new fields (`window`, `button`, `press`, `icon`, `iconOff`, `ok`, `rim`, `tint`, `scrim`) and
  a new `UiLook` runtime struct with the per-style accent (1.3).
- Shapes -> `edlook::roundFill`, `edlook::shadow(level)`, `edlook::brackets(rect, t)`, `edlook::bubble(rect, tail)`.
- Motion -> the `anim` helper (17.4), the curves table, `Options::reduceMotion`.
- Sound -> `UiSfx` enum mapped per style to existing SFX ids.
- Docking -> `edlook::Dock` (layout tree of splits + tab groups, serialised to `editor_ui.json`), section 15.
- Tests -> contrast loop (1.4), focus-reachability per screen (every focusable reachable by pad), snapshots of
  each screen in SMB, SMW, NSMB (`multiverse-screenshot-check`).

---

## 14. Editor interaction spec (D7b): intuitive, fun, professional

Benchmarks: **Mario Maker 2** (direct touch, instant feedback, sounds on everything, shake an object to open its
options), **Figma / Aseprite / Tiled / LDtk** (pro shortcuts, eyedropper, box select, quick search, docking) and
**AntonCut** (the look, toasts with Undo). The rule: **the mouse does the obvious thing without a mode switch.** You
never have to pick "Erase" to remove one block.

### 14.1 Mouse (default bindings; all rebindable in Customize Keyboard / Mouse)

| Input | On empty space | On an object | Notes |
|---|---|---|---|
| hover | ghost of the brush at 50%, snapped | **hover outline** (1 px white + 1 px black, 2 px corner ticks) on what a click would hit; name tooltip after 600 ms | the outline promises what you'd hit |
| left click | place the brush | select it (Select tool) or replace it (Paint tool) | place = **pop** (14.5) |
| left drag | paint a line of the brush (on the tile grid, one undo step) | **move** it and the selection; ghost + snap readout | Alt+drag = duplicate-move |
| **right click** | context menu (after a 300 ms hold) | **delete it** (puff + sound) | Mario Maker rule; Shift+right = context menu on objects |
| **right drag** | **erase** everything under the path | same | one undo step; toast "Deleted 14 - Undo" |
| middle click / **Alt+click** | - | **eyedropper**: the object (with its properties) becomes the brush | pipette cursor; the palette cell flashes |
| double click | - | **in-place property popover** next to the object (14.3) | Esc / click away closes; edits apply live |
| Shift + left drag | **box select** (marquee: accent 1 px, 10% fill) | add to the selection | Ctrl+drag = subtract |
| wheel | **zoom** around the cursor (25-400%, eased 160 ms) | same | Shift+wheel = horizontal pan; Ctrl+wheel = brush variants |
| Space + drag / middle drag on empty | **pan** (hand cursor, 300 ms inertia) | pan | |
| touch (Android tablet, Wii U GamePad) | tap place, drag paint, two-finger pan / pinch zoom | long-press = popover; drag to the **trash bin** bottom-left or shake it = delete (Mario Maker) | |
| pad | cursor on the stick, A place, B delete, Y eyedropper, X popover, L/R palette category, ZL/ZR zoom, right stick pan | | |

### 14.2 Keyboard

| Keys | Action |
|---|---|
| Ctrl+Z / Ctrl+Shift+Z (Ctrl+Y) | undo / redo **everything**: place, delete, move, property edits, layers, stage settings; unlimited in memory, the History panel lists it |
| Ctrl+C / X / V | copy / cut / paste (paste follows the cursor as a ghost; click to drop) |
| Ctrl+D | duplicate, offset one tile, selected |
| Delete / Backspace | delete the selection |
| arrows / Shift+arrows | nudge 1 tile / 8 tiles; Alt+arrows = 1 pixel for free-placed objects |
| Ctrl+K or `/` | **quick search** (14.4) |
| 1-9 | recent brushes |
| V B E G I H R | Select, Paint, Erase, Fill, Eyedropper, Hand, Region |
| Ctrl+Enter / F5 | **play-test from the cursor** (player spawns at the mouse tile); F6 = from the start point |
| Esc (in play-test) | back to the editor at the same camera and selection |
| Ctrl+S | save (toast "Saved") |
| Tab | hide / show all panels (focus mode) |
| F1 / ? | keyboard help sheet |

### 14.3 Editing in place

- **Property popover** (double-click / long-press / X): a `window` card (e3, `rWindow`, 280 px wide) with a tail to
  the object. It holds the 4-6 most-used properties of that type as big controls (switches, steppers, chips), then
  "All properties..." which scrolls the Properties panel to it. Live; one undo step per change.
- **Block contents** (? blocks, bricks, pipes, cannons): clicking a selected block's content slot opens a **radial
  quick menu** around it with 8 slices (Coin, 10 coins, Mushroom, Fire, Star, 1-Up, Vine, More...). Direction picks,
  release / A confirms; "More..." opens quick search filtered to items. Dragging a palette item onto a block puts
  it inside (the block bulges and swallows it with a pop).
- **Resize handles** on sizable objects (platforms, pipes, water, regions): 8 px round handles; a size chip ("6 x 2")
  follows.
- **Inline text** for signs and messages: double-click the text to type in place.

### 14.3b The hotbar (Mario Maker 1-style selection toolbar)

The default way to pick what you place (Simple layout and every pad / touch layout):
- A **hotbar** across the top of the canvas: 10 slots (8 on 3DS, 12 at 1080p+), 56 px square, big sprite icons from
  the active style, the slot number under each (1-0). The current slot has the accent rim + a 1.08 scale (`spring.snappy`).
- One tap / click / number key picks a slot. L / R (or the wheel with Ctrl) cycles it; the rim glides.
- **Customisable:** drag an item from the inventory, palette or the canvas (eyedropper) onto a slot; drag a slot off
  the bar to clear it (it puffs); drag slots to reorder. Several saved bars (Bar 1-4, a dot switch at the right end,
  Shift+1-4 or a ZR + L/R chord); saved in `editor_ui.json`.
- The last 3 slots are **Recent** (auto-filled, a small clock badge) unless you pin something there.
- Variants: hold a slot (400 ms) or press Down on the pad to open a pop-out strip (Goomba > Galoomba / Goombrat).
- Every slot has a tooltip with its name; with "Show labels" (on by default for new players) the name sits under
  the icon.

### 14.3c The inventory (Minecraft-style, E key / Y button)

- Opens over the canvas (scrim 45%, the stage still visible) as a big kit window, 960 x 560 px at 720p, with the
  hotbar mirrored along its bottom so you can drag straight onto it.
- **Category tabs** down the left with big icons and names: Favourites, Recent, Terrain, Blocks, Items, Enemies,
  Platforms, Gizmos, Pipes & Doors, Events, Custom (your custom enemies / blocks / pixel art). L / R or click switches.
- **Search as you type:** typing anywhere starts the search (the field focuses itself), and the results filter live
  across every category, with the matching letters bold. An empty result says so and suggests the closest match.
- **Grid** of 64 px cells (big icons), group headers inside a category ("Goombas", "Koopas"), a hover / focus card
  with the name, a one-line description and the shortcut. A star toggles Favourite.
- **Drag** from the grid to a hotbar slot (it slots in with a pop); **click** an item = it becomes the brush and the
  inventory closes (or stays, with Shift); **A** on pad = put it in the current hotbar slot.
- Items the active style has no art for are hidden (Mario Maker rule); a dim "+12 hidden in this style" line says so.
- Opening slides up 12 u + fades (`tPanel`); tabs slide their pill; results ease in with a 20 ms stagger.

### 14.3d Full controller support in the editor (and touch)

| Pad | Action |
|---|---|
| left stick / d-pad | move the cursor (accelerates; d-pad = one tile per press) |
| right stick | pan the view; click = recentre on the cursor |
| A | place (hold + move = paint) |
| B | delete under the cursor (hold + move = erase) |
| X | property popover / radial for blocks |
| Y | inventory |
| L / R | previous / next hotbar slot |
| ZL / ZR | zoom out / in |
| ZR + L/R | switch saved hotbar |
| Select (- / View) | toggle Select mode: A starts a box, A again ends it |
| Start (+ / Menu) | play-test from the cursor |
| hold Start | editor menu (save, stage settings, layouts, help) |

- The cursor is a big 2-tile glove with the brush ghost; it snaps to tiles, and a 6 px dead zone stops drift.
- Every editor command lives in a radial **editor menu** (hold Start) so nothing needs a mouse; dialogs use the
  standard pad focus rules (section 5).
- **Wii U GamePad:** the canvas on the TV; the GamePad shows the hotbar + inventory + touch canvas (tap to place,
  drag to paint, a trash bin to delete). **New 3DS:** the canvas on top; the bottom screen is the hotbar + inventory
  (touch), the stylus places on a mini view.
- Easy for everyone: hit targets at least 48 px with the mouse and 16 u on touch, labels under icons by default,
  tooltips everywhere, and the first-time tips in 14.6 show the pad buttons when a pad is in use.

### 14.4 Finding things

- **Quick search** (Ctrl+K): a centred command box over a 30% scrim, fuzzy-searching every object, variant, command
  and setting ("goomba", "wing", "autoscroll", "play from start"). Results show the sprite icon, name, category and
  shortcut; Enter picks the brush or runs the command.
- **Recent** row (last 8 brushes) at the top of the palette; **Favourites** with a star on hover.
- Palette icons are the active style's sprites; cells without art are hidden (Mario Maker rule).
- Objects list panel (neoarc's "Objects - double click to jump") with a filter; clicking a row pans to the object
  and flashes it.

### 14.5 Feedback and delight (each paired with a sound, section 17)

- **Place:** scale 0 -> 1.15 -> 1 (`spring.bouncy`, ~220 ms) with 4 dust pixels; `ed_place` pitched per category.
- **Paint drag:** each new tile pops; the pitch climbs a semitone per tile up to +7, then resets.
- **Delete:** a 6-frame white puff, the object shrinks to 0 in 120 ms; `ed_delete`. Right-drag erase plays a soft
  scrub.
- **Move:** the lifted object rises 2 px with a stronger shadow; on drop it settles with a tiny bounce.
- **Eyedropper:** the palette cell flashes and the ghost snaps to the cursor.
- **Undo / redo:** the changed objects flash white for 120 ms.
- **Invalid placement:** red hatch ghost, 2 px shake, `ui_deny`, tooltip with the reason ("Only one start point").
- **Readout chip** by the cursor: tile coordinates on hover, size while dragging, delta while moving.
- **Play-test:** an iris wipe from the cursor (320 ms); returning reverses it.

### 14.6 First-time tips

- The first time an action becomes useful, one **tip card** slides in bottom-left (`panelAlt`, accent bar, one line
  + a key glyph): "Right-click deletes", "Double-click to edit", "Ctrl+K finds any object", "Space+drag pans",
  "Ctrl+Enter plays from here". Each shows once (saved in `editor_ui.json`), one at a time, and leaves with a tick
  when you do the action. Help > Show tips again resets them.
- An empty new stage shows: "Pick something from the palette and click to place it."

## 15. Docking system (movable sections)

Every panel (Palette, Properties, Layers, Objects list, Minimap, History, Stage settings) is **dockable**. The
layout is a tree of splits and tab groups around the canvas (Visual Studio / Blender / AntonCut).

- **Panel header** (26 px, `panelAlt`): a 6-dot grip, the title (or tab chips when several share a group), a collapse
  chevron and an overflow menu (Float, Dock left / right / bottom, Close).
- **Drag:** after 4 px of movement the panel lifts into a **drag ghost** (60% opacity, e3, scale 0.98, tilts up to
  3 deg with speed) following the pointer.
- **Drop zones:** a **compass** of 5 targets over the group under the pointer (left, right, top, bottom, centre =
  add as a tab) plus 4 edge targets on the window border (dock to that whole edge). The hovered target shows an
  **accent preview rectangle** (25% accent fill, 2 px accent border, `rCard`) of exactly where it lands, gliding
  between targets in 120 ms.
- **Float:** drop away from targets = a floating window (e3; snaps to edges within 8 px). Double-click the header
  toggles float / docked.
- **Resize:** 6 px splitters; min sizes (palette 180 px, properties 240 px); double-click resets.
- **Collapse:** fold to the header, or to a 36 px icon strip on the side edges with hover fly-outs.
- **Dock spring:** on drop the panel springs in (`spring.snappy`) and neighbours slide (`spring.gentle`); `ui_dock`.
- **Layouts:** **Simple** (the hotbar across the top like Mario Maker 1 + the inventory on E / Y, properties as popovers only, no minimap),
  **Pro** (palette left, Properties + Layers tabbed right, Objects + Minimap tabbed bottom-right), **Classic**
  (neoarc's ribbon on top + Properties right). Window > Layout: pick, Save current as..., Reset. Saved in
  `MyLevels/editor_ui.json` per screen size class.
- **Keyboard / pad:** Ctrl+Shift+arrows move the focused panel to that edge; F6 cycles panels; the overflow menu
  covers everything without a mouse.
- **Small screens** (< 1280 px, Android tablets): panels become bottom sheets, one open at a time.

## 16. Custom creation tools (D7c): easy but deep

For the theme editor (ThemeSettings, Theme Definition, Character Definition), custom enemies (templates,
transformations, weapons, gallery), custom items, custom blocks (+ Import TileSet) and pixel art. Each opens as a
**workspace tab** in the docked shell (next to the stage tab), not a modal dialog. Mockup: `creator.html`.

1. **Start from a template:** a strip of starting points with animated previews ("Walker", "Flyer", "Jumper",
   "Shooter", "Boss"; for themes "Clone SMB"...) and "Blank". One click makes a copy.
2. **Live animated preview** in the centre: the thing running in a small test room of the current style (the enemy
   walks, jumps, throws; the block gets hit; the theme shows overworld / underground / water side by side). Play /
   pause, speed, spawn player, reset. Changes show instantly.
3. **Plain-word properties with tips:** "How it moves", "Speed", "Hurts when touched", "What it throws", "How
   often", with good defaults, a tip in the description footer and a reset arrow when changed.
4. **Advanced fold** (closed by default, remembered): every original Demo 2.1 property with its original name in
   brackets, e.g. "Throw height [WeaponPosition]", grouped as in the original property grid (Fly, Transformation,
   Attack, Respawn...). Nothing in `recovery/export/editor_ui/demo2.1/dialogs.txt` is lost.
5. **Behaviour chains:** a vertical list of "When ... -> Do ..." cards (When: player near, stomped, timer, health
   below, sees player; Do: transform into, throw, jump, change speed, play sound). Drag to reorder; each has an
   on/off switch. The friendly face of TransformCondition and the weapon settings.
6. **Import / export / share:** export `.mvenemy` / `.mvtheme` (JSON + PNGs), import by dropping a file, share to the
   gallery (Resource Committer agreement first, F43), Favourites.

Validation is live: a yellow row marker and a "Checks" chip at the top ("Weapon has no sprite"), never a blocking
pop-up.

---

## 17. Motion and juice (D11): satisfying, fun, never slow

Every interaction gets **motion + sound + (on pads) a light rumble** together. Motion never blocks input: a new
press retargets the running animation.

### 17.1 Curves

Springs for position and scale; cubic-beziers for fades and colour. Unit mass, stiffness k, damping c.

| Name | k | c | Damping ratio | Settles | Overshoot | Use |
|---|---|---|---|---|---|---|
| `spring.gentle` | 170 | 26 | 1.0 | ~300 ms | 0 | panels, sheets, screen content |
| `spring.snappy` | 400 | 28 | 0.70 | ~220 ms | ~5% | selection rim glide, tab pill, dock drop, tile focus |
| `spring.bouncy` | 520 | 20 | 0.44 | ~380 ms | ~20% | button release, place pop, NEW!, card pop-in, Switch row |
| `spring.wobbly` | 180 | 12 | 0.45 | ~600 ms | ~20% | rating sign, rewards, error shake |

| Bezier | Value | Use |
|---|---|---|
| `ease.out` | cubic-bezier(0.2, 0, 0, 1) | hover washes, fades in |
| `ease.in` | cubic-bezier(0.3, 0, 1, 1) | things leaving |
| `ease.inOut` | cubic-bezier(0.65, 0, 0.35, 1) | screen cross-moves, camera pans |
| `ease.back` | cubic-bezier(0.34, 1.56, 0.64, 1) | CSS stand-in for `spring.bouncy` |
| `ease.snap` | cubic-bezier(0.2, 1.4, 0.4, 1) | CSS stand-in for `spring.snappy` |

No linear tweens, except looping rotations (coin spin, spinners) and the loading shimmer.

### 17.2 Durations and stagger

| What | Timing | Curve |
|---|---|---|
| press (squash) | 70 ms | `ease.out` to scale (1.06, 0.92) on pixel buttons, 0.96 on smooth ones |
| release | spring | `spring.bouncy` back to 1 |
| hover lift | 140 ms | `ease.out`: up 2 u, shadow e1 -> e2 |
| selection rim glide | spring | `spring.snappy` on position + size; the rim never teleports |
| screen change | 320 ms | old: scale 0.98 + fade (160 ms, `ease.in`); new: rise 8 u + fade (`spring.gentle`) |
| open a tile into its screen | 360 ms | shared element: the tile grows into the new screen's header |
| modal | 240 ms | scrim fade + window 0.94 -> 1 (`spring.snappy`) |
| toast | 240 in / 180 out | slide 12 u + fade |
| card pop-in | spring | 0.6 -> 1 + fade (`spring.bouncy`), **40 ms stagger** |
| card flip | 300 ms | rotateY 0 -> 90 (`ease.in`), swap face, 90 -> 0 (`spring.snappy`) |
| Switch row move | spring | `spring.bouncy` on the row offset |
| count-up | 600-1400 ms | `ease.out`; length grows with log10 of the number |
| NEW! / record burst | 420 ms | 0 -> 1.25 -> 1 (`spring.bouncy`) + 12-ray star burst (500 ms) |
| clear confetti | 1800 ms | 60 pieces (24 on 3DS), gravity 900 u/s², drag 0.6, spin, fade the last 400 ms |
| stars on clear | 900 ms | 5 stars arc out from the banner |
| editor place pop | ~220 ms | 0 -> 1.15 -> 1 (`spring.bouncy`) + 4 dust pixels |
| editor delete puff | 200 ms | shrink (`ease.in`) + 6-frame puff |
| panel dock | spring | `spring.snappy`; neighbours `spring.gentle` |
| drag ghost | live | 40 ms lag (lerp), tilt up to 3 deg with speed |

Stagger: `delay = min(i, 9) * 40 ms` (30 ms for rows), reading order.

### 17.3 Sound + rumble pairing

| Moment | Sound | Rumble (strength x ms) |
|---|---|---|
| focus move / rim glide | `ui_move` | none |
| confirm press | `ui_ok` | 0.15 x 30 |
| back | `ui_back` | none |
| error / locked | `ui_deny` | 0.35 x 80, two pulses |
| card pop-in (each) | `ui_tick`, pitched up per card | none |
| card flip | `ui_flip` | 0.1 x 20 |
| count-up | `ui_count` every 3rd step | 0.2 x 40 at the end |
| NEW! record | `ui_fanfare` | 0.5 x 120 |
| stage clear | the style's clear jingle | 0.6 x 200 |
| editor place / delete | `ed_place` / `ed_delete` | 0.1 x 15 / 0.2 x 30 |
| panel dock | `ui_dock` | 0.2 x 40 |
| like | `ui_like` | 0.3 x 60 |

Options > Controls > Rumble: Off / Light (default) / Normal; SDL2 `SDL_GameControllerRumble`; skipped where there is
no rumble. The same sound id restarts instead of stacking.

### 17.4 The C++ `anim` helper (built in D1, used by every screen)

```cpp
namespace mvr::anim {
struct Spring { float k, c; };                         // stiffness, damping (unit mass)
inline constexpr Spring kGentle{170, 26}, kSnappy{400, 28}, kBouncy{520, 20}, kWobbly{180, 12};
struct Bezier { float x1, y1, x2, y2; };               // cubic-bezier, solved by Newton + bisection
inline constexpr Bezier kOut{.2f, 0, 0, 1}, kIn{.3f, 0, 1, 1}, kInOut{.65f, 0, .35f, 1};

struct SpringValue {                                   // retargeting keeps velocity: no jumps
    float value = 0, velocity = 0, target = 0; Spring s = kSnappy;
    void set(float t); void snap(float v); bool step(float dt); bool resting() const;
};
struct SpringVec2 { SpringValue x, y; };

struct Tween {                                         // time-based, with a curve
    float from = 0, to = 1, duration = .16f, t = 0; Bezier curve = kOut;
    float value() const; bool step(float dt); bool done() const;
};

float stagger(int i, float step = .040f, int cap = 9); // min(i, cap) * step (0 with Reduce motion)

class Sequence {                                       // steps in order or together, with sound / rumble cues
public:
    Sequence& then(std::function<bool(float dt)> step);
    Sequence& wait(float seconds);
    Sequence& cue(UiSfx sfx, float rumble = 0, int rumbleMs = 0);
    Sequence& together(std::initializer_list<std::function<bool(float)>> steps);
    bool step(float dt);
    void skip();                                       // any button jumps to the end
};

float ease(uint32_t id, float target, Spring s = kSnappy); // per-widget value for immediate-mode UI
void  tick(float dt);                                  // once per frame; dt clamped to 1/20 s
bool  reduceMotion();                                  // Options + the OS setting
}
```

- Integration: semi-implicit Euler in fixed 1/240 s sub-steps (stable up to k = 600), so it looks the same at 30, 60
  or 144 fps.
- With `reduceMotion()`: springs snap, tweens become 90 ms fades, `stagger` returns 0, confetti and bursts are
  skipped (sound and rumble still play).
- `--anim-slow` runs UI animation at 1/4 speed to check curves.

### 17.5 Frame budgets

| Platform | Target | UI animation budget | Light variant |
|---|---|---|---|
| Windows / Android / Wii U | 60 fps | 1.5 ms CPU, < 400 extra draw calls | full |
| New 3DS | 60 fps (30 allowed in menus) | 0.8 ms CPU, < 120 extra draw calls | 24 confetti, 1-rect shadows, flips as width squash, no parallax, stagger cap 5, no glow |

Animate transforms and alpha, never layout; particles are pooled; off-screen things stop ticking; `--perf-ui` shows
the per-frame UI cost.

### 17.6 Reduce motion

Options > Accessibility > Reduce motion (OS setting as the default): no position / scale motion, no overshoot,
parallax, confetti or breathing; changes become 90 ms cross-fades; count-ups jump; flips cross-fade. Drag ghosts
still follow the pointer (direct manipulation, not decoration). Sound and rumble stay. The mockups honour
`prefers-reduced-motion`.

---

## 18. Settings and controls (D12)

### 18.1 Options (`options.html`)

- **Where:** a wide kit window (1040 x 600 px at 720p, `rWindow`, e3) over the **live game**: the title backdrop or
  the paused stage keeps drawing behind, so changes show for real (window size, pixel grid, smooth font, accent,
  HUD scale, Reduce motion). Only a 35% scrim, so you can see the effect.
- **Tabs** across the top as a segmented strip with a sliding accent pill: **Game, Video, Audio, Controls, Online,
  Accessibility** (L / R or Q / E). Each tab has an icon + a word.
- **Search** box at the right of the tab strip (Ctrl+F, or just start typing): it filters rows across every tab,
  shows the tab name as a small chip on each result, and highlights the matched letters.
- **Rows** (44 px): the name, then the control on the right: animated **switch**, **slider** with a value bubble
  that follows the knob, **segmented** choice, **stepper**, or ".." for a sub-page. A changed-from-default row shows
  a `warn` dot and a reset arrow on focus.
- **Live preview strip** (right column, 300 px): a small live picture of what the focused row does (a mini stage at
  the new pixel scale, a HUD at the new size, a sound wave for volume with a test blip on change, a colour-blind
  filter preview, the font sample). On Video rows the whole game behind reacts too.
- **Section headers** inside a tab (e.g. Video > Window / Picture / Performance), each with **Reset section**.
- **Footer:** the description of the focused row (one or two plain sentences from `Text/<lang>.txt`), then
  **Reset tab** and **Done**. Changes apply instantly; a "Keep this window size? 10 s" confirm guards the risky ones.
- **Rows per tab** (from the config keys, B7): Game (language, skip stage intro, continue BGM, show timer, camera,
  character, hints), Video (window size, full screen, UI size, pixel grid, smooth font, HD textures, frame rate
  "Follow theme", object shadows "Follow theme", screen shake, accent colour), Audio (master, BGM, S.E., UI sounds,
  voice, mono), Controls (-> 18.2, rumble, stick dead zone, touch layout -> 18.3), Online (server, account, name,
  privacy, auto-update), Accessibility (Reduce motion, colour-blind filter, high-contrast UI, text size, hold-to-run,
  hold vs toggle, input display).

### 18.2 Controls (`controls.html`)

- **Device bar** at the top: chips for each connected device (Keyboard, Pad 1 "Xbox", Pad 2 "Switch Pro", Touch),
  the active one first; glyphs switch automatically to the device last used. **Player profiles** for co-op: P1-P4
  tabs, each with its own bindings and a name, saved per device.
- **A drawn controller** (vector, our own drawing, never a photo or logo) in the centre for the detected family:
  Xbox, PlayStation, Switch Pro / Joy-Con, Wii U GamePad / Pro, 3DS, plus a keyboard drawing. Each button has a
  **callout line** to a label chip with its action ("Jump", "Run / Fire", "Pause"). Hovering a row lights the button
  on the drawing, and pressing a real button lights its row (a live input test).
- **Bindings list** (right): action, then primary and secondary binding chips with the device glyph. Click /
  A on a chip = **press-to-rebind**: the chip pulses "Press a button... (Esc to cancel, 5 s)", the drawing waits
  with a ring; on press it snaps in with a pop. **Conflicts:** if the button is already used in the same context,
  a `warn` banner says "Run is already on X: Swap / Keep both / Cancel", and the other row flashes.
- Reset to defaults per device; a "Glyphs" override (Auto / Xbox / PlayStation / Nintendo) for third-party pads.
- Glyph sets: Xbox (A B X Y, LB RB LT RT, View Menu), PlayStation (cross circle square triangle, L1 R1 L2 R2,
  Create Options), Nintendo (A B X Y with Nintendo positions, L R ZL ZR, - +), Wii U, 3DS (A B X Y L R, ZL ZR on
  New 3DS, Start Select). Each glyph is our own drawing in the 8.1 icon rules, 16 u, filled circle or pill.

### 18.3 Touch layout editor (Android, Wii U GamePad, 3DS bottom screen) (`touch.html`)

Today (engine/platform/TouchControls.h): a slide d-pad on the left (one finger can hold two directions), a big
Jump plus Run / Fire on the right, Start top-right, Back top-left, and the overlay fades after 5 s without a touch.
The editor keeps that logic and makes the layout editable:
- The **game runs behind** (a looping demo of the current stage) with the buttons drawn on top as they will look.
- **Drag** any button to move it (snaps to an 8 u grid and to the other buttons' edges, with guide lines); **pinch
  or drag the corner handle** to resize (min 16 u, max 64 u); a per-button **opacity** slider (20-100%) and a
  global "Fade when idle" (Off / 5 s / 10 s).
- The selected button shows handles, its name and its size; a side sheet has Opacity, Size, "Show label",
  "Haptic on press".
- **Presets** (segmented): **Classic** (today's layout), **One-hand** (d-pad and buttons both on the right, small),
  **Big buttons** (everything +40%, more spacing), and Custom slots 1-3.
- **Haptics** switch (Off / Light / Strong) with a test tap; d-pad style (Slide cross / Floating stick); left-handed
  mirror.
- **Try it** button: plays the stage for real with the new layout, a back arrow returns to the editor.
- Saved per device in `config.json` ("TouchLayout"); Reset to Classic.

## 19. Per-theme custom UI (B9): packs can skin any screen

A style or theme pack can ship its own UI art. If a piece is there, that screen uses it; if not, it falls back to
the kit. The kit always draws the *structure* (layout, focus, motion, sound timing, accessibility), so a themed
screen still behaves like every other screen.

| Element | Override file in the pack (`UI/`) | What the kit keeps |
|---|---|---|
| HUD | `HUD/layout.json` + sprites (lives, coins, score, timer, reserve box, banner) | safe area, scaling, HideHUD, colour-blind filter |
| Clear banner | `Banners/clear.png` (or a font + text), `Banners/timeup.png`, `gameover.png` | timing, NEW! burst, count-up |
| Fonts | `Fonts/pixel.png` + `.fnt` (big / small), `Fonts/number.png` | fallback glyphs (CJK -> smooth font), outline rules |
| Panels | `Panels/window.9.png` (9-slice), `Panels/card.9.png`, `Panels/band.png` | padding, focus rim, shadow (unless the art has one: `"shadow": false`) |
| Pause / intro / clear | `Screens/pause.json`, `intro.json`, `clear.json`: backdrop, band art, card frame art | the layout grid, the toolbar order, the characters |
| Ability card frames | `Cards/movement.png`, `rule.png` | the face art, spin, flip |
| Cursor | `Cursor/pointer.png`, `Cursor/brackets.png` | the glide and breathe motion |
| Icons | `Icons/<name>.png` (24 u) | tooltips, labels, the 8.1 sizes |
| Sounds | `Sounds/ui_*.wav` (any of section 7) | volume, the no-stack rule, rumble |
| Accent / tint | `theme.json`: `accent`, `tint`, `textOnAccent` | the contrast clamp in 1.3 / 1.4 always runs |

Rules so it stays cohesive: pack art is drawn at whole pixel multiples on the kit's grid; text colour and outline
come from the kit unless the pack passes the contrast test; a screen may mix pack art and kit parts (e.g. a pack
pause band with kit icon buttons). The full file list for pack makers goes in `docs/style_packs.md` (B9).

## 20. Screen inventory (D13): every screen, one system

Nothing keeps the old look. Each row is redesigned from this document; tick **Done** when the C++ screen matches
its mockup or pattern. "Pattern" names the layout from section 21.

| # | Screen / pop-up (code) | Pattern | Components | Mockup | Done |
|---|---|---|---|---|---|
| 1 | Boot / loading (main.cpp bootFrame; 3DS progress) | Loading | logo, 4 u progress bar, tip line | follows Loading | [ ] |
| 2 | Title (`TitleScreen`) | Home | profile chip, icon buttons, mode row, bubble | `title.html` | [ ] |
| 3 | Name prompt (`NamePromptScreen`) | Form modal | window, text field, on-screen keyboard (pad), OK | follows Form modal | [ ] |
| 4 | Avatar pick / painter (`AvatarPickScreen`, PickIcon) | Grid picker | circle avatars, grid, tabs | follows Grid picker | [ ] |
| 5 | Welcome / What's new / History (`ChangelogScreen` Mode) | Reader | window, header, scroll, chips per version | follows Reader | [ ] |
| 6 | Update available (`UpdateScreen`) | Confirm | window, progress, two buttons | follows Confirm | [ ] |
| 7 | Server screen (`ServerScreen`) | List + detail | rows, status dots, test button, toast | follows `online.html` | [ ] |
| 8 | Profile (`ProfileScreen`) | Card grid | stat cards, count-up, bubble, toolbar | `profile.html` | [ ] |
| 9 | Options (`OptionsScreen` Main / Display) | Settings | tabs, rows, switches, sliders, preview, search | `options.html` | [ ] |
| 10 | Controls (`ControlsScreen`) | Settings | controller drawing, binding chips, rebind, conflicts | `controls.html` | [ ] |
| 11 | Touch layout editor (new) | Canvas tool | draggable buttons, handles, presets | `touch.html` | [ ] |
| 12 | Credits (`CreditsScreen`) | Reader | scrolling roll, section headers, avatars | follows Reader | [ ] |
| 13 | Adventure save slots (`AdventureSlotScreen`) | Card row | 3 slot cards, stats, Continue / Worlds / Delete | follows Card row | [ ] |
| 14 | World select (`WorldSelectScreen`) | Card row | world cards, locks, progress | follows Card row | [ ] |
| 15 | Adventure world map (`WorldMapScreen`) | Map | path nodes, level card pop-up, HUD strip | follows Map | [ ] |
| 16 | Stage select (`StageSelectScreen`) | List + detail | rows, preview, badges | follows `online.html` | [ ] |
| 17 | Levels hub (`LevelsHub` tabs Mine / Game / Online) | List + detail | tabs, rows, search, filter, actions | `online.html` | [ ] |
| 18 | Levels hub pop-ups (Actions, Confirm, Text, Filter, Detail, Rate, Code) | Modal / sheet | window, chips, stars, text field | follows Modal | [ ] |
| 19 | Online stage browser + stage detail | List + detail | rows, badges, lock, comments | `online.html` | [ ] |
| 20 | Filter modal / "Oops!" modal | Modal | logo toggles, difficulty badges / one message | follows Modal | [ ] |
| 21 | Theme gallery (F17) | List + preview | style list, preview, info, accent change | `gallery.html` | [ ] |
| 22 | Stage pack (`StagePackScreen`) | Card row | pack cards, progress, stage list | follows Card row | [ ] |
| 23 | Challenge / planets (`ChallengeScreen`, `ChallengePlanetScreen`) | Card row / Map | planet cards, leaderboard | follows Card row | [ ] |
| 24 | Run summary (`RunSummaryScreen`) | Results | count-up, records, toolbar | follows `clear.html` | [ ] |
| 25 | Stage intro (`StageIntroCard` + modern branch) | Intro | title drop, tags, characters, spinning cards | `intro.html` | [ ] |
| 26 | Play HUD (per style) | HUD | pack art or kit HUD (19) | per style (B2) | [ ] |
| 27 | Pause (`PauseMenu`) | Overlay + toolbar | band, ability cards, toolbar, bubble | `pause.html` | [ ] |
| 28 | Ending sequence (per style, B8) | In-game | style art, score count | per style | [ ] |
| 29 | Stage clear (`Result`, Demo 2.1 SingleStageClear) | Results | banner, count-up, records, characters, rating | `clear.html` | [ ] |
| 30 | Game over / Time up (`Kind`) | Banner | banner on scrim, Retry / Quit toolbar | follows Banner | [ ] |
| 31 | Confirm dialog (`ConfirmDialog`, "Ask") | Confirm | window, message, Yes (primary) / No; danger variant for delete | follows Confirm | [ ] |
| 32 | NPC / message boxes (F8) | Bubble | speech bubble, theme font, typing | follows Bubble | [ ] |
| 33 | Toasts (game + editor) | Toast | bottom-right stack, Undo | in `editor.html` | [ ] |
| 34 | Editor main window (`Editor` Edit / Menu / Settings) | Editor shell | hotbar, inventory, docking, popovers | `editor.html` | [ ] |
| 35 | Editor Open / Prompt / ObjectList (`Editor::Mode`) | Modal / panel | file grid, text field, list with filter | follows Modal | [ ] |
| 36 | Editor managers: Manage, Theme, Costume, PixelArt, EnemyTemplate, Music | Workspace | template strip, preview, props, Advanced | `creator.html` | [ ] |
| 37 | The 45 MapEditor dialogs (pickers, managers, tools, app) | Kit dialog | window shell, list + preview + info | `dialog.html` | [ ] |
| 38 | Play-test overlay (editor) | Overlay | iris wipe, "Esc back" chip | follows Overlay | [ ] |
| 39 | Loading / skeleton (online lists, thumbnails) | Loading | skeleton rows, shimmer | in `online.html` | [ ] |
| 40 | Error / offline states | State | inline error card, offline chip | section 9 | [ ] |

## 21. Layout patterns (what "follows pattern X" means)

| Pattern | Shape | Used by |
|---|---|---|
| Home | top bar + centred hero row + footer | Title |
| Card row / Card grid | one or two rows of big cards, focus rim glides, details on A | Profile, save slots, worlds, packs, challenge |
| List + detail | 60/40 split: rows left, big preview + actions right | Levels hub, online, stage select, server |
| List + preview | narrow list, big preview, info column | Gallery |
| Settings | tab strip, search, rows, live preview column, footer | Options, Controls |
| Reader | one scrolling column in a window, version / section chips | Welcome, What's new, Credits |
| Modal / Confirm / Form modal | window e3 on a scrim, title, body, actions bottom right (primary right) | every pop-up |
| Overlay + toolbar | dim level + top band + bottom icon toolbar with bubbles | Pause, clear, summary |
| Results | banner, count-up rows, then panels slide in | Clear, run summary |
| Intro / Banner | centred title on black or dimmed level | Intro, game over, time up |
| Map | scrolling map with path nodes and a level card | World map, planets |
| Editor shell / Workspace / Canvas tool | docked panels around a canvas | Editor, creators, touch layout |
| Toast / Bubble / State | small parts | everywhere |
