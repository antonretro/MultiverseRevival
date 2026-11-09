# Multiverse Mayhem — Episode 1 plan and status

Channel name: **Multiverse Mayhem**. Episode: **"Every Time Mario JUMPS, the GAME Changes!"** (~3:00 main, 16:9) + a Shorts cut (≤55 s, 9:16).
Original art and sound are read from `recovery/data/v7.8/Resources` and never copied into git.

## Status (2026-11-09)
Script lives in `episodes/ep01_every_jump.py` (main ~1:54, Short ~52 s). Kit docs: `README.md`; recipe: skill `multiverse-mayhem-episode`.
The beats below are the plan; the script is the truth where they differ.

## Running gags
- Only Mario's jumps change the game. Luigi tries it: nothing happens (NotCorrect buzzer).
- Gary the Goomba: stomped, comes back in every new style, keeps following Mario.
- In the HD styles (NSMB/NSMBU/NSMBWii) Luigi and Toad stay 8-bit: those style packs never had their art. Caption: "NOT INVITED TO HD".
- Jump counter HUD + the current game's name pops up on every switch. The music hard-cuts to that game's Overworld theme.

## Beats (main)
1. Cold open 0:00–0:06: rapid switches SMB→SMW→NSMBU→WarioLand (Mario becomes Wario "?!"). "EVERY JUMP = A NEW GAME". Logo: ? block reveals MULTIVERSE MAYHEM (Coin).
2. Mushroom 0:08–0:30 (SMB): Mario hits a ? block, gets the "?" mushroom (item 27), PowerUpWeird, shake, nothing… shrug. Jumps → SMB3. Luigi tests it → buzzer.
3. Gary 0:30–1:05: stomp in mid-switch → SMW (Pressed + Combo1); jump off → NSMBU, Gary pops back up; Luigi and Toad still 8-bit. Stomp again → Yoshi's Island, Gary angry.
4. Don't jump 1:05–1:40: "RULE: DON'T JUMP". Tiny hop → SML2 (Game Boy grey). Pit: Luigi carries Mario across (CarryIdle), "LOOPHOLE" + ClapLong. Mario celebrates with a jump → City (suit and fedora): "MARIO HAS GONE CORPORATE".
5. Chaos 1:40–2:10: Gary returns with friends; a switch every half second: CandyArcade (Mario is a blue cat), MarioInKA (Luigi is KIRBY), SMB2, SMBS ("MY EYES"), NSMB, SMA4… Combo1–7 → 1UP.
6. Wario 2:10–2:40: lands in WarioLand, music stops, everyone is Wario. "WAH". Panic jumps back to SMB1, relief, 1UP.
7. Ending 2:40–3:00: Gary eats a second mushroom, hops, glitch → "TO BE CONTINUED". End card: "Next time: every time GARY jumps…" + subscribe.

## Shorts cut (9:16, view 216x384 → 1080x1920)
Hook text → mushroom → SMB3 → Gary stomp/respawn (NSMBU 8-bit Luigi) → Luigi = Kirby → corporate Mario → Wario punchline → "Part 2?"

## Asset ids (root sheets)
Tiles: brick 1, ? 2 (animated 160–163), used 5, hard 6, pipe head 14/15, body 30/31, ground 121 → auto-tiled 184–254.
Enemy: goomba 0,1 / flat 2; koopa 5,6 shell 7; bowser 104–107; boo 122. Item: coin 1,13,14; mushroom 2; 1up 3; mystery 27.
Sounds for switches: MagicBlast 0.42 s, SceneCut 0.31 s, CircleOut 0.78 s, PowerUpWeird 1.08 s.
