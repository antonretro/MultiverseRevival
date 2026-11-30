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

## Sessions in flight (2026-11-30 ~00:30, coordinator = local_9520516f-e4b5-4f0a-857d-19de3183fd79)
Landed today (in the play copy): SM64 polish, Yumetaro fix, A8 pixel shimmer, theme picker lag, msgbox + HUD scale,
B4 gizmos + B8 (half: classic SMB goal rules), D1 UI kit, Hotel Mario #167 (real sprites).
| Session | Job | State |
|---|---|---|
| ui-kit-cpp `local_0cb1b91c-221f-46d5-b431-d1ce09a3d39f` | Options live preview = real game (Anthony: "EWW" at placeholder art), then D16 Phosphor icons (claude/options-live-preview, claude/phosphor-game) | working |
| D2 title `local_46b3f2a7-7ca2-43da-8a25-2c692521edd4` | claude/d2-title, E:\mvr_d2title (Sonnet) | working |
| D3 profile `local_4c81117b-638e-44fa-8b91-a6b584bd7a0c` | claude/d3-profile, E:\mvr_d3profile (Sonnet) | working |
| style-packs `local_efde7f1b-a424-4e9a-8b8c-67bd99ca3b6c` | E9b, waiting on Anthony's "big / small pumpkin" answer | idle |
AntonCut: claude/phosphor-icons in AntonRetro-Editor + anton-ui (not merged, not screenshot-checked: a hook blocks launching AntonCut).
Briefs: side-session-notes/.../brief_*.md; every UI brief follows side-session-notes/.../ui_brief_rules.md
(kit, no placeholder art, D17 3DS + Wii U dual screen, D18 Android phone + tablet, ccache).
**This coordinator can't start sessions while Anthony is on Remote Control**: ask local_d7af378e (Anthony's own
session) to start them from a brief file.
Lessons: check every branch for whole-file CRLF churn before merging (`git diff --shortstat` vs `--ignore-space-at-eol`);
helpers must never switch branches in a shared checkout (use a worktree).
Build speed: ccache 4.14.3 is on (E:\mvr_ccache, 25 GB, base_dir E:\), commit 6aa032c; E: worktrees share hits.
Crash reports (G5): plan = Anthony's server + a crash page, shared with AntonCut (not started).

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
