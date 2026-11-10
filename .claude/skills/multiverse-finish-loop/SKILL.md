---
name: multiverse-finish-loop
description: Repeatable loop that finishes the 54 partial Multiverse Revival objects and then the open roadmap items from docs/FINISH_LIST.md, one batch (about 4 objects) at a time, with cheap models (Haiku lookups, Sonnet code). Use when Anthony says "finish the list", "run the loop", "next batch" or "keep going" on the object backlog.
---

# Finish loop

Load `multiverse-find` (paths, build, test) and `multiverse-add-object` (recipe) first. Truth source: `docs/AUDIT.md`, work list: `docs/FINISH_LIST.md`.

## One iteration
1. **Pick** the first unchecked `- [ ]` line in `docs/FINISH_LIST.md`. Note the clock time.
2. **Lookups (Haiku sub-agent, `model: haiku`).** Brief: "for object ids X,Y,Z read `docs/object_index.md`; if an entry is missing or lacks update / collision / draw
   addresses, constants, sprite frames or sounds, use `multiverse-decomp-lookup` and fix the index entry. Return a short table." Skip if the index is complete.
3. **Code (Sonnet sub-agent, `model: sonnet`).** Brief it with the lookup table, the batch line, the AUDIT evidence (file:line of the stub) and the add-object recipe.
   It must: give the object real behaviour (update, Mario/world interaction such as stomp / hurt / mount, draw), wire it in `LevelViewerBatch*.cpp`,
   add test cases (`tests/batch*_objects_test.cpp`), add new .cpp files to `CMakeLists.txt` only after they exist, and remove the ids from `STUB_BEHAVIOUR` /
   `TILE_PARTIAL` / `FORM_NOT_BUILT` in `site/tools/gen_objects.py`. One code writer in the checkout at a time.
4. **Build + test.** Never use `ship.ps1` while the game runs (it calls `Stop-Process`). First `tasklist | findstr -i MultiverseRevival`.
   - Game NOT running: `powershell -ExecutionPolicy Bypass -File tools\ship.ps1 -Single` (build, tests, play copies, one-file exe).
   - Game running: do NOT close it. Run `build.bat` via `cmd /c "<root>\build.bat"`, run the `build\mvr_*tests.exe` loop (same args as ship.ps1), skip copies and `-Single`,
     and say in the report that the exe copy waits for the game to close.
   - Failure: let Sonnet fix once and repeat step 4. A second failure for the same batch = STOP the loop (see below).
5. **Progress.** `python -I site/tools/gen_objects.py` (regenerates `objects.js`, `ObjectStatus.cpp`, the bottom of `AUDIT.md`), then the `multiverse-progress` skill
   (project.js rows, `node site/tools/progress.js` for the new %).
6. **Commit.** Tick the batch box in `FINISH_LIST.md`. Commit ONLY files this batch touched (never `git add -A`; other sessions share the folder; do not touch the level
   share-code files: `LevelsHub*`, `LevelCode*`, `StageService*`, editor share UI, until local_81d7a142 ships them). Git: `C:\Program Files\Git\cmd\git.exe`,
   message in a file, `commit -F`, trailer `Co-Authored-By: Claude Sonnet 5.5 <noreply@anthropic.com>`.
7. **Report one line:** `B<n> <names> | <minutes> min | overall <x>% | built <a>/ partial <b>`. Then go to the next batch.

## Stop only when
- the list has no unchecked box, or
- a build or test breaks twice on the same batch (report the failing lines, leave the box unticked), or
- the user says stop.

Rules: never force-close the user's running game; no inventing issues; label numbers confirmed / inferred / guess; keep replies short.
Non-object items (R1..R7) use `multiverse-editor-feature` / `multiverse-add-powerup` as fits.
