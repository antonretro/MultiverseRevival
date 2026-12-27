# The 2.0 trailer
Every picture is the real game, filmed hidden; the cuts sit on the beat of "Sunset" (Construct SMW, 128.5 bpm).
1. Film: `film1.py`, `film3.py` (levels and special scenes), `styles2.py` (one run in every style), `s64.py` (Mario 64 in 3D),
   `edpic.py` (the editor filling up), `walk.py` (Wonder), `rec.py` (the level bot plays, 1080p).
2. `trailer.py seg <n>` renders one scene, `sound.py` makes the sound, ffmpeg joins them.
Paths are the ones of the machine it was made on. Footage, music and the video itself stay out of git.

Filming 3D styles (SM64, Wonder): set `MVR_B3_BUDGET_MS=0`, or a busy computer makes the game fall back to the flat background mid-shot.

The opening wall and the old and new levels (second cut):
- `wallfilm.py` films a second of play from every different level in the data folders (487; four ways to start, it keeps the one where the
  player keeps moving). `wall.py` lays 361 of them out, best ones in the middle, and draws the zoom. `trailer.py` scenes 0, 1 and 11.
- `mix.py` names the picked levels, `runs.py` finds a clean run in each by trying short random games, `runfilm.py` films it. Makers and titles
  come from the level files; the year comes from the id in the file name, and is left out where there is none.
