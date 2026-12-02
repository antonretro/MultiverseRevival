# Multiverse Revival 1.0: the complete list

Anthony, 2026-11-29: "make this complete with all the features, everything polished, everything 100%, the new interfaces,
UIs, icons… finish this game and make sure it's amazing." "I want the UI and the style of the UI to be extremely polished,
high quality, world class." **Decided (2026-11-29): no more betas. The next release is 1.0**, when this list is done. Play copies still update as
things land, so Anthony can test along the way.

**Order (ROADMAP "goal order"):** A, then B (exact Demo 2.1 parity = the engine), then C to F, then G. Every item: read the
index and decomp first, then build, test, screenshot check, commit, and tick the box here.
**Visual quality rule (Anthony, 2026-11-29):** the game must keep looking great. Every job that changes anything visible ends
with a screenshot check (multiverse-screenshot-check) in at least 3 styles (SMB, SMW, NSMB) and every screen size it
affects. Nothing ships that looks worse than before, and every wave ends with a full visual sweep
(`--snapshot` of every style x theme, plus every menu screen).
**Budget:** at most 3-4 sessions at once, a fresh short session per item, Haiku for lookups, Sonnet for code, Opus for
design and review.

Sources: `docs/ROADMAP.md`, `docs/ui_redesign_plan.md`, `docs/parity_beta5.md`, `docs/ui_kit_from_antoncut.md`,
`docs/editor.md`, `Documents/Mario Multiverse Archive/FEATURES.md` (F1-F57) and `UI_LOOKS.md`.

## 1.0 scope is LOCKED: three pillars (Anthony, 2026-12-01)
Anthony: "Yes, lock it", then "get everything from the original games in here, and that the 3DS, Wii U, PC and Android
versions are really great, and that the game flow is really high quality." Built + reviewed 1.1 work may still land; no NEW
1.1 work starts before these are done. Items stay in their sections below with their notes; tools/make_checklist.py tags them.
1. **Full parity with the ORIGINAL games:** Demo 2.1 (the base) + the v5.22 / v7.8 content. Every row of docs/demo21_parity.md
   and docs/gameflow_parity.md built and checked against the decomp. Plus the play bugs (docs/QUEUE.md item 2) and every
   shipped level beatable (release check, 0 crashes, official-levels-beatable test). Only 2026 devlog / changelog features
   (no decomp) and our own extras go to the 1.1+ updates.
2. **All four platforms genuinely good, not just compiling** (platform checklist below): PC, New 3DS (.pak, fast boot, 3DS
   layouts for title / menus / editor), Wii U, Android (touch controls, phone layouts), each tested on hardware or an emulator.
3. **High-quality game flow:** intro card, death / lives, game over, time up, goal sequences, score tally, result screen, pause,
   warps and transitions, every flow matching the decomp and polished in the kit. Menus + editor finished in the kit.
**1.0 IDs:** F1 D19 C1 A4 A5 A6 B1 B3 B5 B6 B7 B8 B9 C1 C1b C2 C3 D4 D5 D6 D7 D7b D10 D12 D13 D14 D17 D18 E4 E19 G1 G2 G3 (+ every parity row,
+ the QUEUE item 2 play bugs).
**1.1 IDs (open):** A2 A3 A7 D7c D8 D9 D11 D15 E0 E1 E2 E3 E5 E6 E7 E8 E9 E9b E14 E21 F2 G4 G5 (F1 placeholder art is
1.0 now, Anthony 2026-12-01: "placeholder ... we can definitely add it"). After-1.0 items stay After 1.0.

### Platform checklist (1.0)
- [ ] **PC (Windows):** single-file exe, every screen at 720p / 1080p / 1440p / fill, keyboard + mouse + controller on every screen.
- [ ] **New 3DS:** .pak single file (CLAUDE.md rule 1), boot to title in seconds on real hardware, loading bar, 3DS layouts
      (top 400x240 + bottom 320x240 touch) for title, menus, pause, editor; tested on hardware and Azahar.
- [ ] **Wii U:** .wuhb runs on hardware / Cemu, TV + GamePad layouts, GamePad touch, controller on every screen.
- [ ] **Android:** APK installs and runs on a phone and a tablet, touch controls tuned, phone + tablet layouts, back button.
- [ ] **All:** the official-levels-beatable test passes on each build; no crash in a full release check per platform.

## A. Land the work already done (nothing lost)
- [x] A1 The main checkout's uncommitted changes (~70 files: lifts, HUD, editor, characters, online, BitmapFont, tests…):
      sort them by feature, build and test, commit per feature, and list anything half-done.
      Landed (ship.ps1: build ok, tests ok):
      - 8a1e37a lifts carry enemies and items standing on them (Lift.h claimRiders/carryRiders, Enemy/Item carry), object_index notes.
      - 23e6093 viewer: Luigi/Toad physics, HideHUD, InitialLifeCount (-1 = infinite), RestartBGMMethod, flagpole PlayerCanJumpOver, parity_beta5 notes.
      - 862d358 objects: Pumpkin Head helmet 9500, 3UP Moon sprite 80, Safe Block 138, Pixel Art glow (Brightness), 6063 tiling.
      - ff20047 editor: new fields, F1 sheet scrolling, theme picker wheel/scrollbars, clean palette backgrounds.
      - 2db8d96 online: Options > Server screen (ServerList/ServerScreen, servers.json), TLS messages; 3DS boot progress bar; peaceful title attract; settings list panels.
      - 26e0169 3DS single-file .pak mount + release packaging. 5561986 Costume165.png. 33c7131 CLAUDE.md, SFX review tool, .gitignore.
      Care taken: the working tree had silently reverted the committed Mario Maker hide rule, theme fallbacks, semisolid /
      layer-order audits and missing-layer backdrop (older tree state). Those 9 deleted files were restored and the revert
      hunks undone; nothing of that was committed as a deletion. Two stale tests fixed (platforms riders count, server_list
      bad-address case + focus step). BitmapFont.cpp and site/data/project.js had whitespace-only changes: dropped.
      Half-done / for later: the new editor fields (Brightness, PlayerCanJumpOver, RestartBGMMethod) and Pumpkin Head have no
      in-game screenshot check; Server screen on 3DS / Wii U has no keyboard (list + servers.json only); the 3DS boot bar and
      .pak packaging are untested on real hardware; docs/parity_beta5.md section 6 lists remaining devlog gaps.
      Disk note: C: hit 100% full once and broke ninja (failed recompaction); free space before long builds.
- [ ] A2 The ability cards WIP (`claude/peaceful-tesla-ea12b6`, 79b9022): finish, then merge.
  Anthony, 2026-11-30: every extra move is an ability card the stage can switch on or off (the F36 ability flags
  picker, with presets): **triple jump, wall jump, slope slide (E19), spin jump, ground pound**, plus the original
  flags. Each style has defaults (e.g. triple jump on in SM64 / NSMB, off in SMB1); a stage can override them, and the
  intro / pause screens (D4 / D5) show the cards that are on.
- [ ] A3 Multiplayer (`claude/multiplayer-7e7f93`, local co-op + online phase 1): rebase, test, merge.
- [ ] A4 The Android debug APK branch: merge.
- [ ] A5 The per-style HUD / UI-kit decode worktree (`sad-kepler-866c98`): land what's there.
- [ ] A6 The NSMB stuck-in-wall starts: 26 left (CandyNights).
- [x] A8 **Pixel mode shimmer (Anthony, 2026-11-29):** in pixelized mode Mario (and every sprite and the camera) must
      sit on whole game pixels: round the sprite and camera positions to the pixel grid at draw time (physics keeps
      its sub-pixel values), so Mario never flickers between two pixels while walking or scrolling. Check it at
      every window scale and on 3DS.
- [ ] A7 Clean up stale worktrees on E: (remove junctions first, see build-env-quirks).

## B. Demo 2.1 parity: the engine (must match before C-F)
- [x] B0 Parity sweep: every Demo 2.1 class, screen and system marked same / different / missing (`docs/demo21_parity.md`).
- [ ] B1 Game flow and screens from the decomp: stage intro, pause (ability cards + toolbar), stage clear (title band,
      clear / best time / best score, NEW!, Back / Retry, InitRatingUI), game over, time up, page scroll, mini game,
      warp in/out, sky intro.
- [x] B2 Per-style HUD exactly like the demo (reserve-item bubble, banners, fonts), plus the per-style clear banner.
      Done on claude/style-hud: every style draws its own Hud sheet (pack styles too), a layout per real game, per-style banners, Options > HUD style (Per game / Multiverse) and Text outline Auto / On / Off; docs/hud_by_style.md. Open: layouts are placed by eye (ours), reserve bubble / SMB3 cards / dragon coins are not tracked in play.
- [ ] B3 Physics: Luigi / Toad / Peach numbers; Yoshi and the Goomba Shoe rules; the 23 enemies with guessed numbers.
- [ ] B3b **Spin jump / airspin (S) and the item stack (A releases a stored item)** (neoarc DEMO1 readme, Anthony 2026-11-30): both are missing. Spin jump from the decomp (player state 0x1b, MaxSpeedOnAirSpinJump); the item stack (reserve) from the decomp. Owner: contact-fixes session, after crouch-walk. Also check the default keys vs the readme (X jump, Z run/attack, A item, S spin, Esc pause; ours: Z jump, X run, Enter pause): Anthony decides.
- [ ] B3c **Theme clone (neoarc DEMO2 readme + hotfix 1):** "Manage Game Themes" clones a style / theme; the clone must load in the editor after a restart (the original's hotfix-1 bug) and play. Not found in our editor today (no clone code): build it, test restart + play. Owner: D7 editor session, after Beta 5.
- [ ] B3d **Import from an older version:** pick up a Demo1 / Demo2 / 2.1 install's UserData and Resources\Map (levels, settings, themes if compatible), or offer "Import from an older version..." in Options / My Levels that copies them. Nothing exists today. Owner: modals / My Levels session, after Beta 5.
- [x] B4 Gizmos: lift types 10-14 move (10 [C] from 7.8, 11-14 [guess]); Cannon Interval x24 / Chance / FireType / Ignited, Burner Action / Bullet, Conveyor Design, Generator Range (was already read); the BackgroundTheme key (2019 int-Theme maps). Open: Cannon FireType table unreadable [unknown]. Branch claude/endings-gizmos.
- [ ] B5 Demo 2.1 features (FEATURES.md):
  - F1 Safe Block (done), F3 character flags, F4 generator limits (done), F5-F7 NPC + text options + voice;
  - F9 / Crate 6065 with all 5 kinds, F11 light Brightness (done);
  - F12 HideHUD, F13 InitialLifeCount, F14 RestartBGMMethod, F15 Continue BGM;
  - F17 / F18 Gallery, F19 ThemeSettings, F22 locked stage, F24 Magic Orb (done), F25 3UP;
  - F27 / F33 / F34 Music Block tools, F28 / F30 Pixel Art tools, F29 AutoScroll custom, F32 retro display;
  - F35 FlagPole jump-over, F36 ability flags dialog, F37 character select, F38 custom enemy transforms;
  - F40 Live Text Editor, F42 Angry Sun, F44 shader effects, F45 property tips, F54 enemy PowerUp / Winged.
- [ ] B6 The editor matches the Demo 2.1 MapEditor: every ribbon command, every one of the 45 dialogs, the property grid,
      stage tabs and status bar (`recovery/export/editor_ui/demo2.1`).
- [ ] B7 Config / Options: every Demo 2.1 config key, including "follow theme" values and ObjectShadow.

- [ ] B8 **The correct ending for each stage and style (Anthony, 2026-11-29):** each goal plays its own full sequence.
  - **Goals:** flagpole + FlagDown (score by height) and walking into the castle; Goal Box / roulette card (HitGoalBox);
    Goal Post / tape (HitGoalPost); Magic Orb (HitGoalOrb); the axe + bridge cut + rescue the princess (CutBridge,
    RescuePrincess); stars, keys and so on as the style uses them.
  - **Per style:** each style shows its own version (SMB castle and fireworks, SMB3 card, SMW tape, NSMB flag + COURSE
    CLEAR!, SML bell / gate…) with the right music, timing, score countdown and fireworks rules from the Demo 2.1
    GameStates. Then the stage clear screen.
- [ ] B9 **Per-theme custom UI (Anthony, 2026-11-29):** if a style / theme pack ships its own UI art (HUD, banners, fonts,
      pause / clear / intro panels, cursor, sounds), the game uses it; otherwise it falls back to the shared kit
      look. Document the override file names in docs/style_packs.md so pack makers can theme every screen.

## C. Content the demo lacks (7.8 / 5.22 code)
      Part done (claude/style-hud): a style or theme's own Hud sheet and HudSprite picture is used, falling back to a same-game base, then the shared sheet. Still open: banners / fonts / pause / clear / intro panels, cursor and sounds from a pack, and the docs/style_packs.md file-name list.
- [ ] C1 Profile (name, special codes), avatar painter, player list, shop, inbox / mail, name-change coupon, EXP.
- [ ] C1b **Saved avatar library (Anthony, 2026-11-29):**
  - avatars you paint in the avatar painter are saved as up to **10 slots**, next to the built-in icons;
  - pick any slot as your current avatar (title chip, profile, online), and edit, duplicate or delete slots;
  - stored in the profile save.
- [ ] C2 Challenge mode with leaderboard and summary.
- [ ] C3 Any 7.8 / 5.22 objects or rules the B0 sweep finds missing.

## D. World-class UI (the AntonCut / AntonSuite kit look, neoarc's layouts)
- [x] D0 The design system: tokens, type scale, spacing, motion, focus, sound feedback, per-style accents, and a mockup
      of every screen before code (`docs/ui_design_system.md` + HTML mockups).
- [x] D1 The kit in C++ (`edlook`): rounded panels, shadows, sliding tabs, switches, toasts, easing, focus rims, Reduce motion.
      Done as `engine/ui/Kit.*` (tokens in one runtime-swappable table, per-style accent clamp, AA shapes and soft shadows,
      every component) and `engine/ui/Anim.*` (springs, beziers, stagger, sequences, per-id ease, Reduce motion, light 3DS
      mode); demo on F7 / `--kit-demo`; Options restyled to `site/mockups/options.html` as the proof; tests
      `mvr_anim_tests`, previews `mvr_kit_preview` (720p / 1080p / 400x240).
- [x] D1b **Refactor `app/main.cpp` (Anthony, 2026-11-29).** Today it is 2,337 lines: one `main()` with 47 lambdas, a 27-value
      `Screen` enum and about 92 scattered `screen == Screen::` checks.
  - **Screens:** one class per screen in `game/screens/` (enter / exit / update / draw / input), plus a screen stack
    (push / pop / replace with kit transitions; no more `optionsReturn`).
  - **Per-screen flags** (`pausesWorld`, `showsAttract`, `allowsWorkshop`, `wantsTouchPad`) instead of hand-kept
    lists.
  - **One AppContext** (config, window, audio, data roots, online, profile / save) instead of captured lambdas.
  - **Split out** boot (data folders, 3DS .pak, loading bar), input (F11, pads, touch, Android back) and services.
  - **A display layer with primary / secondary targets:** PC = one window, 3DS = top / bottom, Wii U = TV / GamePad
    (needed for D17).
  - **Result:** `main()` around 100 lines, with headless tests per screen. It is a pure refactor with no behaviour
    change, and every test plus a screenshot sweep must pass.
  - **Timing:** after D2 / D3 merge, before D4-D6.
- [x] D2 Title: neoarc's top bar (circle avatar, flag, 8 icons) + the Switch-style centred row of the 5 modes.
      Done on branch claude/d2-title as `game/states/TitleScreen.cpp` (kit chip + icons with tooltips, 5 picture tiles with springs, rim,
      sounds, pad / key / mouse / wheel; attract cycles through the first 8 stages with a fade; preview `mvr_title_preview`).
      Open: 8 icons use temporary kit glyphs until D16 (kit::Icon); the dual-screen 3DS / Wii U GamePad and Android portrait / swipe layouts (D17 / D18) are not done.
- [x] D3 Profile / stats screen (10 cards, details, circle avatars, country flag). Done as `game/states/StatsScreen.*` on the kit:
      ten equal portrait cards (two rows of five, or one swipeable row when they do not fit), real counters in
      `game/profile/Stats.*` saved in the config, card art in `data/ours/Profile`; F8 / `--profile`; test `mvr_stats_tests`.
      Not yet checked on hardware: Azahar (top / bottom screens), Cemu (GamePad), Android phone + tablet emulator.
- [ ] D4 Stage intro (2026 look): title, creator + flag, tags, character pick, spinning ability cards, level backdrop.
- [ ] D5 Pause (2026 look): pixel ability cards (blue / orange kinds) + full toolbar with bubble tooltips.
- [ ] D6 Stage clear online parts: top-3 world records, comments (talking portrait, scrolling), rating sign, Like, Report.
      The **two characters** (the commenter on the left who talks while their comment types out, and the rater on the
      right holding up the score sign) are our own original pixel art, with talk, idle and sign-raise animations (F1).
- [ ] D7 The editor in the kit: ribbon, property grid with tips, dialogs, dark mode default, document tabs.
- [ ] D7b **Editor that is intuitive, fun and professional (Anthony, 2026-11-29: "right now it's really bad"):**
  - right click deletes (and right-drag erases); left click and drag paints;
  - hover outlines what you'd hit; double-click an object opens its properties right there (a popover), and you edit
    blocks in place (block contents picked from a radial / quick menu);
  - middle-click or Alt+click picks the hovered object as the brush (eyedropper);
  - drag to move, Shift+drag to box-select, Ctrl+C / V / D, arrow-key nudge, and undo for everything;
  - a quick-search palette (type "goomba"), recently-used items, and Space+drag / wheel to pan and zoom;
  - instant play-test from the cursor, a snap and size readout, and friendly first-time tips;
  - small delight: place and remove pops, sounds, and tiny animations.
  Benchmark against Mario Maker 2 and modern editors. Mock it in D0 before coding.
  **Not too simple (Anthony, 2026-11-29: "it's trying to be too simple that it's appealing to absolutely no one"):** a
  powerful, professional level-design tool (the full Demo 2.1 MapEditor feature set plus modern pro-editor features:
  layers, multi-select / edit-many, outline, find and replace, history, minimap, custom shortcuts), with the easy layer
  on top. Pro is the default; nothing is removed or hidden.
  **Inventory and selection (Anthony, 2026-11-29):**
  - a **Mario Maker 1-style toolbar** along the top: your quick slots of blocks, items and enemies, one tap to pick.
    You can **customize the toolbar** (drag items in and out, reorder them, save several bars) and it remembers
    recently used items;
  - a **Minecraft-style full inventory** (open with E / Y): every block, item, enemy and gizmo in clear categorised
    tabs with big icons, **search as you type**, hover names, favourites, and drag an item straight onto the toolbar;
  - **full controller support:** a cursor driven by the stick, shoulder buttons cycle the toolbar, a radial or
    inventory button, and every action reachable without a mouse (Wii U GamePad touch and 3DS touch screen too);
  - easy for everyone: big targets, readable labels, tooltips, and the same layout on every platform.
  **Rebuilt from scratch (Anthony, 2026-11-29):** not a reskin. The editor gets a new shell in the AntonCut kit look, with
  **movable, dockable sections**: drag panels (palette, properties, layers, minimap, objects list) to any edge, float
  them, tab them together, resize them and collapse them, and the layout is saved. Plus ready-made layouts (Simple /
  Pro). It should feel like a really good tool: super easy, never clunky.
- [ ] D7c **Custom creation tools, easy but deep (Anthony, 2026-11-29):** the theme editor (ThemeSettings + Theme Definition
      + Character Definition), custom enemies (templates, transformations, weapons, gallery), custom items, custom blocks
      (+ Import TileSet) and pixel art.
  - **Easy:** start from a template, live preview of the thing moving, plain-word property names with tips, and good
    defaults.
  - **Complex:** every original property is exposed (Demo 2.1 dialogs); there's an "Advanced" fold, behaviour chains
    and conditions, and import / export / share.
  - All of it in the new kit shell with dockable panels.
- [ ] D8 Options, online browser (tags, badges, lock when a theme is missing), theme gallery, save slots, welcome / what's new.
- [ ] D9 The 10 dynamic per-style looks (ui_redesign_plan §5), including Mario Maker object shadows.
- [ ] D11 **High-quality, satisfying animation everywhere (Anthony, 2026-11-29):** "make it feel really satisfying and fun to use".
  - **Screen transitions:** screens slide, scale and fade into each other; no hard cuts.
  - **Buttons:** they squash on press and spring back, with a hover lift and a selection rim that glides between items.
  - **Cards and tiles:** they flip, pop in staggered, and the Switch-style row eases with overshoot.
  - **Numbers and rewards:** numbers count up, records burst with NEW!, and confetti and stars play on clears.
  - **The editor:** objects pop and settle when placed, puff when deleted, panels spring when docked, and drag ghosts
    are shown.
  - **Feel:** every animation is paired with a sound and, on pads, a light rumble.
  - **Rules:** 60 fps on every platform (light versions on 3DS), real spring / ease curves (no linear tweens), and
    Reduce motion still works. A shared `anim` helper (springs, tweens, stagger, sequences) is used by every screen.
- [ ] D12 **Settings and controls, redesigned (Anthony, 2026-11-29):**
  - **Options:** category tabs (Game / Video / Audio / Controls / Online / Accessibility), a live preview of each
    setting (the window size or pixel mode changes behind the menu), descriptions, a search box, Reset per section,
    and animated switches and sliders.
  - **Controls:**
    - a picture of the actual controller (Xbox / PlayStation / Switch / Wii U / 3DS glyphs auto-detected), with each
      action shown on its button;
    - press-to-rebind for keyboard and pad (this exists already, but gets the new look), with conflict warnings and
      per-player profiles for co-op;
    - **a touch layout editor (Android):** drag, resize and fade every on-screen button; presets (Classic / One-hand /
      Big buttons); haptics on or off; and a preview with the game behind it.
  - **Every other menu** gets the same quality bar (D0 spec).
- [ ] D13 **Every single menu redesigned, one cohesive game (Anthony, 2026-11-29).** Group C landed 84b8847 (Stage Pack, Challenge, Planet, Summary, Workshop); A, B, D in flight. Inventory every screen and pop-up
  The screen inventory has a **3DS column** (D17): for each screen, what sits on the top screen (400x240) and what on
  the bottom touch screen (320x240), checked on Azahar.
      (title, name / avatar pick, save slots, welcome, what's new, tutorial prompts, levels hub, stage packs, adventure
      map, online browser and details, server screen, profile, gallery, options, controls, credits, pause, intro,
      clear, game over, time up, every dialog and confirm box, toasts, loading). Each one is redesigned from the D0
      system, uses the same components, and is ticked off in a table in docs/ui_design_system.md. Nothing keeps the
      old look.
- [ ] D19 **Help / documentation, like AntonCut's Help (Anthony, 2026-11-30).** A Help section reachable from the title
  and the editor (F1), in the kit look, searchable: getting started, controls (keyboard / controller / touch), playing
  (power-ups, ability cards), the editor (every tool, panel and shortcut), every object and enemy with its properties,
  styles and themes, stage packs and adventures, style packs and mods (Lua), online and settings. The same pages are
  also published as a docs page on the Revival site. Pages are written as the features land, so they stay current.
- [ ] D14 **Dialogue box system redesigned (Anthony, 2026-11-29: "the UIs are so small").**
  - **Message blocks, NPC talk, speech bubbles and signs** all go through one dialogue system, and it draws on top of
    everything.
  - **The box:** big readable text at every window size, a typewriter reveal with a sound blip, a speaker name plate +
    portrait (NPC voice F7), a page arrow, choices, and a skip / fast-forward.
  - **Style:** a frame per style or theme (B9), and it animates in and out (D11).
  - **HUD:** Mario's head, lives, coins, score and time sized for the screen like the real games, not tiny.
  - Mock it in the D0 system first, then build it on the D1 kit.
- [ ] D15 **Classic UI theme (Anthony, 2026-11-29):** the original menus' colours (neoarc's Demo 2.1 / 7.8 look, taken from
  the decomp and real screenshots) as a full UI theme: one switch in Options > Display, "Modern" / "Classic". The kit's
  colour tokens must swap at runtime, so every D-screen gets the Classic colours for free. Which one is the default is
  Anthony's call once he has seen both side by side (mockup first).
  Anthony, 2026-11-30: the Classic brown / orange colours matter a lot to him. Also **more UI themes and customization**:
  a theme picker with several full UI themes (Classic, Modern, and more) plus custom colours / accent, all on the kit's
  runtime tokens. Do right after the D13 menu redo.
- [x] D16 **One icon set: Phosphor (MIT), smooth, same as AntonCut (Anthony, 2026-11-29).** Replace the hand-drawn
  `glyph()` icons in the kit with Phosphor (outline at rest, filled for on / selected), one metaphor per action
  (ui_design_system 8.1). Game-content icons stay drawn from the active style's sprites (8.2). Optional later: a
  pixel icon set (e.g. Pixelarticons, MIT) used only by the D15 Classic theme. Do right after D1, before D2.
      Done: `kit::Icon` (one enum; AntonCut's action -> icon choices) drawn from Phosphor regular / fill / bold by
      `engine/ui/IconFont` (baked per device-pixel size, whole pixels, 1-bit edges in the 3DS pixel mode, bold under 14 px);
      fonts + MIT notice in `data/ours/Resources/Font`; title top bar uses real icons (gallery, music, mail, messages, shop,
      help, friends, power); the square strip under icon buttons is gone.
- [ ] D17 **A native-feeling New 3DS version (Anthony, 2026-11-29):** every menu and screen is designed for the 3DS, not
      squeezed onto one screen.
  - **Top screen (400×240, 3D-capable):** the game, title art, previews, the level, stage intro / clear art.
  - **Bottom screen (320×240, touch):** menus, buttons, the editor palette / toolbar / inventory / properties, the
    map, stats, options, keyboard; big touch targets.
  - **Each screen** gets a deliberate 3DS layout (the D0 screen inventory gets a 3DS column) with crisp pixel fonts
    sized for the small screens, 3DS button glyphs, and light animations that hold 60 fps.
  - **Fast:** loads from the .pak.
  - Checked on Azahar and on real hardware.
  - **Wii U too (Anthony):** use the TV and the GamePad screen the same way. The TV shows the game and big visuals; the
    GamePad (854×480, touch) shows menus, the editor tools / inventory / properties, the map and stats (off-TV play
    keeps a full single-screen layout). Use Wii U button glyphs, and check it on Cemu and the real console.
- [ ] D18 **Great Android phone and tablet touch experience (Anthony, 2026-11-29).**
  - **Polished on-screen controls:** semi-transparent and styled per the kit; press feedback and haptics; a slide
    d-pad or a floating joystick (option); auto-hide; the D12 layout editor with phone and tablet presets.
  - **Menus** built touch-first: big tap targets, swipe through the title row and lists, pull / scroll with
    momentum, long-press for info.
  - **Editor on touch:** tap to place, drag to paint, two-finger pan and pinch zoom, long-press to edit, swipe-up
    inventory sheet.
  - **Tablets:** a layout using the larger screen (side panels like the PC docking); landscape plus portrait for
    menus; safe areas and notches respected; 60 fps.
  - **Checked on** the emulator (phone + tablet sizes) and Anthony's devices.
- [ ] D10 Controller, keyboard, mouse and touch parity on every screen; every platform layout (Wii U, New 3DS bottom screen, Android).

## E. Ours (after parity)
- [ ] E0 **(1.1 since the 1.0 lock, 2026-12-01) Every open changelog feature (was 1.0 earlier the same day):** all 43 partial / missing / todo items in `docs/changelog_gaps.md`, run as the changelog-features track (docs/QUEUE.md 2d), gameplay-visible first, tooling last. **Custom Blocks 900-907 + TileSet import / tile sprite overrides first** ("we need custom blocks as well for release"): properties, art import and level-file format as the v7.8 decomp, editor UI to create / pick them in the kit look, and a save / load test. (Custom-block Lua scripts stay with E15, After 1.0.)
- [ ] E1 Icicle object (Anthony: like Mario Maker 2: a falling icicle that shakes then drops and breaks, and a fixed one that doesn't fall; both hurt on touch). E2 Custom Blocks + Import TileSet (F39). E3 Resource Committer (F43).
- [ ] E4 Score popups and the power-up freeze. E5 Online lobbies, likes and featured levels. E6 Translucent item panels (F52).
- [ ] E7 Halloween costumes (F53). E8 neoarc tilesets as user-loaded packs (F46-F48, never committed).
- [ ] E9b **Community style packs online (Anthony, 2026-11-29).**
  - **Packs:** packs are one easy, compatible format (`pack.json` + a GameTheme folder, validated and auto-fixed on
    import, with a preview made automatically).
  - **Uploads:** players upload a pack from the game (name, maker credit, description, preview, version) to our
    self-hosted server.
  - **The Theme Gallery** (F17) lists them with preview, credit, size and downloads, and Download installs into
    `Data\Styles`.
  - **Moderation:** report and remove.
  - **First featured packs:** SMB1 Reimagined, NSMBDS, Construct SMW (with the makers' OK where reachable).
  - No pack ships inside the release.
  - Deploying to the live server needs Anthony's OK.
- [ ] E14 **Per-style default hero:** each style or pack can set its default playable character (Gimmick! → Yumetaro,
      our own style → the new hero, Mario styles → Mario); the player can always switch in the
      character menu.
- [ ] E19 **Better slopes (ours, Anthony, 2026-11-30):** slopes work but are our own addition (Demo 2.1 has none), so
  they get the SMB3 / SMW / NSMB feel:
  - **Slide:** press Down on a slope to slide on your bottom, gaining speed, and knock enemies out of the way. A
    per-style default (on in SMB3, SMW, NSMB and later; off in SMB1 / SML) plus a Stage Settings switch, so it's
    optional per level.
  - **Speed:** walking and running speed changes going up / down (slower uphill, faster downhill), and Mario leans.
  - **Enemies and items:** Goombas, Koopas, shells, mushrooms and stars follow slopes; shells and items roll down.
  - **More shapes:** gentle (1:2), normal (1:1) and steep slopes, ceiling slopes, and smooth joins between them.
  - **Art:** every style's own slope tiles where it has them, with clean edges where slopes meet ground.
- [~] E9 style packs + gallery downloads: **local part done** (`Data\Styles\<PackId>\` + `pack.json`, auto-scan, clash renames, 10 community packs
      installed and rendering, `docs/style_packs.md`, `docs/style_packs_check.md`, never in releases); **later**: Theme Gallery download (needs server endpoints + Anthony's OK to deploy).

## F. Art and icons (no placeholders left)
- [x] F0 Placeholder audit: every missing or stand-in icon, card, portrait and sprite listed in `docs/art_needs.md`, each with a
      size, palette and a written prompt.
- [ ] F1 Generate the art (Anthony OK'd ChatGPT image generation), clean it to exact pixel sizes, and check it in each style.
      This covers the stats-card bottom row, the title tiles, the toolbar icons, tag icons, flags, the commenter / rating
      portraits and the 8 title icons.
- [ ] F2 Our own art only (no Nintendo or neoarc assets in git).

## G. Release 1.0
- [ ] G1 Release check: every level from every version plays without a crash; every palette object places, saves, reloads
      and works; tests green.
- [ ] G2 Performance: real New 3DS load times (.pak), Wii U, Android.
- [ ] G3 Build all 4 packages (Windows, Android, Wii U, New 3DS), README, changelog, version 1.0.
- [ ] G5 **Crash reports (Anthony, 2026-11-29), same system as AntonCut:** catch crashes on every platform (Windows
  exception filter + minidump, Android signal handler, Wii U / 3DS error screen), save `crash-<time>.txt` (version,
  platform, style / level, what and where), and on the next start show "Multiverse Revival closed unexpectedly"
  with Send / View / Don't send (+ "always send"). Opt-in only; usernames and paths stripped, no level files. Where
  reports go (his server + crash page, or email / GitHub) is decided once for both apps.
- [ ] G4 The website and version.json (only with Anthony's OK).

## Updates after 1.0: small, regular, themed (Anthony, 2026-12-01)
Not one big 2.0: small updates that keep players coming back, each a themed bundle of 3-6 items that ships on its own.
- **1.1 Custom Blocks:** Custom Blocks 900-907, Import TileSet, tile sprite overrides, Manage Custom Blocks dialog (E0/F39).
- **1.2 NPCs that talk:** NPC voice + octave, text options (font, ProportionalPitch, WordWrap), ActionAfterEvent, LookAt, dialogue trees (E20).
- **1.3 Seasonal pack:** Halloween costumes (E7), boot logo variants, Santa helmet, Angry Sun, crates.
- **1.4 Experimental styles polished:** SM64, SML1, SML2DX and the other experimental styles to full support (E14 per-style hero).
- **1.5 Gimmick!:** the Gimmick! style with Yumetaro (E13).
- **1.6 Creator tools:** PixelArt manager, Resource Committer, pixel shaders, theme gallery, config v2, Live Text Editor, Help (D19), UI themes (D15).
- **1.7 Level Bot (Anthony approved):** from the release-check beatable-levels bot: goals (beat it, collect all / N coins then finish, find the secret exit, no damage, speedrun); editor "Can the bot beat it?" clear check, optionally required before upload (may move earlier if cheap once the bot is solid); "Watch the bot play" demo mode (title attract or any level); hint / ghost mode when a player is stuck.
- **Adventure Maker (Anthony, 2026-12-01: make your own adventures and play other people's; number when scheduled):** pick a style's world map, place your levels on its nodes (worlds 1-8, castles, bonus), 3 save slots like Classic Adventure; share and download through the level server under the same upload / remix / moderation rules. Built on Stage Packs + the per-style world maps.
- **1.8 Custom Costumes (own update, order can change):** players make their own costume: a frame-grid painter (shared pixel painter) plus "import a sheet and map frames", small + big, shared with levels. Not original (v7.8 / 2019 only load numbered Costume%03d sheets; no maker in any decomp). Design (Anthony): every animation is an option in the maker (idle, walk, run, jump, fall, crouch, swim, climb, skid, death, victory, small + big...); the creator picks which to draw and any skipped animation falls back to the closest drawn one (run uses walk, fall uses jump, big uses small scaled, or the costume is small-only), so a 2-frame costume works and a full sheet works too. The hitbox is measured from what they drew (same as today's per-costume boxes). Clone / copy (Anthony): copy a frame or a whole animation to another slot (e.g. make Fall a copy of Jump, then tweak it), and start a new costume by cloning an existing one (any built-in costume or one of your own) as a base to edit.
- Later: online community packs (E9b), Lua mods (E15), MCP / AI (E16), Wonder / Minecraft / SMW packs (E10-E12), gravity (E17), big blocks (E18), our own style (F3).

## After 1.0 (Anthony, 2026-11-30: "split it")
- [ ] **PRIVATE (Anthony 2026-12-01: "Yes, private first") Multiverse Animate ("Animate"; renamed from Mayhem Studio):** an Animate mode / timeline editor for Multiverse Mayhem episodes (characters, moves, camera, speech bubbles, sound) with a live preview in the engine and render to video; episodes exported from the Python kit (tools/animation) as timeline JSON. His own tool: must NOT ship in public builds (compile-time off in release / open-source builds), never on any public page, tracker update list or changelog. A simpler public version is his later call.

1.0 is about polish and completeness (Demo 2.1 parity, game flow, every menu, the editor, play bugs, UI themes, help, style support panel, experimental styles, ability cards, slopes, PC / Android / 3DS / Wii U layouts). These big new features are not dropped: they are the first updates after 1.0. Also after 1.0: the online part of E9 (community style-pack gallery uploads / downloads) and SM64's full polish (SM64 ships as an Experimental style in 1.0).

- [ ] E11 **Super Mario Bros. Wonder style (Anthony, 2026-11-29),** from his own dump
      (`E:\08 Archive\Super Mario Bros. Wonder [010015100B514000][v0][Base]….xci`; the file name was copied from a
      friend's, but it is his dump). Steps:
  1. Extract the romfs to E: with his own console keys (the emulator's prod.keys); local only.
  2. Inventory the models, textures, sounds and music.
  3. Render every character, enemy and object to 2D sprites, turned about 30° toward the camera (the same rule as
     SM64).
  4. Build themes from real Wonder places, plus the HUD, SFX and BGM.
  5. Run the snapshot check.
  - Reference: his footage in `E:\01 Footage Library\Nintendo Switch\Super Mario Bros. Wonder`.
  - Never in git; the build scripts are committed.
- [ ] E12 **Minecraft style + resource pack support (Anthony, 2026-11-29).**
  - **Base style** from his own Minecraft Java install (`%APPDATA%\.minecraft\versions\<ver>\<ver>.jar` textures,
    local only, never in git). Its 16×16 textures map 1:1 onto our tiles.
  - **Map every object by Minecraft texture name:** ground = grass / dirt / stone; ? = chest; used = bedrock; brick =
    cracked stone bricks; note block = note block; pipes = stone / copper tunnels.
  - **Enemies:** Goomba = zombie, Koopa = creeper, Piranha = cave-vine trap, Bullet Bill = ghast fireball, boss =
    Wither / Ender Dragon.
  - **Player:** a Steve / Alex costume.
  - **Themes:** Overworld, Caves, Nether, the End, Ocean, Snowy Taiga.
  - **HUD:** hearts and hotbar, with block sounds and calm music.
  - **Resource packs:** drop any Java Edition 16× resource pack `.zip` into the style and it re-skins (Mario Mash-Up
    fan ports, Faithful…).
  - Later, an original blocky version we can share.
  - **Backgrounds (agreed):**
    - 2D parallax layers made from the real block textures: the real sky with the square sun / moon and blocky
      clouds;
    - mid hills / mountains / tree lines built from blocks, faded and blued with distance (fog);
    - fast near layer (grass, flowers, fences);
    - per-theme sets (caves, Nether, End, ocean);
    - the Overworld far layer may use Minecraft's own title panorama;
    - resource packs re-skin them too. Must look polished, not placeholder.
  - **Target look (Anthony's concept image):**
    `Documents\Mario Multiverse Archive\Devlog\FromChat_2026-11-27\minecraft_mashup_concept.webp` shows Mario
    Mash-Up-style 16 px textures in 2D:
    - blocky cube clouds in the sky;
    - square leaf-block trees as the mid layer;
    - mushroom platforms (red / yellow / green) on log stems;
    - a brick castle, signs, a Bill Blaster;
    - grass + wavy dirt ground with subtle shading on each block;
    - a Mario-style HUD.
- [ ] E13 **Gimmick! style (Anthony, 2026-11-29)** from his own Gimmick! ROM (+ the GimmickRevival decomp and costume #166):
  - **Look:** tiles, slopes, the real parallax backgrounds and the music; Gimmick enemies mapped to ours (Ohagi →
    Goomba…); a Gimmick-style HUD.
  - **Default hero = Yumetaro** (his sprites, jump, star throw instead of fireballs).
  - Local only.
- [ ] E15 **Lua scripting and mods (Anthony, 2026-11-29).** Embed Lua (all platforms).
  - **Scripts on** custom enemies (onStomp / onTouchPlayer / onTick…), custom blocks (onHit / onStandOn…), levels
    (events, timers, cutscenes, custom win rules) and mod packs (new objects / power-ups / rules / HUD bits) that
    are shareable via the gallery.
  - **Sandboxed:** no file / network / OS access, with a CPU / memory budget so a bad script can't freeze the game.
  - **Code editor panel** in the editor: syntax colours, live errors, API docs.
  - **Later:** a "When… → Do…" event editor that writes the Lua for non-coders.
- [ ] E16 **MCP / AI integration, off by default (Anthony, 2026-11-29).**
  - **What it is:** the game / editor runs an optional local MCP server (localhost only) so an AI client can build
    content: "add a block that…", "add an enemy that…".
  - **Tools:** create custom blocks / enemies / items (properties + a Lua script, E15), draw their sprites through the
    pixel-art API, place and edit objects in the open level, read the level / palette / docs, and run a play-test.
  - **Every AI change** is a normal undoable editor command, shown in the history.
  - **A toggle in Options > Advanced** ("AI tools (MCP)"): off by default, not hidden. When off, no server runs and
    no AI UI appears; when on, a small status chip plus connection instructions.
  - Same sandbox and safety rules as Lua.
- [ ] E17 **Gravity Flip block / switch and gravity zones (ours, Anthony, 2026-11-29):**
  - **Flip block / switch:** hit it and gravity reverses (Mario, enemies and items fall up; the camera and controls
    adapt; the sprites flip).
  - **Zones:** areas with low, high or reversed gravity (an editor rectangle object with a strength property).
  - **Works with** every power-up, vehicle and enemy, in every style.
  - **Also scriptable** through the E15 Lua API.
- [ ] E18 **Big blocks, 2x2 / 3x3 (ours, Anthony, 2026-11-30):** like SMB3's giant blocks. Any block (? Block, brick,
  used block, note, coin...) gets a Size property in the editor: 1x1 (default), 2x2 or 3x3 tiles. The art scales up
  pixel-perfect (or uses a style's own big-block art when it has some), collision covers the whole size, and a hit from
  any tile under it bumps the whole block. Contents pop out of the centre. Saved in the level file as an extra property
  so old levels load unchanged.
- [ ] E20 **Dialogue trees (ours, Anthony, 2026-11-30):** level makers build their own conversations for NPCs, signs and
  message blocks, on top of the D14 dialogue box (pauses the game, pages, button to advance).
  - **Editor:** a node graph (drag nodes, connect them): Say (speaker + portrait + text), Choice (2-4 answers, each to its
    own branch), Condition (has power-up / coins >= N / flag set / visited before), Set flag, Give item / coins, Trigger
    event (open door, switch, spawn), End.
  - **In game:** choices shown as buttons in the box (mouse, keys, pad, touch); flags saved per level run.
  - **Saved in the level file**, so old levels load unchanged; shared with E15 Lua (scripts can start a tree).
  - **Templates:** a simple shop, a quiz, a quest-giver, to start from.
- [ ] E10 **SMW ROM-hack graphics packs → styles (Anthony, 2026-11-29):** `Downloads\Redrawn Overworld Pack.zip`
      (redrawn FG / Mario ExGFX .bin) and `SMBD - Overworld.zip` (ExGFX80 + .pal + IPS). Write a converter (SNES 4bpp
      tiles + palette → our sprite sheets / tilesets), build them as SMW-based style packs in `Data\Styles` (local
      only), credit the authors, and snapshot check.
- [ ] F3 **Our own default style (Anthony, 2026-11-29):** First look approved as a direction (Anthony 2026-12-01: "Oh, that's nice. I like that."): site/mockups/own_style_sample.png (tools/mockups/own_style_sample.py): teal-hooded hero, pink blob enemy, blue spark block, stone bricks, gems, dusk sky. a complete original pixel-art style that isn't Mario. It has its own
      hero, enemies, blocks, items, tiles, backgrounds, HUD and sounds, and covers every object (same gameplay, all-new
      look), in the spirit of DMCA Royale's re-skin but genuinely original, not a lookalike. It's the default style, so
      a fresh install with no Nintendo data still looks complete. Hero: a brand-new original character (Anthony, 2026-11-29). Steps: design bible (hero + palette + 16 px grid),
      then the object-by-object sprite list from art_needs.md, then generate and clean the art, then wire it in as a
      style and run the snapshot check.
- [ ] E21 **Seesaw (Mario Maker 2 style, Anthony 2026-11-30):** a tilting platform that leans toward the weight on it (Mario, enemies, items), adjustable length and pivot; sized object in the editor; ours, art per style or a style-neutral fallback.
- [ ] E22 **Movable / placeable theme decorations (Anthony, ship 62: "why can't those be moved or adjusted?"):** the theme's ground decorations (bushes, fences, flowers from the BgObjectSet) as editor objects: place any of the theme's decorations anywhere, move and delete them like objects. 1.0 has the rest: they follow the tiles live, Stage settings "Theme decorations" on / off, and the eraser hides a single one (claude/d7-decor).
