# Work queue: one thing at a time (Anthony, 2026-11-30)

Anthony: "do one thing at a time and then just make a list of all the things that we do".
Only the item marked **NOW** may build. Everything else waits, with its code kept on its branch / worktree.
When NOW lands (merged + play copy updated + Anthony told), the coordinator ticks it, moves it to Done and starts the next one.
Builds: only what the item needs (`cmake --build build -j 6 --target MultiverseRevival <its test>`), not every test target.

## Queue (top = next)
1. **NOW** **D1b: split app/main.cpp into one class per screen (Anthony 2026-11-30: "main should probably be refactored").** Right after the editor lands. Pure refactor, no behaviour change; brief: side-session-notes/.../brief_d1b_main_refactor.md (Opus design pass in docs/screens_refactor.md, then one screen per commit, all tests + before/after screenshot sweep). Menus B and D are already written: their main.cpp edits are a few lines each, so they rebase onto D1b afterwards. While D1b runs, the play-bug sessions keep reading the decomp (no builds).
1b. **Make the project easier to work on (Anthony 2026-11-30: "do all of that ... with the easier parts"), right after D1b, no behaviour change:**
   - Faster builds: precompiled headers for the big shared headers; split `mvr_game` into smaller libraries (objects / states / ui / editor) so one change rebuilds less; check ccache hit rate; each test target links only what it needs.
   - One short `docs/HOW_WE_WORK.md` that replaces the scattered rules (build lock, worktrees on E:, one item at a time, code review before merge, assets rule, line endings, checklist refresh); point CLAUDE.md and the briefs at it.
   - Remove dead code paths found by D1b and the reviews (e.g. the unused `Screen::StageSelect` path).
   - Measure before / after (clean build time, one-file change rebuild time) and record it in the doc.
1c. **D7 editor follow-ups (Anthony):** camera boundary as the original's yellow line, shown by default; a visible draggable START marker for Mario's real start + a separate TEST start flag (right-click clears); Show trail on by default as a clear dotted line; hide blank ribbon palette cells (Mario Maker rule); review leftovers (zoom-in from an off-step zoom, stale focus-mode layout after a preset change, hotbar drop sfx); theme picker as kit cards; editor UI-size row in Options.
   - **Old Theme menu (Ctrl+T / Home > Theme, `game/editor/EditorTheme.cpp`) is still annoying and laggy (Anthony, 2026-11-30, after trying the new editor).** Replace it with the new style / theme picture picker (one picker everywhere, kit look), and fix the lag: theme preview pictures are rendered on the UI thread one per frame and re-made when hash.txt mismatches; make them load from the PNG cache asynchronously, never block a frame, and never re-render unless the style's files really changed. Measure frame time while opening and scrolling it (target: no frame over 16 ms).
   - More from Anthony trying the new editor (2026-11-30): (a) palette entries that draw empty, e.g. "Solid", should show a real icon or be hidden (with the blank-cell rule); (b) the object Properties panel is hard to get out of: add a visible close (X), Esc / right-click / click-outside closes it, and it never traps focus; (rule, Anthony agreed: an object with no sprite in the current style is HIDDEN from the toolbar / palette; an "Show unavailable" toggle in the palette shows them greyed with a "no art in this style" badge for creators who want them) and IN PLAY (Anthony): an object already placed in a level whose current style has no art / doesn't support it is kept in the level file (never deleted) but is NOT spawned in the game at all: no invisible hitbox, no collision, no effect. In the editor it shows as a small "not in this style" marker so the creator can see and move it; switching to a style that supports it brings it back. Match the original's UnsupportedTypes handling where it exists. Plus a **Style support panel** (Anthony): for the current style, a list of everything NOT supported (objects, enemies, power-ups, characters, themes), grouped and with icons from a style that has them; reachable from the style picker (an info button on each style card), from the editor (Home > Style info) and as a warning when a level uses unsupported objects ("3 objects aren't in SMEW: show"). It also lists what the style supports, so packs can be compared. Exception (Anthony): **1027 Solid** (Demo 2.1-only MapObjectSolid) in a style with no Solid art borrows that style's **1026 Wall** art at runtime with a slight colour shift (hue / brightness tint, ours, labelled [ours] in the code), so it still shows and plays; done at draw time, nothing new committed. (c) the SMEW style is missing some art in the palette (list which entries have no art in SMEW; hide them by the Mario Maker rule, or fall back to SMB art where the original does).
   - Sized map objects (Solid 1027, Semi Solid, Wall, River Bridge, other width x height objects) can only be selected / deleted by clicking their top-left corner (Anthony: "kind of weird"). Make the whole object area clickable for select, right-click delete, move and properties, with resize handles on the edges / corners, like the original MapEditor; highlight the whole object on hover.
   - **Icon sweep (Anthony: "many of them are kind of crap"):** every UI icon in the game and editor uses the Phosphor set via `kit::Icon` (D16). Find every remaining hand-drawn / old glyph / pixel icon in menus, ribbon, toolbars, palettes' tool buttons and dialogs (grep for the old glyph() and skin icon draws), replace it with the matching Phosphor icon (one metaphor per action, ui_design_system 8.1), add any missing Phosphor glyphs to the icon font. Game-content icons (blocks, enemies, items) stay the style's own sprites. Before/after contact sheet.
2. **Anthony's play bugs (hitbox first) (2026-11-30):**
   - **Hitbox / block-hit accuracy (Anthony: "I'm hitting blocks and it doesn't seem right"; his main concern).** Today big Mario's box height is measured from the drawn sprite (ours, `fitBoxToSprites`), not the style's ControllableObjectBigHeight (SMB 32, SMB3 28, SMW 29 [C]); Anthony chose **per style (2019)**: ControllableObjectBig/SmallHeight per style, fallback 32 / 16 [C]; head bump from 00562a80 (all columns under the box; Classic = contact tile; corner nudge). Findings: side-session-notes/hitbox_findings.md. **Plus a Show hitboxes toggle (Anthony):** Options (and a hotkey) draws the collision boxes of Mario, enemies, items and gizmos, the head-bump columns and the block that got hit. Today only an env var MVR_SHOW_HITBOX draws Mario's box (LevelViewer.cpp:2577). Built first, so the other fixes can be checked with it. The head-bump rule (which block a head hits, any corner nudge) is inferred, not from the decomp: take it from Demo 2.1's ControllableObject. Small stays 16 [C], width 12 [C].
   - **Movement accuracy audit vs the Demo 2.1 decomp:** coyote time / late jump, jump buffer, ledge and corner rules, stomp window. Each rule labelled [C] from the decomp or removed if it's ours and the demo has none.
   - Camera steps down in ~32 px jumps while falling (pixel-shimmer session; was #5).
   - Stomp chains: stomping one enemy then landing on another (or two at once) sometimes kills Mario. Match the decomp's stomp rules (bounce, invulnerable frames, order of checks).
   - HUD cut off in some levels (e.g. Indigo Caves, Classic 2019, style SMEW); timer missing in some styles (e.g. All-Stars SMB). HUD session.
   - Changing style / theme in the editor is still very laggy (Anthony, trying the style packs; the earlier theme-picker-lag fix wasn't enough). Profile it: probably whole-pack texture loads on the UI thread.
   - Dialogue / message boxes (Anthony): they pop up with no way to close them and move around with Mario. Fix: always at the top of the screen, never moves and never goes to the bottom (Anthony: "never below Mario"), game pauses while open, close with Jump / Enter / click / tap and a visible close hint, text types out and a second press shows it all. Also fix the look: text and box edges get cut off or drawn oddly (Anthony); wrap text inside the box, size the box to the text, and check long messages in SMB / SMW / NSMB at 720p, 1080p and 400x240. Anthony again (2026-11-30): "it never wants to leave ... takes such a big amount of space". Behaviour: hitting a message block pops the box up and PAUSES the game; long text is split into pages, a button press goes to the next page (a small blinking arrow shows there's more), the last press closes it and the game resumes. Compact box (only as tall as the text, max ~1/3 of the screen), high-quality text (kit font, crisp at any scale). This is the first slice of D14.
   - NSMB Wii style shows no HUD / UI at all (HUD session).
   - NSMB Wii music: maybe only one song (Anthony). Check which BGM tracks the NSMBWii style maps per theme vs the original data.
   - Platforms (Anthony): the toolbar icon is right, but once placed in a level the platform draws the top of a *different* platform. Check every platform type's in-level sprite frame / width pieces against the decomp, in SMB / SMW / NSMB, with before/after shots.
   - Crash opening a level from Levels > My levels (std::string::_M_assign), if not already fixed.
2b. **Experimental styles + SM64 (Anthony 2026-11-30):**
   - New "Experimental" flag for styles: shown in their own section of the style picker with an "Experimental" badge, still playable, plus an Options switch "Show experimental styles" (on by default). SM64 is the first experimental style ("a cool look ... but not polished").
   - SM64 fixes for later: Mario's animations are too fast (match frame timing to the style's sprite data); Toad is very low resolution (use high-res art like Mario's, never upscaled low-res); Fire Mario doesn't change colours (fire palette / sheet); springboards draw as stones instead of trampoline-looking blocks (wrong sprite mapping); and the theme is mostly SMB1 reskinned: use SM64's textures in their own ways (unique terrain, backgrounds, block looks) instead of 1:1 SMB tiles.
3. **Game flow restored from Mario Multiverse (B1; Anthony 2026-11-30: "a major thing").** Everything between levels must work and look like the original (Demo 2.1 decomp first, 7.8 / 2026 for later screens):
   - Stage start: the intro card / transition and Mario's entry animation.
   - Death: the death animation, losing a life, the lives screen, then back into the stage (not dumped to the title screen). Game over and time up as in the original, and where each one returns to.
   - Stage clear: the goal sequence (flagpole / goal box / axe), score tally, then the result screen: title band, clear / best time / best score, NEW!, Back / Retry, rating (InitRatingUI). D6's 2026 look builds on this.
   - Every state change from the decomp's GameState machine (warp in / out, page scroll, sky intro, mini game), with a test per flow and screenshots.
   Anthony: "the result screen when you win the level ... is currently really bad".
3b. D13 menus group B: Levels hub (`E:\mvr_d13menus-b`, code written). Also (Anthony): uploading a level and loading online lists / downloads have no animation. Add a kit progress state for upload, download and list loading (spinner or progress bar plus a short status line, then a success / error toast), never a frozen screen.
4. D13 menus group D: Adventures, Worlds, world map panels (`E:\mvr_d13menus-d`, code written).
5. (camera fall fix moved into 4)
6. Layering fixes: vines / pipes / Piranha order (`claude/layer-order`, `E:\mvr_goomba`, committed).
7. QA bug-hunt report over all 635 levels (`E:\mvr_qa_out2`), then fix batches.
8. B2/B9 HUD follow-up (decomp positions, banners).
9. Avatar creator + shared pixel painter redesign (d3-profile session, plan first).
10. (D1b moved up to 1b)
11. D15 UI themes: Classic brown / orange + theme picker + custom colours.
12. D4 / D5 / D6 stage intro, pause (ability cards), clear screen; D14 dialogue box.
13. A2 ability cards (triple jump, wall jump, slide, spin jump, ground pound as cards).
14. B5 changelog batches 3-5; B3 enemy batch 2; Bubble Flower to parity; Kuribo's / Goomba's Shoe riding (8004: get in, hop, stomp, spike-proof; Anthony 2026-11-30: "the shoes don't work yet"); Online-test level crash if not fixed sooner.
15. E19 better slopes.
16. D19 Help / documentation.
20. D17 3DS + Wii U layouts; D18 Android layouts.
21. G release check, 1.0.

Later (lower priority). **Style-pack engine support (was the NSMBDS fix; Anthony removed that fan pack, moved to Data\Styles.disabled):** per-file background fallback to the closest built-in style for packs with no BaseTheme; finish MarioSpriteVersion 3 from the decomp (LevelViewer.cpp ~1497). Plus a guard test: a pack can never replace or hide a built-in style. Today StyleCatalog already renames a pack whose style id clashes with an official folder (StyleCatalog.cpp:161-166), and the editor's style list takes full names from a fixed table, not from the pack's FullName, so a pack can't show as "New Super Mario Bros.". Still to add: a "(pack)" / pack-name tag on pack rows in the style list and Stage select, and a test for both.

## After 1.0 (Anthony 2026-11-30: split it; see RELEASE_1_0.md "After 1.0")
- E18 big blocks; E17 gravity block / zones.
- E-styles: E12 Minecraft, E13 Gimmick!, E11 Wonder, E10 SMW packs; E9 community gallery.
- E15 Lua mods; E16 MCP / AI toggle.
- F3 our own default style + new hero.
- E20 dialogue trees; the online part of E9; SM64 full polish (SM64 ships as Experimental in 1.0).

## Done
(the coordinator adds each landed item here with its date)
- 2026-11-30 01:22 Play-copy update (a86f27f): per-style HUD (B2), fix batch 2 (B5), enemy batch 1 (B3), menus group C (D13), avatar "+" icons; ship.ps1 HUD test args fixed.
- 2026-11-30 D13 menus group A merged (ffe8d0b): Credits, Stage select, Confirm, Controls, Update, Server, What's new on the kit.
- 2026-11-30 Stage select list + detail merged: style plates, picture, name / creator / style / theme / size / time, Play.
- 2026-11-30 D7 editor first version merged (c8579b1): Demo 2.1 MapEditor layout in the kit, docking panels, properties grid, whole-pixel zoom, style switch fix; 10 review findings fixed and re-verified.
