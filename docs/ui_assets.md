# UI assets, HUD and menu kit

How the original game's HUD, font and menu graphics work, and how the remake draws them
(`engine/ui/BitmapFont`, `engine/ui/UiKit`, `game/ui/Hud`). Sources:

- Data: Demo 2.1 `Resources/Sprite` (engine v8.3). All UI sprites are plain JSON
  "Neoarc's Sprite v2.0": no encryption, no named animations.
- Code: Ghidra pseudocode of the 2019 build (`recovery/export/Mario2019/decomp`, from
  `recovery/bin/v0.1.1/Mario.exe`). Addresses below are from that build.
- Tool: `python recovery/tools/ui_sheets.py <Resources/Sprite> <out dir>` writes, for each UI sprite,
  a frame table (`<name>.txt`) and a numbered sheet (`<name>.png`), plus `font_glyphs.txt`.
  These outputs contain original art, so keep them out of git.

Status words follow docs/CONVENTIONS.md: **confirmed**, **inferred**, **placed by eye**.

## Files

| Sprite | PNG | Frames | Use |
|---|---|---|---|
| Hud.sprite | Hud.png 128x256 | 44 | HUD digits, icons, heads, banners |
| FontPP.sprite | **Font.png** 128x128 | 256 | proportional font, one frame per char code |
| (none, built in code) | Font.png | 256 | fixed 8x8 font ("Font" in the exe) |
| UIElement.sprite | UIElement.png 512x512 | 184 | box pieces, 9-slices, icon buttons |
| Etc.sprite | Etc.png 512x512 | 73 | misc effects / big art (not used yet) |
| StageWorld.sprite | StageWorld.png | 7 | world-map stage markers (not used yet) |
| ThemeIcon.sprite | ThemeIcon.png | 8 | theme icons for the editor (not used yet) |
| Transition.sprite | Transition.png | 4 | screen-wipe shapes (frame 0 is a 256x256 circle mask) |

No `.ui` files ship with Demo 2.1. The 2019 build's `.ui` JSON ("Neoarc's Mario User Interface
v1.0") is not decoded here.

## Hud.sprite (confirmed from the sheet)

| Frames | Content |
|---|---|
| 0–9 | digits 0–9 (7x7) |
| 10 | '-' |
| 11 | clock icon |
| 12–14 | coin, 3 spin frames |
| 15–18 | red "{ + = }": the collectible bar (left cap, got, missing, right cap) |
| 19–22 | white "[ ~ ` ]" set (mushroom icon at 20) |
| 23, 24 | P-meter arrow, white and red |
| 25 | Mario head (anchor 6,12, bottom-centre) |
| 26 | 'x' |
| 27 | reserve-item box 28x28 (anchor 14,28) |
| 28 | '/' |
| 29–32 | banners: GAME OVER, TIME UP, STAGE CLEAR, HURRY UP |
| 33–36 | hearts: double, full, dark, empty |
| 37, 38 | ':' and '.' |
| 39 | stopwatch |
| 40–43 | heads: Luigi, Toad, unknown "?", Peach |

## Font

**Confirmed** (RenderManager::vfunction19 @ 0x0054AAE0 draws, vfunction22 @ 0x005498A0 measures):

- **Two modes.** Proportional uses FontPP: advance = Rect width x scale + 1 (the +1 is not
  scaled). Fixed uses the 8x8 grid: advance = 8.
- **Glyph sizes.** Glyphs are 8 px tall. Line height is 8, and '\n' starts a new line.
- **Coin glyph.** '$' is drawn as code 3, the coin.
- **Measuring.** Measured width is the sum of advances on the widest line, so it includes the
  trailing +1.
- **Shadow.** It is drawn at (+1,+1) in colour 0x90000000.
- **Alignment.** The renderer has none. UIText centres itself in its parent. The remake adds
  Left / Center / Right for convenience.
- **Glyph widths** (FontPP): space 6, 'i' 4, 'l' 4, 'I' 6, 'L' 6, most capitals and digits 7.
  Codes 0x80–0xFF are symbols, emoji faces, box drawing and accented letters.

## HUD layout

**Confirmed** from the call arguments in the 2019 build.

The dispatcher `FUN_00480E80` picks the classic HUD `FUN_00480030` or the modern HUD
`FUN_00480900`, based on a game flag at +0x60 whose meaning is not traced. HUD strings go through
`RenderManager::vfunction28` @ 0x0054A610:

- **Character mapping.** Digits use Hud frames 0–9. The other mapped characters are:
  `$` coin, `*` x, `-`, `/`, `\x01` / `\x02` arrows, `\x0F` clock, `{ + = }`, `[ ~ \` ]`.
  Any other character uses the fixed Font.
- **Coin animation.** Over a 60-frame cycle the coin shows frame 12 (0–9), 13 (10–19),
  14 (20–49), 13 (50–59).
- **Pitch.** Every character advances by a per-stage pitch, Stage+0x2A8. Its setter was not
  found, so the remake uses **8 (guess)**. That is a 7 px digit plus 1.

Modern HUD at W = 416, P = 8:

| Item | Function | Position | String |
|---|---|---|---|
| Lives | FUN_00481010(16,14) | text (20,14), head (20,22) | `" *%03d"` |
| Coins | FUN_00480600(16,28) | (16,28) | `"$*%02d"` |
| P-meter | FUN_004817F0(16,42) | (16,42), pitch 8 | see below |
| Score | FUN_00481540 | (W−13P−16, 14) | `"%08d"` |
| Time | FUN_00481B00 | (W−16−4P, 14) | `"\x0F%03d"`, or `"\x0F---"` without a limit / over 999 |
| Reserve box | FUN_00480ED0 | frame 27 at (W/2, 40); item at (W/2, 34) | |
| Collectible bar | FUN_00481300 | (W−16−max·P−12, 26) | see below |
| P counter | FUN_004811B0 | (W−16−4P, 26, or 40 below the bar) | `"P%03d"`, colour 0xFF0000FF |

- **P-meter:** speed/10 arrows are lit and the rest are drawn at half alpha. At speed 70 or more,
  all six arrows flash white/red every 12 frames. It is only shown when a player check returns
  true.
- **Collectible bar:** when the max is under 7 it draws `"{" + "+"·n + "="·(max−n) + "}"`.
  Otherwise it draws `"+*n/max"`; the x of this numeric form is inferred.

Classic HUD (`FUN_00480030`): fixed Font, white, no shadow.

- "MARIO" at (22,14), score `%06d` at (22,24), coins `$*%02d` at (88,24).
- "WORLD" at (W−112,14), with the name under it.
- "TIME" at (W−56,14), time `%3d` at (W−48,24).
- The original pads 4-character world names with '&' and splits names of 5+ characters with
  `"%ls\n%ls"`. The remake does not reproduce this yet.

Not traced: what Game+0x60 means (modern vs classic), what the collectible bar counts (red coins?
keys?), and what the P counter is (P-switch timer?). The modern HUD shows **no world name**;
only the classic one does.

## UIElement.sprite

**Confirmed:** frames from the sheet, and how they are used from `FUN_0054BD30` / `FUN_0054BE50` /
`FUN_0054C210`.

| Frames | Content | Used by |
|---|---|---|
| 0–3 | rounded corners 8x8 (TL, TR, BL, BR), white | rounded box |
| 4 | 8x8 white tile | fill box / centre of rounded box |
| 5–8 | rounded corners 7x7 | not traced (tooltip?) |
| 9 | 1x1 white pixel | UIButton box |
| 10 | small down triangle 9x6 | not traced |
| 11–19 | 9-slice style 0: brown fill, white rim | BoxType 2 |
| 20–28 | 9-slice style 1: riveted orange block | BoxType 3 |
| 29–37 | 9-slice style 2: brown with drop shadow | BoxType 4 |
| 38–46 | 9-slice style 3: navy fill, white rim | BoxType 5 |
| 47 | large white circle | not traced |
| 48–183 | 24x24 icon buttons in triples: normal (dark) / focused (orange) / disabled (grey) | icon buttons |

- **9-slice order** is TL, T, TR, L, C, R, BL, B, BR. Corners are 8 px and the 1 px edges stretch.
- **BoxType** on UIList / UIScrollForm: 0 fill, 1 rounded, 2–5 the four 9-slice styles.
- **Icon bases** (meanings placed by eye): 48 back, 51 play, 54 delete, 57 retry, 60 like,
  63 comment, 84 more, 87 trophy, 90 help, 93 skip, 96 search, 102 filter, 105 music, 178 info,
  181 lock. From 108 onward the icons are green/white editor tools.
- **Default colours** (ARGB):

  | Widget | Colour |
  |---|---|
  | UIPanel | D0000000 |
  | UIList / UIScrollForm | C0000000 |
  | UIRectangle | B0000000 |
  | UIButton box | B0000000 |
  | UIPopup screen dim | 70000000 |
  | Disabled text | FF707070 |
  | Scrollbar thumb | C0FFFFFF (8 px track at x+1, thumb at least 16 px) |

- **UIButton "RenderBox":** frame 9 at (x−4, y−4), size (w+8, h+8), colour 0xB0000000, then the
  label.
- **Focus:** `UIContainer::vfunction19/20` step to the previous/next child that takes focus,
  wrapping, and play "MenuTok". Confirm plays "MenuTak".
- **Focus look:** no code drawing a focus highlight or cursor was found. The remake's yellow
  label + '>' cursor is **placed by eye**.

## Using the code

```cpp
#include "engine/ui/UiKit.h"
#include "game/ui/Hud.h"

const std::string spriteDir = dataDir + "/Resources/Sprite";
TextureCache tex(renderer);
tex.setSearchPaths({spriteDir});

// HUD: fill values from the game each frame; no dependency on the level code.
Hud hud = Hud::load(spriteDir);
HudValues v;
v.lives = 5; v.coins = 12; v.score = 4200; v.time = 287;
v.pMeter = player.runSpeedPercent();   // < 0 hides it
hud.draw(renderer, tex, v, frameCounter);                     // modern HUD, 416x240
hud.draw(renderer, tex, v, frameCounter, Hud::Layout::Classic);
hud.drawBanner(renderer, tex, Hud::Banner::TimeUp);

// Menus: one skin shared by the game and the editor.
UiSkin skin = UiSkin::load(tex, spriteDir);
UiMenu menu;
menu.add("Play"); menu.add("Editor"); menu.add("Options", -1, /*enabled=*/false);
menu.layoutCentered(skin.font(), 208, 100);

UiInput in;            // edge-triggered: fill from keyboard / gamepad / touch
in.down = pressed(Down); in.confirm = pressed(Jump); in.cancel = pressed(Back);
switch (menu.update(in)) {
case UiMenu::Event::Moved:     playSound("MenuTok"); break;
case UiMenu::Event::Activated: playSound("MenuTak"); open(menu.focus()); break;
case UiMenu::Event::Cancelled: close(); break;
default: break;
}
skin.dim(renderer, 416, 240);                       // pop-up backdrop, 0x70000000
skin.panel(renderer, menu.bounds(), PanelStyle::Fill, UiColor::Panel);
menu.draw(renderer, skin);
skin.text(renderer, "Hello", 10, 10);               // proportional font, shadow on
```

Mouse / touch: `menu.hit(x, y)` returns the button under a point in virtual-screen coordinates.

Menu screens (`game/states/MenuScreens.h`): each one takes a `UiInput` per frame and returns
an action enum. `sound()` then holds the cue to play ("MenuTok" / "MenuTak" / "Pause"), or is
empty.

```cpp
TitleScreen title;      title.load(spriteDir);         // logo from Etc.sprite
switch (title.update(in)) {
case TitleScreen::Action::Play: startGame(); break;    // also Editor, Options, Quit
default: break;
}
if (!title.sound().empty()) playSound(title.sound());
drawLevelBehind(); title.draw(renderer, skin);

PauseMenu pause;        pause.open();                  // cues "Pause"; pause the music too
// update() -> Continue (also on Back), Retry, ExitLevel
StageIntroCard intro;   intro.load(spriteDir); intro.open("1-1", lives);   // Done after 150 frames
ResultBanner banner;    banner.open(ResultBanner::Kind::TimeUp);           // Done after 180 / 360 frames or on confirm
banner.draw(renderer, skin, hud);
```

Preview: `build/mvr_menu_preview <Resources/Sprite> <out>` writes `menu_*.bmp` for each screen.
Those images contain original art, so keep them out of git. Tests: `build/mvr_menu_tests`.

Tests: `build/mvr_ui_tests [Resources/Sprite]` checks font metrics (synthetic, plus the real
FontPP when a path is given), menu navigation and the HUD character mapping.

## Menu screens

Code: `game/states/MenuScreens` (TitleScreen, PauseMenu, OptionsScreen, StageIntroCard,
ResultBanner). Sources: GameStateTitle.c, GameStatePause.c, GameStateLogo.c,
GameStateStageIntro.c, GameStateGameOver.c, GameStateTimeUp.c and the helpers they call in
`_global.c` (2019 build). Float constants were read from `recovery/bin/v0.1.1/Mario.exe`.

**Where the menus live.** The 2019 build builds its menus from `.ui` files loaded by name
(`FUN_0047D340(L"Title Menu")`). Each button has a control id, and the state's `vfunction4`
switches on the id of the clicked control. No `.ui` files ship with the 2019 build or with
Demo 2.1, so the button labels, order and positions are lost. Demo 2.1 `Resources/Text/en.txt`
has only editor labels (`menu.32xxx` / `menu.57xxx`, the ribbon, object names); it has **no
game menu labels**. All labels below are ours.

**Game state ids** (`GameStateBase+0x4`, set in each constructor; confirmed):
7 Logo, 8 Title, 9 Profile, 6 Credits, 0xE WorldStage, 0x13 StageIntro, 0x14 Play, 0x16 Pause,
0x18 Die, 0x29 TimeUp, 0x2A GameOver, 0x2C SingleStageGameOver. `FUN_004405A0(id, 0, 0)`
switches state.

### Title (GameStateTitle, state 8)

| What | Original | Status |
|---|---|---|
| Logo | sprite "Etc" (string @ 0x007A3F50), frames 0, 1, 2 at (W/2, 24), (W/2, 66), (W/2, 99), `vfunction5` @ 0x004E5040 | confirmed (2019) |
| Logo in Demo 2.1 | Etc.sprite frame 0 is the whole "Mario Singleverse / Super Fanmade Mario Bros." logo, 205x85, anchor (102,85) = bottom-centre | confirmed from the sheet |
| Logo in release builds | v0.1.0, v5.22 and v7.8 (identical sheets): Etc frames 0–2 = "MARIO" / "Multiverse" / "Super Fanmade Mario Bros.", anchored top-centre. v0.1.1 has a "New MARIO Multiverse" variant in the same slots. All four sheets also hold unused big "MARIO MULTIVERSE" art with no frames | confirmed from the sheets |
| Logo (remake) | `TitleScreen::load(spriteDir, logoDir)`: the release logo (e.g. `recovery/data/v5.22/Resources/Sprite`) is drawn at y = 24 / 66 / 99, as in the 2019 code. The Demo 2.1 Singleverse frame falls back to bottom-centre (W/2, 104) | release layout confirmed; Demo 2.1 placement placed by eye |
| Credit line | `"Made by neoarc. Original Game by %c1985 NINTENDO."`, %c = 9 (the © glyph in Font.png), fixed font at (16, H−20) (x = float 16.0 @ 0x0079027C) | confirmed |
| Credit line (remake) | only "Original Game by ©1985 NINTENDO.", centred on the same line; neoarc's name dropped because this remake is not his work | ours |
| Background | `Init` loads a stage named "Title" and plays BGM "Title"; the menu draws over it | inferred (string args) |
| Menu | `.ui` "Title Menu"; ids seen in `vfunction4` @ 0x004E4A80: 0x4C6 → Credits, 0x4C8 → `PostQuitMessage` (Quit), 2 → circle transition, 0x74/0x75/0x13 paths → StageIntro, 0xE → WorldStage | ids confirmed, labels unknown |
| Classic / modern | the stage pack's style string is compared with "Classic" and stored in Game+0x60 (`FUN_004E4550`); 2 = single-stage mode (`FUN_004E46F0`) | inferred (the compare's sense not checked) |

Remake: Play, Editor (disabled until the editor exists), Options, Quit. The labels, the 96 px
buttons from y = 124 and the rounded backdrop (UIPanel colour) are **placed by eye**. Back
jumps the focus to Quit, which is ours too.

### Pause (GameStatePause, state 0x16)

- **Opening.** `vfunction3` @ 0x004D9950 plays the sound "Pause" and pauses the music
  (`FUN_004CA870(1)`). **Confirmed.**
- **Esc.** Key 0x1B resumes: it pops the state and turns the music back on. **Confirmed.**
- **Control ids** (`vfunction4` @ 0x004DB190, **confirmed**):
  - 0xC: resume.
  - 9: restart. It goes through StageIntro, i.e. Retry.
  - 6: Die (give up, lose a life).
  - 1: Title (exit).
  - 3 / 4: music / sound volume, clamped 0..100, stored in the profile at +0x10C / +0x110 and
    applied as value / 100.
  - 0xB: Showcase.
- **Fade-in.** Each frame `v += max(1, (target − v) / 3)` until it reaches the target. The dim
  is black with alpha `3·v` (`vfunction5` @ 0x004DB730). At the same time two UI panels slide
  in from opposite edges by the same step.
  - The update rule is **confirmed**.
  - The target (`GameStateBase+0x14`) is **not traced**. The remake uses 0x30, which gives
    alpha 0x90 after about 10 frames.
  - The remake has **no slide**: there should be no over-the-top animation.
- **Other drawing.** The 2019 pause also draws ability-flag icons ("It's classic SMB1 mode!"
  at y = 44 when there are none) and world records. These are not reproduced.

Remake: a Brown window with a "PAUSE" plate holding Continue, Retry and Exit level. Back
resumes. Both are placed by eye on top of the confirmed behaviour.

### Options

There is no options state in the 2019 build. The volume controls live in the pause `.ui`
(ids 3 / 4 above). The remake's options stub has Music and Sound (0..100, ±10 with left/right,
MenuTok on change) and Back. The range is **confirmed**. The step, the layout and the "< 70 >"
look are **placed by eye**.

### Stage intro (GameStateStageIntro, state 0x13)

These are the classic branch of `vfunction5` @ 0x004EE5D0, used when Game+0x60 == 0:

| What | Original | Status |
|---|---|---|
| World line | `"WORLD %ls"`, fixed font, x = W/2 − 40 | confirmed; y not traced (80, placed by eye) |
| Lives | `"*"` at (W/2 − 8, 111) and `"%d"` at (W/2 + 15, 111) (111.0 @ 0x007A5CEC); `*` is the × glyph in Font.png | confirmed |
| Character | the player object is drawn (vtable +0x9C); its position is not in this function | placed by eye: MarioSmall frame 0, feet at (W/2 − 28, 119) |
| HUD | drawn after the card (`FUN_00480E80`) | confirmed |
| Length | 150 frames (`FUN_004EC550`: timer == 0x96), then a 30-frame transition `FUN_004C6410(7, 1, …, 0x1E)` | confirmed |
| Skipping | none found | confirmed (no input check) |

Not reproduced: the modern branch. It has character select (MenuTok on change), lives that
blink after 60 frames (hidden when `t % 16 < 8`, until 180), and the centred name at
W/2 − 4·len. The black background is **inferred** from SMB1. The card clears to black because
no backdrop draw was found.

### TIME UP / GAME OVER

| | TIME UP (0x29, `vfunction5` @ 0x004EF7E0) | GAME OVER (0x2A, `vfunction5` @ 0x004EF520) |
|---|---|---|
| Art | Hud frame 30 at (W/2, 120) (120.0 @ 0x007A5CF0), colour white, shadow 0x90000000; text "TIME UP" at (W/2 − 32, 128) only when the Hud sheet has ≤ 28 frames | text "GAME OVER", fixed font, at (W/2 − 40, 128) (128.0 @ 0x007A5DB0) |
| Hold | 180 frames | 360 frames, BGM "GameOver" |
| Skip | jump / confirm press → end | same |
| Then | StageIntro if lives remain, else GameOver (or SingleStageGameOver in mode 2) | Title (state 8) |

All **confirmed**. The remake draws both with `Hud::drawBanner` (frames 30 / 29), bottom edge
at y = 120. Using the banner for GAME OVER is a Demo 2.1 choice: the frame exists in its Hud
sheet, while the 2019 build uses text. The 0x90000000 shadow is not drawn yet, because
`Hud::drawBanner` has no shadow option.

### Logo (GameStateLogo, state 7), for later

- **Frame 60:** shows a text logo (seasonal variants on Jan 1–6 and Dec 24–25) and plays
  "BigCoin".
- **Frame 240:** shows the fan-game disclaimer, 7 lines at 16 px spacing. It can be skipped
  between frames 241 and 589.
- **Frame 800 and later:** goes to the Title.
- **Status:** confirmed (`vfunction4` @ 0x00506190 area). Not implemented.

### Sounds

| Sound | When | Status |
|---|---|---|
| MenuTok | focus moves | confirmed |
| MenuTak | a button is confirmed | confirmed |
| Pause | the pause opens | confirmed |

Demo 2.1 ships all three in `Resources/Sound`. Each screen exposes the cue through `sound()`,
and the caller plays it.

## Open questions

- HUD pitch (Stage+0x2A8): where is it set, and is it really 8?
- What the modern / classic flag (Game+0x60) is. It looks like it comes from the stage pack's
  style string ("Classic"), with 2 meaning single-stage mode. The direction of the compare
  still needs checking.
- The real focus highlight on buttons and lists. GameStateTitle and GameStatePause do not draw
  one themselves. It must be in the `.ui` widgets (UIButton / UIList render paths) or in data.
- The pause fade target (GameStateBase+0x14). Also, the y of the classic "WORLD" line and the
  character position on the intro card.
- Etc, StageWorld, ThemeIcon and Transition frames are catalogued but not yet named one by one.
