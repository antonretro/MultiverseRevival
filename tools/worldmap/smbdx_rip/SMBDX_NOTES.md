# Super Mario Bros. Deluxe (GBC, USA/Europe Rev 1) - reverse-engineering notes

Findings from running Anthony's own ROM headless in PyBoy (2026-12-02). Kept for the future SMBDX decomp / recomp
(widescreen, native 3DS, multiplayer) and for the Revival Adventure world map. No Nintendo data in this file.

## Tools
- PyBoy (pip, in `C:\mvr_tmp\pyboy_env`), always `python -I`. `pb.memory[bank, addr]` reads VRAM bank 0/1;
  BG palette RAM via `memory[0xFF68] = i; memory[0xFF69]` (BCPS/BCPD), 8 palettes x 4 colours, 15-bit BGR.
- Scripts here: boot.py (button sequences + frames), dumpbg.py (full CGB BG render), tilesheet.py (both VRAM tile banks in
  their palettes), findx.py / tryx.py (find a RAM byte by behaviour), clear11.py (clear 1-1 by warping to the flagpole),
  diff12.py (RAM diff of two save states), tryprog.py, ripall.py (every map node of every world).

## Boot / menu flow (frames at 60 fps)
- ~600 frames to the title. Start -> mode menu (Original 1985 / Challenge / VS Game, Records / Album / Toy Box).
- A -> Select File (3 files, "NEW"). A -> the world map ("WORLD 1-1"), which waits. A again -> the level.
- Press A only ~240 frames after the map appears (inputs during its fade-in are ignored).

## RAM (WRAM, file "Original 1985")
| Address | Meaning | How found |
|---|---|---|
| 0xC163 | progress: world * 4 + level (0 = 1-1, 5 = 2-2, 31 = 8-4); the map draws Mario / the label from it | diff before / after clearing 1-1; poke 5 -> map "WORLD 2-2" |
| 0xC162 | changed 0 -> 1 with 0xC163 on the 1-1 clear (level-in-world or a copy) [unconfirmed] | same diff |
| 0xC160 | the CURRENT level's world (reloads the level's area live when poked; the map ignores it) | poke test |
| 0xC1EE | Mario's x page (256 px pages) in a level; 11 in 1-1 = the end staircase, 12 = past the flagpole | monotonic scan + poke |
| 0xC168 | a game-mode / scene byte (pokes jump to other screens: title, "Super Mario Bros. Since 1985") | poke test |
| 0xC1B1 | changes the scene too (pokes -> the "Since 1985" screen) | poke test |
Other bytes that went 0 -> 1 on the 1-1 clear (unexplored): C00B C00F C013 C017 C18E C1A9 C1D8 C1EC C1F3 C380 D186 D294 D2A3 D2A4.
The save file (SRAM A000-BFFF) did not change on a 1-1 clear (saved later, maybe at world end).

## World map screen
- LCDC 0x87 (BG map 0x9800, tiles 0x8800 signed mode), SCY 112, SCX 0. Black screen, "WORLD x-y" label at the top, the map
  in a 160 x 64 strip (20 x 8 tiles) at screen y 32, lives ("x 5") and the CLEAR LIST below.
- The level dots, castle, hills, water and paths are BG tiles (World 1 uses 62 tiles, bank 0); Mario is an OAM sprite.
- One strip per world (shown for that world's 4 levels); the strip changes per world (0xC163 / 4).

## Levels
- 1-1 flagpole: page 12 (x ~ 3160). Warping to page 11 then holding Right and jumping every 24 frames climbs the staircase
  and grabs the pole; the clear returns to the map ~1100 frames later with progress + 1.
- Lives drop by 1 when the timer runs out (~11000 frames with no input).
