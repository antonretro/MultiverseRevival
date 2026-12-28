# Rebuilding the stages of neoarc's 2025 showcase

neoarc's showcase video of 2025-02-03 shows eight stages whose files are lost. neoarc and the makers (SanS1m0n, TheLBcats) said
yes to rebuilding them. These are the tools; the art they produce comes from the video and stays out of git.

| Stage | Maker | Style | State |
|---|---|---|---|
| Cinnamon Timbers | TheLBcats | Yoshi's Island | rebuilt |
| Emerging Emergency | SanS1m0n | SMW | best interpretation |
| The Pit of 100 | SanS1m0n | SMW frame, art from the video ("MarioBros" is a style we don't have) | best interpretation |
| A Pane in the Glass | SanS1m0n | SMW frame, art from the video | best interpretation |
| Honeycomb Hustle & Buzzle | TheLBcats | SMW | best interpretation |
| Futuristic Frenzy | TheLBcats | SMW | best interpretation |
| Prehistoric Panic | TheLBcats | SMW | rebuilt |
| Caliente Cavern | TheLBcats | SMW | best interpretation |

## Rules
1. Only what the video shows. Anything hidden (behind the HUD, off screen) is plain ground, and is listed.
2. Every stage gets a start, a goal, and a note where the shown part ends. It must be proven that it can be finished.
3. Art, in this order: the style's own sheets, Construct SMW, then the video. Blurry video pixels are cleaned by stacking many
   frames and by `kit/pixel.py`: a small palette, whole pixels, and the common tile where one was seen only once or twice. Where the
   video stays blurry the piece is drawn new in the same colours (Caliente's cave backdrop `kit/cc_back.py`, Honeycomb's ledges and
   clouds); Anthony allowed that on 2026-12-26.
4. No engine hacks for one stage. What a stage needs goes in as a general feature, checked against the original's code.
5. A normal player must get through: `python kit/reach.py <level>` checks every place with plain jumps (4 tiles up, 5 across). Steps,
   ledges and hearts added for that are ours: Caliente, Futuristic, Honeycomb and A Pane in the Glass. Hearts need the original's
   mode switch, AbilityFlag bit 0x1000: "InitialHP" / "MaxHP" alone do nothing (`kit/hearts.py` sets it).
   After an engine change run `kit/proofs.sh` (replays every route) and `kit/renew.py` for a route that no longer finishes.
6. Title "<name> (recreation)", creator "<maker> (recreated from neoarc's 2025 showcase)".

## Steps
1. `grab.py` reads the video at the game's own 426x240 (block centres of the 4.5x picture) at 10 frames a second.
2. `track2.py` follows the camera; `compose.py` lays all frames on one map (median, so moving things and the HUD vanish).
3. The sky layers scroll slower: find each layer's factor and stitch it on its own (`ct_layers`, `ct_sky`, `ct_final_bg`).
4. Read the map into tiles and objects (`ct_layout`). The ground pattern depends on RandomSeed: try seeds until all cells agree.
5. Pixel art pieces: find repeats, stack them, cut them out (`ct_match`, `ct_kit`, `ct_merge`, `ct_trim`), then place copies until
   the picture is explained (`ct_greedy`).
6. `ct_theme` writes the theme add-on (sheet, crates, sky, enemies), `ct_level` the level.
7. `cmp.py <tile> <tile>` puts the running game (left) beside the video (right); `hi.py` shows every video frame of one moment.
8. `route.sh <level>` proves the stage can be finished: `mvr_route_search` (tests/route_search.cpp) plays it over and over until it
   finds keys that reach the goal, then plays the same keys again. The result goes next to the scripts (`route.txt`).

The scripts carry the paths of the machine they were made on (C:/mvr_video/work); change them at the top.

Newer and better than step 1 and 2, for every stage after Cinnamon Timbers: `prehistoric_panic/grab2.py` samples the exact pixel grid
of the 1080p video and `pp_snap.py` fixes the camera on the ground's own texture. The map comes out pixel for pixel.
`pp_fix.py` turns the video's colours back into the game's (fitted on stock blocks). `pp_fr.py <frames>` shows the game beside the real
frame at the same camera. The test folder needs the style as players have it: v7.8 with v7.25 on top, not the old "DEMO2" pack.

## The shared kit (the last six stages)
`kit/kb.py` writes a stage from a stitched map: the video's own picture is the scenery, and invisible solid or one-way tiles, items,
creatures, doors and pipes lie on top. One script per stage (`fu` Futuristic, `cc` Caliente, `ee` Emergency, `ho` Honeycomb, `pa` Pane,
`pi` Pit); `*_art.py` cut out the creatures. `shots.py` photographs the running game, `go.sh <tag> "<stage>" <seconds>` searches for a
way to finish it (`<tag>.via` = way points, `stage:x,y` or `stage:x,y,key coins`), and a finish only counts if the same keys work again on a freshly loaded stage.
`library.py <stages> <data folder>` puts every unique creature on the editor's "Creatures" shelf (Resources/EnemyLibrary), so it can be
placed in any level and any style.
`crisp.py` turns the cut-outs into real pixel art: one game pixel per art pixel, hard edges, 15 colours per creature (the video's blur
leaves hundreds). `kb.write` does it for every stage. A creature that is a stock enemy does not go on the shelf: the Pit's tan Goomba
is SMB3's own, so the stage uses that sprite.

## The last six: what is not from the video
These are playable best interpretations, not pixel-exact copies. In all of them the goal, the ground around it, and the man with the note
are ours, because the video cuts away before the end.
- **Futuristic Frenzy:** what is behind the HUD, and the exact on and off times of the beams.
- **Caliente Cavern:** the way out of the cave. The lava columns' rhythm is measured, but where the HUD hid a column it is a guess.
- **Emerging Emergency:** the door that joins the two halves, and the small ice pieces, which are one size.
- **Honeycomb Hustle & Buzzle:** the top room with the goal and the two steps up to it, where the locked door leads, and four extra hives
  (one in the right shaft, three on the last climb): the video's player bounces 6 tiles off a hive, in our game it is 4.
- **A Pane in the Glass:** the glass block that shatters is made of five breakable blocks; pokeys stand still; the checkpoint is ours.
- **The Pit of 100:** only the rooms the video shows. In the original every beaten enemy counts and the last one gives the key; here the key
  comes from the room's red coins. The way back up is an ordinary door. The last room stands far right in the main area, because a level
  has four sub areas at most.

## The three big ones again, from the author's own 1080p videos
Honeycomb Hustle & Buzzle, Prehistoric Panic and Futuristic Frenzy were rebuilt whole from TheLBcats' own playthroughs (60 fps, every
room, all the way to the goal): `kit/ho3.py`, `kit/pr3.py`, `kit/fu3.py`; `video/` holds the scripts that measured them (camera, layers,
sprites, creature paths). What the sections above say about guesses in these three no longer applies.
- `kit/pack.py` makes a real theme of a finished stage: every ground shape, platform, post, log and mushroom in the stage's own art, the
  stage's background and colour. Eight themes: Futuristic, Futuristic Dark, Honeycomb, Honeycomb Night, Prehistoric, Prehistoric Hill,
  Prehistoric River, Prehistoric Sky. `kit/packlevel.py` writes one small level per theme to look at.
- The look a rebuilt stage itself uses (`<name>Stage`) is marked `"StageOnly": true`: it works, but the editor does not offer it.
- `kit/loop2.sh <tag> "<stage>" <rounds> <seconds>` searches for a way to the goal and goes on from its best game; `kit/check.sh
  <saved game> <level file>` says whether a saved game still finishes a level file.
- Ours in Futuristic Frenzy: the floor button right of the blue pipe opens the red blocks (in the video they open after a ground pound or
  the last key coin), and the bonus door's key comes from the area's red key coins.

## Prehistoric Panic, the first version: what is not from the video

- The last pink flower of the river, right before the high ledge (89.5, 7), is ours: a bounce in our game is half a tile too short
  for the ledge the video's player reaches from the flower before it.
- Everything right of column 80: the far side of the last rock, the floor, the goal, the talking man's text.
- The six rows above the picture: the ceiling, walls and pipe simply go on.
- One stomp beats a dinosaur, its baby or an egg; the plants can't be stomped. The video never shows either.
- Where the dinosaurs start, and how close Mario must be (80 px) for an egg to hatch. The baby does not hop out of the shell.
- What the ? blocks hold (coins), and whether the pipes lead anywhere (they don't).
- The butterflies' exact paths. Ground shapes the stage never uses are put together from the ones it does.
- Abilities: the "SFMB" preset, as in Cinnamon Timbers.

## Cinnamon Timbers: what is not from the video
- The first three tiles and row 0-1 above them (the HUD hides them), the last 25 tiles with the goal, the talking man's text.
- Two crates the player had already broken before they were in view; their size comes from the hole they left.
- The squashed and carried pictures of the green-shoed Goomba (the style's own, shoes recoloured).
- How high the leaves start.
- Pumpkins take two hits; in the video (a newer build) one is enough. Two is the weakest crate Demo 2.1 has.
- Abilities: the original editor's "SFMB" preset. The video shows its item box and ground pound, and no wall slide.

## Finish proofs
Each of the three levels has a saved game that reaches the goal, checked against the finished file with `kit/check.sh`: Honeycomb 21852 ticks (clock 999: the clock goes along through pipes now),
Futuristic 9839, Prehistoric 11692. The Prehistoric search found a real mistake: the river's last pipe stood one row lower than in the video, so nobody
could enter it.

## TheLBcats' other levels (asked for on 2026-12-26: all stages and themes)
No level files of these were found in the folders used for the trailer; the videos on the TheLBcats channel are the source.
| Video | Levels | Quality |
|---|---|---|
| Malicious Mangrove (2025-03) | 1 | 1026p, 60 fps |
| Christmas Level (2024-12) | 1 | 1080p, 30 fps |
| 4 SMB3 Levels (2023-05) | 4 | 1080p, 30 fps |
| 3 Levels From Me (2023-03) | 3 | 1080p, 30 fps |
| Shadow Puppets (2023-02) | 1 | 1080p, 30 fps |

### Peppermint Peak (the Christmas level)
`kit/pp.py` writes the level (5 areas) and three themes: Peppermint Peak, Peppermint Cave, Peppermint Ice Cave (snowfall, candy-cane vines, an
ice-cane goal). `video/pp/` cuts the pictures out of the video, `kit/ppcmp.py` puts level and video side by side. Creatures on the shelf: Jolly
Goomba, the Bowser ornaments (hanging, and going up or down), the glowing snowflakes.
The finish search works one area at a time: `kit/area.py` (way points `kit/pp0.via` .. `pp4.via`), `kit/join.py` joins the areas' games,
`kit/check_join.sh` plays the joined game on the whole level.
`kit/lite.py` writes the same level without pictures (searches about 3x faster), `kit/chain.py` searches the next room from the real joined game, and
`kit/winshots.py` plays a finishing game in the real program and takes pictures. Proof for this level: `routes/peppermint_peak.txt` (7970 ticks, start to goal). He needs the cloud in area four.

### Shadow Puppets and Malicious Mangrove
`kit/sh.py` and `kit/mm3.py` write the levels. Whole games, start to goal, on the finished level files: `routes/shadow_puppets.txt` (19215 ticks,
10 left on its clock of 800) and `routes/malicious_mangrove.txt` (8278 ticks). Creatures on the shelf: Curly Vine, Blue / Orange / Sleeping Wisp, Night Bud.
`kit/best.py` runs three searches on from a saved game and keeps the quickest, `kit/hand.sh` plays a few steps by hand, `kit/splice.py` puts saved
games one after the other, `kit/card.py` takes the pictures, `kit/shelftest.py` shows shelf creatures in another style.
The wisps must not be stomped (OnStomp 1): a Mario who landed on a flying star used to end the puzzle.

### Gravity Insanity, Moonlit Maroon, Boney Badlands ("3 Levels From Me")
`kit/gi.py`, `kit/mm.py` and `kit/bb.py` write the levels, `kit/gi_notes.md` and `kit/mm_notes.md` hold what the video shows. Proofs: `routes/gravity_insanity.txt`
(9,189 ticks, three hearts for the whole level), `routes/moonlit_maroon.txt` (9889 ticks). Moonlit's boss room counts nine numbers with a real shell that breaks one brick under the floor at every
bounce; the shell then takes the key coin and the key opens the door. That needed one engine fix: a shell in a gap one block high still breaks the brick it hits.
Boney Badlands has a clock of 800 (500 in the video). Proof: `routes/boney_badlands.txt`, 12,668 ticks.

### Ventilation Venture and Entangled Citadel ("4 SMB3 Levels")
- `kit/vv.py`: light rooms and their dark twins inside the vents. The fire gates are ON/OFF blocks, and the switch changes every room he has been in.
  Proof: `routes/ventilation_venture.txt` (19,086 ticks of its clock of 999). `kit/vvseq2.sh` searches it leg by leg.
- `kit/ec.py`: the art is measured pixel by pixel from the 1080p video, the sky towers are redrawn from one clean tower, the clouds are the style's own.
  The trick of the level is that one block under every upside-down vine runs a floor nobody sees. Half-block ledges are still Lifts whose deck the theme hides.
- Ours in Entangled Citadel: the three red coins give the key (in the video a Koopa's shell leaves one in the goal room, which our enemies can't do), and the left
  pipe of the goal room leads back to the first area, so nobody gets stuck without the coins.
- Entangled Citadel has a clock of 800 (500 in the video). Proof: `routes/entangled_citadel.txt`, 12,321 ticks.

### Mirrored Mansion ("4 SMB3 Levels")
- Five areas: outside, House 1, the hall, House 2, the wing. Steps: `mastitch.py`, `maart.py`, then `bash kit/ma_all.sh` (`mafix`, `masky`, `mabrk`, `ma`).
- The houses are walked twice. The dark way back is a second, darkened copy further right in the same area, with the face blocks turned round.
- Ours: the tops of the sofa and the plant pots can be stood on, and the clock is 999. The Giant Boo is a custom creature; the ring of Boos is the game's own.
- Proof: `routes/mirrored_mansion.txt`, 19,657 ticks. It was found leg by leg with `kit/maseq.sh`, `kit/hand.py` (hand-made ends) and `kit/keep.py`.
- How to search: `kit/onward.py` plays on from a saved game, `kit/where.sh` shows where the best game stands. Way points on ledges need a small radius
  (`stage:x,y,0,10`) a little above the ledge, or a jump that only brushes it counts.

### Until Death Do Us Part ("4 SMB3 Levels")
- Two areas: the graveyard with the crypt under it, and the long crypt. Steps: `udstitch.py`, `udart.py`, `udbones.py`, `udfix.py`, then `ud.py`.
- Hearts mode: he starts with one, at most two. A grave with a heart tells a joke (Up), then blows up: it takes a heart and the orange
  blocks next to it, or makes a vine grow. So a Heart Container comes before every grave that has to go.
- Heart Containers float where they are put (`MVRStill`, ours), as in the video.
- Ours: the giants are custom creatures that are already there (in the video one climbs out of a grave), the title is lighter (nearly black in
  the video) and the clock is 900. The container over the first spike field hangs one tile lower, so a normal jump reaches it.
- `ud2h.py` makes a test copy for search tools built before hearts went along through pipes.
- After a hit he is safe for 240 ticks: long enough to run over a field of spikes, or for the blast of a grave to cost nothing more.
- Proof: `routes/until_death_do_us_part.txt`, 14,826 ticks. `kit/ud_all.sh` runs every step after the stitching.
- `kit/scan.py` tries one hand-made end with many waiting times, for a jump or a talk that has to come at the right moment.

### Themes for the editor out of these stages
- `pack.make` (all styles): `gi.py` Gravity Station, Gravity Shaft; `bb.py` Badlands, Badlands Cave; `udpack.py` Space Station, Castle Ruins, Haunted
  Mansion, Haunted Mansion Night, Crypt, Graveyard. `remake=` builds every shape of ground from a few pieces by rule, for stages that never show most shapes.
