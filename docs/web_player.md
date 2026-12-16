# Web player (proof)

Goal (post-1.0 idea): a "Play in browser" button on levels.antonretro.com that loads only the one stage's theme files.
This branch is the first proof only: one built-in CandyArcade stage (Abacta's CandyNights pack), play only, in a local tab.
Nothing is deployed anywhere.

## Build

Toolchain: Emscripten 7.0.5, unpacked from the official release zip into `E:\emsdk\upstream_tmp\install` (only the tools
the build needs: one clang, wasm-ld, wasm-opt and friends; ~0.6 GB instead of 1.9 GB). Config: `install\emscripten\.emscripten`
(LLVM_ROOT, BINARYEN_ROOT, the system node). `EMSDK_PYTHON` = the system Python 3.12.

```
emcmake cmake -S . -B E:/mvr_web_build -G "MinGW Makefiles" -DCMAKE_MAKE_PROGRAM=C:/mingw64/bin/mingw32-make.exe ^
    -DCMAKE_BUILD_TYPE=Release -DMVR_WEB_DATA=<folder with Base/ and Ours/>
powershell -ExecutionPolicy Bypass -File tools\build_lock.ps1 cmake --build E:/mvr_web_build -j 4
```

- `CMakeLists.txt`: `if(EMSCRIPTEN)` adds only `MultiverseRevivalWeb` (app/web_main.cpp + mvr_game) and `return()`s, so the
  app, its screens and the tests are never configured. `--preload-file MVR_WEB_DATA@/data`.
- `app/web_main.cpp`: Window + LevelViewer + Audio, keys straight to `LevelViewer::handleEvent`; `?level=1-2.map`.
- `engine/core/GameLoop.cpp`: under `__EMSCRIPTEN__`, `emscripten_set_main_loop_arg` with one frame per callback (same
  60 Hz fixed tick); the desktop loop is unchanged.
- Audio / TexturePrefetch: the 3DS no-thread paths (no pthreads in the page).
- `platform/web/shell.html`: "Press to play" (browsers start audio only after a click), then `callMain([level])`.

Data in the proof (`build-web-data/`, git-ignored): `Base/Resources/GameThemes/CandyArcade` + `Base/Resources/Map`
(from the Beta 7 base staging) and the repo's `data/ours` Resources / parity / lang. No Nintendo assets.

## Step 2 (later): stream one stage's files out of a .mvrpack with HTTP Range

What the pack format gives us (tools/make_pack.py, engine/platform/Vfs.cpp `mountWith`, game/packs/ThemePack.cpp):

- Layout: `[blobs][index][footer]`. Footer = last 32 bytes: `u64 packStart, u64 indexOff, u64 indexSize` (from the file
  start, little-endian) + `"MVRPACK1"`.
- Index: `u32 count`, then per file `u16 len, utf-8 path ('/'), u64 offset (from packStart), u64 stored, u64 raw, u8 method`.
  Method 0 = stored (png / ogg / mp3 / jpg), 1 = zlib (miniz `mz_uncompress`, already linked).
- So a browser can mount a pack with 2 requests: `Range: bytes=-32` (footer), then `Range: bytes=indexOff-(indexOff+indexSize-1)`
  (index; ~50-150 KB for a big pack). Each file is then one `Range: bytes=off-(off+stored-1)` request. Identical files share
  one blob, so a range can be fetched once and cached by offset.
- `mountWith` already takes a `readAt(offset, buffer, bytes)` callback: a web back end is a new `readAt` that does a
  synchronous fetch... except the main thread cannot block in a browser. Two ways:
  1. **Prefetch per stage (recommended):** before `openLevel`, JS (or C++ with `emscripten_fetch`) reads the stage file,
     works out the theme's file list (style folder + the stage's music + the shared core it uses), fetches those ranges in
     parallel, and writes them into MEMFS under the same paths. The game then reads plain files: no engine changes beyond
     the list. A list per style can be precomputed at pack time (`<pack>.stage-files.json`) so the page does not need to
     guess.
  2. Asyncify a lazy `readAt` (bigger wasm, slower, every file read can stall a frame). Only if 1 misses files.
- Server: themes.antonretro.com must answer `Range` with `206` and send `Access-Control-Allow-Origin` +
  `Access-Control-Expose-Headers: Content-Range, Content-Length` for levels.antonretro.com. Most static hosts do; check the
  real one before building on it (a quick `curl -r 0-31` test, no deploy needed).
- Integrity: packs are checked today by the SHA-256 of the whole file (PackCrypto, against the signed packs.json). Range
  reads skip that. Either add a per-file hash to the index / a signed side manifest, or accept it for play-only (nothing is
  written to disk in the browser).
- Size per stage: the CandyArcade style is ~6.8 MB on disk; most is the sprite sheets and 9 OGG tracks, and a stage uses one
  track, so a per-stage fetch is ~2-3 MB, as the feasibility check guessed.

## Music blocks and MIDI (later)

The proof plays the stage's OGG track only. MIDI support is NOT removed: MidiSynth / NoteSynth / MusicLibrary are compiled
in unchanged. Music / Marimba blocks render notes through a SoundFont (`Audio::notePcm`, `Resources/Soundfont/default.SF2`,
NoteSynth fallback) and the Music Library picks style soundfonts (MusicLibrary.cpp `soundFontFor`, e.g. `8bitsf.sf2`).
Plan for the web player:
- Fetch a small soundfont (e.g. `8bitsf.sf2`, a few hundred KB) only when the stage contains music blocks or a MIDI track
  (scan the stage's objects before `openLevel`, add the .sf2 range to that stage's prefetch list).
- Render on the main thread: `Audio::loadMidi` already falls back to rendering the whole song when `SDL_CreateThread`
  fails (no pthreads in the page), and note blocks render one short note at a time (cached per note in `notes_`).
  A long MIDI song rendered all at once may stall the first frame: render it in slices from `Audio::pump()` if it does.
- Without a soundfont, note blocks still sound through NoteSynth.

## Results of the proof

See the report at the end of the session (sizes, FPS, what broke) - copied below once measured.
