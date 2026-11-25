# SMW ROM-hack soundtrack ripper (AddmusicK)

Rips every AddmusicK (AMK) song of a Super Mario World hack into looping OGG files with loop points,
using only Mesen2 (headless test runner), a home-made SPC renderer, Python and ffmpeg.

## Files

| File | What it does |
|---|---|
| `dump_spc.lua` | Mesen2 test-runner script. Boots the ROM to the title screen, savestates, then for each song number: reloads the state, clears AMK's "current song" ($7FB000), writes the request to $1DFB (SA-1 hacks: BW-RAM offset $1DFB), waits until all voices are silent (old song stopped / new song uploading) and dumps a v0.30 `.spc` at the exact moment the new song writes its first key-on (KON), so the intro is complete. Optional `trace=N` logs key-ons + envelopes for N more frames (validation). |
| `run_dumps.sh` | Runs `dump_spc.lua` in batches of 12 songs (the test runner quits after ~100 s wall time). |
| `trace_spc.lua` | Plays a `.spc` directly in Mesen2 and logs key-ons/envelopes; used as the reference when validating `spcrender`. |
| `spcrender.cpp` | SPC700 CPU + S-DSP emulator (BRR, gaussian interpolation, ADSR/GAIN with the shared rate counter, noise, pitch modulation, 8-tap FIR echo, timers). Renders a `.spc` to a 32 kHz stereo WAV and logs every voice key-on. |
| `rip_smw_hack.py` | Renders each `.spc`, finds the loop from the key-on log (refined on band spectra), resamples to 44.1 kHz, encodes OGG Vorbis q5 with LOOPSTART/LOOPLENGTH/TITLE/ARTIST/ALBUM, writes `<name>.bgm` ({"LoopBegin": ms, "LoopEnd": ms}) and a report. |
| `make_names.py` | Writes the names JSON (SMW song-slot roles 01-28, extra names, else "Song XX"). |
| `write_credits.py` | Writes `credits.json` and `quality.txt` for an output folder from the rip report. |

## How to run

```
# 0. Portable Mesen2 copy (never the user's own install): Mesen.exe, MesenCore.dll, libHarfBuzzSharp.dll,
#    libSkiaSharp.dll + settings.json with "AllowIoOsAccess": true and "ScriptTimeout": 100.
# 1. Build the renderer
C:\mingw64\bin\g++ -O2 -std=c++20 -o spcrender.exe spcrender.cpp
# 2. Dump songs (song numbers in hex; sa1=1 for SA-1 hacks; boot = frames until the title screen plays)
bash run_dumps.sh "<rom>" "E:/mvr_music/spc/<Game>" "<Game title>" 420 0 01 02 03 ... 53
# 3. Names, render + loop + encode
python make_names.py
python rip_smw_hack.py --spcdir E:/mvr_music/spc/<Game> --out "E:/mvr_music/out/<Game>" --album "<Game title>" --names names_<game>.json --jobs 2
# 4. Credits + quality table
python write_credits.py --out "E:/mvr_music/out/<Game>" --game "<Game title>"
```

Song table: AMK's ROM block starts with `@AMK`; the 3-byte pointer at +8 is the song pointer table
(3 bytes per song, songs 01-09 are global/in-engine, 0A+ local, each pointing just past a RATS "STAR" tag).
The SNES-side request code may cap the number (Twelve Magic Orbs: requests >= $7F are turned into $FF = fade).

Notes: loops are detected from the music itself (key-on sequence), so LOOPSTART is where the music
really repeats, with sample-accurate cut points; tiny (< 5 ms) tempo jitter between passes is normal for AMK.
