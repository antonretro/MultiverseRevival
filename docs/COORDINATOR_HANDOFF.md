# Multiverse Revival: coordinator hand-off (2026-11-29, evening)

## 1.0 FREEZE (Anthony, 2026-12-01 ~23:00: "just finish everything that we're doing right now ... making sure that everything from 1.0 is complete, and then post features")
1.0 = original-game parity + must-haves (the 11-30 lock stands; NOT every changelog item). Do NOT start 1.x work before 1.0 is done.
**In 1.0:** (1) everything in flight: ship 61 (Angry Sun, clear conditions, header fonts, character coverage, Custom Blocks: already
fully built), the real-art Toad / Peach fallback fix, the SML fixes; (2) the 7 ability-card moves, carry first (contact-fixes): Carry,
Spin jump, Ground pound, Item box, Air spin, Super jump, Items from shells; (3) PARITY_1_0.md original-game gaps with [C] evidence:
lift riders, lift types 10-14, BackgroundTheme, Yoshi, the enemy-number fixes, Goomba Shoe, sky stages, the ability / character
pickers, Config v2 options, Safe Block, auto-save recovery, Custom Enemy WeaponPosition; (4) the QA archive fixes, the platform builds
(3DS / Wii / Android / Wii U), the polish jobs (crash soak, performance, first launch, save safety, the final full run).
**After 1.0 (1.x):** devlog-only changelog extras with no decomp (NPC voices, shader effects, Halloween costumes, Resource Committer,
theme manager ...), proper per-style Toad / Peach redraws, Adventure Maker, Wonder, SM64, the themes shop, any new idea from now on.
Also post-1.0: Experimental style **Super Paper Mario** (Anthony: "very reasonable", 2D sidescroller): art from his own copy as a
bring-your-own add-on pak like Wonder; flat paper sprites over 3D-ish backgrounds; the flip-to-3D mechanic is out of scope (style only);
lives in the Experimental tab next to Wonder and SM64. Theme-picker slowness (Anthony, ship 60) is a 1.0 BUG: next free slot, local_0f11bf29.
**Done rule:** PARITY_1_0.md has no Missing rows (except agreed Dropped) + every platform build passes.
**HARD LOCK (Anthony, same evening):** "let's lock in everything we have and not add any more things. Everything we have is good to
finish and fix up." Only bug fixes + finishing the list above go into ships. Anything new from any session goes to the 1.x list here.

The old coordinator session reached about 700k tokens of context, so this file holds everything a fresh coordinator needs.

## 1.0 POLISH QUEUE (2026-12-01 ~22:00, from main)
1. Crash hunt (av-hunt via the ship build) + a 30 min hidden soak of random archive levels. 2. Performance: cold start, level load,
editor frame time on a big level, 3DS .pak load. 3. First launch (fresh profile: name / avatar, defaults, pad prompts, no What's new on
first run, tip card). 4. Save safety (tmp + rename + one .bak for profile / config / adventure / records / edited level). 5. Final
full run of every menu with mouse and pad only, PC + 3DS, shots into C:\mvr\shots\final\. Plus the changelog / parity objects (1.0).

## RESTART RESUME LIST 3 (2026-12-01 ~20:30; supersedes the lists below)
Play copy = ship 55 (20:00), feature = fb9c4ef, tag ship-55. Pagefile hit 33 GB -> C: 2 GB -> restart.
**Rules (Anthony):** max 4 active workers + coordinator; ONE build at a time (lock slot B off); write a batch of changes, then one build;
bundle 3-5 green branches per ship; workers don't build when C: is tight: the ship builds their branches in C:\mvr\ship;
push after every step; shots for his phone in C:\mvr\shots\<ship>\ (hidden, --pad-script shot / --intro / --hidden); never run exes from
C:\mvr\ship\build while a ship runs; packaging / staging on E:. Wonder + SM64 = Experimental (post-1.0, own tab in the style picker).
**Ship 56 queue:** lives-title c7c209f (intro uses the style's own heroes, HD), 3ds-beta5 2548078 (PC side: make_release add-on list fix,
stylus Window::toUi), d7-flip 80feecd (dup of fb9c4ef), + whatever of these is green: design-pass-3 (+ Experimental tab, uses
wonder-grassland-b5 styleExperimental()), controller pad-walk fix + prompts, QA archive panorama compare.
**1.0 areas (slots):** platforms (3DS CIA + Azahar retest + release on E: -> Wii -> Android / Wii U), controller, design (design-pass-3 ->
Profile hub follow-ups -> ability cards), bugs (QA -> HD art -> note blocks done). Don't call it 1.0 until all green.

## RESTART RESUME LIST 2 (2026-12-01 ~17:00; supersedes the 15:45 list below)
Play copy = ship 48 (batch 14, 16:13). Feature = 23c320e+ (batch 14 + ship.ps1 compares with origin's tip).
**Ship next, in order** (C:\mvr\ship, reset ObjectStatus.cpp / objects.js, checkout --detach, tools\ship.ps1 -NoBackup):
1. claude/beta5-batch15 bac8ac4 = Profile hub (tabs) + level-check tool; ship 49 failed to LINK, fixed in bac8ac4 (stale Profile::menu()), not yet built.
2. claude/beta5-batch16 7280111 = batch 15 + the Wii port (review OK; Vfs __WII__ branch + mountAddons merged by hand).
**Queued after (pushed):** level-check 2b26bfc (real Crate / Rugby Ball / wings / NSMBU Solid + mvr_standin_test), platform-overlap da0e221 (semi-solid draw order),
addon-pak-2 ee0a7b9 (release-builds rebases on batch16 + Wii case), lives-title cc8d4c5, ability-art 70edaa8, stage-clear 7903394 (WIP),
open-level-file 2c192f3 (WIP), upload-feedback 2c700c3 (WIP), d7-still 6f4e8c7 (WIP), design-pass-3 d262d99 (WIP), profile-hub2 follow-ups, pumpkin-helmet 6f3f314 (WIP).
**Disk / RAM:** the pagefile grew to 27 GB twice (RAM ~2 GB free of 16) and filled C:; build_lock refuses under 5 GB. After the restart: keep -j 2,
no emulators / bakes during the ship. Every worker was told to push WIP and resume by itself after the restart.

## RESTART RESUME LIST (2026-12-01 ~15:45; PC restart to reclaim a 27 GB pagefile; coordinator #3 = local_87a6414c)
Shipped to the play copy: up to ship 46 (batch 12, Stats list). Feature = batch12 + docs + build-lock fixes (9800e89).
**Re-run first:** ship 47 = origin/claude/beta5-batch13 (e76970e): presets-fixes + composer, negro-fix, addon-pak (Wonder own pak),
platform-rel-2 (APK arm64 + PNG), Wonder steps up to pitch-1 re-bake, social_test fix. Was stopped before the restart (not half-copied).
From C:\mvr\ship: reset ObjectStatus.cpp / objects.js, checkout --detach origin/claude/beta5-batch13 (or newer), tools\ship.ps1 -NoBackup.
**Build lock now:** slot B only with 6 GB RAM + 8 GB C: free; cmake --build defaults to 3 jobs (ship) / 2; refuses under 5 GB C: free.
**Queued for batch 14 (pushed, mostly unbuilt):**
| Branch @ hash | Session | State / next |
|---|---|---|
| addon-pak-2 ee0a7b9 | release-builds local_7998163e | unbuilt review fixes (allow-list, O(1) replace, Android BOM, thread check); build + vfs_addon tests + Android / Wii U compile |
| 3ds-beta5 cd97a83 | 3DS local_7b34e8d8 | pad walks 53/53 in Azahar; PC files touched (TitleScreen, MenuScreens.h, AppContext): check at ship. Next CIA + make_release -N3DS + .pak boot |
| wii-port-b5 3a4cebe | Wii local_63cd2a94 | needs mountAddons(base, base) in its __WII__ Vfs branch when merged |
| back-swap d6d2df7 | modals-kit local_91399a3b | unbuilt; Adventure / My Levels to kit::backButton. Next: Stage Clear (F56) redesign in the kit (decomp 7.8: STAGE CLEAR!, CLEAR / BEST TIME / BEST SCORE + yellow NEW!), reuse worktree C:\mvr\back-swap |
| lives-title cc8d4c5 | HUD local_95d744e5 | unbuilt; intro title fits uiW, infinity mark, kit::fitTitle. Next: D4 intro (level backdrop + zigzag, creator, character pick, cartridge row) |
| ability-art 70edaa8 | fix-batch-2 local_2b82a97b | Demo 2.1 AbilityFlag cartridges everywhere (all 14 exist); editor row icons; pause skipped. Owes shots\intro_cartridges.png for Anthony |
| wonder-grassland-b5 5bf7655 | wonder local_0667032f | tools-only steps after 414c9c7 (layers, pitch re-bake); next background colour / camera pass, Wonder Flower object, Elephant Mario (Data\Wonder only) |
| (new) open-level-file | levels-hub local_cfd88f8c | drag-drop / double-click / "Add level file..." -> MyLevels copy + Play / Edit |
| (new) level-check | qa-bughunt local_a9a7a544 | tools\check_levels.ps1 + run on his downloaded levels (read-only) -> notes levelcheck.md |
| profile rebuild | d3 local_4c81117b | Profile tabs Profile / Stats / Items, shared Back, on batch13 |
| design-pass follow-ups | ui-design-system local_da5ba679 | 3DS painter fit + review items (compact Back <= 320, editor theme migrate, coinItem_ reset) |
| D7 editor | d7 local_5ef64680 | Stays still / Home button / Creator, -j 2 |
| platform-art, online-protocol | local_df6b35c6, local_2bb9346a | ask them for their state |
Each session was told to push WIP and reply "branch @ hash + next"; their replies after the restart win over this table.

## STATE 2026-12-01 morning (coordinator #3 = local_87a6414c; read this first)
Anthony (2026-12-01): "complete everything, keep going": a solid 1.0 PC version with everything, all versions ready and high quality,
every screenshot / neoarc-readme feature, all menus modernised with personality. He is away; only real decisions go to him.

**Shipped to his play copy:** ship 36 = 22:41 on 11-30 = 67777ba (Beta 5 batch 1). origin feature = 8d9394d (docs on top).
**Next ship = beta5-batch2** (origin/claude/beta5-batch2 ef27614, built in C:\mvr\fix-b): pad-parity 54fa1a6 (+ on-screen keyboard),
tuner-icon 155c010, thumbs-hires 416d15a, ability-insert 3e10e7c, d7 palette d3a25ec, readme-keys d4e7a20, title-icons-4 c464720.
**Waiting to join a batch:** d13-kit-menus (modals local_91399a3b: rebasing onto batch2 as -2), crouch-walk 7f65b0f (breaks the 2 ramp
checks; contact-fixes to fix), powerup-transform / gallery-shots / pumpkin-helmet (not pushed yet), 3ds-beta5 3e6ac7d, wii-port-b5 7720253.
**Owners now:** 3DS local_7b34e8d8; Wii U + Android local_7998163e; controller local_1300acb8; Wii local_63cd2a94 (PAUSED: needs his
OK for wii-sdl2 + wii-opengx and a portable Dolphin); D3 local_4c81117b (Gallery screenshots-only, Stats entry); contact-fixes
local_27355388 (power-up transformation, then spin jump + item stack); platform-art local_df6b35c6 (pumpkin helmet); ui-design-system
local_da5ba679 (APPROVED design pass: pill buttons, area colours + Mario touches, one shared Back; Bloq optional, ask him).
**Queued (max ~4 workers at once):** theme clone + 30 sub-stages (D7 local_5ef64680), import from older versions (modals), lives screen +
cartridges (HUD local_95d744e5), world maps from his ROMs (Downloads\Anton Retro PicoDS\SD_ROOT, local only), jump buffer / coyote only
if the decomp has it.
**Pending his OK:** wii-sdl2 / Dolphin downloads. Main checkout is behind origin: docs/AUDIT.md (someone's edit) plus the generated
ObjectStatus.cpp / objects.js block a fast-forward; regenerating the generated two is fine, never discard his edits.
**Ship from C:\mvr\ship** (reset game/editor/ObjectStatus.cpp there first: ship.ps1 regenerates it). Batches in C:\mvr\fix-a / fix-b.

## Beta 5 plan (Anthony, locked 2026-11-30; tick as items ship; also on the tracker page: site/data/tracker_status.json "beta5")
**Tonight**
- [x] 1. platform-art (the lift as in the icon): shipped 20:34 (311d87d, ship 34, first from C:\mvr\ship)
- [x] 2. contact-fixes (Star kills, stomp / Goomba death, Bowser immune, music resume): shipped 21:01 (9c84771 + offset fix 5002cb4, ship 35)
- [x] 3. (shipped 22:41, ship 36 = 67777ba, plus My Levels, online-hang fix, stomp-ceiling; feature fast-forwarded) Batch ship: HUD step 2, modals batch 1 (pause) + Open in Editor, title-icons-3 / -4 (Help, Messages, Friends, Mail, Gallery, Shop option-3 rules, jukebox scroll), ability cards, D7 (free items / coins, Home tab), batch-2 (signs, pumpkin), costume width, theme-apply-v3, shimmer-enemies, fall camera, determinism + bots
**Beta 5 next**
- [ ] crouch-walk - [ ] jump feel - [ ] editor sizes (NOTE: Anthony told D7 directly "Keep 3.25 / 3.5 / 4"; confirm before changing) - [ ] palette regroup - [ ] 30 sub-stages - [ ] per-style lives screen with cartridges
- [ ] Anthony plays it - [ ] release builds (PC, Android, 3DS .pak)
**RE-SCOPE 2026-12-01 (Anthony, via main): Beta 6 and Beta 7 are folded into Beta 5.** Beta 5 = the final major beta = everything on the 1.0 list: platforms + controller + design pass + Stats list, preset messages + name filter, Shop menu themes, spin jump, item stack, theme clone, 30 sub-stages, lives screen + cartridges, palette regroup leftovers, crouch-walk, world maps from his ROMs, power-up movement, Home button, Wonder style (wonder-grassland branch now merges in). After Beta 5 comes 1.0; extras (Adventure Maker, custom costumes, more Wonder themes) are 1.x. Keep shipping small batches.
**Wonder art decision 2026-12-01 (Anthony, warned about takedown risk):** Beta 5 builds INCLUDE the Wonder art (PC + platform paks). 1.0+: "bring your own copy" = a separate Wonder add-on .pak generated from the user's dump. release-builds builds the add-on pak mounting (claude/addon-pak: Vfs pak stack, Data\Wonder in its own pak, one switch to drop it). Wonder session adds Elephant Mario; all Wonder data stays under Data\Wonder.
**Formerly Beta 6 (now Beta 5)**
- APPROVED 2026-11-30 ("that's way better, I like that mock-up, we'll do that tomorrow"; mock-ups in side-session notes shots\design_pass; "Bloq" helper optional, ask him). Menu design pass (Anthony: "world class" but "all look the same"): one button-shape rule per role; personality per area (accent colours, Mario motifs, playful motion / sounds, style art behind); ONE shared Back component (same corner, size, font, icon; B / Esc / pad back). ui-design-system session makes 3 mock-ups first, nobody codes before his OK.
- World maps per style from his own ROMs (local only, never in git): Downloads\Anton Retro PicoDS\SD_ROOT: SMB Deluxe GBC (SMB1), SMB3 NES / SMA4 GBA (SMB3), SMW SNES / SMA2 (SMW), SML2 DX GBC (SML2); SMB2 gets our own.
- Also (ex-Beta 6, now Beta 5): crouch-walk (7f65b0f, breaks the 2 ramp checks), jump feel, spin jump, item stack, palette regroup (d3a25ec), sub-stages, lives screen + cartridges, d13 kit menus (158b7ea), default keys (readme), theme clone, import from older versions.

**1.0 after**: Wii U / 3DS / Android layouts and controls, every level beatable (bot), the parity "partial" items.

## Goal
Finish **Multiverse Revival 1.0**: everything in `docs/RELEASE_1_0.md`.
- No more betas. Anthony said "do that whole list".
- Demo 2.1 parity comes first (it is the engine). Then everything else.
- The UI must be world-class: `docs/ui_design_system.md` and `site/mockups/` (approved).

## Standing rules (also in memory)
- **Sessions and budget:** 3-4 working sessions at a time, fresh short sessions, Sonnet for code, Haiku for lookups, Opus
  for design and review.
- **Builds:**
  - Builds go only through `tools/build_lock.ps1`. The mutex is now `Global\MultiverseRevivalBuild2`, because the
    old one was jammed by a stuck shell.
  - **One build per session at a time, `-j 6`, as one background command.** Never dot-source the lock into a
    long-lived shell, and never queue duplicates (14 queued waiters jammed everything on 2026-11-29).
  - The lock no longer waits for AntonCut cargo builds.
- **Where to work:** C: is nearly full, so new worktrees go on E:
  (`git worktree add E:\mvr_<name> -b claude/<name> feature/multiverse-mayhem-animation`).
- **Merging and the play copy:** merge a session branch into `feature/multiverse-mayhem-animation` only when Anthony
  says so (he said yes for style packs). Then `tools/ship.ps1 -NoBackup` refreshes the play copy
  (`Downloads\Multiverse Revival`).
- **GitHub (Anthony, 2026-11-30: "Yes, push it"):** after each merge, check the new commits for assets (no Nintendo /
  neoarc / community-pack art beyond the approved stat cards and Hotel Mario #167, no big binaries:
  `git diff --stat origin/feature/multiverse-mayhem-animation..HEAD` plus a size check), then
  `git push origin feature/multiverse-mayhem-animation`. Last push: 30667b5.
- **Never** force-close Anthony's running MultiverseRevival.exe.
- **Visual rule:** every visible change gets a screenshot check in SMB, SMW and NSMB.
- **Progress:** each landing updates `site/data/tracker_status.json` (the tracker at
  http://127.0.0.1:8093/site/tracker.html, served by `python -m http.server 8093` from the repo root), ticks
  RELEASE_1_0.md, and updates `site/data/project.js` (the multiverse-progress skill). The public AntonRetro site
  needs his OK each time.
- **Assets:** never commit Nintendo, neoarc or community-pack assets. The exceptions are Hotel Mario art (approved to
  ship) and the 5 profile sketch cards (neoarc OK'd).
- **Disk:** no moving or deleting of Anthony's files without a per-item yes. He paused all folder moves ("zip first,
  then we'll talk"). The Pictures zips are done and verified at `E:\09 Backups\`. Protected: PicoDS, YSMenu,
  oddity-rpg, Docs, all Claude / AI chat folders.
- **Defender:** an exclusion for the build folders was blocked for us. Anthony may add it himself.

## Sessions in flight (2026-11-30 ~04:10, coordinator #2 = local_9520516f-e4b5-4f0a-857d-19de3183fd79, handing off)
In the play copy: SM64 polish, Yumetaro, A8 shimmer, theme picker lag, msgbox + HUD scale, B4 + B8 half, D1 UI kit +
restyled Options with a real-game live preview, Hotel Mario #167, D2 title.
Merged but NOT yet in the play copy (refresh waits for Anthony to close both game windows, Downloads + dist):
D3 profile / stats (482ca1d), title icon line fix (9426267). Run `tools\ship.ps1 -NoBackup` when he says go.
ALL sessions below were stopped at ~04:00; restart each only with Anthony's yes ("go on" message).
| Session | Job | State |
|---|---|---|
| ui-kit-cpp `local_0cb1b91c-221f-46d5-b431-d1ce09a3d39f` | D16 Phosphor icons in the kit (E:\mvr_phosphor, claude/phosphor-game, uncommitted WIP); no bottom strip under kit icon buttons | stopped |
| d3-profile `local_4c81117b-638e-44fa-8b91-a6b584bd7a0c` | next: Back arrow direction fix, C1b 10 avatar slots, then the avatar creator redesign (separate commits) | stopped |
| d7-editor `local_5ef64680-949b-4b81-9950-bc76c4d5059f` | D7 / D7b editor rebuild (Opus, E:\mvr_d7editor, claude/d7-editor); waits for "go on" | stopped |
| goomba-sprite-fix `local_ad00bfe3-ff32-4d0a-91bb-6b1d6bd16224` | NSMB Goomba, pipes / ground, split Piranha, layer order, floating fence, overlapping dirt pillars | stopped |
| pixel-shimmer `local_e351d417-e83c-4c62-9b4f-88c9bd90fff4` | camera jumpy when falling; then Big Mario back to per-style ControllableObjectBigHeight (Anthony: "back to original"); then pipe enter / exit states from the decomp | stopped |
| qa-bughunt `local_a9a7a544-f77f-41e1-ba87-c54ee830bdcb` | auto bug-hunt across every level (started by local_d7af378e) | stopped |
| style-packs `local_efde7f1b-a424-4e9a-8b8c-67bd99ca3b6c` | E9b, waiting on Anthony's "big / small pumpkin" answer | idle |
Queued briefs (side-session-notes/.../): brief_b2_style_hud.md (HIGH: every style shows the SMB1 HUD; start when a slot
frees), brief_d1b_main_refactor.md (after B2), D2 follow-up for D17 / D18 layouts. New list items: C1b, D17 (3DS / Wii U
dual screen), D18 (Android), E15 Lua mods, E16 MCP / AI (both after the D7 editor; plug into its undo system), G5 crash
reports (plan: his server + crash page, shared with AntonCut).
AntonCut: claude/phosphor-icons in AntonRetro-Editor + anton-ui (not merged, not screenshot-checked: a hook blocks
launching AntonCut).
Briefs follow side-session-notes/.../ui_brief_rules.md (kit, no placeholder art, D17, D18, ccache, line endings).
**A coordinator started by another session can't start sessions while Anthony is on Remote Control**: ask
local_d7af378e (Anthony's own session) to start them from a brief file.
Builds are off C: (Anthony OK, fbda8bb: build_lock sets TEMP/TMP to E:\mvr_tmp); ship only from E:\mvr_ship.
Clean ship worktree: E:\mvr_ship (detached, recovery\data is a JUNCTION: remove it with `cmd /c rmdir` before
removing the worktree). If the main checkout has someone's half-done edit that breaks the build, `git -C E:\mvr_ship
checkout --detach <tip>` and run tools\ship.ps1 -NoBackup there (it ships when the checkout holds the tip).
Last play copy: 3458296 (2026-11-30 00:15) = everything merged incl. D3, D16, profile Back fix.
Lessons: check every branch for whole-file CRLF churn before merging (`git diff --shortstat` vs `--ignore-space-at-eol`);
helpers must never switch branches in a shared checkout (use a worktree); ship.ps1 prints only "BUILD FAILED", so rerun
`toolsuild_lock.ps1 cmake --build build -j 6` to see the error; game/editor/ObjectStatus.cpp has a stray uncommitted
2-line edit (generated file, harmless) that nobody owns.
Disk: C: breakdown in E:\c_drive_big.txt / E:\c_drive_deep.txt (Documents 188 GB, AppData 170, Program Files 126 + 77);
Anthony was offered: clear C:\tmp (12 GB; NOT the Recycle Bin: it holds his Top 10 Switch AntonCut projects, leave it), old emulators (9 GB), Steam move (48 GB). No answer yet.


Update 2026-11-30 ~01:30: merged + pushed since: C1b avatar slots (f290b9b), B2 per-style HUD (cf64a28; "Per game" stays the
default by Anthony, layouts are ours: Demo 2.1 has one HUD layout), B5 batch 2 + B3 enemies batch 1 (13e0311). Play copy refresh
for 13e0311 is queued from E:\mvr_ship (log E:\mvr_ship_12.log). In flight: HUD follow-up (B9 + tracking, claude/style-hud-decomp),
d3 session: "+" icon for empty avatar slots, then the shared pixel painter (avatar creator + PixelArt editor), D7 editor,
goomba/draw fixes, pixel-shimmer (camera fall, Big Mario per-style heights, pipe states), QA bug-hunt, D13 menus groups A-D
(started by local_d7af378e; group C ready: claude/d13-menus-c, clean, needs Anthony OK). D1b waits until ALL D13 groups merge.

## Next, once these land (in order)
1. Merge each finished branch (ask Anthony), run ship.ps1, tell him what to try.
1b. Right after D2 + D3 merge: D1b main.cpp -> screen classes (brief_d1b_main_refactor.md), before D4-D6.
2. On the UI kit:
   - D2 title (Switch-style row + neoarc top bar);
   - D3 profile / stats;
   - D4 intro, D5 pause, D6 clear (records, comments, rating);
   - D14 dialogue box;
   - D12 Options / Controls / touch editor;
   - D13 every menu.
3. D7 / D7b / D7c: the editor rebuilt from scratch (docking, MM1 toolbar, Minecraft-style inventory, controller,
   custom tools).
4. B-section parity items in order of `docs/demo21_parity.md` (top 40).
5. E-section styles:
   - E12 Minecraft + resource packs (his pack: `Downloads\smb1r_mario_mash-up_resource_pack_v010.zip`; concept image
     in the archive);
   - E13 Gimmick! (Yumetaro default);
   - E14 per-style hero;
   - E11 Wonder (his own dump `E:\08 Archive\Super Mario Bros. Wonder…xci`);
   - E10 SMW redrawn packs;
   - E1 Icicle; the Crate 5 kinds.
6. F: the art (ChatGPT image generation OK'd) and F3 our own default style with a brand-new hero.
7. G: release check, 4 platforms, 1.0.

## Coordinator #3 state at shutdown (2026-11-30 ~05:30)
- Play copy: 05:20, db75c89 (D13 A + C, stage select, D7 editor + C1-C3 follow-ups, layer order + vine fix, D1b split, sharp icons, one paint note).
- Rules added today: docs/QUEUE.md is one-thing-at-a-time; auto-merge (Anthony typed "Yes, auto-merge" in coordinator #3) when build + tests + independent review fixed + SMB/SMW/NSMB shots + clean pre-check; new looks / his files / website still ask. ship.ps1 runs tests with a private TEMP (other worktrees' tests clobbered E:\mvr_tmp). Worktree junctions: unlink only with (Get-Item p).Delete() or C:\Windows\System32\cmd.exe /c rmdir; recovery\data was emptied by D1b cleanup and restored from the play copy.
- Next builds, in order (all planned, all waiting for "go"):
  1. D7 C4a review fixes (local_5ef64680, claude/d7-c4; 10 findings sent), then C4b new looks (shots to Anthony first).
  2. Hitbox (local_e351d417): Show hitboxes toggle, per-style heights (2019), crouch 12x14, exact stand-up rule (13 px), head bump 00562a80, camera. hitbox_findings.md.
  3. Platform art = editor icon, lifts 6003 first (local_ad00bfe3, lift_art_plan.md).
  4. HUD bugs (local_95d744e5, plan_hud_play_bugs.md): CommonEx file-stem world name, clamp, HUD above clouds, Indigo Caves, All-Stars timer, NSMB Wii.
  5. Castle soft-lock + STAGE CLEAR (local_f2d599a1, castle_softlock_plan.md).
  6. Note blocks (local_2b82a97b, noteblock_plan.md): tiles 164-167 / 169-171 passable today; landing bounce is newer-build [I].
  7. Star kills + stomp chains + music resume (local_f2159ccc, contact_plan.md): star 768 ticks [C].
- Landed list for Anthony: side-session-notes/.../landed_while_away.md.

## Rules added 2026-12-01 (coordinator #3)
- **Push every branch after each commit** (Anthony OK): `git push -u origin <branch>` with Git for Windows (`C:\Program Files\Git\cmd\git.exe`, never devkitPro's msys git), so no work lives only on this PC. All 23 local-only claude/* branches were pushed as a backup.
- **Work on C:** (Anthony: "Yes, move to C:"; E: is a slow USB drive). Build temp = C:\mvr_tmp and ccache = C:\mvr_ccache (max 3 GB), both falling back to E: when C: has under 10 GB free. New worktrees: `tools\new_worktree.ps1 <name> <branch>` → C:\mvr\<name> (recovery\data junction + offline configure from C:\mvr\deps). Remove ONLY with `tools\remove_worktree.ps1 <path>` (unlinks junctions, checks recovery\data, no --force).
- Hide SML2Color (Anthony): levels in SML2Color open as the SML2DX pack; then the Data\SML2Color line comes out of his data_folders.txt (folder kept).

## Open pieces that must not be dropped (coordinator #3, 2026-11-30 evening)
**Ship from C:\mvr\ship (Anthony 2026-11-30: EVERYTHING builds on C:; E:\mvr_ship is retired).** One-time configure there with the offline args from tools/new_worktree.ps1, then `git -C C:\mvr\ship checkout --detach <tip>` and `tools\ship.ps1 -NoBackup` (incremental). Warm fix worktrees: C:\mvr\fix-a, C:\mvr\fix-b. Workers: C:\mvr\<name> only (new_worktree.ps1 refuses E:). Batch ships: merge every reviewed green branch, one ship; single ships only for platform-art and contact-fixes. At most 4 workers build at a time: platform-art, contact-fixes, fall camera, D7.
**Ship order (Anthony):** platform-art -> contact-fixes -> fall camera (steppy 32 px fall, every level) -> costume width -> title icons 3 -> theme speed-up -> determinism + bot v2/v3 -> batch-2 (signs, pumpkin) -> HUD step 2 -> effects-batch1 -> the rest.
Rule: a branch with unbuilt or unmerged WIP stays on this list until it ships, and every coordinator checks it at start and after each ship. (Platform art sat unbuilt since the shutdown and was lost from the queue; Anthony was rightly angry.)
- **Platform art (TOP PRIORITY):** origin/claude/platform-art, 4 WIP commits (Lift / Sky Lift deck frames 8-11, deck box y-8..y, Solid 1027 fallback chain); being finished by session local_df6b35c6 ("platform-art"); build priority, ship as soon as it reports.
- Messages + Friends + Mail: claude/title-icons-2 (local_4c81117b), reviewed OK, waiting for the rebase onto Music + tests. Then: the icon row reachable by keyboard / pad, Help (own screen, Options separate), Gallery, Shop: shots to Anthony first.
- Theme speed-up: claude/theme-apply-v3 (local_0f11bf29), waiting for the 3DS fix (song worker off on 3DS).
- Costume width: claude/costume-width (local_e351d417), waiting for the 14 px cap + 1-tile gap test.
- Determinism + castle time bonus: claude/determinism (local_a9a7a544), with beat-bot-v2.
- HUD step 2 + pack-sheet check: claude/style-hud-packfix (local_95d744e5).
- Modals in the kit look: local_91399a3b (brief: side-session notes brief_modals_kit.md).
- D7 block contents in Properties (local_5ef64680); head icons in the Character list.
- Pumpkin helmet draws as a Buzzy shell (palette / placed / worn): queued to platform-art (local_df6b35c6) after platform art, branch claude/pumpkin-helmet, next small batch.
- Jump feel (buffer ~6 ticks + coyote ~5 ticks, "Classic controls" toggle off): contact-fixes session local_27355388 after its push, branch claude/jump-feel, batch after the fall camera.
- "Edit" button on every level (Levels hub details, Adventure / Select World, pause; official levels open a MyLevels copy): modals-kit local_91399a3b, branch claude/open-in-editor, after modals batch 1.
- Ability cards: claude/ability-cards becbbff (B5), unbuilt, big: its own batch after the first one. shimmer-enemies 4c761c5 (pixel-shimmer): batch after the fall camera.
- 1.0 must: spin jump / airspin (S, decomp state 0x1b) and the item stack (A releases a stored item): contact-fixes local_27355388 after crouch-walk (RELEASE_1_0 B3b).
- **claude/batch-2** (next small batch, after platform art + contact fixes): bf492d7 signs never flip (unbuilt); add the pumpkin helmet fix when it comes.
- Challenge level by AntonRetro for online tests (coordinator subagent).

### Every unmerged origin/claude/* branch (audit 2026-11-30 ~19:40; re-run: git branch -r --no-merged feature/multiverse-mayhem-animation)
| Branch | Owner | What | Built | Wanted |
|---|---|---|---|---|
| platform-art | platform-art local_df6b35c6 | lift deck art = icon, deck box, Solid never invisible | no (WIP) | YES, top priority |
| contact-fixes | contact-fixes local_27355388 | Star kills + combo, stomp chain, music resume, shell wall bump | no | YES, right after platform art |
| title-icons-2 | d3-profile local_4c81117b | Messages / Friends (+ Mail) screens | yes | YES (reviewed OK, rebase pending) |
| theme-apply-v3 | theme-picker-lag local_0f11bf29 | theme switch speed-up | yes | YES (3DS fix pending) |
| costume-width | pixel-shimmer local_e351d417 | costume box width + alignment | yes | YES (14 px cap pending) |
| style-hud-packfix | per-style HUD local_95d744e5 | pack Hud.sprite layout check | yes | YES, with HUD step 2 |
| style-hud-decomp | per-style HUD local_95d744e5 | step 2 draft: one text treatment, no double outline, edge clamp | no | YES, as HUD step 2 (to be rebuilt on packfix) |
| beat-bot-v2 | qa-bughunt local_a9a7a544 | bot v2 (vines, pipes, pit jumps) | yes | YES, with the determinism fix |
| beat-check | qa-bughunt local_a9a7a544 | bot v1 + death-cause log | yes | check: likely folded into bot v2 |
| qa-bughunt | qa-bughunt local_a9a7a544 | mvr_qa_hunt detectors + qa.html | ? | YES (QA tool), owner to confirm |
| effects-batch1 | B5 local_2b82a97b | Dust / Twinkle / Hit / FireBoom, Message Block hop + delay, costume fly-off | no? | YES (1.0 B5) |
| msgbox-pager | msgbox-hud-fix local_851aee5c | smaller message box, top, pages, typewriter | no | YES, shots to Anthony first |
| fall-camera-rebased | pixel-shimmer local_e351d417 | steady fall camera + probe | no | YES after costume width (fall-camera, pixel-shimmer-cam = older copies) |
| changelog-features | changelog track (no live session) | Angry Sun, locked stage padlock, Crate kinds, NPC LookAt options... | no | **1.0** (Anthony ruled ALL changelog items 1.0, QUEUE.md 2d; 2026-12-01 again: "everything from the changelog"; the full list: docs/PARITY_1_0.md; worker: contact-fixes, ~4 objects per ship, Angry Sun 3061 first) |
| peaceful-tesla-ea12b6 | B5 local_2b82a97b (after effects-batch1) | ability cards WIP (Beta 5) | no | YES (1.0 list 340a809) |
| d13-menus-b / d13-menus-d | modals-kit local_91399a3b (after pause + confirm) | Levels hub / Adventure saves / world map in the kit | no | CHECK: Levels hub was redone since; Adventure saves + world map in the kit may still be missing |
| multiplayer-7e7f93 | multiplayer local_35de26ed | local co-op + online lobbies / rollback | ? | after 1.0 (not in the 1.0 IDs) |
| android-debug-apk | release-builds local_7998163e | debug APK build options | ? | check with release builds (Android is a 1.0 platform) |
| style-packs-ec250e | style-packs local_efde7f1b | server pack validator (paused, E9b after 1.0) + theme sweep sample fix | no | after 1.0; 510f94b sample fix could go in a batch |
| avatar-creator | (none) | painter preview test exe only | ? | low: test tool only |
| pixel-shimmer-crlf-old | - | old CRLF copy of A8 | - | no: merged as a520bcb |
| hitbox-toggle, style-hud-step1, d7-editor-2 | - | merged under other names | - | no: done (delete only on Anthony's OK) |
| theme-apply-final / -rebased / -speed | - | older copies of theme-apply-v3 | - | no: superseded |
| pensive-payne / silly-cerf / upbeat-lamport | - | Oct research notes (UI art catalogue, patcher, 2019 boot trace) | - | no merge; reference only |
