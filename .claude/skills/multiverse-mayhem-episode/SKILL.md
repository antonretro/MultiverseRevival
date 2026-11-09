---
name: multiverse-mayhem-episode
description: Make a "Multiverse Mayhem" YouTube animation episode (16:9 main video + 9:16 Short + thumbnail) from Mario Multiverse's own sprites, sounds, music and 28 game styles, with the reusable mvanim kit in tools/animation. Use when Anthony wants a new episode, a Mario animation, a Short, a clickbait/Level-UP-style video, or to change, re-render or extend an existing episode.
---

# Multiverse Mayhem episodes

Channel: **Multiverse Mayhem** (its own new channel, not AntonCraft: Nintendo strikes must not risk his main channel).
Kit: `tools/animation/` (read its README first, it has the full API).
Episodes: `tools/animation/episodes/epNN_<slug>.py`. Renders go to `tools/animation/out/` (git-ignored: they contain Nintendo art).

**Read `tools/animation/SERIES.md` first**: the series bible (Animator-vs-Animation style ongoing story, cast, arc, episode ideas).

## Episodes so far (keep the story going: each one ends on a hook the next one pays off)
| # | File | Title | Ends on |
|---|---|---|---|
| 1 | `ep01_every_jump.py` | Every Time Mario JUMPS, the GAME Changes! | Gary eats the mushroom -> TBC |
| 2 | `ep02_gary_jumps.py` | Every Time GARY Jumps, Mario Gets WEIRDER! | Gary and Mario swap: Gary IS Mario -> TBC |
| 3 | `ep03_noob.py` | A Roblox NOOB Fell Into Mario's World! (SMW style) | A portal pulls Mario into Roblox -> TBC |
Cast: Mario, Luigi (always loses, never gets the power-up, gets the "EZ" wins), Toad (dies first, has a 1-UP), Gary the Goomba.

## Recipe
1. **Pitch**: a clickbait rule ("Every time Mario X, Y happens") that uses something only Multiverse has (28 styles, Weird/Giant
   forms, Toad/Luigi variants). 3 running gags; end with a "next time" hook. Write the beats with rough times in the episode docstring.
2. **Copy the last episode** as the template (`ep02_gary_jumps.py` is the newest): `make_level()`, `build(portrait)` returning `(ep, markers)`,
   `short_segments(M)`, `short_banner`, `thumbnail`. Keep markers (`M['name'] = t`) at every beat so the Short can be cut from them.
3. **Write scenes with chained times**: `t = mario.walk(t, 300)`, `t = mario.jump(t, h=40)`, `ep.switch(t, 'SMW')`,
   `ep.emote(luigi, t, t+1, '?!')`, `ep.caption(t, t+2, 'TEXT', 'top', color=X.YELLOW)`, `ep.zoom_on(t, 0, actor, z=2, hold=1)`.
   Tell the story with **sound**: hard music cuts on every switch, game SFX on every joke (NotCorrect = fail buzzer,
   PowerUpWeird, PowerDown, Pressed + Combo1-7, ClapLong, 1UP, Pause, CutScene). Silence (`ep.music_stop`) before a punchline.
4. **Check cheaply before rendering**: `python -I episodes/epNN.py contact` and `contact_short`, then look at the PNGs in `out/`.
   Fix bad framing (zoom cutting the ground, captions on top of the HUD, things hidden behind characters) before rendering.
5. **Render**: `main`, `short`, `thumb` (run in the background, ~2-4 min each). Spot-check a few frames and listen to one cut.
6. Commit only `tools/animation/**` code and this skill. Never commit `out/` or any original asset.

## Look and feel (Anthony's taste: it must look polished, never cheap)
- Branding is shared in `mvanim/cards.py`; change it there, never per episode. `logo_sting` = six game-style stripes, each a mini
  scene with that style's Mario + Goomba, a ? block bonk and the MULTIVERSE / MAYHEM wordmark on a soft band, crossfading in.
  `end_card` = YouTube-style end screen over the blurred last scene: WATCH NEXT box (left, shows another episode's thumbnail) and a
  channel-logo SUBSCRIBE circle (right), placed where YouTube's clickable end-screen elements go. `to_be_continued` = sepia freeze.
- Rejected as "ugly": black backgrounds with spinning ray bursts, plain Impact text slammed on black, tiny mismatched sprites. No ray bursts.
- Character comedy needs the camera close: `Z = 1.8` default zoom for ep02-style episodes (ep01 used 1.0 for wide style tours).
- Flashes on repeated events stay subtle (`strength=0.2`); full white flashes only for big moments.
- Physical jokes beat captions: someone falls in a pit (death jingle `Die`, music cut), then a 1-UP and applause (`ClapLong`).
- Characters must never walk through scenery (pipes, blocks): keep obstacles out of walking paths or script the jump.
- Before the end screen, place the cast in a calm group shot (base style, zoom Z) so the blur behind it looks good.

## Our own characters (`tools/animation/art/`, loaded before any game art, same in every style)
- **Noob**: `ep.char('noob', 'Noob', x)`. A real 3D model (R6 boxes + cylinder head) rendered to pixel art by `art/noob3d.py`:
  per-part outlines, rounded corners, true face normals (limb ends show when they swing), face wraps the head when turning.
  Extra anims: Front, Back, Turn, Wave, TPose, Dance, Oof (lying flat), Shock. Regenerate with `python -I art/noob3d.py`
  (also writes game costume `data/ours/Resources/Sprite/Costumes/Costume165`). Colours live in `PALETTE`.
- New characters: model them in 3D the same way (copy noob3d.py) so they can turn around; never hand-draw single frames.
- Anthony may drop reference art in `art/source/`: sample its colours/face into the model rather than tracing it.

## Gotchas (learned on ep01-ep03)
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
