# Multiverse Mayhem animation kit (`mvanim`)

Code-made cartoons built from Mario Multiverse's own art, sound and music. The original files are read from
`recovery/data/v7.8/Resources` at render time. Nothing original is copied into git, and renders go to `out/` (ignored).

```
python -I episodes/ep01_every_jump.py contact        # contact sheet, 16:9 (seconds)
python -I episodes/ep01_every_jump.py contact_short  # contact sheet, 9:16 Short
python -I episodes/ep01_every_jump.py main           # out/ep01_main.mp4  (1920x1080, 30 fps)
python -I episodes/ep01_every_jump.py short          # out/ep01_short.mp4 (1080x1920)
python -I episodes/ep01_every_jump.py thumb          # out/ep01_thumb.png
python -I episodes/ep02_gary_jumps.py main            # episode 2 (same commands)
```
Needs Python 3 with Pillow and numpy, plus ffmpeg on PATH.

## Modules
| File | What it does |
|---|---|
| `mvanim/assets.py` | `sheet(name, style)` sprite sheets with the game's per-style fallback; `tile`, `sound`, `bgm`, `sky`, `settings`; reads plain, old-text and encrypted `.sprite` files |
| `mvanim/world.py` | `Level`: ground, gaps, pipes, blocks on 16 px tiles; ground edges use the game's own auto-tile rules |
| `mvanim/core.py` | `Episode` timeline + `Actor`s, camera, style switches, captions, bubbles, HUD, effects |
| `mvanim/text.py` | Hi-res captions, reaction bubbles, pills |
| `mvanim/cards.py` | Channel branding: `logo_sting`, `to_be_continued`, `end_card` |
| `mvanim/check.py` | Coverage check: characters inside each other, bubbles or captions covering someone (`report(ep)`) |
| `mvanim/render.py` | Audio mix (music keys + SFX), `render` (MP4), `render_cut` (Shorts from segments), `contact`, `stills` |

## Episode API in one screen
```python
ep = core.Episode(TITLE, view=(384, 216), out=(1920, 1080), level=lv)   # portrait: view=(180, 320), out=(1080, 1920)
mario = ep.char('mario', 'Mario', x=150)          # 'Luigi', 'Toad'; form='Big'|'Small'|'Weird'|'Giant'|...
gary  = ep.enemy('gary', 'goomba', x=600, face=-1) # core.ENEMY: goomba, koopa, bowser, boo, hammerbro, ...
shroom = ep.item('m', 'mystery', x, y)             # core.ITEM: coin, mushroom, oneup, flower, star, mystery, ...
blk = ep.block('q', tile_x, tile_y)                # animated ? block; ep.bump(blk, t) turns it used

t = mario.walk(t, 300)              # speed px/s; Run anim above 90
t = mario.jump(t, x=None, h=40, dur=0.55, y=None, sfx='JumpBig')
mario.hop / shiver / knock / move(t, dur, x, y, kind, arc) / at(t, x, y, anim, face)
mario.set_anim(t, 'LookUp') / set_form(t, 'Small') / face(t, -1) / show / hide / grow / spin / fade
mario.ride(t0, t1, luigi, dy=-29)   # carried (script the carrier first)
mario.lock_theme(t, 'SMB3')         # stays in one style while the world changes

ep.switch(t, 'SMW')                 # flash + glitch + sfx + that style's Overworld music + jump counter
ep.set_theme / set_level / music(t, 'Overworld', theme=...) / music_stop / sfx(t, 'Coin')
ep.caption(t0, t1, 'TEXT', 'top'|'upper'|'center'|'bottom', color=X.YELLOW)
ep.emote(actor, t0, t1, '?!')       # pixel-art bubble in the game font, rides on the actor's head
ep.cam_set / cam_move(t, dur, cx, cy, z) / zoom_on(t, 0, actor, z=2, hold=1) / follow(t0, t1, actor)
ep.shake / flash / glitch / hold(t0, t1) / hud(t, on) / set_jumps(t, n) / overlay(t0, t1, fn)
```
Disguises and per-actor styles:
```python
mario.become(t, 'item', species='coin')     # Mario is a coin;  become(t) = himself again
mario.become(t, 'char', who='Luigi')         # a second Luigi
mario.lock_theme(t, 'WarioLand')             # only Mario turns into Wario
mario.flip_upside(t, 'stand')                # upside down, still standing
ep.hud_label = 'GARY JUMPS'; ep.hud_style = False; ep.count(t)
```

Style names: None (SMB1), SMB2, SMB3, SMW, NSMB, NSMBWii, NSMBU, NSMBR, SML2, YoshiIsland, WarioLand, WL2, MarioInKA, City,
CandyArcade, MarioArcade, SMA4, SMAS, SMBS, SMEW, SMO. See `.claude/skills/multiverse-mayhem-episode` for the episode recipe.
