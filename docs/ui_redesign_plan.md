# UI redesign plan: neoarc's MapEditor layout + the AntonCut / AntonSuite kit look, with dynamic per-style looks

Anthony, 2026-11-27: "make a plan of how the menu will have all the dynamic looks", "use the UI kit from AntonCut and
the AntonSuite for the design". Target: Beta 5 (moved from Beta 6 by Anthony, 2026-11-27; work starts after the Nov 29 usage reset). Stays 100% C++/SDL2 (console ports).

## Sources (everything we know)
- **Original editor, fully dumped** (git-ignored `recovery/export/editor_ui/`): `demo2.1/` and `v7.8-2023/`.
  - `dialogs.txt` has every dialog with every control and its position: 58 dialogs in Demo 2.1 and 49 in 7.8.
  - `strings.tsv` has 339 strings. `ribbon_outline.txt` has the ribbon. There are 553 PNG icons in the exe.
  - 7.8 only differs by "Manage PixelArt v0.6" and "Objects".
- **neoarc's devlog:**
  - `Documents\Mario Multiverse Archive\UI_LOOKS.md` covers every screen in the 58 screenshots and 5 clips.
  - `FEATURES.md` has F1 to F45.
  - The posts are in `Devlog\posts*.md`.
- **The kit:** `docs/ui_kit_from_antoncut.md` has the anton-ui tokens, shapes, widgets, motion and focus, mapped
  to `game/editor/EditorLook.h`.
- **The existing ribbon and palette mapping:** `docs/editor.md`.

## Base (Anthony, 2026-11-27)
**Demo 2.1 (SFMB DEMO2 r101, 2025) is the framework.** Every screen and flow starts from its decomp
(`recovery/export/MarioDemo21`). 7.8 (R6818) and 5.22 fill in content the demo lacks (profile, challenge, player list,
shop). The 2026 screenshots are used only for what no decomp has.

## The one rule
- **Layout** comes from neoarc: ribbon tabs, groups, property grid, stage tabs and status bar.
- **Look and feel** comes from AntonCut: dark tokens, rounded panels, sliding tabs, switches, toasts and 0.12 to
  0.16 s easing.
- **Colour accents** come from the current style and theme.
- There are no stock-Windows grey dialogs anywhere.
- Every screen (editor, title, options, pause, online) is drawn by the same `edlook` helpers.

## 1. Editor main window
| Original | Ours |
|---|---|
| Office 2007 ribbon: Home / General / Blocks / Platforms / Items / Enemy / Gizmos / Events / Etc | The same tabs as a `segmented` strip with a sliding accent pill |
| Groups with captions at the bottom; big and small icon buttons | Rounded group cards, caption in dim small text, icons from the **active style's sprites** |
| Split buttons with sprite-thumbnail drop-downs (Goomba > Galoomba / Goombrat / Goombud) | Pop-up grid card with shadow, items easing in, keyboard and pad focus rim |
| Home: File / Edit (Undo, Redo, Manage PixelArt, CustomEnemy, GameThemes) / Play test (Start, Stop, From StartPoint, In game) / Options (inputs, trail, boundary, Config) / About | Same groups and same order |
| General: Tools / Lock x6 / Hide x6 / Stage Main, Sub1-4 | Same; Lock and Hide become icon toggles (`animated_switch` look) |
| Document tabs ("My Stage1") | Tabs above the canvas (several stages open) |
| Status bar: MainStage / Sub1-4, Selected, GAME size, TILE | 24 px `status_bar` with the same fields |
| v9.1 dark mode | Dark is the default (AntonCut); a light theme stays as an option |
| Korean captions on a Korean OS | The captions come from `Text/<lang>.txt` |

## 2. Property grid (dock, right)
- Category fold headers use `section_header`: a turning chevron, an accent dot when changed, and a reset button.
- Each row is a `prop_row`, with a 92 px name column. The name is dim when the value is the default and bright when it has changed.
- Value controls:
  - Bool values use a switch.
  - Enums use a drop-down card.
  - Colours use a swatch and a picker.
  - ".." cells open a dialog.
- **Conditional rows**, as in the original: AutoScroll=Custom shows the X/Y speed rows.
- **Description footer (F45)** at the bottom shows tips for the selected property from `Text/<lang>.txt`.

## 3. Dialogs (all 45 real ones become kit windows)
They share one window: 8 px corners, a soft shadow, a header strip, and OK/Cancel at the bottom right. The "vX.Y"
tags are kept in the titles. Groups:
- **Managers:**
  - ThemeSettings (with clone, theme / character definitions, scan character, supported list);
  - Theme Definition Editor and Character Definition;
  - Manage PixelArt v0.8 (with its token budget, favourites and import);
  - Manage CustomEnemy Template and the Custom Enemy Gallery / Favorites;
  - Supported type management;
  - Custom Blocks and Import TileSet (F39);
  - Resource Committer with its agreement (F43).
- **Pickers:**
  - Select ability flags, as the card grid from the in-game look (blue = on, orange = changed, red = off, pink = hearts);
  - Select characters (the 3 lists);
  - Select BGM, Select Tags, Select Costume and Select Voice Type (with Test);
  - the pipe stage picker and Select a theme;
  - Select Color.
- **Tools:**
  - Music Block Tuner and Helper;
  - the Live Text Editor with its symbol palette (F40);
  - Edit Text and Creator's comment;
  - the "Objects - double click to jump" list.
- **App:** Welcome!, Config for MapEditor, About, Customize Keyboard and Help Keyboard.
- **Patterns copied from the originals:**
  - a list, a big preview, then the info;
  - cost and token readouts;
  - a red hatch for invalid cells;
  - the transparent colour shown as a checker in our version.

## 4. Game menus (title, options, pause, online, gallery)
- **In-game pixel look (neoarc's):**
  - dark navy rounded panels and the white pixel font;
  - square icon buttons with a speech-bubble tooltip and a tail;
  - red corner-bracket focus and the mushroom cursor;
  - status-coloured badges.
- Ours keeps that pixel look in play. Menus get the kit's spacing, easing, toasts and focus rim, plus the pixel-font option.
- **Pause / level intro:**
  - the ability-card row;
  - the bottom icon toolbar (back, sound, view, characters, play, flags/records toggle, more);
  - the bubble tooltip.
- **Game Theme Gallery (F17):**
  - a list on the left, a big preview and an info panel;
  - download / archive / info buttons;
  - a tiled checker backdrop.
- **Online browser:**
  - world list with tag chips, difficulty badges and stats;
  - a lock instead of Play when the theme is missing (F22);
  - the "Oops!" modal and the filter modal with a logo badge per game style.

- **neoarc's newer title screen (F50):**
  - a profile chip at the top left, with a hover tooltip showing the Online / Local name;
  - 8 blue icon buttons at the top right, including Gallery;
  - 4 framed art tiles;
  - a "Made by neoarc" credit line.
- **Our title screen layout (Anthony, 2026-11-27): Switch HOME-menu style.**
  - Keep neoarc's whole top part: the profile chip with the circle avatar and flag, plus the row of icon buttons
    (Gallery and the rest) at the top right.
  - Replace his 2x2 grid of 4 art tiles with **one horizontal row of all 5 main modes, centred on the screen**.
  - Left / right (or d-pad, mouse wheel, swipe) moves between them. The selected tile grows a little, gets the accent
    rim and shows its name underneath. The row slides smoothly (kit easing, Reduce motion = instant).
  - A / click / Enter opens the mode.
  - Up moves focus to the top icons, and down comes back to the row.
  - Each tile uses big framed pixel art, like neoarc's cards.

- **Stage intro screen (F55, the newer neoarc look, from a player's video; Anthony 2026-11-27):**
  - black screen with the stage **title** in big pixel letters;
  - under it, the **creator's name + circle avatar + country flag**;
  - a row of **tags** with small icons (e.g. Traditional, Short, Custom enemy);
  - the **playable characters** standing in the middle, with a red heart / arrow marker over the chosen one. Left and
    right pick the character (uses the stage's PlayableCharacters, F37);
  - the **ability card(s)** at the bottom (the AbilityFlag card, F36), showing what this level changes. The card
    **spins** like a coin (it narrows to its edge and turns) and shows a different card face each turn, so it
    cycles through every ability the level changes;
  - **variant (Sugar Siek 1-10):** when only one character can play, it shows that character in the **style's own
    art** (NSMBU 3D-look Mario) with **x lives** next to it (the "Custom life" tag = InitialLifeCount, F13). The
    backdrop is the **level's own background, dimmed** (dark cave), not black, and **all the ability cards spin
    together in a row** at the bottom;
  - our version adds the kit easing (the title drops in and the cards flip in) and any button starts the level.
  (Image: `Mario Multiverse Archive\Devlog\FromChat_2026-11-27\stage_intro_pest_control.png`. The subtitles in it
  belong to the YouTuber, not the game. Video: "Mario Multiverse in 2026 is INSANE!", stage "Pest control level".)

- **Stage clear screen (F56, neoarc's newer build; Anthony 2026-11-27; `Archive\Devlog\FromChat_2026-11-27\stage_clear_comments_rating.webp`):**
  - top band: the stage title and "by <creator>";
  - **world records**: the top 3 players and their times to the millisecond (1st / 2nd / 3rd);
  - behind it, faded: the normal results (Stage Clear, clear time, best time with a NEW! tag, best score);
  - **comments**: the commenter's big pixel avatar portrait on the left with a speech-bubble comment and
    "(5/7) name", stepping through all the comments. The portrait is the same generic commenter for everyone (only
    the name changes), the bubble grows to fit long comments and the text can include emoji;
    the portrait **talks** while the text types out (mouth opens, little spit dots), and very long comments
    **scroll up** inside the bubble, with older lines fading out on a dim strip above it;
  - **rating**: a player on the right holding up a **score sign** ("4") with their name;
  - bottom toolbar of pixel icon buttons: Back, Retry, Like (thumbs up), Comments (selected, red corner brackets);
  - **the clear banner is per style:** NSMBU shows "COURSE CLEAR!" in its orange logo font (SMB-style themes show
    "Stage Clear"). Clear time and best time (with a yellow NEW!) are centred over the level, which stays visible
    and undimmed, and the time counts down into the score first
    (`Archive\Devlog\FromChat_2026-11-27\clear_nsmbu_course_clear.webp`). Then the records / comments / rating
    panel slides in;
  - **the base screen is already in Demo 2.1 (r101)** (Anthony's video of "Mario tutorial" by levi): the title band
    with the stage name and creator, STAGE CLEAR, clear time / best time / best score with NEW!, and the toolbar
    Back ("Back to the title" bubble) + Retry. Code: `GameStateSingleStageClear` (+ `InitRatingUI`, "Rating:", Likes,
    Tags) and the local records `SingleStageRecord` / `StagePackRecord`. Revival today only draws the Stage Clear
    banner (LevelViewer.cpp:2650), so rebuild this from the decomp, then add the online parts (records, comments,
    rating) from the 2026 screenshots;
  - sources: Demo 2.1 has `GameStateSingleStageClear::InitRating*`, and 7.8 has the leaderboard data
    (`ChallengeModeLeaderBoardData`), so check both decomps first.

- **Pause screen, 2026 look (F57; `Archive\Devlog\FromChat_2026-11-27\pause_ability_cards_toolbar.webp`):**
  - the level dims behind; top: the stage title plus "by <creator>";
  - a row of **ability cards** in pixel-art frames (Mario pictures, e.g. double jump, wall jump, ground pound,
    spin, carrying a shell). The header colour shows the kind: **blue with a run icon** = movement ability, **orange
    with a coin / ! icon** = another kind (e.g. a shell rule);
  - bottom toolbar: Back, Sound, Screenshot/view, Camera, Character, **Continue** (selected, red corner brackets,
    bubble tooltip "Continue"), Ability flags / World records toggle, MORE, **Report** (red !);
  - this replaces the older coloured-square cards from the 1-2 pause screenshot. Ours uses this newer card art style.

- **Profile / stats screen (F49):**
  - avatar, name, flag, coins and EXP;
  - 10 stat cards with tooltip bubbles ("Stages liked: 22 Click to see detail");
  - a name-change coupon and Back to Title.
- **Profile details (Anthony, 2026-11-27):**
  - player avatars are drawn as **circles** everywhere: the profile, the title chip and online lists;
  - an optional **country flag** next to the name, picked in the profile and saved with it;
  - the stats are saved in the save file (and on the server when online). The top 5 follow neoarc: doors entered,
    enemies stomped, deaths, fireballs thrown and total coins;
  - the bottom 5 are ours: stages cleared, Yoshi rides, stages liked, comments and stages made;
  - each card opens a details view.
- **The newer HUD (F51):** a heart HP row, a reserve-item box and a millisecond timer. This joins the per-style HUD.
- **Translucent item panels (F52)** with cloud handles, showing coins 10 / 30 / 50 and item icons.
  (Source: Anthony's screenshots, `Mario Multiverse Archive\Devlog\AnthonyScreenshots`, catalogued in UI_LOOKS.md.)

## 5. Dynamic looks (what changes with the current style or theme)
1. **Accent and background colours from the style's ThemeSettings:**
   - sky, underground, underwater and poison colours tint the editor canvas edge, the menu backdrops and the accent;
   - the accent is clamped so text stays readable.
2. **Icons:** palette and ribbon icons are drawn from the active style's sprites, and are hidden when the style
   has no art (the Mario Maker rule).
3. **HUD, unique per style** (Anthony 2026-11-27: "the UIs are all unique for the themes"). Example, NSMB DS in
   neoarc's newer build (`Archive\Devlog\FromChat_2026-11-27\hud_nsmbds_desert.webp`):
   - top left: Mario's head on a teal brush-stroke banner with x lives, and the coin icon x count under it;
   - top centre: the reserve-item bubble (a round green and white frame holding the stored item);
   - top right: the 9-digit score, then a clock icon and the time;
   - the DS-style chunky white numbers with dark outlines.
   NSMBU (the same video, dark cave): Mario's head with x004, the coin x02 under it, the 9-digit score, and a clock with
   734 at the top right. No banner, no reserve bubble, and soft white numbers with grey outlines. The dark-cave light
   circle follows Mario.
   Every style gets its own layout, icons, font and banner like this (SMB1 plain text, SMB3 bottom bar, SMW reserve
   box, NSMB as above and so on).
   Also:
   - per style ("Text Width in HUD", each game's head icon), already planned for Beta 5;
   - the theme style "8bit (NES)" etc. picks the pixel font size.
4. **Show Object Shadow:** the per-theme default from ThemeSettings, plus a global Options toggle. This is the
   Mario Maker shadow item already on the roadmap.
5. **NPC text font** follows the theme font when set.
6. **Config "Follow theme setting"** option values: shadow, classic water and so on.
7. **Dark-cave light rings** scale with Brightness.
8. **Lock states:** Play becomes a lock when the theme is missing, and uploads are blocked for removed themes.
9. **Theme and difficulty badges** in the online and gallery lists.
10. **Language:** every caption comes from `Text/<lang>.txt`.

## 6. Order of work (one short session each; commit per item; Sonnet for code)
1. `edlook` shapes, tokens and widgets from `ui_kit_from_antoncut.md` §7, plus a dynamic accent per style (§5.1).
2. The ribbon: tabs, groups, split-button pop-ups and style icons.
3. The property grid: sections, rows, switches, conditional rows and the description footer.
4. Document tabs and the status bar.
5. The dialog window shell, then the dialogs by group: pickers, then managers, then tools, then app.
6. Game menus: the pause / intro toolbar and ability cards, the gallery and the online lists.
7. Dynamic extras: object shadows, theme fonts, locks, badges and language captions.
8. A screenshot check of every screen in 3 styles (SMB, SMW, NSMB) with `multiverse-screenshot-check`.

Evidence: dialog and ribbon contents are [C] from the exe dumps. Looks are [C] from neoarc's screenshots. The
AntonCut mapping is ours.
