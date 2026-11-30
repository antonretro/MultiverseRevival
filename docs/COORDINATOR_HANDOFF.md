# Multiverse Revival: coordinator hand-off (2026-11-29, evening)

The old coordinator session reached about 700k tokens of context, so this file holds everything a fresh coordinator needs.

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

## Sessions in flight (2026-11-29 ~20:00)
| Session | Job | State |
|---|---|---|
| ui-kit-cpp `local_0cb1b91c-221f-46d5-b431-d1ce09a3d39f` | D1 UI kit + Anim engine + restyled Options (E:\mvr_uikit, claude/ui-kit) | building |
| pixel-shimmer `local_e351d417-e83c-4c62-9b4f-88c9bd90fff4` | A8 (claude/pixel-shimmer, 1 commit) | final probe + tests |
| msgbox-hud-fix `local_851aee5c-6f18-4ce1-ac68-5f3ad39f1c7f` | message box above sprites + HUD scale (claude/msgbox-hud) | building |
| endings-gizmos `local_b3a302fe-69a2-4d4f-b0bf-779c273870bd` | B8 endings + B4 gizmos (claude/endings-gizmos) | building |
| theme-picker-lag `local_0f11bf29-9a60-424c-858f-4d73f70307de` | async / cached previews (claude/theme-picker-lag) | building |
| sm64-polish `local_eddcde30-5fdc-4231-90d9-e76aa1a14ed3` | SM64 engine fixes; the art / SFX part is already in the play copy (claude/sm64-polish) | building |
| yumetaro `local_8b6008a6-053f-4e2c-94b4-61839de349ac` | costume #166 frame fixes (claude/yumetaro-fix) | building |
| hotel-mario `local_c2affbe6-2dfc-4c97-96d7-3e4def5300e3` | Hotel Mario character: run the compiled sprite routines via the decomp port, ship it in data/ours (no ROM) | working |
| style-packs `local_efde7f1b-a424-4e9a-8b8c-67bd99ca3b6c` | E9b community packs online (server + gallery client), local server only | queued |
| disk-cleanup `local_1849223f-f27b-4c42-bd1f-c9a101cf78b4` | measuring; moves on hold | idle |

## Next, once these land (in order)
1. Merge each finished branch (ask Anthony), run ship.ps1, tell him what to try.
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
