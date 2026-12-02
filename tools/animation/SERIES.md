# Multiverse Mayhem — series bible

Short, clickbait-titled cartoon episodes with a recurring cast, like *Animator vs. Animation*: every episode brings in
**one new character or gimmick** and crosses it over with the cast.

**Storylines can continue between regular episodes, but every episode must make sense on its own** (Anthony,
2026-11-10). E.g. "Mario meets Sonic" brings Sonic into the world; a later "Super Sonic" episode carries that story on,
but is its own story - someone who never saw the first one still understands it. A new viewer lands on any video from
search or Shorts, so: no "previously" recaps the story depends on, no names the viewer has to already know in titles or
set-ups.

**Playlists = storylines.** Each storyline (e.g. the Sonic arc) gets its own YouTube playlist in story order, plus one
"all episodes" playlist, so a viewer can binge a whole arc start to finish (autoplay runs straight into the next part)
while anyone landing on a single episode still gets a complete story. Plan arcs as playlists: end each episode with a
satisfying payoff that also makes the next part appealing (never a cliffhanger it depends on). A character can have a one-off name inside a
joke ("This is Gary. Gary is about to have a bad day."), but titles say what you see ("a GOOMBA", "a Roblox NOOB").
If something happens because of an earlier episode, show it happening on screen instead (ep02's Goomba eats the mushroom).

Made with the `mvanim` kit (see README.md) from Mario Multiverse's art, sound and music.

## The channel: Multiverse Mayhem TV (@MultiverseMayhemTV)
A "network" that airs several shows in one shared multiverse:
- **Multiverse Mayhem** — the main cartoons (Mario chaos, the Roblox noob, crossovers).
- **Blubby & Friends** — Anthony's own mascot (a blue felt puppet blueberry, reference `art/source/blubby_reference.png`),
  presented as a mid-2000s kids' TV broadcast that's a little *off* (light mascot horror, older audience). Blubby is also
  getting a Roblox mascot-horror game (Dandy's-World style); the videos and the game promote each other.
- **Crossovers** tie it together: Blubby cameos in Mario episodes, the noob wanders onto Blubby's set, etc.
Every show still follows the rules below (standalone, two layers of humour, never made-for-kids).

## The rules of the show
The full checklist (story, Shorts, picture, sound, thumbnails, release) is in `README.md` → *Production rules*.
- **Signature sounds.** Each character keeps a small set of voice lines (`art/sfx/voices/<Who>/`) that repeat across
  episodes until they become catchphrases (SMG4's trick). The big library (`art/source/sounds/`) is for one-off gags.
  Family-friendly only; never other YouTubers' own edited clips (e.g. SMG4's).
- **Quality over quantity.** One good episode a week beats a flood. Characters always act and move (no standing
  around), every episode is clearly different; never mass-produce near-identical videos.
- **Kids AND adults.** Every episode has two layers: slapstick anyone gets (falls, bonks, transformations) and jokes
  for older fans (game history, glitches, "not invited to HD", internet/Roblox culture). Never "made for kids".
- **Title = the gimmick.** "Every time X does Y, Z happens" / "A ___ fell into Mario's world". The gimmick is visible in the
  first 3 seconds (cold open) and in the thumbnail.
- **Sound tells the story.** Use hard music cuts, game sound effects, and silence before a punchline. Short real voice
  clips can accompany bubbles. A transformation uses the voice of the form the viewer sees, including Wario, Waluigi,
  Kirby, and the Mario/Goomba swap. Stage the look toward the event, then time the reaction and dialogue to that beat.
- **Physical comedy beats text.** Falls, bonks, squashes, deaths with a 1-UP afterwards. For the jump gimmick,
  count each upward launch by Mario, including a stomp bounce. A stomp contact and a jump by Luigi while carrying
  Mario do not add to Mario's count.
- **One new thing per episode.** New character, new rule, or a new world — never all three.
- **Endings:** a funny twist or a teaser is fine, but the episode must already be complete without the next one.
  The end screen points at another episode.
- **Shorts:** each Short tells a complete story. Existing 9:16 episode cuts use the episode's markers.
- **Look:** polished animation and readable staging. Keep Game Boy dialogue black and white. Start with the cold
  open, then play the centered shared logo before the main story. The intro and end screen are reusable templates
  built on `mvanim/cards.py`.

## Cast
- **Verity** - Anthony's round yellow talking ball (Circle of Eggs; also the Verity Minecraft add-on lore: he comes out of a cardboard box, asks questions, and his face changes to a big, huge creepy smile when you get close). Our own pixel art from Anthony's references (`art/verity.py`): bright yellow, two tall oval eyes and a long thin smile on the side he faces, `Grin` = the huge toothy smile, plus his box (`VerityBox.png` / `VerityBoxOpen.png`). Hops instead of walking; talking face while speaking; a guy's voice: real clips in `art/sfx/voices/Verity/` (hi, yes, exactly, sixseven, melody, givesup, creeper, biome, four) + theme song `art/sfx/verity_song.mp3`.
| Character | Who they are | Running gags |
|---|---|---|
| Mario | The hero, cursed by whatever the episode's rule is | Overreacts; never wins cleanly |
| Luigi | Mario's brother | Never gets the power-up; wins by accident ("EZ"); "not invited to HD" |
| Toad | The friend | Dies first (pit, etc.), always has a 1-UP; laughs at Luigi |
| A Goomba ("Gary" in one-off jokes only) | The enemy who keeps losing | Comes back in every game style; gets stomped; sometimes gets revenge |
| The Noob (ep03+) | A Roblox noob who fell through a crack in the multiverse | Never changes style (he's not from here); "OOF" then respawns; T-pose solves problems; power-ups work on him his own way (Mega, Fire, Star Noob) |

Our own character art lives in `art/` (the noob is a real 3D model rendered to pixels by `art/noob3d.py`, so he can turn around).

## Episodes
| # | Title | Gimmick / new thing | Ends on |
|---|---|---|---|
| 1 | Every Time Mario JUMPS, the GAME Changes! | Mario's jumps switch game styles | A Goomba eats the mushroom |
| 2 | Every Time a GOOMBA Jumps, Mario Gets WEIRDER! | A Goomba's hops transform Mario | The Goomba and Mario swap bodies |
| 3 | A Roblox NOOB Fell Into Mario's World! | The noob (SNES / SMW style): respawns, Roblox physics, T-pose | A portal pulls Mario into Roblox |
| 4 | Mario VS Luigi, But Every Round Is a DIFFERENT GAME! | Best-of-5 races, a new game each round, live scoreboard | Wario Land: Wario VS Waluigi - WARIO WINS |
| 5 | Mario Meets VERITY! | Mario opens a box, Verity pops out: power-up bounce, 6 7, the song | Mario gets close - the HUGE smile - RUN! |
| - | *Idea:* Mario Fell Into ROBLOX! | Mario in a blocky obby world; now HE is the outsider | ? |
| 5 | *Idea:* Every Time the Noob Says "OOF"… | Each oof spawns another noob | ? |

Anthony's ideas (queued):
- **Mario Breaks YouTube** — Mario smashes out of the video player and ends up in the YouTube page itself (progress bar,
  skip-ad button, recommended videos, the scroll).
- **Mario × Brainrot** — Tung Tung Tung Sahur (wooden log with stick limbs and a bat; model him in 3D like the noob,
  reference to be saved as `art/source/tung_sahur_reference.png`) and other brainrot memes cross into Mario's world.
  Meme characters with unclear ownership: same fan-content risk as Mario.

- **Tung Tung Tung Sahur with his bat** chasing someone (brainrot, funny-scary). Two references from Anthony: a
  detailed pixel one and a minimal one; save them in `art/source/`.
- **Mario chased by the floating "Mario Teaches Typing" head** (feature episode). Build the head from Mario's own sprite
  head scaled up huge, with tracking eyes and a flapping jaw, so it stays in the game's art style.
- **The Mario Apparition / Wario Apparition** (Mario 64 creepypasta, feature episode): eyeless, darkened-palette Mario
  from our sprites; creepy-funny, close to the Blubby tone.

- **The big ARMY / WAR episode** (Anthony, Nov 30; later, not next): EVERY character from the game, the costumes
  included, as two huge armies facing off across a wide battlefield. Anthony's tone reference: "like the LEGO pizza
  deliveries" = **Michael Hickox Films' LEGO "Pizza Delivery" stop-motion series** (format + energy reference:
  a numbered run where each part escalates the chaos; watch one before writing beats). So: a **numbered run: Part 1, 2, 3, 4, 5, 6...** (each part still stands alone, per the standalone rule;
  confirm the details with him before writing beats; make our own take, not a copy). Ideas: a roll-call
  pan along the lines (the costume variety IS the joke), a charge, the classic cartoon dust-cloud brawl, a tiny
  standoff payoff (two leaders, one Goomba in the middle). Kit work it needs first:
  - **Costumes as actors:** the game has 165 costume sheets (`recovery/data/v7.8/Resources/Sprite/Costumes/Costume000-164.png`,
    plus our `Costume1003` (Noob) in `data/ours`). Add `ep.char(name, 'Mario', x, costume=N)` that draws Mario's frame layout from
    that sheet (check every costume uses Mario's layout; skip/flag any that don't), and a `costumes()` list for picking.
  - **Crowds:** an `ep.army(side, n, x0, spacing, rows)` helper that spawns dozens of actors in staggered rows (depth = z
    order + small y offsets), with staggered walk/run starts so they don't move in lockstep.
  - **Glitch checker at crowd scale:** crowd members need a crowd tag so crowd-vs-crowd `overlap` / `too_close` /
    `looks_away` / `edge_lurk` are skipped while the LEAD characters stay fully checked; and the pairwise checks
    must not be O(n^2) per frame (spatial buckets or a lower sample rate for crowds), or a 60-actor shot takes forever.
  - **Wide battle shots:** zoom 0.5-0.7 over a long level (300+ tiles), sprite-frame caching per costume, and a RAM /
    render-time test (one render at a time, 2-3 GB free on C:).
  - **Sound:** crowds are silent; one voice per beat (one-bubble rule); a crowd-roar from game SFX layered once, not per actor.
- **Anti-piracy episodes** (Anthony, Nov 30; later): the game "catches" a pirated copy and fights back, like real
  retro anti-piracy tricks - glitched/garbled art, enemies everywhere, Mario suddenly can't jump, the level loops,
  a fake error screen. Standalone ("Mario Played a PIRATED Copy..."), spooky-funny, payoff on screen (e.g. Mario
  buys the real copy, or Luigi was the pirate). Kit: `ep.glitch` / palette-swap / tile-scramble effects, a "no jump"
  pose (jump fizzles), enemy spam spawner.
- **Creepypasta episodes** (Anthony, Nov 30; later): a cursed level, a glitchy/corrupted Mario, wrong colours,
  sudden silence, a creepy costume (pairs with the Mario Apparition idea above). Channel-safe: spooky-funny, NO gore,
  never "made for kids"; jump-scares soft. Kit: per-actor palette shifts (darkened / inverted / eyeless), music
  slow-down or drop to silence, static/VHS overlay, flicker that stays within the `flicker` check's allowances.
- **Roblox world as a real Mario Multiverse style** (Anthony likes it): `art/themes/Roblox` follows the game's tile
  template, so it could ship as a custom style in Multiverse Revival (`data/ours`).

**Formats (Anthony, Nov 9) - rotate them so the channel never looks like one template:**
1. **"Every time X, Y happens"** - the core series (jumps, Goombas, coins...).
2. **"What if ___ was in Mario's universe?"** - crossovers: Tung Tung Tung Sahur, the noob, a Minecraft creeper,
   a Sonic-style speedster, Among Us-style crewmates (our own versions of meme characters, in the game's pixel style).
3. **"Mario meets ___"** - a guest drops in and chaos follows (Tung Tung Tung Sahur is the first pick).
4. **Challenges** - "Mario can't touch RED", "no jumping allowed", "every coin = bigger" (Short 1 already proves it).
5. **Mario VS Luigi** - head-to-head platforming races / mini-games through the same course, split screen or side by
   side, with a scoreboard (the HUD counter as the score); Luigi cheats, the course switches game styles mid-race,
   rematch teases. Works as Shorts (one race) and episodes (best of 5).

Next-episode ideas to pick from: Sonic-style speed gimmick, "Mario can't touch the color RED", a Minecraft-style block world,
"Bowser joins the team", a tournament between styles (SMB1 Mario vs NSMBU Mario).
