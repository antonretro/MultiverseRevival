# Cleanup report (2026-11-30)

Base for "merged": `feature/multiverse-mayhem-animation` (c976e30). Rule: when in doubt, keep it.
Not touched by design: sessions that were working, the coordinator, the main session, everything named in `docs/QUEUE.md`, `E:\mvr_ship`, `E:\mvr_ot*`.

## Safe (removed / archived)

Worktrees removed (3): branch merged (or detached at a merged commit), clean, no unique commits, session idle. The only untracked entry was the `recovery\data` junction, which was unlinked (real `recovery\data` on C: confirmed intact each time).

| Worktree | Branch | Notes |
|---|---|---|
| E:\mvr_d13menus-a | claude/d13-menus-a2 | merged; group A finished |
| E:\mvr_d13menus-c | claude/d13-menus-c | merged |
| E:\mvr_d2title | claude/d2-title | merged; session D2 archived |

Sessions archived (3, idle, work merged): D2 new title screen, B5 changelog gap list, D1 UI kit + animation engine.

Local branches deleted with `git branch -d` (all fully merged, no worktree): see "Result" at the bottom.

## Keep, unfinished

| Where | Branch | What is there |
|---|---|---|
| .claude\worktrees\android-debug-apk | claude/android-debug-apk | 1 unmerged commit (Android debug APK), last 2026-11-20 |
| .claude\worktrees\multiplayer-7e7f93 | claude/multiplayer-7e7f93 | 4 unmerged commits (multiplayer) |
| .claude\worktrees\peaceful-tesla-ea12b6 | claude/peaceful-tesla-ea12b6 | 1 unmerged commit |
| .claude\worktrees\style-packs-ec250e | claude/style-packs-ec250e | 2 unmerged commits + 1 untracked file |
| .claude\worktrees\nervous-visvesvaraya-5a3ada | same name | 13 modified files + 2 untracked (branch at merged commit) |
| .claude\worktrees\sad-kepler-866c98 | claude/per-style-hud | 11 modified + 4 untracked (per-style HUD) |
| E:\mvr_3ds_wt | detached 7a208f2 | 7 modified files |
| E:\mvr_hb2_wt | detached bab8702 | 6 modified + 1 untracked (hitbox) |
| E:\mvr_hitbox_wt | detached 5c8184f | 10 modified (hitbox) |
| E:\mvr_music_wt | detached c542f33 | 8 modified + 22 untracked (music library) |
| E:\mvr_t725_wt | detached ed074cc | 4 modified + 2 untracked |
| E:\mvr_press_wt | detached f8f040a | uncommitted `app/PressScript.h` (new) + `app/main.cpp` edits (press screenshots) |
| E:\mvr_mp_base | detached f8f040a | 1 modified + 1 untracked |
| E:\mvr_endings | claude/endings-gizmos | 1 modified file (branch merged) |
| E:\mvr_msgbox | claude/msgbox-hud | 1 modified file (branch merged) |
| E:\mvr_sm64polish | claude/sm64-polish | 1 modified file (branch merged) |
| E:\mvr_themelag | claude/theme-picker-lag | 1 modified + 1 untracked (branch merged) |
| E:\mvr_stylehud, E:\mvr_hud_before, E:\mvr_ship | style-hud-decomp / detached | uncommitted edits; also queue/ship, left alone |
| E:\mvr_shimmer | claude/pixel-shimmer-cam | 4 modified + 1 untracked; session pixel-shimmer is working |
| E:\mvr_d7editor | claude/d7-editor | 1 unmerged commit + 6 modified; queue item |
| E:\mvr_d13menus-b / -d | claude/d13-menus-b / -d | 1 unmerged commit each; queue items |
| E:\mvr_goomba | claude/layer-order | 1 unmerged commit; queue item |
| E:\mvr_qa_wt | claude/qa-bughunt | 1 unmerged commit; queue item |
| E:\mvr_d3profile | claude/avatar-creator | 1 unmerged commit + 2 untracked; protected |
| E:\mvr_b3_1, E:\mvr_b5b2 | b3-enemies-1, b5-batch2 | merged and clean but protected by coordinator |

Branches with unmerged commits and no worktree (kept): `claude/pensive-payne-b18c10` (1), `claude/silly-cerf-4103af` (1), `claude/upbeat-lamport-01c4dd` (2), `claude/pixel-shimmer-crlf-old` (2), `feature/sm64-style` (6, 2026-11-10).

## Unsure

| Item | Why |
|---|---|
| E:\mvr_d13menus (claude/d13-menus) | Broken leftover worktree per coordinator; branch merged. Not removed. |
| E:\mvr_b4_wt (detached 7a208f2) | Clean, but has a real (not junction) ignored `recovery\data` folder; not checked for unique data. |
| E:\mvr_release_wt (detached 7a208f2) | 1 untracked file, not inspected |
| E:\mvr_sm64_wt (detached a700ff3) | 10 untracked files, not inspected |
| E:\mvr_smooth_wt (detached 2f385ac) | 1 untracked file |
| E:\mvr_yume (claude/yumetaro-fix) | 3 untracked files |
| .claude\worktrees\goofy-fermi-31eaf1 (claude/sml1-sprites) | 1 untracked file |
| E:\mvr_sml1_wt, E:\mvr_3ds_rel, E:\mvr_changelog_gaps, E:\mvr_phosphor, E:\mvr_preview, E:\mvr_uikit | Would be Safe (merged, clean), but `git worktree remove` refused: "does not point back to .git/worktrees/..." (the worktree's `.git` file and the admin dir disagree, probably moved or repaired by another session). Not forced. Folders still on E:. (The `recovery\data` junction in mvr_sml1_wt was already unlinked; recreate it if you use that folder.) Sessions D1 ui-kit / B5 changelog were archived anyway: their branches are merged. |
| Idle sessions with no clear branch: gameflow-audit, hotel-mario-playable-cha, disk-cleanup, and the ~50 older idle/failed sessions not tied to a worktree | Not archived; need a decision. |
| Many `E:\mvr_*` non-worktree folders (build dirs, shots, sweeps, `mvr_ot*`, `mvr_worktree_backups`) | Not repo worktrees; not touched. |

Remote branches: none besides `origin/main` and `origin/feature/multiverse-mayhem-animation`; nothing deleted.

## Result

- Worktrees removed: 3 (d13menus-a, d13menus-c, d2title). Failed validation, kept: 6 (listed in Unsure).
- Sessions archived: 3.
- Local branches deleted (`-d`, 13): avatar-slot-icons, c1b-avatars, d13-menus-a, d13-menus-a2, d13-menus-c, eager-visvesvaraya-d1914d, funny-hertz-355abf, goofy-fermi-31eaf1, lucid-proskuriakova-75833b, practical-sammet-1f430e, sad-hawking-2ee1a1, profile-back, sml2-color. Remote branches untouched.
- Free space: C: 8.64 -> 8.72 GB (no real change), E: 249.14 -> 251.01 GB (about +1.9 GB).
- `recovery\data` on C: confirmed intact after every junction unlink.
