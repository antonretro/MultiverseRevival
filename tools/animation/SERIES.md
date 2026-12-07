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

## Lore (DRAFT, waiting for Anthony's OK: do not put lore scenes in an episode until he approves)
One grand story behind all the crossovers, told ONLY through background clues. Every episode still stands alone: a new
viewer must enjoy it with zero lore ("a Roblox NOOB fell into Mario's world" is a complete story). No "previously on",
nobody explains the plot, nobody says the word "Cursor" until the finale. A fan who watches them all spots the same
clues each time. (Anthony, 2026-12-07: "the mouse to me should be the player", the one in control of everything downloaded
on the computer or device.)

### The force: THE CURSOR (the Player)
- **Who it is:** the mouse cursor, i.e. the PLAYER, the person at the computer who controls everything installed on the device.
  The multiverse is the player's computer: games are windows and folders, characters are things that can be picked up.
  General concept only: our own take, NOT Alan Becker's Animator vs Animation look (no stick-figure hand-drawn style,
  no copied designs or gags).
- **Look (ours, pixel art):** a chunky pixel arrow in the Mario Multiverse editor's own look (the same pointer / grab-hand the
  level editor uses), white fill, black outline, a small Mario-red edge. States: ARROW (idle), HAND (grab), a spinning WAIT
  circle (when it is busy or something is "loading"), and a click ring. It has no face and never speaks. Sound: a soft
  click, a "drag" whoosh, the Windows-style ding is NOT used (own clicks only).
- **What it does:** it DRAGS things. It picks a character up by the head, carries it between windows, folders and games,
  and drops it somewhere else. It can also right-click (a tiny menu pops up), delete, rename and resize.
- **Good or evil? Never decided (open thread).** Sometimes it helps (drops in a power-up, drags someone out of danger,
  un-freezes the game); sometimes it pranks (drags, deletes, renames, resizes someone to tiny). Every episode may show
  either side. Nobody in the world knows which it is.

### Why the portals open
- A portal is the **Drag**: a swirl (dark violet, bright violet, cyan, white core) that opens where the Cursor drops
  something, always with the same glitch flicker and the "magic blast" sound first. The Cursor is dragging someone from one
  window or game into Mario's world.
- Mario's world is where the Cursor keeps dropping things because it is the player's most-opened game (the Multiverse:
  28 styles, always changing). Everything lands there.
- Characters never choose to arrive; they are dragged. Only the Cursor decides.

### Why the Roblox town is empty (the first clue)
- The cold open (recorded in Roblox Studio) is a classic Roblox town: baseplate, houses, trees, a spawn pad. Nobody is
  there. The Cursor dragged everyone else to the **Recycle Bin**.
- The Noob is the last one left. He was wandering around, saw the weird portal, and the Cursor then dragged him through it
  into Mario's world (his arrival is the Drag). He does not understand what happened ("where is everyone?").
- The viewer sees: empty town, a cursor arrow glimpsed once, "1 player" in the player list, a swirl.

### Recurring clues (the same in every episode)
1. **The swirl.** Any portal looks and sounds exactly the same (the Drag).
2. **The arrow.** A small pixel cursor glimpsed in the background or on the edge of the frame, or a click ring / a faint
   drag-trail where someone was moved.
3. **The Recycle Bin.** A little bin icon somewhere in the background (a world, a sign, a corner), and in later episodes a
   bin that is NOT empty.
4. **The drop shadow.** The last seconds of a crossover episode: someone is carried by the head by the cursor into a swirl.

### Arc outline (each episode keeps its own complete story)
Act 1, ARRIVALS (one new character per episode; each is dragged in for a different reason):
1. ep03 **Noob**: last player of a town the Cursor emptied into the Recycle Bin; dragged into Mario's world. End: a
   portal opens and the cursor carries Mario in (a prank drag), then drops him back. (Helpful or prank: unclear.)
2. ep05 **Verity**: dragged in inside his cardboard box ("a file").
3. **Steve** (blocky miner world): his world is dragged to a folder in chunks; he ends up in Mario's world.
4. **Blubby**: his kids' TV show is dragged out of its window onto Mario's desktop.
5. **Other Roblox townsfolk**, one per episode (Guest, Bacon Hair and others), in the Noob style: more of the people dragged
   to the Recycle Bin, pulled back out one at a time (the Cursor "undeletes" them: a good act?). Each is a new 3D model
   built from `art/noob3d.py` (copy it, change the parts, colours and hair), like the Noob. NOT built yet.
Act 2, THE PATTERN (still standalone; the clues get bigger): the crossovers notice they all arrived the same way and that a
cursor is always nearby. The Noob finally says "I think everyone is in the bin". The Cursor is seen once from behind.
Act 3, **HOLIDAY SPECIAL: the finale** (Christmas / New Year): at midnight on New Year's Eve the Cursor right-clicks the
Recycle Bin and opens "Empty Recycle Bin" / "Delete All" for every dragged character and every world. Everyone teams up
(Mario, Luigi, Toad, the Noob, Verity, Steve, Blubby, the townsfolk...) against the Cursor: a player cannot be reasoned
with, but it can be distracted, frozen (the WAIT circle) and out-played. They win by changing too fast to be selected
(style switches, power-ups, Roblox physics, Verity's grin). The bin is restored; the ending leaves the Cursor's side open
(helpful or evil, the story never says). Ends on a countdown to the new year. The finale is a complete story for a new
viewer (a giant cursor wants to delete everyone; they stop it).

### Clue plan for ep03 (the Noob)
- **Cold open (Roblox Studio clip):** the town is empty and quiet; the player list says "1 player"; a small cursor arrow
  glimpsed once on the baseplate or in the sky, moving across the empty street; a Recycle Bin sign somewhere. The clip ends on
  the portal.
- **End of the episode:** the portal pulls Mario in; the cursor arrow carries him by the head into the swirl (one second).
  Nobody in the cast comments.
- **Not in ep03:** any explanation, the word "Cursor", the finale.

## Canon (the continuity bible: READ before writing an episode, APPEND after)
**Rule:** before writing, read this section. After finishing, append new facts here and check that none contradicts an
existing fact. A thing that is not in Canon is not fixed yet; do not rely on it. Mark each fact with the episode it was
first shown in. "planned" = decided by Anthony's lore but not yet shown on screen.

### Fixed facts
| # | Fact | First seen |
|---|---|---|
| C1 | Mario's world is the Multiverse: its game style can change at any moment | ep01 |
| C2 | The cast: Mario, Luigi, Toad (dies first, has a 1-UP), a Goomba. Never named in titles | ep01-02 |
| C3 | Portals are Drags: always the violet/cyan/white swirl, always preceded by a glitch flicker and the magic-blast sound | ep03 |
| C4 | The Cursor (the Player) is a pixel arrow with no face, never speaks, and controls everything on the device: it drags, drops, deletes, renames, resizes | planned |
| C5 | Whoever is dragged does not choose to go: only the Cursor decides | planned |
| C6 | The Noob came from an emptied classic Roblox town; he was the last player left; the rest are in the Recycle Bin | ep03 (planned canon) |
| C7 | The Noob keeps his Roblox look and sounds in every style; power-ups work on him his own way | ep03 |
| C8 | The Cursor is neither confirmed good nor evil: it both helps (power-ups, undelete) and pranks (delete, drag) | planned |
| C9 | The Recycle Bin holds deleted characters/worlds; anything in it can be restored until it is emptied; emptying it is permanent | planned |
| C10 | The Cursor cannot be reasoned with or talked to: it only reacts to being distracted, frozen (WAIT circle) or out-changed | planned |
| C11 | Mario was dragged into a portal at the end of ep03 and returned | planned |
| C12 | Verity arrived in a cardboard box ("a file") | ep05 |
| C13 | Nobody in the cast knows what the Cursor is until Act 2 | planned |
| C14 | The Cursor is our own design (editor-style pixel arrow); nothing copied from other animations or from a company's art | planned |

### Arrivals (who came from where, in which episode)
| Character | World | Arrived in | Why |
|---|---|---|---|
| The Noob | Roblox baseplate town | ep03 | Last one left after the Cursor emptied the town into the Recycle Bin; dragged through a portal |
| Verity | a file / a box | ep05 | dragged in, still in his box |
| Steve, Blubby, Guest, Bacon Hair... | see Arc outline | not yet | not yet |

### Who knows what
- Viewers: only what each episode shows. New viewers never need Canon.
- Mario, Luigi, Toad: they know weird visitors keep arriving; nobody knows what the Cursor is (until Act 2).
- The Noob: knows his town emptied and he left through a swirl; thinks "everyone is gone", not why. Does not know the Bin.
- Verity: knows he was in a box; says nothing useful (his answers are questions).
- The Cursor: knows everything (the Player controls the device) but never says anything.

### Open threads (to be paid off; add new ones here)
1. Is the Cursor good or evil? (left open on purpose; the finale does not answer it)
2. Where did everyone in the Roblox town go? (the Recycle Bin; the Noob learns it in Act 2)
3. Why does Mario's world get most of the drops? (it is the Player's most-played game)
4. Why does Verity grin when you get close? (unresolved)
5. Who else is in the Recycle Bin? (Guest, Bacon Hair, Steve, Blubby...)
6. What happens to a character the Cursor deletes for good? (never shown before the finale)
7. Does the finale air in Dec 2026 or Dec 2027? (depends on how many arrivals are done)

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
    plus our `Costume165` in `data/ours`). Add `ep.char(name, 'Mario', x, costume=N)` that draws Mario's frame layout from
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
