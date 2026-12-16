# Open bugs: one table (Anthony's rows, GitHub, Discord)

**Open: 56** (target 0) · open 16 · needs-repro 18 · fixed-unshipped 22 · proof-owed 0 · proven 76 (not counted) · updated 2026-12-16

Rule (Anthony): a bug is closed only with an in-game shot from the installed build. Feature requests are not counted; they sit in the list under the table.

**Status**
- **open**: not fixed yet.
- **needs-repro**: can't reproduce it, or it waits on Anthony (his level, his steps, or a decision).
- **fixed-unshipped**: fixed in claude/int51 (or in the claude/b65-draw2 merge) but not yet in a released build; the proof shot comes from a worker build.
- **proof-owed**: the fix shipped in Beta 6 (Dec 9-10 merges), but there's no shot from the installed build yet.
- **proven**: shot from a copy of the installed Beta 6 exe (build 2318, c808763b) shows it fixed; scripted test levels in E:/mvr_tmp/b65/proof_b6 (gen.py, run.ps1). Not counted.

**How to shoot a row**
- Sound: proof_b6/run_audio.ps1 runs pad scripts with SDL_AUDIODRIVER=disk (real-time paced; the game writes sdlaudio.raw, 44100 Hz s16 stereo, moved to audio/<name>.raw). Match against the .ogg / SE files by cross-correlation. Proof mode (--snapshot) opens no audio. Never system loopback. (proof rig in E:/mvr_tmp/b65/proof_b6; a copy of the shipped exe, never his folders)
- Pad scripts: `--play-level <map> --pad-script <txt>` or `--editor-level <map>` (run.ps1; extra flags in `<name>.args`, e.g. `--hud-style pergame`). Other screens: `--intro <map>`, `--game-over <map>`, `--stage-clear <map>`.
- Proof-shot mode built into the exe (game/screens/Boot.cpp, `--snapshot <dir>`, runner shot.ps1 with a `<name>.env`):
  - `MVR_SHOT_LEVEL` / `MVR_SHOT_INDEX`; `MVR_SHOT_TICKS`; `MVR_SHOT_AT=t1,t2,..` (shot_<t>.bmp); `MVR_SHOT_INPUT="a-b:RJ;c-d:D"` (L R U D J B=run); `MVR_SHOT_RIGHT`.
  - `MVR_SHOT_BIG`, `MVR_SHOT_HIT=<t>` (hurt = i-frames), `MVR_SHOT_STAR`, `MVR_SHOT_KILL=<t>`, `MVR_SHOT_BREAK_CRATES=<t>`, `MVR_SHOT_HUD`, `MVR_SHOT_DIALOGUE`, `MVR_SHOT_CHAR`.
  - `MVR_TRACE=1`: per-tick Mario x / vx / anim (add `MVR_TRACE_ENEMIES=1` for y and enemies) for number proofs.
- Level keys: `"AbilityFlag"` turns on cards (0x200 ground pound, 0x1 carry, 0x1000 hearts).
- Editor arrow-key pan needs the key held; pad `key` taps don't pan (harness limit). Use `key ctrl+-` to zoom out.

**IDs**
- **A-n**: Anthony's rows in the Dec 14 list (wording kept in docs/ANTHONY_BUGS_HISTORY.md).
- **G-n**: rows that are only in the Beta 6 gate list (git show e51615f0:docs/ANTHONY_BUGS.md).
- **GH-n**: GitHub issue n.
- **D-n**: Discord reports.
- **N-n**: new bugs found by the proof pass.

Duplicates are folded into one row (e.g. G-10 = GH-2).

**Paths**
- P65 = E:/mvr_tmp/b65 (play/, draw/, ui/ shots).
- NOTES = side-session-notes/local_d7af378e-d8c9-4f88-8f0d-c572ef21fd6b.
- Owners: play / draw / ui = the Beta 6.5 workers; coord = bugfix coordinator; Anthony = waiting on him.

**Asks for Anthony (from the proof pass)**
- G-16 Thwomp Caves camera: on the installed Beta 6 the camera follows through the first area and into the pipe cave. Where does it freeze for you (which area, or a screenshot), and with which character?
- A-96 Talking Flower plate: which level has the Talking Flower (name or Discord link)? No Talking Flower picture ships with the game, so it can't be tested without that level.

| ID | Bug | Source | Status | Owner | Proof |
|---|---|---|---|---|---|
| GH-15 | HD styles: objects still drawn with 8-bit art (A-27/28: Ice Bro, Boomerang Bro...). Items done (a7908683 I_ sheets); enemies/objects sweep left | GitHub, Anthony | open | draw | — |
| GH-20 | Editor panels: moving / docking glitchy (A-52; needs a rewrite of the dock code) | GitHub, Anthony | open | ui | — |
| GH-54a | Spin jump: shouldn't twirl while spin jumping; check vs Demo 2.1 (rest of #54 = features, below) | GitHub | open | play | — |
| GH-55 | Settings > menu style Classic does nothing: make it apply or remove the option | GitHub | open | ui | — |
| G-41 | Android: editor in NSMBWii/NSMBU fills the screen with a whole sprite sheet (HD sheet vs GPU max texture) | Anthony (AccAppsBlued) | open | ui | — |
| A-62 | In-level message box: redesign (62b: spacing, wrap, style-matched skin, 2-3 variants for his pick) + SMB1 empty reserve box check | Anthony | open | ui | — |
| A-65 | Mega Mushroom vs 2.1: smashing fixed (see A-175); full compare (grow-in, duration, music, pipes, goal) + shrink-back transition not done | Anthony | open | play | P65/play/mega_smash.png (smash only) |
| A-80 | Flagpole top as an invisible wall (+ setting): d51d0ae7 was a guess and was reverted (779be538); find it in the decomp | Anthony | open | play | — |
| A-87 | Title screen hitches when the attract stage switches: preload the next one, frame-time graph (living background 021ddef8 is in) | Anthony | open | ui | — |
| A-97 | Stage thumbnails out of date after engine changes: re-render auto thumbnails (ship tool step) | Anthony | open | coord | — |
| A-134 | Mushroom from a ? block under a low ceiling glitches | Anthony | open | play | — |
| A-139 | SML1 stages: SMB HUD's white text hard to read on light backgrounds (outline/shadow; pending his pick) | Anthony | open | draw | — 12-16 Anthony wants 3 looks to pick from: branch claude/b65-a139-looks 62b2f0c2 (default = Game Boy-ink HUD on a light sky where the style has an ink; outline / drop shadow kept via dev env MVR_HUD_LIGHTSKY), unbuilt (C: full). SML1 face: no real SML1 HUD face exists (SML1 Hud.png = shared sheet recoloured, and no Hud.sprite); proposed real-pixel crop of SML1 small Mario idle head 18x12 E:/mvr_tmp/b65/shots/sml1_face_crop_18x12.png (not shipped); 17 of 36 styles borrow the SMB1 head (E:/mvr_tmp/b65/head_scan.txt). |
| A-131 | NPC floats after its crate breaks (4678743e, 3acd8cf1) | Anthony | open | play | REOPENED 12-16: the NPC stays in the air after its crate breaks (installed Beta 6, the build's own crate-break hook): E:/mvr_tmp/b65/proof_b6/proof/A-131_REOPENED_npc_floats_after_crate_break.png |
| N-1 | Profile > Name > Rename with a Name change coupon does nothing: stays on Profile, no keyboard, coupon not used (a paid action that does nothing). Suspected: the A press / click that picks Rename carries into the Name screen and confirms the unchanged name at once (Profile.cpp EditName -> Name::update Done). 12-16 re-check: probably a harness artifact. The finding's script used `press A 1` (a 1-frame virtual press), which no screen registers (the same script does not even leave the title). With a normal press, int51 opens the Name screen and stays on it (E:/mvr_tmp/b65/cfgtest/n1/a.out: "ok on Name" x3, Coupons=1), and the rename code is unchanged since Beta 6 (only d2d91c40 touched ProfileHub, a costume line). Click path checked too: clicking Rename opens the Name screen and it stays (cfgtest/n1/f.out "ok on Name" x2). NOT A BUG (test-script artifact); no player reported it | proof pass | proven | ui | E:/mvr_tmp/b65/proof_b6/proof/N-1_click_rename_opens_name.png (int51, click on Rename -> keyboard, 40 ticks later). Old: | E:/mvr_tmp/b65/proof_b6/proof/FINDING_rename_with_coupon_stays_on_profile.png (installed Beta 6, build 2318; proof config Coupons=1, footer "You have 1"; A press and click both stay on Profile; without a coupon A opens the Shop as designed) |
| N-4 | First run after Beta 6 with an old editor size (EditorDock Scale 1-3) reset config.json to defaults (HUD style, ShowFps, device key, profile): AppContext.cpp:227 saved the still-default config before config.load() at :306 (int51 5310d45d, never shipped). Not keyed on the exe name: config path = exe folder + config.json, a renamed exe keeps it | proof pass | fixed-unshipped | draw | claude/b65-cfg-wipe 98590408 (UNBUILT, build_lock): carry-over moved after config.load(); syntax check only. Repro: E:/mvr_tmp/b65/proof_b6 (old editor Scale) resets at boot ~26 s; E:/mvr_tmp/b65/cfgtest (no editor file) keeps HudStyle/ShowFps/DeviceKey with "MultiverseRevival (1).exe". Reviewed, merged into int51 locally (unbuilt, pushes with the next green build). Later nit (low): onlineCfg (AppContext ~247-252) is a second GameConfig on the same file; its device-key save always writes EditorScalePercent, so a fresh install with an old editor_ui.json skips the carry-over. 12-16 BUILT C:/mvr_build/draw/cfgwipe (98590408) and repro proven: same folder (old MyLevels/editor_ui.json + HudStyle Multiverse, ShowFps on); unfixed int51 rewrote config to HudStyle PerGame, ShowFps off, new DeviceKey; the fix kept all three and carried EditorScalePercent 85. E:/mvr_tmp/b65/proof_b6/proof/N-4_settings_survive_before_after.png (E:/mvr_tmp/b65/n4before, n4test) |
| N-2 | Walking from one crate onto the next: Mario flips to the falling pose for one tick at the seam (vy 0.33, JumpDown at t=116) | proof pass | open | play | E:/mvr_tmp/b65/proof_b6/proof/GH-7_crate_trace.txt (installed Beta 6, build 2318). Cause: crateRide_ held Mario only on last tick's crate; at the seam his feet sat exactly on the next crate's top, which the strict box test does not count. Fix claude/b65-n2-crate-seam 52298faf (UNBUILT): feet exactly on any crate's top = standing [I; 2.1 Crate FUN_00503db0 not traced]. Repro queued: same trace, expect no JumpDown |
| GH-3 | SMW Bob-omb + Galoomba walk backwards (A-35): every SMW sheet faces right and both paths mirror; needs an in-game check | GitHub, Anthony | needs-repro | play | — |
| GH-4 | SMW Super Star upside down while bouncing (A-37): frames upright in every sheet; needs an in-game check | GitHub, Anthony | needs-repro | play | — |
| GH-9 | Ice-frozen enemies float in water; timer freeze differs from ice (A-42): already in code (Enemy::floatFrozen), not shown | GitHub, Anthony | needs-repro | play | — |
| GH-11 | Custom enemy sprite origin wrong / flipped (A-48, "Thomas goes a little bit crazy"): Thomas level draws right here; needs the reporter's level. Code read 12-16: ours draws the picture bottom-centre at the feet (LevelViewerBatch2.cpp drawCustomEnemyArt; the "Beta 5.1 row 48" rule is not from the decomp). Demo 2.1's PixelArtMetaEnemy::Render (FUN_004aee00) passes the object X/Y to the shared sprite draw (stage+0xc0 vfunc 0x4c), so the pivot comes from how the picture is registered (PixelArtAttachable::InitSprite FUN_005afaa0 -> FUN_005c6a00); not traced to a number. Plan: number check, not eyeballing: one stage with a 3068 + a 16x24 picture on flat ground, run Demo 2.1 and ours, compare the picture's bounding box against the ground row and X | GitHub, Anthony | open | draw | — 12-16 NUMBER CHECK (Demo 2.1 draw-queue dump, tools/accuracy/parity/orig_draw.py, vs our mvr_draw_dump; E:/mvr_tmp/b65/gh11): a 3068 with a 16x24 picture at (450,720): pivot is bottom-centre at the feet in both (anchor 8,24), flip matches. PowerUp off: identical box 442..458 x 696..720. PowerUp ON: the original draws the picture at scale 2.0 (32x48 from the feet), ours 1x = the "goes crazy" difference. Fix claude/b65-gh11-powerup-art 39bebaa0 (draw 2x when PowerUp; contact box not changed, not measured), unbuilt: C: full, build_lock refuses. |
| GH-18 | Theme picker slow (G-12, A-107): first open 4.7 s cold, later 3-146 ms (dc04882d shipped); needs his timing | GitHub, Anthony | needs-repro | ui | — |
| GH-30 | Cheep Cheep stuck inside a tile: only a 1-tile water pocket flips it in place | GitHub | needs-repro | play | — |
| GH-37 | Enemies stacked inside each other: 2.1 turn rule already ported [C] | GitHub | needs-repro | play | — |
| GH-53 | Android (aminmaryo1387-boop): shell carry, stomps, Goombas, flagpole/castle + timer work on PC (24290579); power-up visuals, Yoshi art, solid walls not reproduced; reporter asked for level + device. Stays open | GitHub | needs-repro | play | P65/play/a53_*.png, carry_shell.png, goal_*.png |
| D-2 | Greenish missing texture + wrong layering in an NSMBDS theme (AabanM): 38 themes checked, no misses; needs his shot. Code read 12-16: no fallback in our draw code is green (a missing sprite draws nothing, or the style's/shared copy), so a green tile has to come from the theme's own files or a style it borrows from; the theme name + shot decide it. Plan once known: load his theme with the tile-coverage script (each Tile*/FarBackground* the stage asks for, and which folder it resolved from) | Discord | needs-repro | draw | — |
| G-13 | Invisible platforms | Anthony | needs-repro | Anthony (his level) | — |
| G-14 | Mario pushed out from under a block | Anthony | needs-repro | Anthony (level + inputs) | — |
| G-39 | Holding Spin doesn't change spin height: 2.1 adds nothing (a1beb708); Anthony to confirm | Anthony (AccAppsBlued) | needs-repro | Anthony | E:/mvr_tmp/proof_b6c/shots/airspin/airspin_rows.png |
| G-50 | Water pit death on 1 life = instant game over: 2.1 does the same (Retry menu); his decision | Anthony | needs-repro | Anthony | — |
| A-36 | A level drawn broken (Luigi, WORLD "Into..": black bar, smooth planks, green blocks from another style): needs the level name | Anthony | needs-repro | Anthony | — |
| A-68 | Can't enter the pipe on "Sand Lake-Place" (askbombe_04558): check vs 2.1 | Anthony | needs-repro | play | — |
| A-100 | Kamek spawns where another enemy should be (title-screen attract; note the stage name next time) | Anthony | needs-repro | Anthony | — |
| A-149 | SMB1 Reimagined: Luigi drawn inside the lower ledge mid-jump | Anthony | needs-repro | play | E:/mvr_tmp/treevalley/anthony.png (his shot) |
| G-16 | Camera froze in Thwomp Caves | Anthony | needs-repro | play | 12-16 proof pass: camera followed Mario through the first area and into the pipe cave on the installed build (E:/mvr_tmp/b65/proof_b6/proof/G-16_thwomp_caves_camera_follows.png); no freeze seen; where did it freeze? 12-16 fuzz tool mvr_warp_camera_fuzz (claude/b65-a86-themesettings e0efba21/94f14aab): first run on Thwomp Caves (32 cases, 4 characters) found no real freeze; its 8 flags were tool artefacts (pit falls; sub-stage return pipes need arrival first). Tool fixed (chains main -> sub-stage warps); rerun blocked: C: full. 12-16 FUZZ v2 BUILT (claude/b65-a86-themesettings, latest commit): 40 cases x 4 characters, 16 warped. 8 flagged, all one chain: main pipe -> stage 1 pipe 3 (a warp inside stage 1 to x 1936,58): Mario appears ~800 px right of the camera (1128) and is off screen for 48 ticks (0.8 s) while it scrolls after him; no permanent freeze. Likely what he saw; needs the Demo 2.1 camera rule for same-stage warps (snap vs scroll) before any fix. |
| A-96 | Talking Flower speaker says "neoarc" (bc0abeb4) | Anthony | proven | ui | 12-16: scanned all 1,408 Discord-archive levels (msgpack): 85 Talking Flower picture NPCs (6052, E:/mvr_tmp/b65/npc_scan.txt). Played Rolla_Koopa_Lane (archive 1368787228012187789, copy in E:/mvr_tmp/b65/proof_b6/a96, nearby Koopas removed in the copy) on the installed Beta 6 and int51, talked to the flower: plate says "Talking Flower" on both. E:/mvr_tmp/b65/proof_b6/proof/A-96_talking_flower_plate_rolla.png |
| A-61 | Music block sound bad in SMB1 (d8031587) | Anthony | needs-repro | play | 2 approaches (theme with no music; subtracting Overworld.ogg) could not isolate the SMB notes from the stage music: E:/mvr_tmp/b65/proof_b6/proof/A-61_note_match.txt (best SMB<->SMW note match 0.2-0.45). Needs a stage with no music (a silent BGM option) or a Demo 2.1 recording of the same notes to compare the sound font |
| A-86 | Crash: json type_error.306 loading themes (63dae741) | Anthony | open | ui | 2 approaches: a test style folder with no ThemeSettings (E:/mvr_tmp/b65/proof_b6/xroot) played, edited, F5 and the theme picker opened, no crash (E:/mvr_tmp/b65/proof_b6/proof/A-86_picker_no_crash_nosettings_folder.png), but Beta 6 skips such folders (level falls back to SMB, picker does not list it), so the crash line is never reached from data. Needs the theme Anthony had in build 7 12-16 REPRODUCED + fixed on claude/b65-a86-themesettings (97cd27a4, dc4b43b5; built C:/mvr_build/draw/a86): a style whose ThemeSettings has wrong-typed keys/definitions made int51 refuse the level ("set-up failed: [json.exception.type_error.302]"); the branch opens and plays it with defaults. E:/mvr_tmp/b65/proof_b6/proof/A-86_wrong_typed_themesettings_opens.png. mvr_theme_settings_tests 30/30 (10 broken folders). Awaiting review/merge. |
| GH-32 | Level lists: hovering during the start transition launches the wrong level: input dropped while fx blocks input (d07dca03) | GitHub, Anthony | fixed-unshipped | ui | no shot possible (transition) |
| GH-39 | Skewer: draw order + stops at tiles: crate box 1c65673c, stops at solid / breaks bricks 07a35c75 + 0a72386f (hidden blocks pass, 2.1) | GitHub | fixed-unshipped | draw, play | P65/play/skewer_crate.png, P65/draw/proof (39) |
| D-1 | Android: in-game bug report button does nothing (AabanM): zip copied to Download/MultiverseRevival (1cc00512, ReportBridge) | Discord | fixed-unshipped | ui | needs an APK build + shot |
| D-3 | Luigi ignores the castle and keeps walking (AabanM): all 16 style/character pairs walk in | Discord | fixed-unshipped | play | P65/play/goal_*.png |
| G-46 | Editor sizes: Small huge at 1080, Esc menu changes the scale... (also A-152) | Anthony | fixed-unshipped | ui | P65/ui/152_editor_100pct_1080.png |
| A-148 | SMB1 Reimagined: only Mario playable (Luigi/Toads swap with a note) | Anthony | fixed-unshipped | play | P65/play/toad_pick.png |
| A-152 | Editor UI blows up on F11 fullscreen: size as a 50-200% setting + Default (0e82c247, 218c9653) | Anthony | fixed-unshipped | ui | P65/ui/152_*.png |
| A-153 | Custom Blocks row: empty slots show "+" and open Custom blocks | Anthony | fixed-unshipped | ui | P65/ui/153_*.png |
| A-154 | NSMBWii Mushroom Island palette icon shows the SMW mushroom (2e901acf) | Anthony | fixed-unshipped | draw | P65/draw/proof |
| A-159 | Fan NSMBW: falling lift icon wrong (4f4e1035, ea91bad4: icons from the drawn art, 18 styles); 159b missing files are pack content | Anthony | fixed-unshipped | draw | P65/draw/proof/159_all_flips.png |
| A-160 | SMAS HUD words MARIO/WORLD/TIME don't match the numbers (1b0de2f6 navy outline) | Anthony | fixed-unshipped | draw | P65/draw/proof/160_hud_outlines.txt |
| A-167 | Menu font "Auto" fell back to the pixel font in small windows | Anthony | fixed-unshipped | ui | needs a shot |
| A-168 | Title hub card labels bleed past the card (4c3def2e, b5dee363) | Anthony | fixed-unshipped | ui | P65/ui/168_title_*.png |
| A-170 | Pipes draw behind jump-through platforms (bee7fdfb, 7c1e5cac: pass-through in front, planted hidden) | Anthony | fixed-unshipped | draw | P65/draw/proof/170_pipe_cases_after.png |
| A-171 | Flagpole slide animation in every style (ClimbIdle fallback) | Anthony | fixed-unshipped | play | P65/play/goal_*.png |
| A-172 | Fireproof enemies: Buzzy + Dry Bones fizzle fireballs [C] (1c65673c, dd62e743) | Anthony | fixed-unshipped | play | P65/play/buzzy_fire.png, drybones_fire.png |
| A-173 | 3DS sub-area loads look frozen: loading card (23cf0e39), untested on hardware | Anthony | fixed-unshipped | ui | needs a 3DS shot |
| A-174 | Big shells break the whole column they hit | Anthony | fixed-unshipped | play | P65/play/big_shell.png |
| A-175 | Mega Mario smashes bricks / blocks / terrain (b5022a09) | Anthony | fixed-unshipped | play | P65/play/mega_smash.png |
| A-176 | 3DS menus cramped / clipped text (544f3b62, 877d43df, b5dee363) | Anthony | fixed-unshipped | ui | P65/ui/176_*.png (real 3DS check owed) |
| A-87b | Title crossfade: both stages keep updating (021ddef8). REOPENED: the outgoing stage freezes during its 40-tick fade-out (tickAttract returns before viewer.tick() while FadeOut); fade through black, no crossfade | Anthony | fixed-unshipped | ui | E:/mvr_tmp/b65/proof_b6/proof/A-87b_fix_fade_motion.txt + A-87b_fix_fadeout_frames.png: fixed by f0f237c3 (merged int51 d14535c6): the stage keeps ticking through its fade-out; motion during fade-out 0.30-0.50 vs 0.30-0.43 before it (Beta 6: 0.012-0.036, frozen); worker build, 70 frames |
| G-23 | Bob-omb / POW fall through the floor (crates part done + shot) | Anthony | proven | play | E:/mvr_tmp/b65/proof_b6/proof/G-23_bobomb_pow_on_floor.png (Bob-omb + POW; crates shot earlier) (installed Beta 6, build 2318) |
| GH-2 | Player hitbox from each style's own sprite (G-10; per-sprite boxes 1f937095): shot for every style owed | GitHub, Anthony | proven | draw | E:/mvr_tmp/b65/proof_b6/proof/GH-2_hitbox_20_styles.png: Show hitboxes on, small Mario standing in 20 styles (SMB..NSMBU, SML1/2, WL/WL2, Yoshi Island, Stickman, CandyArcade): each box fits that style's own sprite (narrow SMA4/SML1, taller NSMB) (installed Beta 6, build 2318) |
| G-37 | Layering by 2.1 priority bands (b6-layers16, edc45a6a) | Anthony (AccAppsBlued) | proven | draw | E:/mvr_tmp/b65/proof_b6/proof/G-37_layers.txt + G-37_layers_SMB_SMW.png + G-37_yoshi_over_goomba_boo_over_pipe.png: Yoshi (61) in front of a Goomba (59), Boo (75) in front of a pipe (71), SMB and SMW, as in 2.1's priority table (installed Beta 6, build 2318) |
| G-33 | Galoombas act like normal Goombas (dc5a7ad2, 7e0d18e4) | Anthony (AccAppsBlued) | proven | play | E:/mvr_tmp/b65/proof_b6/proof/A-56_G-33_galoomba_stomp_flips.png (installed Beta 6, build 2318) |
| G-44 | Yoshi tongue wrong position (b6-layers16) | Anthony (AccAppsBlued) | proven | draw | E:/mvr_tmp/b65/proof_b6/proof/G-44_yoshi_tongue_from_mouth.png + G-44_SMW_tongue_frames.png / G-44_SMB3_tongue_frames.png: riding Yoshi, B: the tongue starts inside his open mouth facing right and left (SMW) and left (SMB3); SMB3 right-facing retried 3 times: tongue every time once past the level-start input gate (the first run's miss was a press inside that gate, a timing fluke; G-44_SMB3_retry.txt + G-44_SMB3_right_3_tries.png) (installed Beta 6, build 2318) |
| A-117b | Cannon position / direction vs 2.1 (cb8f9fa7) | Anthony | proven | play | E:/mvr_tmp/b65/proof_b6/proof/A-117b_cannon_vs_21.txt + A-117b_cannon_21_top_b6_bottom.png: same SMB AirShip stage, Directions 0/2/4/6: body kind, body x -5, head turn and head middle (+0,-9 / +0,-7 hanging) identical to the running Demo 2.1 capture (pixel-exact sprite match) (installed Beta 6, build 2318) |
| A-137 | Brothers Super: water zig-zag over Solid 1027 (5650c443) | Anthony | proven | draw | E:/mvr_tmp/b65/proof_b6/proof/A-137_water_over_solid_orig_vs_b6.png + A-137_water_numbers.txt: the Brothers Super water test stage: Solid 1027 blocks under the water line drawn green as in Demo 2.1, 0.0% wave-texture pixels (no zig-zag) (installed Beta 6, build 2318) |
| G-45 | REPEAT: piranha hiding in a block / ground shows below it (b6-sml2level, f02fe3d0) | Anthony | proven | draw | E:/mvr_tmp/b65/proof_b6/proof/G-45_piranha_hidden_ground_pipe.png (installed Beta 6, build 2318) |
| G-49 | Ground pound somersaults, too floaty (c8202ed7) | Anthony | proven | play | E:/mvr_tmp/b65/proof_b6/proof/G-49_pound_trace.txt (accel to 5 px/tick, no drift, 14-tick stall) (installed Beta 6, build 2318) |
| A-55 | HUD text black outlines: off by default + toggle (c06938fb) | Anthony | proven | draw | E:/mvr_tmp/b65/proof_b6/proof/A-55_hud_no_outline.png (installed Beta 6, build 2318) |
| A-56 | Stomped Galoomba vanishes instantly (409d8c2e) | Anthony | proven | play | E:/mvr_tmp/b65/proof_b6/proof/A-56_G-33_galoomba_stomp_flips.png (installed Beta 6, build 2318) |
| A-60 | Double white heart left of the hearts on the lives card (9e1ee388) | Anthony | proven | draw | E:/mvr_tmp/b65/proof_b6/proof/A-60_lives_card_no_white_heart.png (hearts mode: card shows lives only, HUD 3 red hearts) (installed Beta 6, build 2318) |
| A-63 | Wiggler head faces the wrong way (d0a795d1) | Anthony | proven | draw | E:/mvr_tmp/b65/proof_b6/proof/A-63_wiggler_head.png (installed Beta 6, build 2318) |
| A-64 | Crate not solid for Mario / Wiggler / enemies (c1be27e9) | Anthony | proven | play | E:/mvr_tmp/b65/proof_b6/proof/A-64_crate_solid.png (installed Beta 6, build 2318) |
| A-66 | Climbing animation wrong in some styles (264b561e) | Anthony | proven | draw | E:/mvr_tmp/b65/proof_b6/proof/A-66_climb_SMB_SMW_NSMBU.png + A-66_vine_climb_SMB3.png (SMB, SMB3, SMW, NSMBU) (installed Beta 6, build 2318) |
| A-69 | Ground pound through a whole brick/crate stack (24a07c75) | Anthony | proven | play | E:/mvr_tmp/b65/proof_b6/proof/A-69_pound_through_stack_SMW.png (installed Beta 6, build 2318) |
| A-70 | Ground pound a Chain Chomp's peg (24a07c75) | Anthony | proven | play | E:/mvr_tmp/b65/proof_b6/proof/A-70_pound_frees_chomp.png (stake gone, chomp follows Mario) (installed Beta 6, build 2318) |
| A-71 | Mushroom out of a ? block vanishes (668d2f8e) | Anthony | proven | play | E:/mvr_tmp/b65/proof_b6/proof/A-71_block_mushroom_stays.png (installed Beta 6, build 2318) |
| A-72 | Bump collects the coin on top + knocks enemies (24a07c75) | Anthony | proven | play | E:/mvr_tmp/b65/proof_b6/proof/A-72_bump_collects_coin.png (installed Beta 6, build 2318) |
| A-73 | Rex on a bumped brick vanishes (409d8c2e: flies off upside down) | Anthony | proven | play | E:/mvr_tmp/b65/proof_b6/proof/A-73_rex_bumped_brick.png (installed Beta 6, build 2318) |
| A-76 | Winged enemies: wrong wing frames (ffa243b1) | Anthony | proven | draw | E:/mvr_tmp/b65/proof_b6/proof/A-76_winged_SMB_SMB3_SMW.png (installed Beta 6, build 2318) |
| A-78 | Fireballs pass through Goombuds | Anthony | proven | play | E:/mvr_tmp/b65/proof_b6/proof/A-78_fireball_hits_goombud.png (installed Beta 6, build 2318) |
| A-79 | Big -> Small: runs too fast / sped-up animation (5d3e85dd) | Anthony | proven | play | E:/mvr_tmp/b65/proof_b6/proof/A-79_big_to_small_trace.txt (after big -> small, walk speed + animation equal a plain small Mario tick for tick) (installed Beta 6, build 2318) |
| A-82 | Pause panel bottom corners square (0e4f7fb7) | Anthony | proven | ui | E:/mvr_tmp/b65/proof_b6/proof/A-82_pause_corners.png (installed Beta 6, build 2318) |
| A-84 | Keyboard shortcuts menu outdated (39e0e1e1) | Anthony | proven | ui | E:/mvr_tmp/b65/proof_b6/proof/A-84_f1_shortcuts.png (installed Beta 6, build 2318) |
| A-92 | Stick Man Cave: X box, floating flagpole, half HUD (15126b3c) | Anthony | proven | draw | E:/mvr_tmp/b65/proof_b6/proof/A-92_stickman_cave_end_hud.png (flagpole on its base block, no X box on the castle, full HUD; castle star after a clear not shot) (installed Beta 6, build 2318) |
| A-95 | Swimming up into a crate teleports Mario sideways (b9106a07) | Anthony | proven | play | E:/mvr_tmp/b65/proof_b6/proof/A-95_swim_into_crate.png (stays in its column) (installed Beta 6, build 2318) |
| A-99 | Conveyor belts glitchy, enemies pass through (5ecd0ec1) | Anthony | proven | play | E:/mvr_tmp/b65/proof_b6/proof/A-99_goomba_on_conveyor.png (installed Beta 6, build 2318) |
| A-105 | Big Stickman floats 1 px | Anthony | proven | draw | E:/mvr_tmp/b65/proof_b6/proof/A-105_stickman_big_feet_on_ground.png (installed Beta 6, build 2318) |
| A-114 | SMB3 status bar full width, view above it (d30147b9) | Anthony | proven | draw | E:/mvr_tmp/b65/proof_b6/proof/A-114_A-118_smb3_statusbar.png (installed Beta 6, build 2318) |
| A-118 | SMB3 WORLD label cut off by the P-meter (586904f3) | Anthony | proven | draw | E:/mvr_tmp/b65/proof_b6/proof/A-114_A-118_smb3_statusbar.png (installed Beta 6, build 2318) |
| A-132 | Crate debris never disappears (4678743e) | Anthony | proven | play | E:/mvr_tmp/b65/proof_b6/proof/A-132_crate_debris_gone.png (real pound break, debris gone by tick 300) (installed Beta 6, build 2318) |
| A-136b | Brothers Cold: stray ground tile shows through a Solid 1027 corner (5650c443) | Anthony | proven | draw | E:/mvr_tmp/b65/proof_b6/proof/A-136b_solid_over_stray_tile.png (installed Beta 6, build 2318) |
| A-57 | Thwomps too eager + flying "football" (Chuck art, 331ec977) | Anthony | proven | play | E:/mvr_tmp/b65/proof_b6/proof/A-57_thwomp_trigger.txt + A-57_chuck_own_art.png: Thwomp found per tick by diff vs a run without it: Mario within 16 px at t=185, slam at t=235 (2.1: gap < 16 px, 48-tick warning), so a walking Mario is past when it lands; Chargin' Chuck draws its own SMW art (the "football") (installed Beta 6, build 2318) |
| GH-7 | Crates: standing on / pushing makes the player jerk (A-40, fixed 5.1, crateRide_): motion bug, needs a clip | GitHub, Anthony | proven | play | E:/mvr_tmp/b65/proof_b6/proof/GH-7_crate_trace.txt: MVR_TRACE: pushing a crate moves 1.0 px every tick (0 reversals, feet y fixed); standing/walking on a crate keeps y fixed with Walk/Idle only (installed Beta 6, build 2318). Seam flicker split to N-2 |
| G-4 | NSMBWii sign low-res (kept its real sign, b5a51f9b) | Anthony | proven | draw | E:/mvr_tmp/b65/proof_b6/proof/G-4_nsmbwii_sign_zoom.png + G-4_nsmbwii_sign_2x.txt: real play at 4x: the NSMBWii Sign draws its own @2x frame (edge steps of 2 screen px = half a game px); that frame is pixel art in the original data, so none sharper exists. Palette icon (b5a51f9b) not shot (installed Beta 6, build 2318) |
| G-51 | Blue line under the Autumn NSMBDS background (5632ecb4) | Anthony | proven | draw | E:/mvr_tmp/b65/proof_b6/proof/G-51_autumn_pit_no_blue_band.png + G-51_autumn_pit_bottom.txt: NSMB DS Autumn with a pit: bottom 32 px of the pit columns 0.0% blue (backdrop bottom row stretched) (installed Beta 6, build 2318) |
| G-36 | SMW goal gate in other styles: freeze + music restarts (b6-items15, 07ce6639) | Anthony (AccAppsBlued) | proven | play | E:/mvr_tmp/b65/proof_b6/proof/G-36_goalpost_SMB_NSMBWii_frames.png + G-36_goalpost_music.txt: SMW goal gate in SMB and NSMBWii: tape taken, enemy pops, Mario walks on, camera follows (no freeze); disk audio: stage track opening found once at level start, never again after the tape (no restart) (installed Beta 6, build 2318) |
| A-151 | REPEAT: menu colour flashes red then blue (G-2, dece385e) | Anthony | proven | ui | E:/mvr_tmp/b65/proof_b6/proof/A-151_ghost_colour.txt + A-151_options_close_ghost_frames.png: Options (blue) > B > main menu (red): the first frame after B shows the fading Options menu; its colour shift is toward blue (R -19, B +4), not red (installed Beta 6, build 2318) |
| A-150 | REPEAT: input works during the level-start transition / intro card (G-53, 82fd9830) | Anthony | proven | play | E:/mvr_tmp/b65/proof_b6/proof/A-150_input_ignored_during_card.png (Right held during the card; Mario still on START after) (installed Beta 6, build 2318) |
| A-128 | Smooth mode: lifts still step in whole pixels (99644492) | Anthony | proven | draw | E:/mvr_tmp/b65/proof_b6/proof/A-128_lift_subpixel.txt: real play loop at 4x, side-to-side lift: Smooth deck x mod 4 = {0,1,2,3} (sub-pixel), Retro = {0} (whole px) (installed Beta 6, build 2318) |
| G-52 | Loading screen frozen, then crash (b6-loadfix, 4b157879) | Anthony | proven | ui | E:/mvr_tmp/b65/proof_b6/proof/G-52_load_numbers.txt + G-52_load_frames_card_then_intro.png: Levels > game level > Play: game log "Loading level: 1126 ms, 7 loading frames, screen still at most 258 ms"; loading card + running bar drawn, then intro; no crash (installed Beta 6, build 2318) |
| A-107 | Theme menu slow + crashes (dc04882d, 63dae741; speed also GH-18) | Anthony | proven | ui | E:/mvr_tmp/b65/proof_b6/proof/A-107_theme_menu_timing.txt + A-107_picker_after_scroll.png: MVR_THEME_TIMING, 2 runs: style lists 2.2-2.7 s total (6.0-6.6 s before the fix), worst 258-515 ms (707-755 before); scrolled 6 styles, no crash (installed Beta 6, build 2318) |
| G-17 | Decorations follow the ground, deleted with it | Anthony | proven | ui | E:/mvr_tmp/b65/proof_b6/proof/G-17_decorations_ground_vs_swapped_5_styles.png: NSMBWii, SMB3, SMBLL, SMB, SMW: theme bushes/plants on plain ground (left); the same columns turned to bricks (right) -> those decorations gone (rule checked live at draw, e12888b3) (installed Beta 6, build 2318) |
| G-18 | Save As doesn't show in My Levels / keeps the old title | Anthony | proven | ui | E:/mvr_tmp/b65/proof_b6/proof/G-18_save_as_new_name_in_my_levels.png + G-18_title_property_zoom.png: editor Save as (pad Y keyboard) "G18 Old Title" -> "G18 Old Titleq": tab, Title property and the My Levels card all show the new name; file MyLevels/G18 Old Titleq.mmr written (installed Beta 6, build 2318) |
| A-67 | Vertical camera dead zone (b2267e6f) | Anthony | proven | play | E:/mvr_tmp/b65/proof_b6/proof/A-67_camera_dead_zone.txt + A-67_bounce_ticks_120_133_139_146.png: note-block bounce in a 2-page level, camera read off the tile row per tick: view stops with Mario's feet at 0.247-0.249 of the view (cam 229 then <=225; the old 0.20 band stops at 237) (installed Beta 6, build 2318) |
| A-77 | Camera weird after exiting a pipe (82fd9830 cut) | Anthony | proven | play | E:/mvr_tmp/b65/proof_b6/proof/A-77_pipe_exit_camera_frames.txt + A-77_pipe_exit_ticks_116_160.png: same-stage pipe 2300 px away, one shot per tick: one scene change at the exit tick, then only Mario moves (camera still, no pan) (installed Beta 6, build 2318) |
| G-54 | Door warp pans instead of cutting + "Pan camera after warps" option (82fd9830) | Anthony | proven | play | E:/mvr_tmp/b65/proof_b6/proof/G-54_door_warp_camera_frames.txt: door pair 2300 px apart; proof mode per tick: one frame change at the warp tick, then 0.0 change every tick (no pan); real game loop: the first frame after Up is already the final view (diff 0.0). Default cut proven; the "Pan camera after warps" option only changes in-tick interpolation (not visible in tick shots); a BOM config is read (G-54_bom_config_read_hitboxes.png) (installed Beta 6, build 2318) |
| A-58 | Music volume ignored on a stage (d8031587) | Anthony | proven | play | E:/mvr_tmp/b65/proof_b6/proof/A-58_music_volume_notes.txt: disk-audio capture, music blocks: music volume 100 -> notes audible (66/103 windows), music 0 with sound 100 -> silent (0/93) (installed Beta 6, build 2318) |
| G-31 | Jump sound missing (AccAppsBlued): wall-jump sound d2fe19c4; audio, needs an SE log | Anthony (AccAppsBlued) | proven | play | E:/mvr_tmp/b65/proof_b6/proof/G-31_wallkick_onsets.txt + G-31_wallkick_slide_kick.png: disk-audio capture; wall run has 2 JumpSmall onsets (jump + the kick off the wall), the mid-air no-wall control only 1 (installed Beta 6, build 2318) |
| G-38 | Air Spin needs its own sound (a1beb708) | Anthony (AccAppsBlued) | proven | play | E:/mvr_tmp/b65/proof_b6/proof/G-38_airspin_onsets.txt + G-38_airspin_vs_control.png: AirSpin card + Spin (RB) in mid-air plays SMW JumpSpinOnce (xcorr 0.96 at the press); control without the card 0.18; Mario floats in the spin (installed Beta 6, build 2318) |
| A-119 | Stage music keeps playing in the menus (3dd56be3) | Anthony | proven | ui | E:/mvr_tmp/b65/proof_b6/proof/A-119_walk15_music_log.txt: padwalk 15 on the installed Beta 6 copy: stage asks Overworld; after pause > Back to Levels (and after Restart, then Back) the menu is on StageList again, back to the title = Title; all music checks ok (installed Beta 6, build 2318) |
| GH-16 | NSMBWii airship plays overworld music (G-11, 3afabcc0; 646b9131 BGM log): needs a sound log | GitHub, Anthony | proven | draw | E:/mvr_tmp/b65/proof_b6/proof/GH-16_airship_music_match.txt + GH-16_nsmbwii_airship_vs_overworld.png: SDL disk-audio capture of the game's own mix; NSMBWii Airship theme best matches Airship.ogg (0.62, next InsideAirship 0.41), Overworld theme matches Overworld.ogg (1.00) (installed Beta 6, build 2318) |
| G-47 | Title background moves in 1 px steps; enemies frozen (b6-polish2, 021ddef8) | Anthony | proven | ui | E:/mvr_tmp/b65/proof_b6/proof/G-47_title_pan_deltas.txt: 47 title shots ~3 ticks apart, ground scroll 6-10 screen px every step, 0 stalls, 39/47 steps not a multiple of 4 (= sub-world-pixel pan; a 1 px step pan gives only multiples of 4). Enemies move between shots (E:/mvr_tmp/b65/proof_b6/b9_t.png) (installed Beta 6, build 2318) |
| A-104 | On-screen keyboard has no Go key (7960d7a8) | Anthony | proven | ui | E:/mvr_tmp/b65/proof_b6/proof/A-104_osk_from_options.png + A-104_osk_go_key_crop.png: Options > Y opens the shared on-screen keyboard; Go key (Start badge) the same size as Back (installed Beta 6, build 2318) |
| A-83 | Editor opens Large after leaving a level (e3fe440a) | Anthony | proven | ui | E:/mvr_tmp/b65/proof_b6/proof/A-83_editor_size_after_playtest.png: editor -> F5 play test -> F5 back: same layout, panel widths and 25% zoom as before (installed Beta 6, build 2318) |
| A-106 | Falling (blue) lift as its own palette tile (524f9edc) | Anthony | proven | ui | E:/mvr_tmp/b65/proof_b6/proof/A-106_falling_lift_palette_and_level.png: Platforms group has its own blue Falling Lift tile next to Lift; a BridgeType 10 lift is drawn blue in the level, a normal lift orange (hover tooltip not captured) (installed Beta 6, build 2318) |
| G-26 | Adventure Shop button (32918142) | Anthony | proven | ui | E:/mvr_tmp/b65/proof_b6/proof/G-26_adventure_map_shop.png: Adventure world map shows the Shop pill (top right) and Shop in the map menu (installed Beta 6, build 2318) |
| A-74 | Ability-card title pills not centred / uneven (1248789c) | Anthony | proven | ui | E:/mvr_tmp/b65/proof_b6/proof/A-74_card_pills_3_and_6.png: intro card with 3 and 6 ability cards; each name pill centred under its card, equal heights, never wider than the card (installed Beta 6, build 2318) |
| A-98 | Red X placeholder tiles / one-way gates (183bcac6) | Anthony | proven | draw | E:/mvr_tmp/b65/proof_b6/proof/A-98_oneway_wall_4_styles.png: One-Way Wall 6025 drawn with the Mario Maker art in SMB, SMB3, SMW, NSMBU, no red X (installed Beta 6, build 2318) |
| A-133 | Magnets "just kind of there" (a3b86849) | Anthony | proven | play | E:/mvr_tmp/b65/proof_b6/proof/A-133_magnet_holds_goomba_and_crate.png + A-133_magnet_trace.txt: Goomba and crate under 6059 magnets hang in mid-air from tick 5 to 180 (x/y fixed), magnets invisible in play (installed Beta 6, build 2318) |
| G-20 | Signs auto-talk (needs Press to talk) | Anthony | proven | ui | E:/mvr_tmp/b65/proof_b6/proof/G-20_real_speech_point_press_to_talk.png: real Demo 2.1 speech point (Sunrise Skies DEMO): inside it only the Talk prompt shows, no auto-talk for 180 ticks, Up opens the text. (Type 6022 "Sign" in 2.1 is an arrow sign with no text.) (installed Beta 6, build 2318) |
| G-43 | Big Mario held shell wrong position (b6-items15) | Anthony (AccAppsBlued) | proven | play | E:/mvr_tmp/b65/proof_b6/proof/G-43_big_mario_holds_shell_SMW_SMB3.png + G-43_carry_trace.txt: big Mario grabs a resting shell (run held, after the 32-tick carry delay); shell held 12 px in front at y 218, swaps sides when he turns (SMW + SMB3) (installed Beta 6, build 2318) |
| A-59 | Kicked shell vs Goombas; full shell review 59b; Koopa/shell boxes 59c (e1d84101, 5d3e85dd) | Anthony | proven | play | E:/mvr_tmp/b65/proof_b6/proof/A-59_kicked_shell_knocks_out_goombas.png + A-59_shell_trace.txt: kicked shell knocks out all 3 Goombas (state 4, fall off screen), then rebounds off the wall (installed Beta 6, build 2318) |
| G-48 | Thrown Galoomba layered in front of another, no hit (c8202ed7) | Anthony | proven | play | E:/mvr_tmp/b65/proof_b6/proof/G-48_thrown_galoomba_knocks_out_other.png: thrown Galoomba hits the second one, which is knocked out and falls through the ground (installed Beta 6, build 2318) |
| A-129 | Talking during i-frames leaves the player invisible (4678743e) | Anthony | proven | play | E:/mvr_tmp/b65/proof_b6/proof/A-129_talk_during_iframes_visible_after.png: Goomba hit -> flashing, Up opens the box, box closed, Mario visible again after the flash ends (installed Beta 6, build 2318) |
| A-130 | NPC talk range too far (4678743e) | Anthony | proven | play | E:/mvr_tmp/b65/proof_b6/proof/A-130_talk_range_16px_vs_48px.png: 16 px away shows the Talk prompt and Up opens the box; 48 px away no prompt, Up does nothing (installed Beta 6, build 2318) |
| A-75 | Two Galoombas where one should be, Pebble Path (50e76891) | Anthony | proven | play | E:/mvr_tmp/b65/proof_b6/proof/A-75_pebble_path_no_duplicates.png + A-75_runtime_enemy_count.txt (level copy from E:/mvr_tmp/parity/levels/discord: 24 Galoombas in the file = 24 at run time; the only pair is the author's own stack at x 7984) (installed Beta 6, build 2318) |
| A-81 | "1-1 but you are actually a turtle!" plays wrong (48d4fc24 JumpStyle 7) | Anthony | proven | play | E:/mvr_tmp/b65/proof_b6/proof/A-81_turtle_level_plays.png (Discord archive copy: the Koopa follows the hidden Mario, hops when he jumps, drops its wings; 2.1 side-by-side not done) (installed Beta 6, build 2318) |
| G-22 | Blurry cards, green lines on cards | Anthony | proven | ui | E:/mvr_tmp/b65/proof_b6/proof/G-22_cards_numbers.txt + G-22_cards_zoom_SMW.png / G-22_cards_SMW.png / G-22_cards_SMB3.png: real 4x window, stage intro with 14 ability cards: hard pixel edges (57-63 colours in the card row), 0 columns/rows of green line (installed Beta 6, build 2318) |
| G-24 | Challenge Game Over: Main Menu or Continue (Challenge variant not shot) | Anthony | proven | ui | E:/mvr_tmp/b65/proof_b6/proof/G-24_challenge_game_over.txt + G-24_challenge_game_over.png: a real Challenge run from the title to its game over: GAME OVER with Continue / Back to Challenge / Main menu (installed Beta 6, build 2318) |
| A-135 | Hitbox overlay not smooth at 120/144 Hz (use the sprite's interpolated position) | Anthony | proven | draw | E:/mvr_tmp/b65/proof_b6/proof/A-135_box_vs_sprite.txt + A-135_box_on_sprite_frames.png: fix 2d9590a8 is in Beta 6; uncapped frame rate, every presented frame dumped while walking: hurt box sits 4 screen px from the sprite-placed box in all 63 frames, frame-to-frame steps 1/5/11/13 px (in-between-tick positions) (installed Beta 6, build 2318) |
| A-91 | SMB1 hill backdrops smear vertical lines up from the hilltops on some stages | Anthony | proven | draw | E:/mvr_tmp/b65/proof_b6/proof/A-91_notes.txt + A-91_no_smear_4_themes.png: fixed by 534e8e23 (backdrop top-row stretch only for a one-colour sky, in Beta 6); tall SMB stages at 4x in 7 themes, including the 3 hill layers the old stretch smeared (Autumn/Desert/PipeLand): clean sky above every hill (installed Beta 6, build 2318) |
| N-3 | mvr_anim_tests crashed in about 13% of runs (access violation 0xC0000005; 2/15, 3/40 from C:/mvr/ship/build; 0/100 under gdb): the test destroyed its software renderer while the kit fonts still held that renderer's textures (the game frees them first: test-only) | suite run | proven | coordinator | fixed by int51 060ecf01: 0/60 crashes after the fix (coordinator's suite runs); test-only, players never had it |

## Not counted: features, 1.x, decisions, not bugs

- **Decided, not changed:**
  - GH-29 Piranha Plants always behind tiles: Anthony chose "Keep 2.1 layering" (2.1 draws them behind only while moving in/out). The issue can be closed with that reply.
  - A-116 floating cannon in Auto Ship: author intent, answered.
  - G-40 "liked the old menu": feedback.
- **1.x:**
  - GH-24 online level asks for a missing style pack: auto-download packs.
  - A-53 per-character physics rule.
  - A-122 / A-123 / A-124 / A-136 (token budget).
  - A-125 2x enemy sizes.
  - A-120 moves.
  - A-49 DMCA-free theme.
  - GH-56 (moved out of the bug table 2026-12-16): each style uses its own console's real sprites (NES Yoshi in SMB3, SNES in SMAS, GBA in SMA4; NES SMB2's 2-frame walk), E:/mvr_tmp/b65/proof_b6/proof/GH-56_yoshi_by_style.png. Matching / extra-frame art and SNES / GBA SMB2 styles are 1.x ideas.
  - G-6 (moved out of the bug table 2026-12-16): the original data ships the DS Toad doubled (v7.8 / Classic 2019 NSMBWii + NSMBU ToadSmall@2x = the NSMB DS sheet x2; the engine loads @2x fine); real HD Toad = sprites from Anthony's own NSMBW disc, an art job, 1.x.
- **Approved features, after bugs reach 0** (coordinator brief):
  - GH-54b extras: multi-twirl, spin wind, look-up per style, smooth-scroll setting, more power-ups.
  - Enhancement issues GH-41 to GH-52.
- **Features / content in progress or planned:**
  - A-85 / A-85b Level Bot hidden + Replay.
  - A-88 menu music.
  - A-89 / A-108 / A-109 style merges.
  - A-90 attract stage name.
  - A-93 / A-94 Stickman music + stages.
  - A-102 Noob costume.
  - A-103 2.1 coverage gate.
  - A-110 hide stages with missing themes.
  - A-111 Smiley.
  - A-112 stats pictures.
  - A-113 green screen.
  - A-98b 16x16 one-way wall.
  - A-121 wings on any object.
  - A-126 / A-127 menu transitions.
  - A-138 / A-141 / A-144 neoarc showcase.
  - A-140 languages.
  - A-142 death marker: not started; Anthony wanted it in Beta 6.
  - A-143 / A-145 / A-146 / A-147 editor + custom content.
  - A-155 to A-158 and G-3 NSMBWii note / spring / marimba blocks: wait for his art OK.
  - A-161 to A-166 hidden 2.1 content.
  - A-169 Christmas present crate.
  - A-177 / A-178 Beta 7.
  - A-179 interaction matrix.
- **Assets / not bugs:**
  - D-4 Peach sprites for SMB2/SMB3 (MylesWS, Beta 7 pack).
  - D-5 SMW Vanilla theme (MylesWS).
  - D-6 Stage World map files (SuperStar: Anthony answers by DM).
  - A-45 website update.
  - A-47 open GitHub: done, repo public.
  - A-50 salvage Codex work.
- **Closed** (fixed with proof or folded into a row above):
  - From the Beta 6 gate list: G-1, 5, 7-9, 15, 19, 21, 25, 30, 32, 34, 35, 42. GH issues closed on GitHub: 5, 6, 8, 10, 12-14, 17, 19, 21-23, 25-27, 31, 33, 35, 36, 38, 40.
  - A-27 to A-44 / A-46 / A-48 / A-51 / A-52 / A-54 became GitHub issues (rows above, or closed).
