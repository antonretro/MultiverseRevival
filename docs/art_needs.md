# Art needs: every missing or stand-in piece (F0 audit)

Task F0 of `docs/RELEASE_1_0.md`. Written 2026-11-29 from static reading only (grep of `game/` and `engine/`,
`docs/parity_beta5.md`, `docs/object_index.md`, `docs/ui_redesign_plan.md`, `data/ours/`). Nothing was run.

## How to read this

- **Status**: `missing` = nothing drawn or no art exists; `placeholder` = a box, bar, borrowed frame or
  stand-in drawn by us (the game logs it as `PLACEHOLDER` or `STANDIN` through `LevelViewer::noteFallback`).
- **Per style**: `per style` = one set for every game style (the object's art comes from the style's sprite
  sheet, so each style needs its own). `once` = one set for the whole game (UI, title, profile, flags).
- **Sizes**: a size marked `[guess]` is a proposal, not taken from a source. Exact sizes for art that comes
  from the data files are `[C]` in the parity docs.
- **Prompt rules** (apply to every prompt below): ChatGPT image generation does not give exact pixels. Ask for
  the subject at a large size (for example 1024 px on the long side, on a plain background), then clean it up:
  downscale to the target size with nearest-neighbour, snap to a 1-px grid, and flatten to the palette.
  Every prompt says **original pixel art, not a Nintendo or neoarc asset, not Mario, not from any existing game**.
  Never paste a copy of an original sprite into a prompt or into git.
- **Palette rule for every item**: 6-8 colours per sprite, 1-px dark outline, flat shading, no anti-aliasing,
  transparent background (PNG alpha). Match the game's own pixel grid (the 16-px tile grid of the 416x240 screen).

## Audit findings that need Anthony's decision first

1. **`data/ours/TitleLogo.png` looks like a Mario-branded logo** ("MARIO Multiverse", "Super Fanmade Mario Bros.",
   with the rainbow lettering). Files in `data/ours/` are tracked in git. Under F2 (no Nintendo or neoarc assets
   in git) and F3 (our own default style), this logo should be redrawn as an original title. Status: `placeholder`
   (needs a decision). Origin is not known from the repo, so this is a flag, not a verdict.
2. **`data/ours/EditorCard.png`** shows a Mario-like character with blocks and a pipe. Same question as 1. Status:
   `placeholder` (needs a decision). It is the editor card / thumbnail.
3. **`data/ours/worldmap_art.png`** and `data/ours/WorldMap/classic.json` were not inspected in this pass.
   Check them before F1.
4. **Count of palette icons and object frames is not done here.** The full per-style list of `PLACEHOLDER` and
   `STANDIN` kinds comes from `tests/placeholder_scan.cpp` (it writes a markdown table). It was **not run**, because
   F0 is read-only and static. Run it in a later session, then append its table to section 9.

---

## 1. Title screen (ui redesign D2) — once

Source: `docs/ui_redesign_plan.md` §4 (top bar + 5 mode tiles). Status: `missing` (D2 not built yet).

| id | where used | size | style notes | status | prompt |
|---|---|---|---|---|---|
| T1-T8 | title top bar: 8 blue icon buttons, top right, incl. Gallery (plan §4) | 16x16 frame, icon 12x12 [guess] | flat blue rounded-square button, white glyph, 1-px outline; one set | missing | "Original pixel art set of 8 small square UI icons, 16x16 pixels each, flat blue rounded-square button background, simple white glyph, 1-pixel dark outline. Icons: (1) gallery / picture frames, (2) save / floppy disk, (3) settings gear, (4) help question mark, (5) mail envelope, (6) friends / people, (7) trophy, (8) power / exit. Transparent background outside the button. No text. Original design, not any existing game's icons." |
| T9 | profile chip, top left: circle avatar frame | 24x24 frame [guess] | round gold/white ring, drawn once; the avatar fills it | missing | "Original pixel art circular avatar frame, 24x24 pixels, a round white ring with a dark outline and a small shadow at the bottom-right, transparent centre (avatar sits behind). No text. Original design." |
| T10 | profile chip: country flag (16x11) | see flags, section 2 | | missing | see section 2 |
| T11-T15 | 5 mode tiles in one centred row (plan §4): big framed art, one per main mode | 96x96 each [guess] | framed pixel art panel with a scene; the 5 modes are the main menu modes (names from `game/states/MenuScreens.cpp`, not checked here) | missing | "Original pixel art menu tile, 96x96 pixels, a framed scene illustrating [MODE SCENE], warm bright palette of 8 colours, 2-px wooden or stone frame, no text, no characters from any existing game. Scene for the mode: [fill in]." (One prompt per tile, 5 in total.) |

## 2. Profile and stats (D3) — once

Source: `docs/ui_redesign_plan.md` §4 (F49 + "profile details"). `docs/AUDIT.md:39`: the flag is a frame number
only (the 2019 sheet has no names). Status: `placeholder` for flags, `missing` for the stat icons.

| id | where used | size | style notes | status | prompt |
|---|---|---|---|---|---|
| P1 | 10 stat cards, top 5: doors entered, enemies stomped, deaths, fireballs thrown, total coins | 24x24 icon [guess] | one icon per card, same flat style as T1-T8 | missing | "Set of 5 original pixel art stat icons, 24x24 pixels each, flat style, 1-px dark outline, 6-colour palette: (1) an open doorway, (2) a boot stomping a round enemy, (3) a small skull, (4) a fireball, (5) a gold coin. Transparent background, no text, original designs." |
| P2 | bottom 5 cards (ours, plan §4): stages cleared, Yoshi rides, stages liked, comments, stages made | 24x24 [guess] | **the bottom 5 are still sketches in neoarc's build; they must be drawn, not copied** | missing | "Set of 5 original pixel art icons, 24x24 pixels each, flat style, 1-px dark outline: (1) a flag on a castle, (2) a green dinosaur-like rider on a saddle (original character, not Yoshi), (3) a heart, (4) a speech bubble, (5) a hammer and a block. Transparent background, no text, original designs." |
| P3 | flags for the country on the profile and the title chip | 16x11 [guess] | simplified national-style flags, pixel art; one per country in the country list (list not in the repo yet: `docs/RELEASE_1_0.md` C1 does not name it) | missing (only a frame number exists) | "Pixel art flag icon, 16x11 pixels, simplified flat design of the flag of [COUNTRY], 4-6 colours, 1-px dark outline, transparent corners rounded. No text. One image per country." |
| P4 | 10 stat cards: detail-view header icon | 32x32 [guess] | a larger version of P1 | missing | "Same style as the 24x24 stat icons, enlarged to 32x32, one per stat card (10 in total)." |
| P5 | avatar painter / profile chip: default circle avatar (when no painting exists) | 16x16 [guess] | a generic round face in one neutral style | placeholder (no default avatar) | "Original pixel art default avatar, 16x16 pixels, round head with two dot eyes and a small smile, neutral colours, 1-px outline, transparent corners. Original design, not any existing character." |

## 3. Stage intro (D4) — once for the frame, per style for the backdrop

Source: `docs/ui_redesign_plan.md` §4 (F55). Status: `missing`.

| id | where used | size | style notes | status | prompt |
|---|---|---|---|---|---|
| I1 | ability card face: 1 per ability (plan lists double jump, wall jump, ground pound, spin, carrying a shell) | 40x56 card [guess] | the card has a coloured header: blue = movement, orange = other (plan §4, F57); the card art is 32x32 inside | missing | "Original pixel art card, 40x56 pixels, rounded corners, blue header strip at the top with a small run icon, a 32x32 picture of [ABILITY] in the middle, 1-px dark outline, 8-colour palette. Original character, not Mario, Luigi, Toad or Peach. No text." (Make 5 faces, one per ability.) |
| I2 | ability card header icon, orange kind | 12x12 [guess] | coin or "!" icon on an orange strip | missing | "Original pixel art small icon, 12x12, a gold coin on an orange header strip, 1-px dark outline. No text." |
| I3 | "x lives" next to the character | 16x16 [guess] | the hero's head icon in our own style (not Mario) | missing (the hero is not ours yet) | "Original pixel art head icon for the player's hero, 16x16, a simple round head with a cap in red and brown. Original character, not Mario. Transparent background." (Replace with the F3 hero when it exists.) |
| I4 | character pick: small portrait per playable character (F37) | 24x24 [guess] | one per playable character; only the ones in the stage's PlayableCharacters list | missing | "Original pixel art portrait, 24x24, [CHARACTER] head and shoulders, 8-colour palette, 1-px outline. Original design; not any existing character." |
| I5 | tag icons (3 named: Traditional, Short, Custom enemy; the others come from the tag list) | 12x12 [guess] | small flat icons, one colour each | missing | "Set of tag icons, 12x12 pixels each, flat, 1-px outline, one colour per tag: (1) Traditional: a scroll, (2) Short: a stopwatch, (3) Custom enemy: a little monster. No text. Original designs." |
| I6 | level backdrop: dimmed level background (plan says it is the level's own background dimmed, not a new asset) | none | uses the level's background; a dimming overlay only | not missing | nothing to draw; the overlay is code. |
| I7 | the creator avatar (circle) and creator flag | 24x24 and P3 | | missing | see T9 and P3 |

## 4. Pause screen (D5) — once

Source: `docs/ui_redesign_plan.md` §4 (F57); `docs/object_index.md:2053` says the pause draws the `AbilityFlag` sprite.
Status: `missing` for the toolbar; the ability card art is in I1.

| id | where used | size | style notes | status | prompt |
|---|---|---|---|---|---|
| U1-U9 | pause toolbar, bottom: Back, Sound, Screenshot / view, Camera, Character, Continue (selected, red corner brackets), Ability flags / records toggle, More, Report (red "!") | 24x24 icon, 32x24 button [guess] | flat pixel icons in the kit colours; Continue and Report use red accents | missing | "Set of 9 original pixel art toolbar icons, 24x24 pixels each, flat style, 1-px dark outline, 6-colour palette: (1) left arrow (Back), (2) speaker (Sound), (3) camera frame (View / screenshot), (4) video camera (Camera), (5) a hero head (Character), (6) play triangle (Continue), (7) a clipboard with a star (Records), (8) three dots (More), (9) a red exclamation mark in a triangle (Report). Transparent background, no text." |
| U10 | selected-button corner brackets | 4x4 corner pieces [guess] | red, drawn as a frame, not a sprite | missing | drawn by code, no art prompt needed (a red bracket shape). |

## 5. Stage clear and online parts (D6) — once

Source: `docs/ui_redesign_plan.md` §4 (F56). Status: `missing` (the online parts are planned; the local stage clear is in B1).

| id | where used | size | style notes | status | prompt |
|---|---|---|---|---|---|
| C1 | commenter portrait, talking: 2-3 frames (mouth closed, open, open + spit dots) | 48x48 [guess] | one generic portrait for everyone; talks while the text types out | missing | "Original pixel art portrait, 48x48 pixels, a friendly generic person's head and shoulders, 3 frames: mouth closed, mouth open, mouth open with two small spit dots. 8-colour palette, 1-px outline, transparent background. Original character, not any existing character." |
| C2 | rating sign: a small board for the rating number | 32x24 [guess] | wooden board with a star, number drawn by code | missing | "Original pixel art sign board, 32x24 pixels, wooden frame, a yellow star on the front, transparent background, 1-px outline. No text (numbers are drawn in code)." |
| C3 | Like (thumbs up) and Comments (speech bubble) and Retry and Back icons (toolbar) | 24x24 [guess] | same flat style as U1-U9 | missing | "Set of 4 original pixel art icons, 24x24 pixels each, flat style, 1-px outline: a thumbs up, a speech bubble, a circular arrow (retry), a left arrow (back). Transparent background, no text." |
| C4 | top-3 world records medals (gold, silver, bronze) | 16x16 [guess] | three medal discs | missing | "Set of 3 pixel art medals, 16x16 pixels each: gold, silver, bronze discs with a small ribbon, 1-px dark outline. Transparent background, no text." |
| C5 | NEW! tag (yellow) | 32x12 [guess] | bold yellow tag, text drawn by code | missing (a tag shape only) | "Original pixel art tag shape, 32x12 pixels, a yellow rounded tag with a dark outline, no text (the word is drawn in code)." |

## 6. Editor ribbon and palette (D7) — per style for palette icons, once for the ribbon

Source: `docs/ui_redesign_plan.md` §3 and §5 item 2: palette and ribbon icons come from the active style's sprites and are
hidden when the style has no art (Mario Maker rule). Status: `placeholder` where the style has no art. Palette
data is in `docs/data/editor_palette.json` (one icon per entry; not counted in this pass).

| id | where used | size | style notes | status | prompt |
|---|---|---|---|---|---|
| E1 | ribbon tab icons: Home, General, Blocks, Platforms, Items, Enemy, Gizmos, Events, Etc | 16x16 [guess] | one per tab, flat, 1-px outline | missing (the ribbon tabs are plan §3 text right now) | "Set of 9 original pixel art ribbon tab icons, 16x16 pixels each, flat style, 1-px outline: (1) house (Home), (2) gear (General), (3) brick block (Blocks), (4) bridge (Platforms), (5) mushroom (Items), (6) small enemy (Enemy), (7) pipe (Gizmos), (8) flag (Events), (9) three dots (Etc). Transparent background, no text, original designs." |
| E2 | group buttons, big and small: the Lock and Hide toggles (x6 each) and Tools | 16x16 / 24x24 [guess] | locked = closed padlock, hidden = closed eye | missing | "Set of 4 original pixel art icons, 16x16 pixels: open padlock, closed padlock, open eye, closed eye. 1-px outline, flat colours. Transparent background." |
| E3 | status bar icons (MainStage / Sub1-4, Selected, GAME size, TILE) | 8x8 [guess] | small flat glyphs | missing | "Set of 4 original pixel art glyphs, 8x8 pixels: a stage flag, a cursor, a box with size marks, a tile grid. Transparent background." |
| E4 | palette icons (per object): one per palette entry | 16x16 | from the active style's sprites; some styles have no art (hidden by the Mario Maker rule) | per style, `placeholder` where the style has none | Per style, these come from the sprite sheet, not a new drawing. For a style with no art (F3's own style), draw one icon per palette entry. Prompt for each entry: "Original pixel art icon, 16x16 pixels, [OBJECT NAME] drawn in the style of [STYLE], 1-px outline, transparent background, no text." |
| E5 | pop-up grid cards: sprite-thumbnail drop-downs (Goomba > Galoomba / Goombrat / Goombud) | 16x16 thumbnail | from the same palette entries as E4 | per style | same as E4 |

## 7. Objects and gizmos with placeholder or stand-in art (per style)

Each row is a `noteFallback` the game logs in play. Every row needs its own art in **every style** (the "per style" note).
Where the code says "placed by eye" or "[guess]", the size is the one the game draws now.

| id | where used (file:line) | what is drawn now | size (now / proposal) | style notes | status | prompt |
|---|---|---|---|---|---|---|
| O1 | Pixel Art Wall 6063: `game/states/LevelViewerBatch3.cpp:52-53`; `docs/object_index.md:2093` | the game draws a placeholder frame; no class found | proposal 16x16 tile [guess] | per style; a wall tile | placeholder | "Original pixel art wall tile, 16x16 pixels, [STYLE] look, a painted pixel mural of a simple pattern, 1-px outline, 6-colour palette, seamless when tiled. Transparent background if needed. No text." |
| O2 | Magnet 6059: `docs/object_index.md:2094`, `LevelViewerBatch3.cpp:53` | placeholder; state `HeldByMagnet` | 16x16 [guess] | per style | placeholder | "Original pixel art magnet, 16x16 pixels, a horseshoe magnet red and blue, 1-px outline, transparent background. Original design." |
| O3 | On/Off Button 6062: `game/states/LevelViewerOnOff.cpp:29`, `LevelViewerBatch3.cpp:54`; `game/objects/GizmosBatch4.h:203` | the placeholder frame, frames 0x4a (on) and 0x4b (off) | 16x8 button [guess] (footprint 16 px [guess]) | per style; two frames | placeholder | "Original pixel art on/off button, 16x8 pixels, two frames: blue (off) and red (on), a round dome with a dark outline, transparent background, no text." |
| O4 | Crate 6065: `game/states/LevelViewerBatch3.cpp:1424-1425`; `docs/ROADMAP.md:47` | a brown box drawn by us (STANDIN) | 16x16 [guess] | 5 kinds: Crate, Pumpkin, Metal, Ice, Crystal (ROADMAP:47) | placeholder | "Set of 5 original pixel art crates, 16x16 pixels each, same shape, 1-px outline: (1) wooden crate, (2) pumpkin crate with an orange face, (3) metal crate with rivets, (4) ice crate, pale blue translucent, (5) crystal crate, purple faceted. Transparent background, no text." |
| O5 | Banzai Bill Blaster 6054: `game/states/LevelViewerBatch3.cpp:1190-1191` | borrowed Enemy frame 0x88 at x2 [guess] | 32x32 [guess] | per style | STANDIN (borrowed) | "Original pixel art bullet cannon, 32x32 pixels, a grey cylinder with a grille on the front, facing right, 1-px outline, transparent background. Original design." |
| O6 | Banzai Bill 3069: `LevelViewerBatch3.cpp:1194-1195` | Bullet Bill frame 85 at x4 (E_BanzaiBill art not mapped) | 64x64 [guess] | per style; the big bill, 2 frames (fly, blink) | STANDIN (borrowed) | "Original pixel art giant bullet, 64x64 pixels, flying left, 2 frames: normal eyes and blinking eyes, a black and grey bullet with a red stripe, 1-px outline, transparent background. Original design; not Bullet Bill." |
| O7 | Rugby Ball 3076: `LevelViewerBatch3.cpp:1308-1309` (`docs/object_index.md:2234`) | Boulder frame 0xb5, spun (no Rugby Ball frame) | 16x16 [guess], 4 spin frames | per style | STANDIN (borrowed) | "Original pixel art ball, 16x16 pixels, a brown and white rugby ball, 4 frames rotating, 1-px outline, transparent background. Original design." |
| O8 | Yoshi tongue (vehicle): `LevelViewerBatch3.cpp:1336-1351`, `:386-411`; `docs/parity_beta5.md:90` | pink bar drawn by eye (STANDIN) | tongue segment 8x4 + tip 8x8 [guess] | once (the tongue is one shape); not per style | STANDIN | "Original pixel art tongue, 8x8 pixels, a pink tongue tip with a darker outline, plus a 8x4 segment for stretching, transparent background, 1-px outline. Original design." |
| O9 | Yoshi egg: `game/states/LevelViewerFinal.cpp:89` | white box with green spots, drawn by us | 16x16 [guess] | per style | STANDIN | "Original pixel art egg, 16x16 pixels, a white egg with two green spots, 1-px outline, transparent background. Original design." |
| O10 | FrozenIce block: `game/states/LevelViewerFinal.cpp:102` | translucent blue box, drawn by us | 16x16 tile [guess] | per style | STANDIN | "Original pixel art ice block tile, 16x16 pixels, translucent light blue with white highlights, 1-px dark outline, transparent background, seamless when tiled. Original design." |
| O11 | Frozen Mario: `game/states/LevelViewer.cpp:2601-2602` | blue tint instead of the FrozenIce block art | hero frame, same size as the hero (F3 hero) | per style (per hero) | STANDIN | "Original pixel art frozen hero, same size and pose as the hero's idle frame, covered in a pale ice crust with frost highlights, transparent background, 1-px outline. Original design." |
| O12 | Snow (EventObject snowflake): `game/states/LevelViewerObjects.cpp:637-642` | snowflake drawn by us (the original is not copied) | 8x8 [guess] | once; not per style | STANDIN | "Original pixel art snowflake, 8x8 pixels, a six-point flake in white and pale blue, 1-px outline, transparent background. Original design." |
| O13 | Lift deck: `game/states/LevelViewerPlatforms.cpp:144` | brown bar: the style tile sheet has no lift cells | 32x8 [guess] | per style | PLACEHOLDER | "Original pixel art lift platform, 32x8 pixels, a wooden plank deck with rivets, 1-px outline, transparent background, seamless when tiled horizontally. Original design." |
| O14 | Track platform (roadmap extension): `game/states/LevelViewerRoadmap.cpp:84` | gold bar drawn by us | 32x8 [guess] | once | STANDIN | "Original pixel art track platform, 32x8 pixels, a gold bar with a dark outline and small rail marks, transparent background. Original design." |
| O15 | Pipe outline, MapObject 1001: `game/states/LevelViewer.cpp:1153` | PLACEHOLDER outline | pipe art per style | per style | PLACEHOLDER | "Original pixel art pipe, [WIDTH] x [HEIGHT] pixels, green (or the style's colour) with a lip, 1-px outline, transparent background. Original design; not any existing pipe." |
| O16 | Enemy SpikeTop shell: `game/states/LevelViewer.cpp:2119` | shell drawn by us (no original sprite) | 16x16 [guess] | per style | STANDIN | "Original pixel art spiked shell enemy, 16x16 pixels, a red dome with white spikes, 2 frames (walk), 1-px outline, transparent background. Original design; not Spiny." |
| O17 | Custom Enemy wings: `game/states/LevelViewerCustomEnemy.cpp:146` | two pale rectangles drawn by us (no wing frame in the data) | 16x12 [guess], 2 frames (flap) | once | STANDIN | "Original pixel art pair of wings, 16x12 pixels each, white with grey feather lines, 2 frames (flap up, flap down), 1-px outline, transparent background. Original design." |
| O18 | Custom Enemy with no picture: `game/objects/CustomEnemy.h:75`, `LevelViewerBatch3.cpp:1330` | the Goomba placeholder walker frame | 16x16 [guess] | once; a neutral "missing picture" walker | placeholder | "Original pixel art missing-picture enemy, 16x16 pixels, a grey blob with a question mark, 2 walk frames, 1-px outline, transparent background. Original design; not Goomba." |
| O19 | Key inventory (flying key stand-in): `game/states/LevelViewerDoors.cpp:43` | the bar shows keys held as stand-in | key icon 8x8 [guess], key-door icon 8x8 [guess] | once | STANDIN | "Set of 2 original pixel art icons, 8x8 pixels: a gold key, and a small locked door with a keyhole. 1-px outline, transparent background." |
| O20 | Generic PLACEHOLDER (any palette object with no art): `game/states/LevelViewer.cpp:1432-1433` | a coloured box / outline | per object | per style | PLACEHOLDER | Not yet listed object by object. The per-style list comes from `tests/placeholder_scan.cpp` (see the audit notes). |
| O21 | MISSING_ART (enemy with no animation and no frame): `game/states/LevelViewerBatch3.cpp:1096` | nothing drawn | per enemy | per style | MISSING_ART | Not yet listed object by object. Same source as O20. |

## 8. HUD, items and panels (F51, F52, E1, E4, E6) — per style for the HUD, once for panels

| id | where used | size | style notes | status | prompt |
|---|---|---|---|---|---|
| H1 | HUD heart row (F51): one heart per HP unit | 8x8 [guess] | per style HUD (the heart is a new icon for styles without one) | missing | "Original pixel art heart, 8x8 pixels, red with a white highlight and dark outline. Transparent background." |
| H2 | HUD clock icon (F51, ms timer) | 8x8 [guess] | per style | missing | "Original pixel art clock icon, 8x8 pixels, white face with a dark outline and two hands. Transparent background." |
| H3 | HUD reserve-item box (F51) | 24x24 frame [guess] | per style; holds the reserve item | missing | "Original pixel art item box frame, 24x24 pixels, a grey rounded square with a dark outline and an inner light border. Transparent centre. No text." |
| H4 | translucent item panels with cloud handles (F52): panel 9-slice, coin icon, coin 10 / 30 / 50 text in code | panel 9-slice [guess], coin 8x8 | once | missing | "Original pixel art translucent panel, 9-slice, 24x24 pixels per corner, white at 50% alpha with a soft dark outline and a cloud-shaped handle on the top, transparent background. No text." |
| H5 | Icicle object (E1, ours) | 16x16 [guess] | once; not in any style yet | missing | "Original pixel art icicle, 16x16 pixels, pale blue with a white highlight and a sharp tip pointing down, 1-px dark outline, transparent background. Original design." |
| H6 | Score popups (E4): text only | none | no art needed; the number is drawn by code | not missing | nothing to draw. |

## 9. Still to check (not done in this pass)

- Run `tests/placeholder_scan.cpp` (`build/mvr_placeholder_scan <out folder> <data folder>`) for the full per-style
  list of `PLACEHOLDER` / `STANDIN` / `MISSING_ART` kinds, and append its table here.
- Demo 2.1 B5 features with no art source yet (F9 crate kinds beyond Crate, F24 Magic Orb, F25 3UP, F42 Angry Sun,
  F27/F28/F33/F34 music and pixel-art tools, F35 flagpole jump-over): check the decomp first
  (`multiverse-decomp-lookup`) before any prompt is written.
- The country list (P3) and the tag list (I5): both need a decision from Anthony.
- Costumes `data/ours/Resources/Sprite/Costumes/Costume164-166.png` were not reviewed (they are costumes, not
  placeholders).
- F3 (our own default style): every object here will need its own original version in that style. This file
  lists the art needed now; F3's sprite list is a later step.

## Suggested order for F1

1. Decide the two `data/ours/` logos (audit findings 1-2).
2. Generate the once-only UI sets: T1-T8, P1-P2, U1-U9, C3-C4, E1-E2 (one batch, consistent palette).
3. Generate the object sets for the default style: O1-O21 (per-style items first in the F3 style).
4. Flags (P3) and tags (I5) after the country and tag lists are decided.
