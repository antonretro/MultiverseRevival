---
name: multiverse-mayhem-short
description: Write and render an ORIGINAL Multiverse Mayhem YouTube Short (vertical 9:16, 10-20 s, standalone mini-episode) with the mvanim kit. Use when Anthony asks for a Short, "a new short", "make a short about X", wants to change one of shorts/s0N_*.py, or needs Shorts for the release schedule.
---

# Multiverse Mayhem Shorts

Read first: `tools/animation/README.md` (API + **Production rules** + **Issues log**) and `tools/animation/SERIES.md`.
Existing Shorts: `tools/animation/shorts/s01_coin_bigger.py` ... `s05_roblox_obby.py`. Copy the closest one as a template.

## Recipe
1. **Idea:** one clear, standalone gimmick with a payoff in a title-banner hook ("EVERY COIN MAKES / MARIO BIGGER").
   Never a cut-down of a main episode. Two layers of humour, family-friendly, show don't tell.
   **Complete in itself:** a Short never ends on "to be continued" or needs another video - it has its own payoff.
1b. **Ask Anthony how it ends (every new Short, before writing it):** "Should this one LOOP (the last frame flows
   straight back into the first, so it repeats like a GIF on YouTube) or end differently from how it started?"
   Say whether his story allows a loop and suggest how (e.g. it ends with Mario walking off-screen right while the
   opening has him walking in from the left, same pose/spot/music). If the story doesn't suit a loop, a normal
   ending is fine - but always offer it.
   Loop build: last frame = first frame (same camera, positions, poses, HUD/counter state, music bar); no fade, end
   card or held last frame; voice lines finish before the end; check the seam by comparing `ep.frame(0)` with
   `ep.frame(ep.length - 1/30)`.
2. **Base:** `from common import make, run, world, X` — `make(title, [line1, line2], level, theme, hud_label=..., cx=..., z=...)`
   gives a 1080x1920 episode with the banner; `run(build(), 's0N_name', sys.argv)` gives `contact | check | render`.
3. **Open mid-action:** every character starts off-screen and walks/runs in at frame one. Nobody idles in frame.
4. **Contact is real:** aim jumps/stomps/pickups at the target's real sprite (`actor.bounds(t, tight=True)`), hold a beat on
   contact, give characters room before they act, use the sheet's `GroundPound` for stomps, coins at a height the character
   can touch (Small Mario is 16 px).
5. **Check:** `python -I shorts/s0N_name.py contact` (look at `out/shorts/*_contact.png`) and `check` -> must be 0.
6. **Render:** `python -I shorts/s0N_name.py render` with 2-3 GB free on C:. Move the mp4 into
   `C:\Users\Anthony\Videos\Multiverse Mayhem\Shorts\Short N (Day Mon DD) - Title.mp4` ONLY if the render exited OK.
7. Commit the script (never `out/`).

## Camera patterns
- **Two characters moving apart (races, chases):** a camera that frames BOTH every 0.1 s - centre between them, zoom
  out as they spread (`want(t)` + chained `cam_move` in `s06_mario_vs_luigi.py`). Never chain `cam_move` after
  `ep.follow` (cam_move starts from the raw camera, so the shot jumps).
- **Punchlines:** cut close (z 1.6-1.8) on the one who gets the joke.

## Pitfalls already hit (see the Issues log)
Luigi floating above the target, coins out of reach, characters behind the counter/banner, off-screen voices, idle openings,
narrating captions, cliff edges where characters enter, off-by-one counters.
