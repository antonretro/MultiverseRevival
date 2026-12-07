---
name: multiverse-mayhem-episode
description: Make a "Multiverse Mayhem" YouTube animation episode (16:9 main video + 9:16 Short + thumbnail) from Mario Multiverse's own sprites, sounds, music and 28 game styles, with the reusable mvanim kit in tools/animation. Use when Anthony wants a new episode, a Mario animation, a Short, a clickbait/Level-UP-style video, or to change, re-render or extend an existing episode.
---

# Multiverse Mayhem episodes

**Related skills:** `multiverse-mayhem-short` (Shorts), `multiverse-mayhem-qa` (checking + fixing reported problems),
`multiverse-mayhem-character` (3D-modelled characters), `multiverse-mayhem-sound` (voices, sound packs, music),
`multiverse-mayhem-release` (thumbnails, channel art, upload folder, schedule). All rules + the issues log live in
`tools/animation/README.md`.

Channel: **Multiverse Mayhem** (its own new channel, not AntonCraft: Nintendo strikes must not risk his main channel).
Kit: `tools/animation/` (read its README first, it has the full API).
Episodes: `tools/animation/episodes/epNN_<slug>.py`. Renders go to `tools/animation/out/` (git-ignored: they contain Nintendo art).

**Read `tools/animation/SERIES.md` first**: the series bible (Animator-vs-Animation style ongoing story, cast, arc, episode ideas).

**Standalone rule (Anthony):** every episode must make sense to someone who never saw another one. No lore, no
"previously", no recurring names in titles/set-ups ("a GOOMBA", not "Gary"); show causes on screen.

## Episodes so far
| # | File | Title | Ends on |
|---|---|---|---|
| 1 | `ep01_every_jump.py` | Every Time Mario JUMPS, the GAME Changes! | Gary eats the mushroom -> TBC |
| 2 | `ep02_gary_jumps.py` | Every Time a GOOMBA Jumps, Mario Gets WEIRDER! | The Goomba and Mario swap bodies -> TBC |
| 3 | `ep03_noob.py` | A Roblox NOOB Fell Into Mario's World! (SMW style) | A portal pulls Mario into Roblox -> TBC |
Cast: Mario, Luigi (always loses, gets the "EZ" wins), Toad (dies first, has a 1-UP), a Goomba, the Roblox Noob.

## Recipe
0. **Continuity check (Anthony):** before writing, read `tools/animation/SERIES.md` -> *Canon* (fixed facts, who knows what, open threads). After the episode is
   done, append every new fact (with the episode number) and check that none contradicts an existing one; update the arrivals table and open threads. Lore only
   appears as background clues (the Rift swirl, stamped boxes, the silhouette): the episode must stay fully standalone.
1. **Pitch**: a clickbait rule ("Every time Mario X, Y happens") that uses something only Multiverse has (28 styles, Weird/Giant
   forms, Toad/Luigi variants). 3 running gags; end with a "next time" hook. Write the beats with rough times in the episode docstring.
2. **Copy the last episode** as the template (`ep02_gary_jumps.py` is the newest): `make_level()`, `build(portrait)` returning `(ep, markers)`,
   `short_segments(M)`, `short_banner`, `thumbnail`. Keep markers (`M['name'] = t`) at every beat so the Short can be cut from them.
3. **Write scenes with chained times**: `t = mario.walk(t, 300)`, `t = mario.jump(t, h=40)`, `ep.switch(t, 'SMW')`,
   `ep.emote(luigi, t, t+1, '?!')`, `ep.caption(t, t+2, 'TEXT', 'top', color=X.YELLOW)`, `ep.zoom_on(t, 0, actor, z=2, hold=1)`.
   Tell the story with **sound**: hard music cuts on every switch, game SFX on every joke (NotCorrect = fail buzzer,
   PowerUpWeird, PowerDown, Pressed + Combo1-7, ClapLong, 1UP, Pause, CutScene). Silence (`ep.music_stop`) before a punchline.
4. **Check cheaply before rendering**: `python -I episodes/epNN.py contact` and `contact_short`, then look at the PNGs in `out/`.
   Then run the **glitch checker** (`mvanim/check.py`, also runs automatically before every render and writes
   `out/<name>_glitches.txt`) and get it to 0. It finds: characters inside each other, bubbles/captions covering
   someone, bubbles over blocks or for someone off screen, bodies inside scenery, moonwalking, leftover rotation,
   captions on the HUD or off the edge:
   `python -I -c "import sys; sys.path[:0]=['episodes','.']; import epNN_x as E, mvanim.check as C; C.report(E.build(False)[0])"`
   It finds characters standing inside each other, bubbles over someone else, captions over characters. Fix by spacing
   people out / moving the caption; mark real contact (stomp, carry, bump) with `ep.allow_overlap(t0, t1)`.
5. **Render**: `main`, `short`, `thumb` (run in the background, ~2-4 min each). Spot-check a few frames and listen to one cut.
6. Commit only `tools/animation/**` code and this skill. Never commit `out/` or any original asset.

## Anthony's rules for every video (he asked for these to carry over)
- Standalone episodes, no lore (see above).
- **Nothing important is covered**: no character hidden by another character, a bubble, a caption or the HUD unless the
  joke needs it. The coverage check must say 0.
- **Nobody walks through scenery** or lands inside someone. Leave ledges from the edge while rising; hop over people.
- **Reaction bubbles are pixel art** at the game's resolution in the game's own font (`ep.emote` default), so they zoom
  and scale with the scene. Captions/HUD stay smooth UI text.
- **Thumbnails: ONE text only** (the big title). Build them from `ep.frame(t, clean=True)` (no HUD counter, captions,
  bubbles or cards), no second "?!" label, no split images with leftover UI. The title must not cover a face: frame the
  shot (cam_set with a lower zoom) so the main character sits fully below it.
- **Show, don't tell:** a caption must add what the picture can't (a punchline, an invisible twist like "IT WAS POISON",
  context). Never narrate what's visible ("LUIGI: +1 COIN", "GIANT MARIO", "*T-POSES*" were all cut).
- **No voice from off-screen characters:** bubble voices only play while the speaker is on camera (checked at mix
  time). For a deliberate surprise shout before someone bursts in, use `ep.emote(..., offscreen=True)`.
- **Shorts start mid-action:** characters walk/run in from off-screen at frame one; nobody idles in frame first.
- **Shorts are original mini-episodes** (same cast and gimmicks, different gags, under ~50 s), not cut-downs of the main
  video, so a Short viewer finds new things on the channel. A teaser Short that stops at the twist is the exception.
- Pace: 1 main episode a week + 3-4 original Shorts.
- Characters face where they should (set `face()` after anything that turns them; check facing in the contact sheet).
- Crossover characters (the noob) **can use power-ups**, in their own way (Mega / Fire / Star Noob).
- Use real sounds where they matter (he wants the Roblox oof): he drops them in `art/sfx/`; never download them yourself.

## Look and feel (Anthony's taste: it must look polished, never cheap)
- Branding is shared in `mvanim/cards.py`; change it there, never per episode. `logo_sting` = six game-style stripes, each a mini
  scene with that style's Mario + Goomba, a ? block bonk and the MULTIVERSE / MAYHEM wordmark on a soft band, crossfading in.
  `end_card` = YouTube-style end screen over the blurred last scene: WATCH NEXT box (left, shows another episode's thumbnail) and a
  channel-logo SUBSCRIBE circle (right), placed where YouTube's clickable end-screen elements go. `to_be_continued` = sepia freeze.
- Rejected as "ugly": black backgrounds with spinning ray bursts, plain Impact text slammed on black, tiny mismatched sprites. No ray bursts.
- Character comedy needs the camera close: `Z = 1.8` default zoom for ep02-style episodes (ep01 used 1.0 for wide style tours).
- Flashes on repeated events stay subtle (`strength=0.2`); full white flashes only for big moments.
- Physical jokes beat captions: someone falls in a pit (death jingle `Die`, music cut), then a 1-UP and applause (`ClapLong`).
- Characters must never walk through scenery (pipes, blocks) or end up standing inside each other: check landing spots,
  and leave ledges from their edge while rising (ep03).
- Reaction bubbles are clamped on screen (`ep.emote`); keep their text short.
- Own sound effects go in `tools/animation/art/sfx/<Name>.wav|ogg|mp3` and override game sounds of that name
  (e.g. `Oof`). Never download sounds for Anthony from random sites: he supplies them.
- Before the end screen, place the cast in a calm group shot (base style, zoom Z) so the blur behind it looks good.
- **Subscribe bonk** (Anthony): in that group shot, right before `cards.end_card`, `t = cards.subscribe_bonk(ep, t + 0.4, [mario, luigi, toad, ...])`:
  the whole cast jumps together and bonks one wide pixel SUBSCRIBE button like a ? block (turns grey SUBSCRIBED, bell pops, ~2.5 s). Only at the end, never inside the
  story or the hook, and don't change the story for it. Keep the button clear of blocks. Shorts: none.

## Our own characters (`tools/animation/art/`, loaded before any game art, same in every style)
- **Noob**: `ep.char('noob', 'Noob', x)`. A real 3D model (R6 boxes + cylinder head) rendered to pixel art by `art/noob3d.py`:
  per-part outlines, rounded corners, true face normals (limb ends show when they swing), face wraps the head when turning.
  Extra anims: Front, Back, Turn, Wave, TPose, Dance, Oof (lying flat), Shock. Forms: Big, Small, Fire, Star1-3
  (flash Star1/2/3/Fire every 0.07 s for a star). Power-ups work on him (Anthony's call). Regenerate with `python -I art/noob3d.py`
  (also writes game costume `data/ours/Resources/Sprite/Costumes/Costume165`). Colours live in `PALETTE`.
- New characters: model them in 3D the same way (copy noob3d.py) so they can turn around; never hand-draw single frames.
- Anthony may drop reference art in `art/source/`: sample its colours/face into the model rather than tracing it.

## Framework rules already built in (don't re-solve these per episode)
- Feet: a character whose visible pixels hang below its anchor is lifted to stand on the ground (`core._feet_fix`),
  so no style sheet (or our own art) sinks into the floor.
- Bubbles: pixel art in the game font, ride on the head's visible top, clamped inside the camera view.
- Captions: landscape 'top' sits at 0.17 H so it clears the HUD row.
- Every render runs the glitch checker first.
- Sounds follow the style on screen: `ep.sfx(t, 'Coin')` plays that style's own coin (falls back to the default).
  Deaths use `ep.death(t)`: the style's own death jingle (BGM Death/Die, else its Die sound) and a music cut —
  never `sfx('Die')` (Anthony noticed SML2 deaths playing the generic SMB1 jingle).

## Gotchas (learned on ep01-ep03)
- Write Python edits with the Edit tool, not shell heredocs: backslash escapes like a newline in a string get mangled
  (this broke render.py once mid-render).
- `spin()` keeps its final angle: spin whole turns (1.0, 2.0) or the actor stays rotated (ep03's noob landed upside down).
- HD styles (NSMB/NSMBR/NSMBU/NSMBWii) lack Big Toad and NSMBU lacks Big Luigi: the loader falls back to the NES art, like the game.
  It's a joke ("not invited to HD"), not a bug.
- NSMBU's Enemy sheet uses another frame layout: `core.ENEMY_STYLE_FALLBACK` borrows NSMBWii's enemies.
- Some `.sprite` files are the old text format or encrypted JSON: `assets.load_json` handles all three.
- Sky colour comes from each style's `ThemeSettings.json` ColorSky (the far-background top is transparent).
- `ep.hold()` freezes the world only; overlays keep real time (needed for sliding cards).
- Actors' moves must be added in time order per actor; `ride()` must come after the carrier's moves are scripted.
- Style names shown in the HUD: `core.STYLE_NAMES`. `ep.hud_label` changes the counter text, `ep.hud_style=False` hides the name pill,
  `ep.count(t)` bumps the counter without a style change.
- `actor.become(t, 'item', species='coin')` / `('enemy', species='goomba')` / `('char', who='Luigi')` / `('tile', anim=...)` draws an
  actor as something else; `become(t)` turns it back. `flip_upside(t, 'stand')` = upside down but still standing.
- `lock_theme(t, 'NSMBU')` gives one actor another style (HD-only Mario, Wario Mario, Kirby via `who='Luigi'` + `'MarioInKA'`).
- `cam_set(t, cx, None, z)` keeps the ground at the usual screen height for any zoom.
