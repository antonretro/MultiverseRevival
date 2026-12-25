# Browser player

"Play in browser" on levels.antonretro.com: one online stage in a tab, play only. The page loads the stage, then only the
files of its style out of the theme packs. Live since Beta 9.1 (Dec 19); this is everything it is made of.

| Part | Where |
|---|---|
| Program | `app/web_main.cpp` + the game (`if(EMSCRIPTEN)` in `CMakeLists.txt`), Emscripten 7.0.5 |
| Page | `platform/web/index.html`, `player.css`, `player.js` (bundled and minified; its unbundled source is lost, edit with care) |
| Base data | `tools/web/make_data.py`: out of the released Windows base game, no Nintendo asset |
| Web server | `tools/web/nginx_play.conf`; the level page is `server/web/` |
| Pack index | `tools/web/index_packs.py` (file positions in every style pack), `tools/web/blocks.py` (small files in 2 MB blocks) |

## A new version

1. Push to a branch with `web-player` in its name (or any all-platform build). The `web` job of `build.yml` gives
   `engine.js` + `engine.wasm`: `gh run download <run> -n web -D <engine folder>`.
2. Add the base data (the base game's own exe, from the same release):
   `python -I tools/web/make_data.py --game MultiverseRevival.exe --engine <engine folder> --out <folder>`
3. New folder `/var/www/mvr-browser/play/r<N+1>` on the server (files are cached for a week, so never change an old one):
   the page files, `engine.*`, `music/` (the nine CandyArcade songs, same as before).
4. Index the packs that are online now. Every new pack version needs this, or the browser keeps showing the old one:
   `python3 index_packs.py <folder with packs.json and packs/> r<N+1>/catalog`, then
   `python3 blocks.py r<N+1>/catalog <packs folder> r<N+1>/blocks`.
5. `gzip -k` for js, wasm, data, css, html and json (nginx `gzip_static`).
6. Open `/play/r<N+1>/?id=<level>` and play a few styles, then change `play/r<N>` in the level site's `web/app.js` and the
   `?v=` of `app.js` in its `index.html`. The old folder stays: changing that back is the way back.

## How it differs from the app

- One frame per `requestAnimationFrame`, the same 60 ticks a second (`GameLoop.cpp`). No threads: music is decoded at once.
- 3D backgrounds are off: the flat layers of the style are drawn (`Backdrop3D::enabled`), and the page does not download the
  `.mvb3` files (Wonder 1.1 has 190 MB of them, over the 160 MB limit).
- Message boxes are drawn by the page (`Module.dialogue`); one press closes them (`dismissBrowserDialogue`).
- Styles the page cannot find say so and offer the download. A stage may use up to 160 MB of style files.
- Touch pad: the direction pad is one surface (finger angle picks the direction, corners are diagonals). Keep both
  `-webkit-user-select` and the cancelled `touchstart`: iPhone Safari ignores plain `user-select`, and Chrome's phone mode
  does not show that. To see it in Chrome, take the unprefixed `user-select:none` out and Select All.
