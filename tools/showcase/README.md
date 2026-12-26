# Rebuilding the stages of neoarc's 2025 showcase

neoarc's showcase video of 2025-02-03 shows eight stages whose files are lost. neoarc and the makers (SanS1m0n, TheLBcats) said
yes to rebuilding them. These are the tools; the art they produce comes from the video and stays out of git.

| Stage | Maker | Style | State |
|---|---|---|---|
| Cinnamon Timbers | TheLBcats | Yoshi's Island | rebuilt |
| Emerging Emergency | SanS1m0n | SMW | to do |
| The Pit of 100 | SanS1m0n | "MarioBros" (a style we don't have) | to do |
| A Pane in the Glass | SanS1m0n | "MarioBros" | to do |
| Honeycomb Hustle & Buzzle | TheLBcats | SMW | to do |
| Futuristic Frenzy | TheLBcats | SMW | to do |
| Prehistoric Panic | TheLBcats | SMW | to do |
| Caliente Cavern | TheLBcats | SMW | to do |

## Rules
1. Only what the video shows. Anything hidden (behind the HUD, off screen) is plain ground, and is listed.
2. Every stage gets a start, a goal, and a note where the shown part ends. It must be proven that it can be finished.
3. Art, in this order: the style's own sheets, Construct SMW, then the video. No drawing by hand. Blurry video pixels are cleaned by
   stacking many frames and cutting the result to a small palette.
4. No engine hacks for one stage. What a stage needs goes in as a general feature, checked against the original's code.
5. Title "<name> (recreation)", creator "<maker> (recreated from neoarc's 2025 showcase)".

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

## Cinnamon Timbers: what is not from the video
- The first three tiles and row 0-1 above them (the HUD hides them), the last 25 tiles with the goal, the talking man's text.
- Two crates the player had already broken before they were in view; their size comes from the hole they left.
- The squashed and carried pictures of the green-shoed Goomba (the style's own, shoes recoloured).
- How high the leaves start.
- Pumpkins take two hits; in the video (a newer build) one is enough. Two is the weakest crate Demo 2.1 has.
- Abilities: the original editor's "SFMB" preset. The video shows its item box and ground pound, and no wall slide.
