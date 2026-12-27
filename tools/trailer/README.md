# The 2.0 trailer
Every picture is the real game, filmed hidden; the cuts sit on the beat of "Sunset" (Construct SMW, 128.5 bpm).
1. Film: `film1.py`, `film3.py` (levels and special scenes), `styles2.py` (one run in every style), `s64.py` (Mario 64 in 3D),
   `edpic.py` (the editor filling up), `walk.py` (Wonder), `rec.py` (the level bot plays, 1080p).
2. `trailer.py seg <n>` renders one scene, `sound.py` makes the sound, ffmpeg joins them.
Paths are the ones of the machine it was made on. Footage, music and the video itself stay out of git.

Filming 3D styles (SM64, Wonder): set `MVR_B3_BUDGET_MS=0`, or a busy computer makes the game fall back to the flat background mid-shot.
