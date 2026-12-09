---
name: multiverse-levelbot
description: Record a video of Multiverse Revival's level bot playing a level and send it to Anthony. Use when he says "level bot this level", "/level bot <level>", "bot play <level>", "record the bot", "watch the bot play", or asks whether the bot can beat a level and wants to see it.
---

# Level bot video

The editor's level bot ("Watch bot play") plays a level hidden, and the game's own recorder (`--record`) writes the video with
the game sound. One command does it:

```
python -I tools/levelbot_video.py "<level file or name>" [settings]
```

Run it from a checkout that has `tools/levelbot_video.py` (claude/b6-levelbot or newer; the main checkout once merged). It
picks the newest build that knows `--bot-watch` / `--record` / `--bot-result` (`E:\mvr_c\*\build\MultiverseRevival.exe`, the
repo `build\`). Use the Bash tool with `run_in_background: true` and a long timeout: a run takes about as long as the bot plays
(up to 3 tries, at most 5 minutes each), plus a few seconds of encoding.

## Input

- A path to a `.sfmb_map` / `.map`, or a name. A name is a case-insensitive part of the file name, searched in the built-in
  levels (`Downloads\Multiverse Revival\Data\*\Resources\Map`), the Discord archive (`E:\mvr_tmp\parity\levels\discord`,
  `downloaded`, `builtin`) and My Levels (`Downloads\Multiverse Revival\MyLevels`). `--list <name>` shows the matches first.
  "This level" with no name: use the one he just sent or talked about; if there is none, ask which.
- Optional bot settings (they go into a copy of the level, never the original):
  `--character Mario|Luigi|Toad|YellowToad`, `--power 0..4` (Small, Super, Fire, Ice, Raccoon), `--skill 0..2` (Rookie,
  Normal, Expert), `--effort 0..2` (1, 3 or 8 tries), `--time 0..2` (1, 2 or 5 min a try), `--collect on|off` (coins, ? blocks,
  power-ups; on by default when watching), `--spin`, `--pound`, `--wall`, `--no-goals`.

## Output

- `E:\mvr_tmp\levelbot\<level>.mp4`: 1280x720, 60 fps, with the game's music and sound effects (silent only if the mixer
  could not open). The watch stops after the first try that clears.
- The script prints the verdict in the editor's own words ("Yes! The bot beat it in 95 s (try 1 of 3)." / "The bot got stuck:
  ..."), `Result: cleared / not cleared`, and the video's length. Exit code 0 = cleared.

## Then

1. Send the MP4 to Anthony with **SendUserFile**, with one caption line: the level, the verdict, the length.
2. If it did not clear, say where and why (the verdict text) in one or two lines. Fixing the bot is a separate job
   (`game/editor/LevelBot.cpp`; probe: `build\mvr_levelbot_probe <level> <data folders> --tries 3 --every 60 [--map map.txt]`).

## Rules

- Never write to `Downloads\Multiverse Revival Release`. The script writes only to `E:\mvr_tmp\levelbot`.
- Never close Anthony's running game (`Downloads\Multiverse Revival\MultiverseRevival.exe`). The script only stops the process
  it started itself (on its timeout); never kill MultiverseRevival.exe by name.
- One recording at a time (each runs a whole game).
