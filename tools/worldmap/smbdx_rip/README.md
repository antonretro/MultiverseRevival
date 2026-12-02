# SMB Deluxe world map rip

Tools to rip the Super Mario Bros. Deluxe (GBC) overworld from the player's own ROM with PyBoy (headless), for a
data-driven Adventure world map (Data/WorldMaps/<mapId>/: images + JSON nodes/paths; never in git).

Setup: `python -m venv C:\mvr_tmp\pyboy_env` then `pyboy_env\Scripts\python -m pip install pyboy pillow`. Run every script with `-I`.
- boot.py        boot the ROM, press a button sequence ("start:120,a:120,..."), save a frame after each step.
- dumpbg.py      reach the World 1 map (start, A, A) and render the whole CGB BG map (both VRAM banks, attributes, BG palettes).
- findworld.py / tryvals.py   poke a RAM address at the file-select screen and look at the map.
- scanworld.py / scansram.py  brute-force WRAM / SRAM for the byte that changes the map's "WORLD x-y" label.
- ripnodes.py    per value of a RAM byte: the map's BG strip (no sprites), SCX/SCY, Mario's OAM spot.

Findings so far:
- The map screen: black, "WORLD 1-1" label, a 160 x 64 map strip (BG rows 18-25 at SCY 112), lives and CLEAR LIST below.
- The level dots are BG tiles; Mario is a sprite. The overworld is one continuous map across the 8 worlds (it scrolls).
- 0xC168 is a game-mode byte, not the world. The world number was not found in WRAM (zero bytes); the SRAM scan was not finished.
Next: finish the SRAM scan (or play 1-1 to a save and diff RAM), then stitch the strips into one panorama + node JSON.

## Making the map (done 2026-12-02)
1. `ripall.py`: from a save state on the 1-2 map (made by clear11.py), sets the progress byte 0xC163 to 0..31, enters the level,
   lets the timer run out, and dumps each node's map screen, full BG layer and Mario's sprite spot -> C:\mvr_tmp\smbdxip.
2. `stitch.py`: each world's picture = its BG strip (160 x 64) with nothing cleared (world<N>.png) and with 3 levels cleared
   (world<N>_done.png); node spots from Mario's sprite -> stitch.json.
3. `build_map.py [out]`: writes the data-driven definition (map.json + pictures) to
   `Downloads\Multiverse Revival\Data\Demo 2.1\WorldMaps\smbdx` (a game data folder: Nintendo art, never git). Paths are traced
   over the sand tiles between nodes (relaxed for bridges; an L-shaped walk where no route is found); each world gets a hidden exit
   right of its castle to the next world. The game loads it with worldmap::loadById(dataDirs, "smbdx").
