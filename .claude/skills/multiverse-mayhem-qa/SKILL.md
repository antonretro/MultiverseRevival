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
  Kinds: overlap, bubble, caption, scenery (any block contact), wrong_way, rotated, hud, caption_edge, bubble_scenery,
  hud_covers, unreachable_pickup, pose (jump pose on the ground / walking in air), floating, style_sprite (style
  has no sprite for a visible character), slow_walk, offscreen_event, bump_contact, speaker_offscreen, looks_away, stomp_contact (the stomp sound needs feet on a head), talks_away, voice_too_long, camera_jump, too_close, throw_facing, ride_contact, edge_lurk, flicker, bubble_overlap,
  lying_turn. bump_contact also flags any HitBlock sound without a checked block hit.
  Framework guarantees: jumps never enter solids, hops land back in their pose, characters auto-turn to the action. Must be **0**. Mark real contact with `ep.allow_overlap(t0, t1)` / `ep.allow(t0, t1, kinds...)`.
- Contact sheets: `contact` mode, then LOOK at them (facing, framing, anything covered, anything weird).
- Voices: `[(t, who.name, ep.on_camera(who, t)) for t, who, p, v in ep.speech]` — nobody heard off camera.
- Measure, don't guess: e.g. compare `luigi.bounds(t, tight=True)[3]` with `mario.bounds(t, tight=True)[1]` at each stomp.

## Check every video at once
`python -I tools/animation/check_all.py` (add new videos to its VIDEOS list); all must
be 0 (TOTAL: 0) before any render. After a framework change, re-check ALL videos (and re-render the ones that changed).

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

## Framing rules (Anthony) - what the shot is
- **The subject is in the shot.** Whoever is doing something (hitting, getting hit, talking, reacting) is fully on
  screen, well inside the frame - not at the edge. Two characters interacting = `ep.focus(t, [a, b])` on THEM; back to
  the group (`ep.focus` again) for the reactions.
- **In or out, never half.** Nobody stands still half cut by the frame edge (`edge_lurk`). Off-camera characters wait
  far off screen and **walk in** on camera toward who they're meeting, facing them - they never pop in at the edge or
  stand there facing away. The auto-framing pass nudges camera holds up to 24 px, never pushing a speaker out.
- **No flicker / camera jumps.** A character never pops out of view and back in (`flicker`); every smooth camera move
  starts where the camera really is. A camera `follow` overrides `cam_move` x - end the follow before a pull-back.
- **Conversations face across.** Group talk: everyone faces the other group; teammates never turn to their own
  side's speaker (auto from spacing, or `ep.conversation(t0, t1, side_a, side_b)`).
- **One bubble at a time** (`bubble_overlap`): `emote` waits until the previous line has been said, then closes it.
  Group reactions = one character reacts. No two voices at once (that sounded "doubled"); never play a voice by hand
  on top of a bubble that already speaks (Ep 1's Wario "huh" played twice).- **Lying down = lying still.** Someone in Oof / Dead / Lie never turns round (`lying_turn`).
- **Feet on the ground.** No gaps under feet, also for scaled characters and in the Shorts (one scale for sprites
  and ground); fallen pieces lie on the floor.

## Story sense (not machine-checkable - look for it)
No narration captions (characters say it, or the picture shows it); motives come from the characters; every scene
answers "why is this happening?"; the camera frames who's interacting (`ep.focus`).
