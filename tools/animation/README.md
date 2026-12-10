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

## Production rules (checklist for every video)
- **Continuity:** read `SERIES.md` -> *Canon* before writing; append new facts after and check nothing contradicts an existing one.
Anthony's rules, collected from his feedback. Follow all of them; the glitch checker enforces the visual ones.
- **Speech boxes never shake**, and **whoever talks faces who they talk to** (unless the joke needs otherwise).

**Story and writing**
- [ ] **Frame one is the most surprising image** (Short 1's data: viewers decide in the first 1-2 s): e.g. Ep 2 opens
      on a GIANT Mario already towering over the Goomba, never on the normal cast standing around.
- [ ] **Open on the hook:** show the gimmick in the first three seconds, then play the brief shared logo before
      the main story. Center the logo text and backing band. Keep intro and end screen reusable through the shared template.
- [ ] **Subscribe bonk** (`cards.subscribe_bonk(ep, t, [cast...])`, ~2.5 s): the whole cast jumps and bonks one wide
      pixel-art SUBSCRIBE button at the same moment, like a ? block (Anthony's idea); it turns grey SUBSCRIBED and a bell pops out. Anthony: **at the end, after the
      story, in the calm group shot right before the end screen**, never inside the story and never in the hook; the
      story is never changed to fit it. Keep the button clear of blocks. Shorts: none (or only as a last beat that
      keeps the loop). The end-card subscribe circle stays.
- [ ] **YouTube end screen:** reserve the final 8 seconds for the shared artwork on regular episodes. Add the actual
      video or playlist links and Subscribe in YouTube Studio. Use the placement guide as a starting point and check
      the Studio playback preview. The backplate dimensions are design choices for the 1920 x 1080 frame.
      YouTube Help: https://support.google.com/youtube/answer/6388789
- [ ] **Jump counter:** each upward launch by Mario counts, including a bounce off a stomp. The stomp contact itself
      adds no count. A launch by a carrier alone adds no Mario jump.
- [ ] **Story playlists:** order each arc by story and keep an all-episodes playlist. Give each episode its own payoff.
- [ ] **Storylines can continue, every episode stands alone:** regular episodes may carry a story on (Mario meets
      Sonic -> next time, Super Sonic), but each one is its own story that someone who never saw the earlier ones
      fully understands. No "previously" recaps needed, no names the viewer must already know in titles or set-ups
      ("a GOOMBA", not "Gary"); if an earlier event matters, show or re-establish it on screen. (Shorts: never continued.)
- [ ] **Show, don't tell:** captions only add what the picture can't (a punchline, an invisible twist like
      "IT WAS POISON", context). Never narrate what's visible ("LUIGI: +1 COIN", "GIANT MARIO", "*T-POSES*").
- [ ] **Two layers of humour:** slapstick anyone gets + jokes for older fans. Never "made for kids".
- [ ] **Physical comedy** over text (falls, bonks, deaths with a 1-UP afterwards).
- [ ] **Quality over quantity:** characters act and move (no standing around); every video clearly different.
- [ ] **Family-friendly:** no swearing; never another YouTuber's own edited clips (e.g. SMG4's).
- [ ] Crossover characters **can use power-ups**, in their own way (Mega / Fire / Star Noob).

**Staging and transformations**
- [ ] **Keep screen positions consistent:** preserve characters' left-to-right order between beats. Give each move
      a reason the viewer can see. Avoid walking behind or through another character just to rearrange the shot.
- [ ] **Face what matters:** turn characters toward a threat as it enters. Keep spectators watching the main action
      through cutaways and dialogue. Give important reactions explicit facing cues and check them in the render as
      well as the editor. In Episode 1, Mario and Toad face the Goombas, then Toad follows Mario's combo.
- [ ] **Carry and release:** a carried character faces the same way as the carrier during the ride. After release,
      place them on the ground before turning them toward the next action.
- [ ] **Voice follows the visible form:** use the current sprite identity and theme for voice selection. Examples:
      Wario Land maps Mario to Wario, Luigi to Waluigi, and Toad to Mario. Kirby-form Luigi can say "Poyo!".
      After the Episode 2 swap, Gary uses Mario's voice and Mario uses a Goomba voice. Use an explicit
      voice cue for an intentional exception. Assign exact spoken lines to the correct speaker, such as Luigi's
      "Hello, Mario!", and keep clips short enough for the action.
- [ ] **Game Boy palette:** use black text and outlines with white fill for SML2 dialogue bubbles, including "IDEA!".

**Shorts**
- [ ] **Original mini-episodes**, not cut-downs of a main episode.
- [ ] **Complete in itself:** a Short never ends on "to be continued" and never needs another video to make sense.
- [ ] **Ask how it ends:** for every new Short, ask Anthony whether it should **loop** (the last frame flows back into
      the first, so YouTube's repeat plays it like a GIF) or end differently from how it started. Say if the story
      allows a loop and how; if it doesn't suit one, a normal ending is fine. Loop = last frame matches the first
      (camera, positions, poses, counter, music), no fade or held end frame.
- [ ] **Start mid-action:** characters walk or run in from off-screen at frame one; nobody idles in frame first.
- [ ] Short (10-20 s), one clear idea with a payoff, hook banner at the top.

**Picture**
- [ ] **Glitch checker at 0** (`mvanim/check.py`, also runs before every render): nobody inside each other or inside
      scenery, nothing covered by bubbles or captions (characters and power-ups), no moonwalking (`wrong_way`), no
      leftover rotation, captions clear of the HUD and inside the screen (`caption_edge`), pickups actually touched. Mark real contact (stomp, carry, bump) with `ep.allow_overlap`.
- [ ] **Contact is real:** stomps, landings and pickups are aimed at the target's actual sprite (its visible top /
      body at that moment), never an estimate; hold a beat on contact so it reads.
- [ ] **Room to act:** characters who are about to jump, run or react get space; don't park them against someone.
- [ ] **Nobody behind the HUD or the Shorts title banner** (checker: `hud_covers`); frame high jumps with headroom.
- [ ] **Stomps use the real ground-pound animation** (the sheet's `GroundPound`: spin at the top, slam butt-first,
      hold the pose on contact), never a crouch.
- [ ] **The ground continues off-screen:** no cliff edge where characters walk in (`world.Level` treats past-the-end
      as more ground, unlike the game).
- [ ] **Pickups are reachable:** coins and power-ups sit where that character can actually touch them (Small Mario is
      16 px tall: coins at his height, not above his head); the character visibly touches what they collect.
- [ ] **Nobody walks through scenery;** leave ledges from the edge while rising; hop over people.
- [ ] Characters **face** where they should (check the contact sheet).
- [ ] **Bubbles are pixel art** in the game's own font, riding on the speaker's head; they only show on camera.
- [ ] Camera close enough for character comedy (`Z = 1.6-1.8`); ground never cut off by a zoom.
- [ ] **Blocks are solid:** nobody jumps through a block or brick. `Actor.jump` lowers any arc that would enter a
      solid, so heads stop at the underside; don't do the "every jump changes the game" jumps under a block - step
      out first. Decorative brick rows sit high enough for the tallest style's Mario standing on a Goomba.
- [ ] **The hitbox is the visible sprite:** a block is hit only when the sprite's real top (fist/cap) touches its
      underside at that moment (`bump_contact`) - nothing invisible above the head.
- [ ] **Every block hit goes through `ep.bump`** (or logs `ep.event_log.append((t, 'block hit', block))` when the
      "block" is a disguised actor): the hit happens at the TOP of the jump, and the jump height is measured from the
      character's real head (`bounds(t, tight=True)[1]`) to the block's real underside - never a guessed `h=12`.
      The checker flags any HitBlock sound with no checked contact (`bump_contact`).
- [ ] **Sounds that promise contact must have it:** the stomp sound `Pressed` means feet ON a head at that moment
      (`stomp_contact`) - squash the target just AFTER the landing, never before; use other sounds for squishes that
      aren't stomps (e.g. transformations: `PowerUpWeird`).
- [ ] **Poses match the body:** no Jump/JumpDown pose while standing on the ground, no walking in mid-air
      (`pose`); hops land back in the pose they had. **Nobody floats:** a character standing still in the air
      (after dying, after a 1-up drop, beside a ledge) is a bug (`floating`) - land them on solid ground.
- [ ] **Only styles that support everyone on screen:** switch to a game style only if every visible character has
      their own sprite there (`style_sprite`: e.g. NSMBU has no Luigi/Toad, CandyArcade/City have no Toad). Our own
      worlds (Roblox) may host visitors in their own look on purpose (`ep.allow(..., 'style_sprite')`).
- [ ] **Long trips are runs:** nobody walks a long way slowly (`slow_walk`: over 2.5 s); run (speed 90+) or cut.
- [ ] **Everything happens on camera:** jumps, block hits, effects and pickups (`offscreen_event`); move the camera
      with the action. Off-screen only as a joke or an entrance (`ep.allow(t0, t1, 'offscreen_event')`).
- [ ] **Everyone who talks is on screen** (`speaker_offscreen`); a group talking = frame all of them.
- [ ] **Characters look at what's happening:** standing characters turn to face the action automatically
      (`check.auto_look`, runs before every check/contact/render; `looks_away` flags leftovers). Opt out for a joke
      with `ep.allow(t0, t1, 'looks_away')` or `actor.no_auto_look = True`.
- [ ] **Scene changes fade through black** (`cards.fade_cut(ep, t)`; the logo sting already does): never fade back to
      the shot that was under a card.
- [ ] **Scaled things are crisp, never blurry:** anything with a scale other than 1x (growing, giant, a bubble popping in)
      is drawn at full video resolution with crisp big pixels, off the world's pixel grid (Anthony: blurry looked
      weird; ignore the grid when things grow). The camera upscale is crisp (nearest) for pixel styles, Lanczos for
      HD styles. Things that STAY big should still
      rest on whole sizes (2x, 3x...).
- [ ] **Juice (effects) everywhere** - automatic (`ep.auto_fx`): dust when a run starts or skids, two small dust puffs on
      big landings (a ring looked weird), power-up sparkles whenever someone grows or changes form. By hand: `ep.score(t, x, y, 200)`
      (score pop-ups in the style's own digits - every stomp gets one, combos count up 100, 200, 400...),
      `ep.sparkles(t, actor)`, and the effects `ring`, `smoke`, `sparkle`, `burst`, `twinkle`, `star_hit`, `puff`,
      `boom`, `coinpop`, `debris`, `sweat`. Effects use each style's own sprite (fallback: the classic one) and play
      from their first frame. Map of all 136 effect frames: `out/effects_sheet.png` (regenerate with the snippet in git log).
- [ ] **End screen = blank YouTube slots** (`cards.end_card`, last 8 s of every episode): two empty video boxes and an
      empty subscribe circle exactly where YouTube's clickable elements go - nothing baked in, so it never shows an
      out-of-date video. Placement guide: `cards.end_screen_guide()` -> `Videos/Multiverse Mayhem/Channel art`.
      The red labels ("WATCH NEXT", "MORE MAYHEM") sit fully ABOVE their boxes so the boxes are clear for placing.
- [ ] **Riders stand ON what they ride** (`ride_contact`): riding offsets come from the carrier's measured head top,
      never a guessed number (tiny Mario on Gary was 2 px inside his head).
- [ ] **The ground is a thin strip at the bottom** (like the real games): the camera never lets the ground line rise
      above 82% of the frame (80% in Shorts) - zoom-ins included (`Episode.camera`).
- [ ] **Voice variety:** a line rotates between every real clip that fits it - the one heard longest ago wins, and
      nothing repeats within 10 s if anything else fits (`clip_options`). Only true spoken lines ("MAMA MIA", "YES!",
      "6 7!", "OOF") always use their own clip. Few clips = repeats: ask Anthony for more takes (huh, whoa, laughs).
- [ ] **HD styles use the game's own HD textures:** NSMBU / NSMB Wii / NSMB Remastered ship double-resolution
      `@2x` art (Mario Multiverse draws them with `loadHDTexture`). The kit draws characters, enemies, items, effects,
      ground tiles and backgrounds from those files at video resolution (`assets.hd_sheet`, `world.render_hd`,
      `Actor.sprite_hd`) - sharp, never blocky or blurry. Same frame, same position: logic and checks stay at 1x.
      Pixel-art styles stay crisp; speech bubbles always crisp.
- [ ] **Real voices only - no synthesized beeps and boops.** A bubble plays the speaker's real clip that best fits the
      line (`core.best_clip`: exact line first, then by meaning - question -> huh/mamamia, laugh -> laugh, 'oh no' /
      scream -> scream/nooo, hit -> ouch, greeting -> hi, '!' -> wahoo/yahoo, other words -> mamamia/letsgo).
      No fitting clip (e.g. Goombas, Koopas until Anthony finds sounds) -> the bubble is silent. '...' is silent.
- [ ] **Talkers face who they talk to** (automatic in `check.auto_look`; `talks_away` flags leftovers): a line with
      words faces the person it's said to - or the thing that just happened if it's about that ("HA HA" at the one
      who got hit). Reactions ('!', '?!') face the action. If the script sets the facing at the line, it wins.
      Waving and throwing count too: wave AT someone; whoever throws a fireball faces where it flies (`throw_facing`).
- [ ] **A bubble shows the whole spoken line, for as long as it lasts:** bubbles stretch to their clip automatically;
      a line in several parts gets several bubbles timed to the clip (Verity: "HELLO, I'M VERITY!" then "ASK ME
      ANYTHING!"). Voice clips must say what the bubble says - no 4 s sentence behind a '?' (`voice_too_long`).
- [ ] **No narration captions.** Never caption what the picture already shows ("MARIO MEETS VERITY", "THIS IS GARY",
      "MARIO WINS!"). A line a character would say becomes their speech bubble ("I'M FROM ROBLOX", "LOOPHOLE!").
      No score, combo, label or joke captions either (Anthony removed "LUIGI: 1 MARIO: 0", "COMBO x7!", the Ep 4
      scoreboard + "PHOTO FINISH" + "WARIO WINS", "THE MULTIVERSE MUSHROOM", "T-POSE: SUPER EFFECTIVE",
      "MARIO.EXE HAS STOPPED WORKING": not necessary). Bubbles, sounds and the picture carry it. The only captions
      left: a race's round title + 3-2-1-GO countdown, and a reveal the picture truly can't show ("MARIO IS RED").
      Explain motives through the characters ("NO JUMPING!").
- [ ] **Nobody squashed together** (`too_close`): standing characters keep a few pixels of room between them.
- [ ] **The camera frames who's interacting:** `ep.focus(t, [actors...])` pans/zooms so exactly that group fills the
      shot (e.g. Verity + Mario + the Goombas). Races: a camera that frames both racers.
- [ ] **The camera never snaps** (`camera_jump`): pans are `cam_move`; scene changes cut through `cards.fade_cut`
      (pipe travel and respawns too); hand a follow over with `cam_set` at the follow's end; the countdown shot starts
      where the race camera starts. Punch-in zooms are fine.
- [ ] **The subject is in the shot:** whoever acts (hits, gets hit, talks, reacts) is fully on screen and well inside
      the frame, never at the edge. Two characters interacting = `ep.focus` on THEM; then `ep.focus` back to the
      group for the reactions (the noob vs the Goomba).
- [ ] **In or out, never half** (`edge_lurk`): nobody stands still half cut by the frame edge. The auto-framing pass
      (`check.auto_frame`) nudges camera holds up to 24 px to fix it, never pushing a speaker out; punch-in zooms do
      the same (`Episode._clear_edges`). Bigger problems: widen the shot or move the character.
- [ ] **Entrances happen on camera:** off-camera characters wait far off screen and walk in toward who they meet,
      facing them - never already standing at the edge, never walking in off camera. A `follow` overrides
      `cam_move` x: end the follow (and `cam_set` where it was) before a pull-back.
- [ ] **No flicker** (`flicker`): nobody pops out of view and back in. Every smooth camera move starts where the
      camera really is (`auto_frame` re-chains moves added out of order - fixed a one-frame jump in Ep 4).
- [ ] **Conversations face across:** in a group conversation everyone faces the OTHER group, whoever speaks -
      teammates never turn to look at their own side's speaker (groups found from the gap between characters, or set
      with `ep.conversation(t0, t1, side_a, side_b)`).
- [ ] **One bubble at a time** (Anthony; `bubble_overlap` flags any two up at once): `Episode.emote` waits until the
      line before has been SAID (its voice clip, or long enough to read), then closes that bubble and opens the new
      one - no stacking, no jumping bubbles, no two voices at once. Lines with separately played sound (`silent=True`,
      a song) never move. Group reactions: ONE character reacts, not three "!!!" in a row.
- [ ] **Lying down = lying still** (`lying_turn`): someone in Oof / Dead / Lie never turns round (auto-look skips
      `check.LYING_POSES`).
- [ ] **Feet on the ground, always:** feet sit on the frame's lowest visible row (`_feet_fix`); sprites and ground
      share one scale, placed exactly (`_scale_box` - the Shorts' view isn't quite the video's shape); fallen
      pieces land at clean angles, lying on the floor (`roblox.fall_apart`).
- [ ] **Rows of coins are one smooth run** - no stop-start at every coin.
- [ ] **Props in the 2D world are flat** (Verity's box: front only, no 3D side); only 3D-modelled characters have depth.
- [ ] **Backgrounds glide:** sky + far background are drawn at video resolution with an exact (sub-pixel) parallax
      offset (`_background_hi`) - crisp art, smooth motion, no chunky stepping.
- [ ] **Roblox characters are Roblox:** a green overhead health bar that drains when hit (`roblox.Health`), the
      Roblox death = OOF + falling apart into head/torso/arms/legs (`roblox.fall_apart`), respawn with the spawn
      sound, Roblox sounds everywhere they go (`actor.sound_theme = 'Roblox'`). Enemies come AT them and hit them.
- [ ] **Channel title font:** counters and the logo use `text.title()` / `text.counter()` (Gill Sans Ultra Bold, gold
      gradient, thick outline, shine, shadow - Anthony's pick). Gold counter: blue was too faint on light skies.
- [ ] **Scenes connect:** the story is obvious from the picture (e.g. the mushroom goes straight to Mario and he
      visibly grabs it - no detours that make it unclear who got what).

**Sound**  (full list of every voice line, download and game sound, and which video uses it: [SOUNDS.md](SOUNDS.md))
- [ ] **Log every sound:** after sorting new downloads or making a video, run `python -I tools/animation/sound_catalog.py`
      to refresh SOUNDS.md; fill in any `?` once you know what a clip is.
- [ ] **Sounds follow the style on screen** (`ep.sfx` default); deaths use `ep.death(t)` for that style's own jingle.
- [ ] **No voice from off-screen characters** (checked at mix time); `ep.emote(..., offscreen=True)` only for a
      deliberate surprise shout before someone bursts in.
- [ ] **Voice lines are never cut off:** the video runs until the last heard line finishes (`render.full_length` holds
      the last frame), and a bubble stays up for the whole clip (e.g. Luigi's 2.9 s laugh).
- [ ] **Characters react out loud:** every big moment to a character (grows huge, gets hit, gets shrunk) gets a
      voice line from them (wahoo / ouch / mamamia...), not silence. For fast repeats (stomps every 0.5 s) voice
      every other hit so clips don't pile up.
- [ ] **Signature voice sets:** each character's lines in `art/sfx/voices/<Who>/` repeat until they're catchphrases;
      voice blips cover any line without a clip. Mario turned into Wario talks like Wario.

**Thumbnails and branding**
- [ ] **One text only** (the title), on a **clean frame** (`ep.frame(t, clean=True)`: no HUD, captions or bubbles),
      and the title never covers a face.
- [ ] Polished, never cheap: no black ray-burst cards. Branding lives in `mvanim/cards.py`; banner/icon in `branding.py`
      (banner design inside YouTube's 2560x423 strip, logo inside the 1546 phone-safe width).

**Production safety**
- [ ] **One render at a time** (a lock file); check_all frees each video; caches stay small - big RAM use grows the
      Windows swap file on C: and fills the disk.
- [ ] Render only with enough disk space (2-3 GB free on C:). A full drive also starves memory (the page file can't grow).
- [ ] A render that fails stops and deletes its partial file; copy a video to `Videos\Multiverse Mayhem` only if the
      render exited OK.
- [ ] Don't edit the kit while a background render is running (half-edited code breaks the next video); stop it first.
- [ ] Edit Python with the Edit tool, not shell heredocs (backslash escapes get mangled).
- [ ] Background shell commands use absolute paths; `rm` with a variable uses `"${VAR:?}"`.

**Release**
- [ ] Pace: **1 episode a week (Saturday) + 2 original Shorts (Tue, Thu)**, same time, scheduled; keep a 2-3 week buffer.
- [ ] Never commit renders, ROM data or downloaded audio (Nintendo/Roblox assets): `out/`, `art/source/sounds/` and
      `art/sfx/voices/` are git-ignored.

## Issues log (everything found so far, and what now prevents it)
Add a row whenever something new goes wrong. "Guard" = what stops it coming back.

| # | Issue (what Anthony saw) | Cause | Guard |
|---|---|---|---|
| 1 | Noob landed upside down after falling in | `spin()` keeps its final angle (1.5 turns = 180°) | Spin whole turns; checker `rotated` |
| 2 | Noob (and Kirby-style sprites) sank into the floor | Visible pixels below the sprite's feet anchor | Framework: `core._feet_fix` lifts every char/enemy; noob sheet anchored on its lowest row |
| 3 | Characters standing inside each other | Spawn/landing spots too close | Checker `overlap`; `ep.allow_overlap` only for real contact |
| 4 | Characters walked through a pipe / cut through the ledge | Obstacle in a walking path; ledge exit too low | Checker `scenery`; leave ledges from the edge while rising |
| 5 | Giant Mario's head inside a brick row | Scenery above a growth spot | Checker `scenery`; move scenery away |
| 6 | Speech bubbles cut off at the screen edge, wrong scale on zoom | Hi-res overlay not tied to the scene | Pixel bubbles in-world (game font), clamped to the view |
| 7 | Bubble over the ? blocks; bubble for someone off camera | Bubbles drawn anywhere | Checker `bubble_scenery`; bubbles only drawn while the speaker is on camera |
| 8 | Captions grazing the counter | Caption 'top' too high | 'top' at 0.17 H; checker `hud` |
| 9 | Caption covering the mushroom | Checker only watched characters | Checker covers items too |
| 10 | Luigi bouncing behind the counter | No headroom for high jumps | Checker `hud_covers` (HUD + Shorts banner); frame high jumps |
| 11 | Coins too high for Small Mario | Coins placed for Big Mario height | Checker `unreachable_pickup` |
| 12 | Luigi's stomps didn't touch Mario | Aimed at an estimate (32 px × size) | Aim at the target's real sprite bounds; hold a beat on contact |
| 13 | Luigi "crouched" when ground-pounding | Crouch used as an impact squash | Use the sheet's `GroundPound` animation |
| 14 | Ground had a cliff edge where Mario walked in | Game rule: past the level end = no ground | `Level._g` continues the ground past the ends |
| 15 | Mario stood right next to Luigi before his leap | No room to act | Rule: give characters room before a jump/reaction |
| 16 | Zoom-ins cut off the ground | Zoom kept the same camera height | `cam_move`/`cam_set` keep the ground line at the same screen height |
| 17 | Sky drew black / bright green | Far background's top is transparent | Sky colour from each style's `ColorSky` |
| 18 | HD styles: Toad/Luigi stayed 8-bit | Style packs never shipped that art | Kept as a joke ("not invited to HD") |
| 19 | NSMBU Goomba drew as another enemy | NSMBU Enemy sheet has another layout | `core.ENEMY_STYLE_FALLBACK` |
| 20 | Poison mushroom drew as a red bag in SMW | SMW item sheet uses that slot for something else | `lock_theme(None)` on that item |
| 21 | Noob: hands/feet ends wrong, seam down the face, dots on corners | Unrotated normals; gaps between faces; extra-dark corner pixels | Real 3D normals, gap filling, plain bevel (`art/noob3d.py`) |
| 22 | "GAME: 11" in a 10-games Short | Off-by-one count | Counts checked in the script |
| 23 | Off-screen Luigi heard saying "oh no" | Voices played regardless of camera | Speech checked on camera at mix time (`offscreen=True` for surprises) |
| 24 | SML2 death played the generic SMB1 jingle | `sfx` defaulted to the base style | `sfx` follows the style on screen; `ep.death()` uses the style's own jingle |
| 25 | Videos too quiet | Raw mix | Loudness normalised to -14 LUFS on every render |
| 26 | Thumbnail had several texts / counter and captions in the background / title over a face | Thumbnails built from normal frames | `ep.frame(t, clean=True)`, one text, frame the shot |
| 27 | Logo and end screen looked cheap (black ray bursts) | First design | Redesigned in `mvanim/cards.py`; rule: no ray bursts |
| 28 | Banner didn't line up on YouTube; its ground repeated | Designed as a full 16:9 picture; floor rows copied | Built to YouTube's template (2560×423 strip, 1546 phone-safe); real auto-tiled ground |
| 29 | Lore nobody would understand ("Gary") | Episodes chained by story | Standalone rule (stories may continue; each episode understandable alone) |
| 30 | Captions narrating what's visible ("LUIGI: +1 COIN") | Over-explaining | Show-don't-tell rule (25 captions cut) |
| 31 | Shorts were cut-downs of the episodes; Mario idled in frame at the start | First approach | Original Shorts; start mid-action |
| 32 | Broken 1-second Short copied into Videos | Disk full mid-render; copy step didn't check | Render fails loudly and deletes the partial file; copy only on success |
| 33 | Render crashed "out of memory" | Disk full, so Windows couldn't grow the page file | Keep 2-3 GB free on C: before rendering |
| 34 | render.py broke mid-render | Shell heredoc mangled a backslash; kit edited during a render | Edit tool for code; stop renders before editing |
| 35 | Commit nearly included downloaded Nintendo audio | `art/source/sounds` wasn't ignored | `.gitignore` covers sounds, voices, `out/` |
| 36 | Luigi's laugh cut off at the end of Short 1 | Video length set from the action, not the audio | `render.full_length`: video lasts until the last heard voice line ends |
| 37 | Mario silent while growing huge and being stomped | Only bubbles made voices; none were placed | Rule: big moments get a voice reaction (wahoo, ouch, MAMA MIA) |
| 38 | Mario's MAMA MIA played as babble, not Anthony's real clip | Take-suffix lookup stripped letters, eating the 'a' of 'mamamia' | Exact suffix match + `assets.unreachable_voices()`: render stops if any voice file can't be found by its own name |
| 39 | Mario jumped through the ? block (3 times) and through brick rows | Jumps ignored solids; checker dropped contacts shorter than 0.6 s | `Actor.jump` clears solids (measured in Jump pose and across style switches); `scenery` counts any contact |
| 40 | Luigi/Toad frozen in the falling pose on the ground | `hop()` never landed back in a standing pose | `hop` restores the previous pose; `pose` check |
| 41 | Toad floated above the pit after his 1-up | Dropped in over the gap | `floating` check; land on solid ground |
| 42 | Luigi/Toad shown in NSMBU/CandyArcade/City in old-game sprites | Those styles have no Luigi/Toad sheets | `style_sprite` check; only styles that support everyone on screen |
| 43 | Long slow walks | Walk speeds 30-60 over 200+ px | `slow_walk` check; run or cut |
| 44 | Noob's REVENGE hit happened off camera | Camera didn't follow | `offscreen_event` check; camera follows the action |
| 45 | Lines said by characters out of shot (silently dropped) | Bubble owner off camera | `speaker_offscreen` check |
| 46 | Characters facing away from the action | Nobody turned to look | `check.auto_look` + `looks_away` check |
| 47 | Unclear mushroom scene (went to Luigi, then back) | Detour gag hid who got it | Story rule: the picture makes it obvious; Mario grabs it directly |
| 48 | After the intro logo, the old scene faded back in, then cut | Logo faded to the scene still under it | Logo fades to black, next scene fades in (`cards.fade_in`); scene changes use `cards.fade_cut` |
| 49 | Noob kicked a leg out in front when jumping/crouching | Poses swung the legs like Mario's | Roblox rule in `noob3d.py`: legs flush under the body except walking/running |
| 50 | Noob's OOF played Mario's power-down | No Roblox oof clip supplied yet | Anthony supplies the clip -> `art/sfx/voices/Noob/oof.mp3` |
| 51 | Growing sprites had uneven pixels, then (smooth fix) looked blurry | Scaled on the low-res world grid | Scaled actors are drawn crisp at video resolution as their own layer (`Episode.frame`); camera stays crisp |
| 52 | Noob looked like he faced the wrong way | 3/4 yaw -38 was nearly front-on | Gameplay yaw -62 (mostly side-on) in `noob3d.py` |
| 53 | Not enough effects | Effects only placed by hand | Automatic juice (run dust, landing rings, power-up sparkles) + `ep.score` pop-ups |
| 54 | Odd rings around characters on landing | The 'ring' effect reads as a shockwave, not dust | Two small dust puffs, big landings only |
| 55 | End card had a baked-in 'watch next' thumbnail | Pointed at one fixed episode | Blank slots matching YouTube's end-screen elements |
| 56 | Toad 'hit' the Mario-block from 8 px below it (Ep 2) | Hand-made block hit: guessed jump height, fixed hit time, no event for the checker | Jump measured head-to-underside, hit at the apex, logged; checker flags any HitBlock sound without a checked contact |
| 57 | Mario 'stomped' Luigi while hovering 16 px above him (Ep 4); a stomp sound on a transformation (Ep 2) | Luigi crouched at the landing moment; sound reused for a non-stomp | `stomp_contact` check on every `Pressed`; crouch after contact; transformation sound |
| 58 | Luigi's '?' played the whole 'Nice of the princess to invite us over for a picnic, eh Luigi?' line | A 4.2 s clip named eh-luigi was filed as his 'huh' | Removed; reaction clips must be short (under ~1.5 s) and match the word - check the catalog's lengths |
| 59 | Characters talking with their back to the listener | Only listeners turned, never speakers | Auto-facing for talkers (+ about-the-event rule, script wins) and `talks_away` |
| 60 | Verity's bubble stopped at "Hello, I'm Verity!" (the clip goes on) | One bubble for a two-part line | Bubbles stretch to the clip; multi-part lines get timed bubbles; `voice_too_long` |
| 61 | Racers looked like they skipped at GO!; other shots snapped | Camera hand-offs started from a stale position | `camera_jump` check; fades on cuts; hand-off `cam_set`; matched countdown shot |
| 62 | Captions narrating the obvious ("MARIO MEETS VERITY", "HE'S FROM ROBLOX" said by nobody) | Captions used as narration | Rule: speech bubbles from characters; captions only for game text / reveals |
| 63 | Toad's 8 s "My name is Toad", 7.8 s scream and Wario's "It is I..." behind short bubbles | Long clips filed as quick reactions | Removed from the voice sets |
| 64 | "NEW RULE: DON'T. JUMP." card made no sense | A text card announced the plan | Mario says "NO JUMPING!" himself after the chaos |
| 65 | Noob walked into the Goomba; no Roblox feel | Old oof gag | The Goomba charges him, health bar, OOF, falls apart, respawn sound |
| 66 | Characters squashed side by side | Positions picked by eye | `too_close` check |
| 67 | Fireball thrown facing away | No facing rule for throws | Throwers auto-face the shot; `throw_facing` |
| 68 | Box drawn with a 3D side in a 2D world | Copied the Minecraft box's 3D look | Flat front-only box |
| 69 | Background moved in chunky pixel steps | Parallax on the low-res world grid | Background drawn at video resolution with exact offsets |
| 70 | Coin row collected stop-start | One walk per coin | One continuous run, coins vanish as he reaches them |
| 71 | Weird synthesized beeps for lines without a clip | Blip voices as the fallback | Best-matching real clip (`best_clip`), else silent; blips off |
| 72 | Ground filled up to half the screen in zoom-ins | Zooms kept the camera centre low | Camera floor: ground line at 82% / 80% of the frame |
| 73 | Same 'Mamma mia' over and over | First matching clip always won | Rotating clip choice (`clip_options`) |
| 74 | NSMB-style art looked blocky / pixelated | Smooth 3D-render art upscaled like pixel art | `HD_STYLES` scaled smoothly |
| 75 | NSMBU stripe in the intro logo / banner still blocky | Stripes scaled like pixel art | Stripes use the HD smoothing too |
| 76 | Tiny Mario's feet sunk into Gary's head (Ep 2) | Ride offset guessed (-14) for a 16 px head | Measured head top; `ride_contact` check |
| 77 | NSMBU looked blurry (then blocky before that) | Used the small 1x art; the game uses its @2x HD textures | HD textures for HD styles (sprites, tiles, backgrounds) |
| 78 | HD (NSMB) styles still soft | Bilinear upscaling ~5x | Lanczos for HD styles |
| 79 | Characters turned to look at their own teammate talking | Everyone faced every speaker | Conversation groups: everyone faces the other side (`ep.conversation`, auto from spacing) |
| 80 | Gap under Mario's feet in the Shorts | Ground scaled with a slightly different vertical scale than sprites (view not the video's shape) | One scale, exact sub-pixel placement (`core._scale_box`) |
| 81 | Noob floated on landing / fallen parts hovered (big hitbox) | Landing frame had empty rows under the feet; sideways parts placed as if upright | Feet always on the lowest visible row; parts land at clean angles on the floor |
| 82 | Luigi stood half off screen facing away, then popped in (Short 1) | His walk-in happened off camera; `follow` pinned the camera on Mario | Checks `edge_lurk`, `flicker`; auto-framing pass; end the follow before a pull-back |
| 83 | Noob vs Goomba fight at the edge of a wide shot (Ep 3) | No `ep.focus` on the interaction | `ep.focus` on who's interacting (QA skill framing rules) |
| 84 | Noob flipped round while lying on the ground | Auto-look turned him to Mario's "!!!" | Lying poses never auto-turn; check `lying_turn` |
| 85 | Two speech bubbles on top of each other | Lines overlapped in time | Newer bubble stacks above; check `bubble_overlap` |
| 86 | One-frame camera jump across the level (Ep 4) | A zoom captured an old camera spot (moves added out of order) | Smooth moves start where the camera really is |
| 87 | Wario's voice sounded doubled (Ep 1 intro) | A voice played by hand on top of the bubble's own voice | Bubbles speak once; QA rule: never add a hand voice to a speaking bubble |
| 88 | NSMBU in Ep 1's intro swapped for SML2 instead of fixed | I replaced it instead of fixing it | Memory rule: fix what's asked, never swap it out |
| 89 | Bubbles jumped above each other / two voices at once | Stacking rule from #85 | One bubble at a time: `emote` queues lines; `bubble_overlap` flags any two at once |
| 90 | Red end-screen labels sat on the boxes | Label drawn across the box's top edge | Labels fully above the boxes |
| 91 | Ep 2 opened on the normal cast standing still; the weird part came half a second later | Cold open built in story order | Rule: frame one = the most surprising image (giant Mario from frame 0) |
| 92 | Loop seam would jump (Short 2): counter + game-name pill popped in at frame 0, song restarted | HUD keys at t=0 animate a pop; music began at offset 0 | Set the start keys before t=0; opening music starts at the offset the closing music reaches; compare `ep.frame(0)` with the last frame (must be identical) |
| 93 | Bubble pointer in the middle of the bubble, not over the speaker, near the screen edge | Clamping slid the bubble on screen; the tail was always drawn centred | Framework: a clamped bubble is redrawn with its tail over the speaker (`pixel_bubble(tail_dx=)`) |
| 94 | Kirby sucked in / spat the Goomba without facing it (Ep 2) | No facing set for the swallow | Face the target before the swallow and the spit, then turn to the others |
| 95 | Speech box and its text shook (Ep 3) | The bubble followed the camera shake and the speaker's walk frames / head bob | Framework: one fixed offset per line (`Actor._anchor`) on a camera without shake (`Episode.bubble_place`). Check `bubble_shake`: a box may never move one way and straight back |
| 96 | Noob said "I'M FROM ROBLOX" / "ez", Mario reacted to Mega Noob, the dance and Bowser with their backs turned | The script set the facing (or a walk left it), which the auto-facing and `talks_away` skip | Check `speaks_away`: over the whole line the speaker faces the other side of its `ep.conversation` (or the one side everyone is on); declare conversations in each scene |
| 97 | Noob's health bar drawn over "HE RESPAWNS?!" | Overlays draw after the speech boxes | Framework: `roblox.Health` hides the bar while a speech box is on that spot |
