---
name: multiverse-index
description: Build or refresh docs/object_index.md (decomp class / handler, addresses, constants, sprites, sounds, linked ids for every object, plus a Systems section) with a cheap Haiku session, once, before feature work. Use before any batch of objects or systems when the index is missing, stale or lacks an entry, or when Anthony says "index", "look it all up first" or "make it faster".
---

# Index first, build second

Searching the decomp (hundreds of thousands of unnamed FUN_ lines) cost about 30 minutes per object batch. Doing the
lookup ONCE on a cheap model and writing it to one file made the later batches about 2-3x faster. Anthony asked for this
to be the default.

## When
- Before starting object, power-up, gizmo or system work, if `docs/object_index.md` lacks the ids or the system.
- After new data appears (a new build or decomp): refresh only the new ids.

## How (one Haiku session, read only)
Start it with `start_session`: model `claude-haiku-5-5`, `use_worktree: false`. It only edits docs/object_index.md, so it
can share the checkout. Give it this recipe, run in passes and committed every 15-25 entries:
1. **List:** run `python -I site/tools/gen_objects.py`, then take the todo / partial items from site/data/objects.js, ordered by levels count.
2. **Class:** use the factory switch tables (see multiverse-add-object step 2), in MarioDemo21 first, then Mario78, then Mario2019.
3. **Inline handlers:** for ids with no class, grep the id as a number (decimal and hex) in the event, tile, item and map-object switch statements, plus MapEditor and the level loader.
4. **Per entry, at most ~15 lines:**
   - type id, name, levels count;
   - class or handler, with file and addresses for update, draw and collision;
   - constants [C], via `recovery/tools/read_consts.py`;
   - sprite sheet and frame names, sound names;
   - linked ids;
   - evidence label: [C] confirmed, [I] inferred, or not found / not in any build.
5. **Systems section:** the same format for player hitbox / size, wall jump, liquids, warps / doors / keys, auto-scroll, characters, power-up forms and vehicles.

## Rules
- Read only. Never run an original exe, and never contact a server.
- Commit only docs/object_index.md: Git for Windows, message in a file with `-F`, trailer `Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>`.
- A batch that finds an entry wrong fixes the index in the same commit.

## Models
- Haiku: lookup and indexing.
- Sonnet: writing object code.
- Opus: planning and checking only.
