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
case TitleScreen::Action::NewGame: startGame(); break; // also StageSelect, Options, Credits, Quit
default: break;
}
if (!title.sound().empty()) playSound(title.sound());
drawLevelBehind(); title.draw(renderer, skin);

PauseMenu pause;        pause.open();                  // cues "Pause"; pause the music too
// update() -> Continue (also on Back), Restart, GiveUp, SoundSettings, GoToTitle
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
switches on the id of the clicked control. No `.ui` files ship with Demo 2.1 (but see `Title.ui` in v5.22 below) or with
the 2019 build, so the button labels, order and positions are lost. Demo 2.1 `Resources/Text/en.txt`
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

Remake: "PRESS ANY KEY TO START", then a text list on a Navy panel with NEW GAME, STAGE SELECT,
Editor, OPTIONS, See credits and Close game. CONTINUE, Stage Pack and Challenge stay in the list
as disabled stubs but get no row until saves exist.
- **Labels:** Demo 2.1 strings (**confirmed** as text; "Editor" is ours). See "Demo 2.1 menu
  strings" below.
- **Order:** follows the string pool (**inferred**).
- **Ours, placed by eye** (kept small, whole UI pixels, no filtering): the logo drops in with one
  6 px hop, then bobs 1 px; a light band sweeps across it every 6 s (the logo added on itself,
  row by row, so only its pixels light up); PRESS ANY KEY pulses softly; a press flickers it,
  flashes the screen white for 14 frames and slides the panel up; a white focus bar glides to the
  focused row with the HUD's Mario head (Hud frame 25) as the cursor; a one-line hint per item
  sits at the bottom of the panel; Back returns to the press-start page.
- **Footer (ours):** "Revival build N (hash)" bottom-left (git commit count, written by CMake),
  "Original game by neoarc" and the original "Original Game by ©1985 NINTENDO." bottom-right, on
  a dark band across the bottom of the UI canvas.
- **Attract stage (ours):** no "Title" stage ships in Demo 2.1, v5.22 or v7.8 (Map folders
  searched), so the first level scrolls right at 0.5 px per frame behind the menu, fades to black
  at its end and starts over. Objects without art are not outlined there.

**Found later: v5.22 does ship `Resources/UserInterface/Title.ui`** ("Neoarc's Mario User
Interface v1.0"). It is one Panel (8, 6, 400x220, colour 0xD0000000) holding a "neoarc" profile
Button at (20, 6) (tooltip "Check your profile"), a "Credits" Button at (336, 6), and three
100x64 ImageButtons on sheet "Etc" at y = 128: x = 40 "Stage Pack" (frame 10, id 12), x = 150
"Single Stage" (frame 11, id 219), x = 260 "Stage World" (frame 12, id 1220). That is the 2019
title menu layout (**confirmed** from the file). **The remake now uses it** (`TitleScreen`): picture cards 100x64 at y = 128, x = 40 / 150 / 260 (confirmed), each a 0xB0000000 box (RenderBox true; box margin inferred) around its Etc picture. Picture rects on the Etc sheet (confirmed from Etc.sprite): Stage Pack (33,94), Single Stage (134,94), Stage World (33,159); frame numbers are 10/11/12 in v5.22 and 9/10/11 in Demo 2.1 and v7.8, so the code finds them by rect. **A 4th picture exists in Demo 2.1 and v7.8 only**: Etc frame 12 at (234,340), Mario in a rocket scene with a "CHALLENGE" plate (inferred to be the Challenge card; v7.8 and Demo 2.1 ship no Title.ui, so its place is not traced). Mapping (ours): NEW GAME = Stage World picture, LEVELS = Single Stage picture, Stage Pack / Challenge = their pictures (stubs, hidden until built), Editor = a card drawn by code (no original art), OPTIONS / Credits / Close game = small buttons stacked top-right (Credits at the Title.ui position x ~336, y 6). Ours: slide-in per card, grow + pulsing yellow rim + 2 px hop on the focused card, dimmed unfocused cards, mouse hover + click, left/right between cards, up/down between cards and small buttons. Demo 2.1 text strings (NEW GAME, "See credits", "Close game", ...) are kept as the labels where they apply.

### Scene transitions (EffectSceneFade / EffectSceneCircle)

Code: `game/ui/SceneTransition`. Sources: EffectSceneFade.c, EffectSceneCircle.c and
`FUN_004C6410` (2019 build).
- `FUN_004C6410(next, type, x, y, frames, delay)`: type 1 fade out, 2 fade in, 3 circle close on
  (x, y), 4 circle open. While type 1 / 3 runs the state's update is skipped; at the end the
  state gets `next`. **Confirmed.**
- Fade: black with alpha `255 * ((t/d - 1)^3 + 1)` (`FUN_00450E70`, ease-out cubic); the effect
  is removed 24 frames after it ends. **Confirmed.**
- Circle: sprite "EtcBigCircle" (256x256, a round hole) scaled so its diameter goes from
  2.5 x screen width to 0 (`FUN_00450ED0`, ease-out quad), the rest of the screen filled black.
  **Confirmed.** The remake draws the same shape as black row spans (crisp at any scale).
- Uses: Title -> StageIntro circle close on the centre, 30 frames (`FUN_004E46F0`); StageIntro
  begins with a 40-frame fade in (GameStateTitle.c:293); StageIntro -> Play fade out, 30 frames,
  then a cut (`FUN_004EDBE0`); Die -> fade out, 20 frames (GameStateDie.c:215). **Confirmed.**
- Ours: the title fades in from black (40 frames) at start and on return; "Go to Title" fades out
  (30 frames).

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

Remake: a Brown window with a "PAUSE" plate.
- **Items** (Demo 2.1 strings): Continue, Restart Stage, Give up 1 life, Sound settings,
  Go to Title.
- **Hint line:** "- You'll lose all progress" under Restart Stage and
  "- Continue from CheckPoint" under Give up 1 life.
- **Restart Stage** asks "ARE YOU SURE TO RESTART ?!?" with "No, It's mistake!" (default) and
  "Yes, Please!".
- **Give up 1 life** kills the player, which leads to the stage intro or GAME OVER.
- **Sound settings** opens Options.
- **Back** resumes.
- **Status:** the strings are confirmed. Their grouping and the window look are inferred / placed
  by eye on top of the confirmed behaviour.

### Options and controls

There is no options state in the 2019 build: the volume controls live in the pause `.ui` (ids 3 / 4
above). Demo 2.1 has strings for a sound page ("Sound settings", "BGM: ", "S.E: ", "Change volume
of BGM", "Change volume of Sound-effect", "Press Up/Down to change volume") and a rebindable input
config (`InputConfig` / `JoypadConfig`; fields `InputKeyCode`, `Joypad.ButtonMap`, `Joypad.UseAxis`, …).
No screen layout was traced for either.

Remake **Options** rows:

| Row | Behaviour |
|---|---|
| BGM | 0..100, ±10 with left/right |
| S.E | 0..100, ±10 with left/right |
| Window size | 1x..5x of 416x240 |
| Full screen | borderless desktop |
| Skip stage intro | Demo 2.1 field `SkipStageIntro` |
| Controls | opens the key screen |
| Back | leaves |

Remake **Controls**: Left / Right / Up / Down / Jump / Run / Pause, each showing its key.
- **Rebinding:** confirm on a row, then press the new key. Esc cancels. Taking another action's
  key swaps the two keys.
- **Reset to defaults** restores every key.
- **Back** leaves.

**Status:** the labels quoted above and the 0..100 range are confirmed; the rest (step, rows,
layout, swap rule) is placed by eye. The volumes are stored but nothing plays sound yet.

**Settings file:** `config.json` next to the exe (`game/states/GameConfig`).
- **Field names** are Demo 2.1's Config.json names (confirmed as strings):
  `VolumeBGM`, `VolumeSE`, `ZoomFactor`, `BorderlessWindow`, `SkipStageIntro` and
  `InputKeyCode` (keys saved by SDL key name).
- **Value formats** are ours.
- **Bad values:** out-of-range values are clamped, and unknown key names are ignored.

### Stage select, credits

- **STAGE SELECT.** Demo 2.1 has "STAGE SELECT" and "%d-%d" (world-level).
  - The remake lists every level from the loaded data folders as "N. folder/file", 14 rows per
    page, with a UIList-style scrollbar.
  - Up/down wrap, left/right jump a page, confirm starts a new game on that level.
  - **Status:** the title string is confirmed; the list is ours.
- **See credits.** Demo 2.1's `CreditsMenu` strings: "Mario Multiverse DEMO", "* Project Name *",
  "Super fanmade Mario Bros.", "* Code Name *", "MarioV3", "since 2016.06.17", "Engine & Game",
  "Presented by neoarc", "Supporters", "DEMO2 Testers", "Inspired By", "Original Game By",
  "Nintendo", the supporter / tester names, "Someone who made 5.22/7.8 patcher", and the "Every
  current and past beta tester…" lines.
  - The names are verbatim (confirmed).
  - Which name sits under which heading follows their order in the string pool (inferred). The
    in-game layout and scroll speed are not traced.
  - The remake shows them in a scrollable window and adds a short "Multiverse Revival" section
    (ours).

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

### Death, TIME UP and GAME OVER flow (remake)

The level reports one event after the death animation, or right away on a fall into a pit
(`LevelViewer::takeEvent`). The level then stays frozen until the menus continue.

| Event | What follows | Original state |
|---|---|---|
| Died | stage intro card with the new lives count, then the level from its checkpoint | GameStateDie → StageIntro |
| TimeUp | black screen with TIME UP for 180 frames; then GAME OVER if lives < 0, else the intro card | GameStateTimeUp |
| GameOver (lives < 0) | GAME OVER for 360 frames, then the title's press-start page with fresh lives | GameStateGameOver → Title |

The order of these states is confirmed from the 2019 code. The lives rules are **inferred**:
start with 3, and GAME OVER below 0 (SMB1-style).

### Screen inventory (both originals) and remake status

The 2019 list comes from the `GameState*` classes. The Demo 2.1 list comes from its RTTI and state
name strings (`Logo`, `Credits`, `Profile`, `WorldStage`, `ChallengeMode`, …).

| Screen | 2019 | Demo 2.1 | Remake |
|---|---|---|---|
| Logo / disclaimer | GameStateLogo | GameStateLogo ("DISCLAIMER" text) | not yet (documented above) |
| Title + main menu | GameStateTitle | GameStateTitle | **built** (press start + list) |
| Stage / world select | GameStateWorldStage (online list), WorldStageDirectPlay | GameStateWorldStageDemo ("STAGE SELECT", filters) | **built** (local list); filters not yet |
| Stage pack select | — | "Select Stage Pack" | stub (disabled) |
| Challenge mode | — | ChallengeMode / ChallengeSummary | stub (disabled) |
| Profile / continue | GameStateProfile, RegisterUser | "CONTINUE (%s)", Profile%d | stub (disabled; needs saves / online port) |
| Avatar painter | GameStateAvatarPaint | AvatarPaint (name only) | later (online port) |
| Options / sound / controls | in the pause `.ui` | "OPTIONS", "Sound settings", InputConfig / JoypadConfig | **built** (keyboard; no joypad yet) |
| Credits | GameStateCredits | GameStateCredits ("See credits") | **built** |
| Stage intro card | GameStateStageIntro | GameStateStageIntro | **built** (classic branch) |
| Pause | GameStatePause | GameStatePause | **built** |
| Restart confirm | — | "ARE YOU SURE TO RESTART ?!?" | **built** |
| Die / TIME UP / GAME OVER | GameStateDie, TimeUp, GameOver | same + GameStateLoseHP | **built** (LoseHP: no HP system yet) |
| Stage clear | GameStateSingleStageClear (+GameOver) | same ("STAGE CLEAR!", "CLEAR TIME", "BEST SCORE", "Retry", "Back to the title") | not yet (single-stage mode) |
| Ending / princess | GameStateRescuePrincess | same ("THANK YOU {NAME}!") | not yet (gameplay) |
| Message block / NPC talk / speech | GameStateMessageBlock, NpcTalk | + GameStateSpeech, SelfSpeech ("Press %s to skip message.") | not yet (gameplay) |
| Mini game | — | GameStateMiniGame (MiniGame.sprite) | not yet |
| System alert / error | GameStateSystemAlert, ErrorMessage | same | not yet (only needed with online) |
| Showcase, AppUpdate, UIDesign, Test, Preview, DesignPlay | yes | most | not planned (dev / online tools) |

### Demo 2.1 menu strings

These are UTF-16 strings in Demo 2.1's `Mario.exe`, in pool order:
- **Title:** "PRESS ANY KEY TO START", "Toggle alternative BGM mode" ("* Currently original
  mode" / "* Currently alternative mode"), "Close game", "See credits", "NEW GAME",
  "CONTINUE (%s)", "Stage Pack", "Challenge", "Select Stage Pack", "STAGE SELECT", "%d-%d".
- **Pause:** "Skip this level" (needs 15 neoCoins), "Sound settings", "Continue", "Go to Title",
  "Give up 1 life" ("- Continue from CheckPoint"), "Give up" ("- Your challenge will end with
  failure"), "Restart Stage" ("- You'll lose all progress"), "BGM: ", "S.E: ",
  "Advanced Settings", "Show inputs", "Show realtime timer".
- **Confirm:** "ARE YOU SURE TO RESTART ?!?" with "No, It's mistake!" / "Yes, Please!".
  "Are you okay?" and "Warning!" are also in the pool.

Not used yet: alternative BGM toggle (no audio), Skip this level (neoCoins), Advanced Settings /
Show inputs / realtime timer.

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
