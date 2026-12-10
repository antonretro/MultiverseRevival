# Anthony's reported bugs: the Beta 5.1 / Beta 6 gate

Rule: a row is DONE only with an in-game screenshot from the installed build (path in the Proof column).
"Coded" or "tests pass" is NOT done. Beta 5.1 ships only when every row is DONE or Anthony moves it.

NOTES = C:/Users/Anthony/AppData/Local/Claude-Data/claude_pzs8sxrjxfjjc/side-session-notes/local_d7af378e-d8c9-4f88-8f0d-c572ef21fd6b
S69 = E:/mvr_c/shots/ship69 (installed ship 69, Dec 2)
B6C = E:/mvr_tmp/proof_b6c/shots (installed 80c25d6a)

| # | Bug (his report) | Owner session | Status | Proof (shot path) |
|---|---|---|---|---|
| 1 | Delete button is square (My Levels / Levels hub pop-up) | modals-kit | DONE + proof (ship 69) | S69/row1_mylevels_delete_a.png |
| 2 | Menu accent flashes red to blue entering Shop / Mail | modals-kit | done, no proof (f149131, merged 54b083c4; a one-frame flash, needs a clip) |  |
| 3 | Marimba Block 8-bit in NSMBWii (and HD styles) | b6-hdart | coded 2b38d213 (in review): no HD Marimba exists in any data; DECIDED (coordinator, "decide and keep going", Anthony may override): HD styles use the style's real HD Music Block recoloured red-orange, NSMBWii borrows NSMBU's; @2x now keeps the tint. Needs installed shot | NOTES/shots/ship69_proof/proof69_sheet.png (top strip: NSMBWii still blocky, NSMBU good) |
| 4 | Sign low-res in NSMBWii | b6-hdart | coded b5a51f9b (in review): NSMBWii's own @2x arrow is blocky in the original data itself; DECIDED (fix, don't swap; Anthony may override): keep NSMBWii's real sign, not NSMBU's red/white one; editor palette icons now use the sharp MapObject frames. Needs installed shot |  |
| 5 | Poison Mushroom 8-bit in NSMBWii | platform-art | NOT DONE (no fix in git; queued HD-art job) |  |
| 6 | Toad low-res in NSMBWii / HD styles | platform-art | blocked: no real HD Toad art; needs a rip from his game copy (Scale2x @2x partners exist, 42d51f0d / db4a41ab) |  |
| 7 | Koopas don't turn at walls | parity-objects | DONE + proof (01d6a41b / fa116545; single frame, older ship 69; a motion re-shoot would be stronger) | NOTES/proof_ship69/row7_koopa_wall_and_slope_SMB3.png |
| 8 | Solid tile 1027 invisible / glitched | parity-objects | DONE + proof (322e25f7 + fa116545, ship 70-71 era) | NOTES/proof_ship69/row8_solid1027_NSMBU.png |
| 9 | Kicked shells break / hit blocks (SMB3 rule) | parity-objects | DONE + proof (3a98aa5d): shell slides into the brick and breaks it | NOTES/proof_ship69/row9_shell_empty_brick_strip.png |
| 10 | Mario hitbox too big (use real ROM boxes) | hitboxes | done, shipped; no Mario shot (only a Wario Land before/after); per-sprite boxes 1f937095 | E:/mvr_tmp/hitbox_wl2_after.png (Wario Land only) |
| 11 | Airship plays overworld music (NSMBWii) | qa-bughunt | done, no proof (3afabcc0 airship/castle music fallback; audio, needs a sound log or clip) |  |
| 12 | Theme picker slow | theme-picker-lag | NOT DONE in the build: fix is on unmerged branch claude/b6-themespeed (43f182e7, d064120b, 9ebe185a, f1a09052), not in int51 |  |
| 13 | Invisible platforms | (needs his level) | waiting on Anthony |  |
| 14 | Mario pushed out from under a block | (needs his level + inputs) | waiting on Anthony |  |
| 15 | Crouch-walk removed (Down + Left/Right) | crouch-lock | DONE + proof (ship 69) | NOTES/proof_ship69/row15_crouch_walk_strip.png |
| 16 | Camera froze in Thwomp Caves | camera-boundary | done (ship 66), no proof shot found |  |
| 17 | Decorations follow the ground, deleted with it | d7-decor | done (ship 66), no proof shot found |  |
| 18 | Save As doesn't show in My Levels / keeps the old title | d7-decor | done (ship 62/66; kit Save-as dialog b6-kitdlg), proof shot of the dialog only | E:/mvr_tmp/proof_b6/shots/kit_saveas_hover.png (dialog, not the My Levels result) |
| 19 | UI scale inverted + slivers at the bottom/right | modals-kit | DONE + proof (ship 69) | S69/row19_title_1366x768_100.png |
| 20 | Signs auto-talk (needs Press to talk) | modals-kit | done (ship 64), no proof: the ship 69 shot does not show a sign prompt |  |
| 21 | Yoshi drawn as a cloud | yoshi | DONE + proof (ship 69) | NOTES/proof_ship69/row21_yoshi_SMW.png |
| 22 | Blurry cards, green lines on cards | sharp-scale / card-bleed | done (ship 64), no proof shot found |  |
| 23 | Bob-omb / POW fall through the floor; crates wrong size | batch 32 | crates DONE + proof (ship 69); Bob-omb / POW floor fall: done, no shot | NOTES/shots/ship69_proof/proof69_sheet.png (bottom strip: 3x3 crates) |
| 24 | Challenge Game Over: Main Menu or Continue | modals-kit | done; proof is the free-play Game Over (Continue / Back to My Levels); Challenge variant not shot | S69/row24_gameover_menu.png |
| 25 | Adventure world map looks bad (SMB Deluxe map) | ui-design | DONE + proof (older build, ship 67 era) | NOTES/shots/worldmap_after_mario_2x.png |
| 26 | Adventure Shop button (coins buy cards + lives) | ui-design | done, no proof (32918142, game/levels/MapShop.cpp, merged 43c40035); needs a shot of the shop |  |
| 30 | UI scale 'Medium' looks huge; wants a % slider; 'why does it keep changing the values' | modals-kit | DONE + proof (3708aee3: 50-125% slider, stored as a plain number) | S69/row30_options_100.png |
| 31 | (AccAppsBlued) Jump sound missing: wall-jump first, then normal jump in every style | queue | wall-jump sound DONE (d2fe19c4, installed 622e54c5); normal jump was never broken (sounds exist, jump height same in every mode). No shot possible (audio): needs an SE log or recording |  |
| 32 | (AccAppsBlued) Propeller suit: a normal jump lifts like the propeller spin | queue | DONE + proof (8901e79f, installed 80c25d6a) | NOTES/b6_batch3_shots/4_propeller_upjump.png + 4b_propeller_plain.png |
| 33 | (AccAppsBlued) Galoombas act like normal Goombas | b6-carry | code in int51 (dc5a7ad2 stun, 7e0d18e4 carry/throw); shot exists from a worker copy, NOT yet from the installed build | E:/mvr_tmp/items15/galoomba/gal_sheet.png (worker exe; re-shoot on installed) |
| 34 | (AccAppsBlued) Ice freeze: no ice block, the enemy just stops | queue | DONE + proof (722f589f + 877232f6, installed 80c25d6a) | NOTES/b6_batch3_shots/5_ice_block.png |
| 35 | (AccAppsBlued) NSMBU Dry Bones uses the SMW sprite | queue | DONE + proof (1d838fec, installed 80c25d6a) | NOTES/b6_batch3_shots/6_nsmbu_dry_bones.png |
| 36 | (AccAppsBlued) SMW goal gate in other styles: Mario/enemies freeze oddly and the stage music restarts; needs a proper clear in every style | b6-items15 | IN PROGRESS: uncommitted in worktree E:/mvr_c/b6-items15 (GoalSequence.h, Effects.h, LevelViewer*); not built |  |
| 37 | (AccAppsBlued/Anthony) Layering like 7.8: player, enemies, items, goal posts, tiles, effects, Yoshi tongue | b6-layers16 | code on branch claude/b6-layers16 (867751ed, 2.1 priority bands decided), under review; not merged, not built |  |
| 38 | (AccAppsBlued) Air Spin plays the regular spin sound; needs its own sound | queue | DONE (a1beb708, installed 80c25d6a): JumpSpinOnce + 2.1 13-tick float; sound itself not shot | NOTES/b6_batch3_shots/7_air_spin.png (float frames) |
| 39 | (AccAppsBlued) Holding spin does not change spin / air spin height | b6-gameplay7 | CLOSED by 2.1 decomp: a1beb708 'holding Spin adds nothing, as in the original'. Anthony should confirm (he said 'per 2.1'); b6-gameplay7 has no commits | E:/mvr_tmp/proof_b6c/shots/airspin/airspin_rows.png |
| 40 | (AccAppsBlued) Liked 'the old menu' | - | feedback, kept by design (ours is closer to Demo 2.1, Anthony) |  |
| 41 | (AccAppsBlued 10) Android: editor view in NSMBWii/NSMBU fills the screen with a whole sprite sheet | queue | NOT DONE: no fix in git, no Android repro yet (needs the HD sheet size vs GPU max texture size check) |  |
| 42 | (AccAppsBlued 11) Cheep Cheeps AND Chain Chomps float in mid-air, all styles | queue | DONE + proof (ffaf8185 + c0e84e20, installed 622e54c5) | NOTES/b6_batch2_shots/5a_cheep_cheep.png + 5b_chain_chomp.png |
| 43 | (AccAppsBlued 12) Big Mario held shell wrong position | b6-items15 | IN PROGRESS: only 'before' shots (E:/mvr_tmp/items15/carry_before); fix not committed |  |
| 44 | (AccAppsBlued 13) Yoshi tongue wrong position | b6-layers16 | code on branch claude/b6-layers16 (867751ed tongue from Bullet frames, steady rider); not merged, not built |  |
| 45 | REPEAT (12.png, then 39.png "I TOLD YOU ABOUT THIS BEFORE"): piranha/snapper that hides in a block or the ground still shows below it while inside; must be clipped/hidden like the original | b6-sml2level | batch 10, in progress |  |
| 46 | Editor: Small looks huge on 1920x1080, Esc menu changes UI scale, no editor Settings entry, long View menu, old Esc menu, Level bot only in Esc | b6-editorsize | batch 10, in progress |  |
| 47 | Title background moves in 1 px steps (should be smooth in smooth mode); enemies/animations frozen | b6-polish2 | batch 10, in progress |  |
| 48 | Thrown Galoomba "went layered in front of" another Galoomba, no hit | b6-gameplay | coded (claude/b6-gameplay): Demo 2.1 traced, a thrown Galoomba (state 0x47) knocks out the Goomba / Galoomba it touches and turns back, bouncing vx x0.75 a landing until it rests; ours now the same (shell-kill path). Engine frames + test only; installed-build shot pending | E:/mvr_tmp/gameplay/galoomba_throw_strip.png (2.1 trace: E:/mvr_tmp/gameplay/orig_throw_galoomba_*.csv) |
| 49 | Ground pound: "constant somersaulting, too floaty" | b6-gameplay | coded (claude/b6-gameplay): gravity now x stage gravity like Demo 2.1 (+0.165 a tick for 8 ticks, then +0.825, max 5), no Left/Right drift, 13-tick landing stall holding the last pound frame (state 0xf), Down held re-presses (0x10). Engine frames + test only; installed-build shot pending | E:/mvr_tmp/gameplay/pound_side_by_side.png (2.1 trace: E:/mvr_tmp/gameplay/orig_pound_*.csv) |
| 50 | Died in a water pit at x001 in an online level: instant game over | b6-gameplay | NOT CHANGED (2.1 does the same): Demo 2.1 decrements to 0 and a death at 0 lives is GameStateSingleStageGameOver, whose menu offers Retry. Ours game-overs one death later (below 0). Offer Anthony: keep 2.1's rule + the Retry (our GAME OVER Continue already restarts the stage with fresh lives) | n/a (decision for Anthony) |
| 51 | "WHY IS THERE BLUE LINE IN THIS AUTUMN NSMBDS": the background stops short of the screen bottom (W1-1 Autumn Hillside, LukePlayz) | b6-tiles2 | coded (bottom row of each layer stretched to the screen bottom); fresh-build shot, installed-build shot pending | E:/mvr_tmp/proof_bgfix/autumn_hillside_before_after.png (top = ship 5b06b586, bottom = fix) |
| 52 | "The loading level screen always is frozen, and the game just crashed" (build 2043) | b6-loadfix | coded (claude/b6-loadfix): the card kept one painted frame for the whole main-thread load (loading::pump() was never called; up to 7 s on a new style) and the stage intro then froze again on the first-frame pictures. Now the load presents frames between steps / files / pictures, pumps Windows messages, draws the start view inside the card; an exception in the set-up (bad_alloc) is a toast, an uncaught one writes crash_log.txt + a message box (was a silent exit). No leak over 20 loads (~170-200 MB). Needs installed proof | E:/mvr_tmp/loadfix/ (frames/, fix20.log, mem csv) |
| 53 | "When the transition happens to the level starting and the level start thing, you can't move, you can't change the character ... I told you about this multiple times" (REPEAT) | b6-inputlock | coded (claude/level-start-input-lock): one gate, LevelViewer::setInputLock (presses dropped, held keys let go, every tick plays with no input) set by AppContext::tick from stageInputGated (any fade / circle, or the intro card) and by the editor play-test's circle. Old gaps: SceneTransition::blocksInput (d3633e9b) only stops fade OUT / circle CLOSE, so Play ticked with the keys under every fade in / circle open (Skip Stage Intro, editor play-test b72e1cd7); the intro card's non-blocking Left / Right hero switch (ecd10e8c) ran during the whole card and its fade in. Needs installed proof | E:/mvr_tmp/input_lock/frames_*.png |
| 54 | "I went in a door into another part of the stage, but it panned to me instead of just going to that room. Make it go instant." + Options toggle | b6-inputlock | coded (claude/level-start-input-lock): every warp already snapped the follow (followCamera(true)) but the drawn view is interpolated from the tick's start (prevCamX_), so the first frame(s) slid across from the old spot (same-stage doors, same-stage pipes, boundary warps, sky vine). followCamera(true) now cuts the drawn view too. Options > Game > PLAY > "Pan camera after warps" (GameConfig PanAfterWarps, default Off = cut; On = the old slide). mvr_door_tests checks door + pipe, both settings. Needs installed proof | E:/mvr_tmp/input_lock/warpcam_*.png |

## Beta 6 queue (not done, in order)

Gameplay-breaking first:
1. #36 SMW goal clear in every style (freeze + restarted music) - in progress, b6-items15
2. #43 Big Mario held shell position - in progress, b6-items15
3. #37 Layering by 2.1 priority bands + #44 Yoshi tongue - on b6-layers16, review, merge, build, shot
4. #33 Galoomba installed-build shot (code already in)
5. #41 Android NSMBWii / NSMBU editor shows the whole sprite sheet
6. #12 Theme picker speed - merge claude/b6-themespeed, build, time it

Visual:
7. #3 NSMBWii Marimba Block, #4 Sign, #5 Poison Mushroom from the real HD sheets
8. Editor 1px seam between Small dock groups (a7300d6b on b6-edges, merge + build)
9. Wonder 3D sky gap in the other worlds / Grassland 3D ground (b6-wonderground, b6-wonderfix)
10. #6 HD Toad (needs a rip path from his game copy)

Nice-to-have / proof owed:
11. Shots owed for done rows with none: #2, #11, #16, #17, #18, #20, #22, #26, #31, #38 (sound), #10 (Mario box)
12. #39 ask Anthony to confirm the 2.1 behaviour (hold adds nothing)
13. #13, #14 wait for Anthony's levels
