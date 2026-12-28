# Multiverse Revival — road to 1.0

One job at a time, in this order. Each job: build → all tests pass → screenshot check → commit → update the play copy
(Downloads) → tick the box here and in site/data/project.js. Then start the next.

**THE GOAL ORDER (Anthony, 2026-11-27):** first make the game **exactly like Demo 2.1 (SFMB DEMO2 r101, 2025)**. That is
the engine, the best version of it: physics, objects, game flow, screens (stage intro, pause, stage clear), HUD, menus
and editor, all from `recovery/export/MarioDemo21`. Only once that matches do we add the rest: 7.8 / 5.22 content the demo
lacks, the 2026-screenshot screens, and our own extras. When a job conflicts, Demo 2.1 parity wins.

Legend: [x] done · [~] started, not finished · [ ] to do

## 0. Finish what is half-done (uncommitted work in the checkout)
- [x] View size (Original / Fill / Large), editor zoom, theme menu + previews + switch animation, camera fix (shimmer, original camera rules)
- [x] Levels hub (My Levels / Game Levels / Online stub)
- [x] Theme sweep follow-ups: hide v3 copies, merge "E" add-on styles, newest data wins (folder order Demo 2.1 → 7.8 → 2019)
- [x] 7.8 objects: Heart, Heart Container, Boomerang Flower, Poison / Rotten Mushroom, Ice Bros, Ball 'n' Chain, Roto Disc,
      Grinder, Bumper, Snow, BGM Area, Speech Point
- [x] NEW GAME → pick a stage pack, play it in order with lives and score carried over (Stage Pack card too)
- [x] Beta 4: Classic Adventure (3 save slots with backup, SMW-style world map in the SMB Deluxe look, 8 islands), first-time tutorial level + editor tips, What's new / welcome screens from data/ours/changelog.json
- [~] Beta 4 also ships (Anthony, 2026-11-24): live title (done) + no grey box (done); hitboxes from each sprite with Big Mario's offset;
      Mario Maker rule (no art in a style = hidden, never another style's art); theme switching (standard names carry over, custom/missing
      -> the style's first classic theme, original remembered); NSMBWii/U layer-order check; SM64 batch 2 enemies + real 64 course themes;
      smooth mode (pixel grid on/off, 144 Hz+, VSync toggle); music library + Snowfall / Twelve Magic Orbs songs; Yumetaro costume
      + editor: Ctrl+/- zoom, builder shortcuts + cheat sheet, theme picker panel; player icon picker + name; final QA pass.
      Partly landed (2026-11-30 check): SM64 batch + real 64 course themes (3f3a708), smooth render test (tests/smooth_render_test.cpp), music library (tests/music_library_test.cpp), Yumetaro (577eae1), editor zoom + theme picker (c8579b1, 3e66d8e), player icon picker + 10 avatar slots (f290b9b); final QA pass not confirmed.
      FROZEN 2026-11-25 (Anthony). Beta 4.1: play-test from camera, searchable palette (favourites / recent), right-click
      object settings + drag-onto, drag lines / rectangles. Multiplayer and the 3DS rebuild wait until Beta 4 ships.
- [ ] Beta 4 (fixed) replaces today's Beta 4 files, same version "1.0 Beta 4" (Anthony, 2026-11-25): music-channel noise
      spam fix (BGM off stops it), world map / tiny map Mario, the 4 editor upgrades, 3DS speed-ups if verified;
      regression pass; all 4 packages rebuilt into Beta4\UPLOAD THESE.
- [~] Beta 5 = the online update: multiplayer (local co-op, online lobbies, cross-play), likes / featured levels,
      AntonCut-style editor UI.
      + player feedback (2026-11-25, Anthony: "all for Beta 5"): per-style SFX (no SMB sounds in other styles),
      no silent SFX, score popups (100-8000 / 1UP) on kills, power-up freeze / resume, fill missing tile art (solids),
      NSMB pack levels starting with Mario stuck in a wall, ability cards (customise the moveset: wall jump etc.).
      + per-style HUD (each game's own Mario head, coin, font, layout; option Multiverse / Per game), real SML1 sprites from
      his ROM, theme picker polish, Options list stripes, editor items without dark boxes.
      + characters that differ from Mario (Luigi / Peach / Toad physics from the decomp, Wario, Yoshi), rideable Yoshi and
      vehicles (Shoe, Clown Car, Cloud, helmets), remaining enemies / gizmos per docs/parity_beta5.md.
      + self-hostable servers: Server address option + server list, one-command run / Docker, SELF_HOSTING.md, level
      export / import between servers, lobbies on any server.
      Landed so far (2026-11-30 check): per-style HUD (cf64a28), UI redesign in the kit (6b11b6e, c8579b1, 45900cc, ffe8d0b, 84b8847), Luigi / Toad physics + HideHUD + lives + BGM restart + flagpole jump-over + Safe Block + 3UP Moon (23e6093, 862d358), server address screen (2db8d96), self-hosting + level export / import (cabe181), profile / stats (482ca1d), stage endings + gizmo keys (ef69fcc). Ability cards (A2), multiplayer (A3), per-style SFX and the rest are still open.
      SCOPE (Anthony, 2026-11-25): Beta 5 = the features already built / in progress (ability cards, characters + Yoshi +
      Shoe, lifts, tile art, per-style HUD, per-style SFX, NSMB spawn fix, server address screen, editor / options polish,
      SML1 sprites, self-hosting, local co-op if ready).
      ADDED (Anthony, 2026-11-27): the UI redesign - neoarc MapEditor layout + AntonCut kit look + per-style dynamic
      looks incl. Mario Maker-style object shadows (docs/ui_redesign_plan.md).
      ADDED (Anthony, 2026-11-27): real Crate 6065 with all 5 kinds from Demo 2.1 (Crate, Pumpkin, Metal, Ice, Crystal;
      enum [C]), breaking + CrateBreakWooden/Ice/Metal/Crystal sounds; replaces our brown stand-in (find the class via the
      demo strings `Crate` / `CrateSprite` in FUN_0041c180).
      ADDED (Anthony, 2026-11-27): Icicle - NEW object (ours; not in Demo 2.1, 7.8 or the devlog): hangs from the ceiling,
      shakes when the player passes under, falls and breaks (Mario Maker 2 style); per-style art, hidden where a style has none.
      ADDED (Anthony, 2026-11-27): neoarc devlog features, Beta 5 half (F-numbers = Documents/Mario Multiverse Archive/
      FEATURES.md; check the Demo 2.1 decomp first): F1 Safe Block, F3 character flags, F11 light Brightness, F12 HideHUD,
      F13 InitialLifeCount, F14 RestartBGMMethod, F15 Continue BGM if difficult, F17 theme gallery, F18 title Gallery
      button, F19 Manage ThemeSettings, F22 locked stage, F24 Magic Orb, F25 3UP Moon, F35 FlagPole PlayerCanJumpOver,
      F36 Select Ability Flags dialog, F37 select playable characters, F41 editor dark mode + options, F45 property
      description footer, F49 profile / stats screen, F50 title top bar, F51 heart HP / reserve / ms-timer HUD,
      F54 enemy PowerUp / Winged.
      ADDED (Anthony, 2026-11-27): 2026-build screens rebuilt clean from screenshots (F55 stage intro, F56 clear screen with
      records / comments / rating, F57 pause cards + toolbar, per-style clear banner and HUD; docs/ui_redesign_plan.md).
      First job after the reset: a Haiku sweep of every Demo 2.1 + 7.8 class name, marked have / partial / missing, so
      nothing in the decomps is left out.
- [ ] Beta 6: online lobbies merged, score popups, power-up freeze, cannon / generator / conveyor /
      burner keys, BackgroundTheme key, enemy fidelity numbers.
      neoarc devlog features, Beta 6 half (Anthony, 2026-11-27): F4 Object Generator max-count / reset, F5-F7 NPC object +
      text options + voice, F16 other config options, F20 / F21 / F23 online stage browser, filter, mixed-theme download,
      F27 / F33 / F34 Music Block tuner, helper, upload checks + CustomEnemy gallery, F28 / F30 Pixel Art wall, animated,
      manager / favourites / import, F29 AutoScroll custom X/Y, F32 retro display options, F38 Custom Enemy transforms,
      F39 Custom Blocks + Import TileSet, F40 Live Text Editor, F42 Angry Sun full config, F43 Resource Committer,
      F44 pixel-shader star / charge effects, F46-F48 neoarc tilesets / backdrops (user-loaded, never committed),
      F52 translucent item panels, F53 Halloween costumes. (Done already: F2, F8, F10, F26, F31; F9 = the Crate item above.)

## 1. Recovery (done)
- [x] Decompile 2019 (v5.22), 7.8 (2021), Demo 2.1 (v8.3)
- [x] Every file format; level writer the original can read
- [x] Original editor studied; hidden content audit; 7.8 content + server address; server protocol spec

## 2. Core game
- [x] Window, loop, VSync, sharp UI at real resolution
- [x] All 631 levels load; 34 styles; backgrounds; HD @2x textures
- [x] Mario movement / jump / swim (Demo 2.1 states, SMB3 / SMW physics)
- [x] Blocks, coins, items, pipes, flagpole, checkpoints
- [x] HUD, menus, title screen, transitions
- [x] Sound and music
- [x] Gamepad
- [~] Touch controls (Android): implemented (d-pad + Jump / Run / Start / Back overlay, menus take taps and the corners; desktop touch screens too); NOT tested on a real Android device yet
- [~] Luigi, Toad, Peach (+ costumes, per-style character limits): Options > Character picks Mario / Luigi / Toad / Peach; Luigi and Toad play with their own sheets; Peach uses her own sheets where the data has them (Demo 2.1; v5.22 falls back to Mario's); styles can limit characters and per-character power-ups (SupportedCharacters / "Luigi:Ice"); no physics differences (the original's keys exist, their values were not extracted)
- [x] Doors 6023, keys 2025, KeyCoin 2024, P-switches 6020 and sub-stage travel in play
- [x] Warp zones: WarpZone Flag 6016, Text 6009 and Boundary Warp 6056
- [~] Auto-scroll (modes 1-13 move the view; Mario carried at the left edge and crushed when blocked is ours [guess]; modes 14/15 have no speed in the original); [x] liquids (water 1023, poison 1024, lava 1025, river 1014); wind, rain; lighting: dark cave (Environment 1, 6) darkness with lit discs round Mario and Light Blocks [guess strengths], lighthouse beam not built (no decomp beam)
- [~] HP mode (done; audit found no missing decomp rule, boss HP display has no evidence), challenge mode (done: title Challenge card), mini game (not in any build we have: demo `GameStateMiniGame` is an unreachable shell with no rules; not built)

## 3. Content (largest part)
- [x] Enemies: all 50 palette enemies work (Finish loop B3-B6, B9-B10 on 2026-11-10: a7a56c5, 3d9806d, 4593540, d61ffdd, ee46348, 4515b68; numbers from the decomp E1-E6 2026-11-24: f97e1ad .. 49a3b90; a few numbers still guessed, docs/AUDIT.md) (batches below; batch 3: Enemy Generator, Grinder V1, castle Loop Handler / Flag; batch 1 of the most-used objects: Fire Bar, Podoboo, Thwomp, Dry Bone, Hammer Bro, Checkpoint, Vine, signs, 10/30/50 Coin; batch 2: Bowser, Chain Chomp, Bill Blaster, Boss Bridge + Axe, Princess, Goal Post, Spring, Trampoline, Wall, Water, Pixel Art)
  - [x] Batch A: Hammer Bro, Ice Bro, Podoboo, Thwomp, Boomerang / Fire / Sledge Bros, Lakitu; Heavy Bros 4515b68 / 6e6d9ea
  - [x] Batch B: Chain Chomp, Cheep Cheeps, Blooper, Bob-omb; Fish Bone, Boo, Stretch, Eerie a7a56c5
  - [x] Batch C: Dry Bones, Muncher, Piranha / Fire Piranha, Wiggler; Rocky Wrench, Monty Mole, Magikoopa, Rex 3d9806d; Chargin' Chuck, Rugby Ball, Boulder, Pokey ee46348; Aggressive / Jumping Piranha d61ffdd
  - [x] Batch D: bosses: Bowser, Boom Boom, Bowser Jr., Dry Bowser (4593540, numbers f97e1ad / 6e6d9ea)
  - [x] Custom Enemy (3068) from templates (runs every template field: 1516ab4; first walker 1a5ade8)
- [x] Power-ups: every suit item id, frame and Mario sheet in game (2018-2034, 2042, 2052, progressive 2101-2112); a
      signature ability per form, some rules ours (marked in code); Weird shroom form c3803ae, POW / P / Light blocks 9d4dd4f; objects page 201 of 201 palette objects done
  - [x] Super Leaf (raccoon), Tanooki Suit (float + tail attack), Frog Suit (1.75 swim), Hammer Suit (thrown hammers),
        Penguin Suit (slide + ice balls)
  - [x] Blue Shell (dash), Propeller (spin jump), Ice Flower (ice balls freeze enemies), Cloud (extra jump),
        Boomerang (existing), Bubble (extra jump; Demo 2.1 sheet), Weird (sheet only, effect unknown), Mystery
        Mushroom (costumes), Mega Mushroom (2x size + timer)
  - [x] Star power (existing), 3-UP Moon (2051), 10 / 30 / 50 Coin (2037-2039), Clock (2028: freezes every enemy)
  - [x] Costumes: all of them (Resources/Sprite/Costumes, ~160 sheets) via the Mystery Mushroom (2800) and the
        "Costume" character; costume picker in the editor / character select
- [x] Gizmos (done 2026-11-10 Finish loop B2, B11, B13-B16: 474daa4, e021fc5, 9d4dd4f, 92df0b2; gizmo keys ef69fcc; site objects page 201 / 201): lifts (15 types), sky lift, bridges, vines, springs, trampolines, bumpers, conveyors, one-way walls,
      on/off switches and blocks, P-switch / P blocks, POW blocks, note / music / marimba blocks, donut, flip, ice,
      death / safe blocks, fire bars, Roto Discs, Ball 'n' Chain, blasters, cannons, grinders, skewers, burners,
      magnets, crates, message blocks, signs, text, pixel art (+ animated), NPCs, speech points, generators
- [x] Vehicles: Yoshi (4 colours), Shoe, Clown Car, Cloud; helmets (Buzzy / Spiny shell) (e3559f1, a8d227c; game/objects/Vehicles.h)
- [x] Goals: castle, Goal Box, Goal Post, Magic Orb, axe + bridge, princess

## 4. Level editor
- [x] Editor Themes tab
- [x] Original layout, full palette, tools, properties, stage settings, undo, save, play-test
- [x] Zoom, theme menu, sub-stages, object list, region move, multi-select, resize handles, live text edit, In game test
- [~] Custom enemy template manager, pixel art editor, game theme manager (pixel art: draw / edit / new in Manage, keys and mouse, saved to the level; templates: view / remove only; theme: pick the style)
- [~] Lock / hide polish, copy between levels, auto-save recovery screen (lock / erase-by-layer fixes 211c702; timed auto-save to .AutoSave in game/editor/Editor.cpp; copy between levels and a recovery screen not confirmed)

## 5. 2019 / 7.8 features
- [~] Profiles + avatar painter (2019), extended avatars (7.4), country flags: local profile built (name, flag, 16 x 16 avatar painted in the pixel art editor; Options > Profile); extended avatars and flag names not built (see object_index R6)
- [~] Revival server (real server code in server/: run_server.py, Docker, self-hosting cabe181; anti-spam + clear proof cb377ad; not deployed live yet) (from docs/server_protocol.md): accounts (no tracking), stage upload / download / list / search,
      likes, ratings, reports, comments; levels kept locally after download
- [~] Online tab in the Levels hub talks to the revival server (HTTP backend + tests/online_service_test.cpp, tests/http_backend_test.cpp; cb377ad; live server not confirmed)
- [ ] Shop / inventory (7.3) — optional
- [x] Challenge mode leaderboard (7.7) — local only (never a server)

## 6. Platforms
- [x] Windows build + one-folder play package
- [~] Wii U build (Aroma .wuhb, SD data folders, fullscreen; render-target colour fixed, on-console run to do)
- [ ] macOS build
- [~] New 3DS build (port 89eec07, 3D slider 16985da, single-file .pak 26e0169, CIA build; real-hardware run not confirmed) (main 3DS target, after Beta 4): top screen 400x240 play, bottom touch screen HUD / editor palette, stream data per style/theme from SD (~128 MB RAM), 804 MHz mode, CIA + banner
- [ ] Wii build (after the New 3DS, reusing its per-style SD streaming; ~88 MB RAM): 854x480 widescreen (2x the original), Wiimote sideways / Classic / GameCube pad, Wiimote pointer in the editor, online needs its own TLS lib or a Wii-only fallback
- [~] Android build: TV box APK done (remote + pad, pack in assets, armv7 + arm64); touch controls written, not run on a device yet
- [ ] Browser build (WebAssembly; player picks their own game folder) — optional

## 7. Extras ("ultimate version", labelled ours)
- [x] Paintra character (Tomataro costume, #164)
- [x] Yumetaro costume (#166, from Gimmick!): built locally from your own ROM by tools/build_gimmick_costume.py, never in git
- [~] World maps: node/path editor, local stage progression, SMB1/SMB3/SMW color presets; full overworld art, terrain and secrets remain.
- [~] Ghost runs: local per-stage best silhouette replay; multi-substage races and sprite ghosts remain.
- [~] Spike Top: surface crawler type 3049 in the palette; original sprite/guide variants remain.
- [x] Tracks (2.0): lines, curves, corners, circles and stops drawn in the editor (type 6049, game/objects/TrackRail.h); Lifts and Grinders ride them; undo, handles, properties. The older waypoint page (MVRTracks) still loads. Other enemies as riders remain.
- [~] Frozen objects: enemy authoring, safe standing, Run shatter, thaw-state preservation; arbitrary objects remain.
- [~] Galleries: enemy icons and first-theme style previews; full themes, user and PixelArt galleries remain.
- [~] Playable Wario / Yoshi: separate character visuals plus initial charge/flutter/eat abilities; full character systems remain.
  Details and controls: [roadmap_features.md](roadmap_features.md). All are Revival additions, not recovered original parity.
- [~] Slopes (ours: no build we have has them; the 9.6 official feature is not in our data): 45 deg and 2-wide gentle slopes,
      collision, shaved-block art for every style, editor Slopes panel, Mario walks / jumps on them. Evidence: Inferred.
- [x] Slopes art per style, generated at run time from each theme's own ground tiles (HD too): layered ground (grass,
      snow, bevel caps) has its top layer follow the diagonal over the unshifted dirt and spill into the cell below;
      plain brick ground is shaved. Checked on a contact sheet of 28 themes (Inferred look).
- [ ] Slopes next: SMW speeds and sliding, enemies / items on slopes, auto-slope editor tool
- [~] Accessibility: reduce motion (Reduce motion switch in the kit, engine/ui/Anim, 6b11b6e), colour-blind-friendly UI hints still to do
- [ ] Multiplayer (after Beta 4, Anthony 2026-11-25): 1) local co-op 2-4 players on one screen (shared game logic, camera);
      2) online lobbies on the level server (room code / friends / open rooms, server only matches) + peer-to-peer play with
      NAT punch-through and relay fallback, rollback netcode on the fixed 60 Hz tick (needs fully deterministic logic + RNG);
      3) co-op, race and versus modes. PC/Android first; Wii U / 3DS later.
      Build it cross-play-ready from day one: fixed-point physics (bit-identical on x86 / ARM / PowerPC), one shared
      protocol; PC<->Android, then Wii U, then New 3DS (maybe 2 players or co-op without rollback).

## Release check (1.0)
- [~] Every level from every version plays start to finish without a crash (automated run: tests/release_check.cpp, 631 levels 0 crashes on 2026-11-10, docs/AUDIT.md; not re-run since the UI rebuild)
- [~] Every palette object places, saves, reloads and behaves (201 of 201 built per site objects page; place / save / reload sweep not confirmed)
- [x] Every style × theme renders (23 styles, 491 themes + 680 old-level names, theme sweep)
- [ ] Tests green, play copies refreshed, backup made
