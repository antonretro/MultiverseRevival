---
name: multiverse-mayhem-qa
description: Check and fix Multiverse Mayhem videos — run the glitch checker, review contact sheets, and turn every problem Anthony spots ("he floats", "covered", "goes through", "too high", "wrong sound", "faces wrong way") into a fix PLUS a permanent guard (checker rule or framework rule) and an Issues-log row. Use whenever he reports something wrong in an episode or Short, or before any render/upload.
---

# Multiverse Mayhem QA

The goal is that a glitch can never come back: every reported problem gets (1) a fix, (2) a guard, (3) a log entry.

## Check
- Glitch checker (also runs before every render; report in `out/<name>_glitches.txt`):
  `python -I -c "import sys; sys.path[:0]=['episodes','shorts','.']; import NAME as E, mvanim.check as C; ep=E.build(); ep=ep[0] if isinstance(ep,tuple) else ep; C.report(ep)"`
  (from `tools/animation`; episodes take `build(False)` / `build(True)` for main / Short).
  Kinds: overlap, bubble, caption, scenery, wrong_way, rotated, hud, caption_edge, bubble_scenery, hud_covers,
  unreachable_pickup. Must be **0**. Mark real contact with `ep.allow_overlap(t0, t1)` / `ep.allow(t0, t1, kinds...)`.
- Contact sheets: `contact` mode, then LOOK at them (facing, framing, anything covered, anything weird).
- Voices: `[(t, who.name, ep.on_camera(who, t)) for t, who, p, v in ep.speech]` — nobody heard off camera.
- Measure, don't guess: e.g. compare `luigi.bounds(t, tight=True)[3]` with `mario.bounds(t, tight=True)[1]` at each stomp.

## When Anthony reports a problem
1. Reproduce it in a frame (`ep.frame(t)` crop) and find the cause.
2. Fix it in the script.
3. **Guard it:** if a machine could have caught it, add a check kind to `mvanim/check.py` (prove it flags the old version,
   then passes the fixed one). If it's a framework issue, fix it in `mvanim/` so every video benefits.
4. Add a row to the **Issues log** in `tools/animation/README.md` (issue / cause / guard) and, if it's a new rule, a line in
   **Production rules**. Mirror important rules into memory.
5. Re-check every episode and Short; re-render only what changed; commit.

## Safety
Render only with 2-3 GB free on C: (full disk also breaks memory). Never edit the kit while a background render runs.
Copy to the Videos folder only after a successful render. Edit Python with the Edit tool, not heredocs.
