# Level-sharing server API

Code: `server/` (Python stdlib, SQLite). Run and deploy: `server/README.md`, `server/deploy/README.md`. Game client:
`game/levels/OnlineStageService.cpp` (LEVELS > ONLINE), `game/levels/OnlineLevelStore.cpp` (clear proofs and edit keys).
All replies are JSON unless noted, UTF-8, with `Access-Control-Allow-Origin: *` (or `--origin`). `OPTIONS` answers `204`.
Errors are `{"error": "<message for the player>"}`. Every route also works without the `/api` prefix (`/levels/by-code/...`).

There are **no accounts yet**. Identity is the client IP (read from `X-Forwarded-For` only with `--trust-proxy`, i.e. behind nginx).
Ownership of a level is a secret **edit key**. Later, accounts own levels (`levels.creator_id` is already a column) and the key moves
to the account; no level needs migrating.

## Routes

| Method and path | Body / query | Success | Errors |
|---|---|---|---|
| `POST /api/levels` | `{code, proof, description?, thumbnail?, creator_icon?, creator_bg?, player_name?}` | `201 {id, code, edit_key, title, version:1, status}` | 400 invalid (message says why), 403 banned, 409 duplicate, 413, 429 |
| `POST /api/levels/<id>/update` | `{code, proof, edit_key, description?, thumbnail?, creator_icon?, creator_bg?, player_name?}` | `200 {id, code, title, version, status}` | 400, 403 wrong key / under review / gone, 409 nothing changed or duplicate of another level, 429 |
| `GET /api/levels` | `q`, `style` (exact game style), `sort` = `new`\|`updated`\|`likes`\|`popular` (likes, then plays)\|`downloads`, `limit` 1-100 (50), `offset`, `list` = `browse` (default) \| `new` | `{levels:[meta]}` | 400 |
| `GET /api/levels/by-code/<code>` | code in any case, with or without dashes or spaces | meta | 404 `Level not available.`, 429 |
| `GET /api/levels/<id>` | | meta | 404 `Level not available.` |
| `GET /api/levels/<id>/code` | | the MVR level code, `text/plain`; counts a download | 404 |
| `POST /api/levels/<id>/like` | | `{likes}`; one per IP per level | 404, 429 |
| `POST /api/levels/<id>/report` | `{kind: impossible\|inappropriate\|other, reason?}` | `{reported:true}` (always, whether or not it tipped the level) | 400, 404, 429 |
| `GET /api/levels/<id>/creator.png` | | the uploader's 16x16 icon on its background colour, `image/png` | 404 |
| `GET /api/levels/<id>/thumb.png` | | the level's preview picture, `image/png` | 404 `Level not available.` (also when it has none) |
| `GET /api/styles` | | `{styles:[{style, count}]}` of the public levels | |
| `GET /` , `/static/{app.js,style.css,placeholder.svg}` | | the level browser web page (below) | 404 for anything else |
| `GET /api/health` | | `{ok:true}` | |

**meta** = `{id, code, title, creator, description, game_theme, theme, version, likes, downloads, created, updated, code_chars, clear_ms, has_thumb}`
(`code` is the share code, `created`/`updated` unix seconds). The edit key, proof and replay are never returned.

## Share codes
Every level gets one on first upload: 9 characters shown `XXX-XXX-XXX`, random (`secrets`), checked for uniqueness, from the alphabet
`23456789ABCDEFGHJKMNPQRSTUVWXYZ` (no 0 O 1 I L). It never changes, also when the level is updated. Lookup is case-insensitive and ignores
dashes, spaces and tabs. **Brute-force guard:** 60 lookups/min per IP, and after 10 misses/min or 40 misses/hour the IP gets 429 for every
lookup (right or wrong) until it cools down. 31^9 is about 2.6e13 codes.

## Moderation states
New levels are `approved` (public) at once by default (Beta 5, Anthony): the clear proof, the text / name filter, report auto-hide
and `admin.py` protect the list. With `run.py --moderate` they start `pending` (new, waiting) -> `approved` (public). `hidden` (moderator) and `auto_hidden` (reports) and `removed` answer
`Level not available.` everywhere and the owner cannot update them.
- **Browse list** (default) shows only `approved`. **Quiet list** (`?list=new`) shows `approved` + `pending`. A `pending` level opens by code.
- With `--moderate`, an **update** puts an approved level back to `pending` (stops approve-then-swap;
  `Settings.update_needs_review`), but the code keeps working. Without it (the default) updates stay public.
- **Auto-hide:** a level becomes `auto_hidden` when `--hide-after` (default 4) different IPs reported it, or `--impossible-after`
  (default 3) different IPs reported it as `impossible`. One report per IP per level (a repeat replaces it). `admin.py approve` after a
  review clears its reports.

## Upload and update rules (every one is checked on both)
1. Per IP: 40 tries/hour (even rejected ones), then 5 uploads+updates/hour and 20/day. Banned IP or creator name: 403. Body <= 3 MB.
2. **Level**: valid `MVR1-`/`MVR2-` code (CRC, zlib with a 4 MB inflate cap), tile data matches `MaxPage x MaxVerticalPage` (<= 128 x 64
   pages), <= 20000 objects, <= 16 sub-stages one level deep. Parsed as data only, never run.
3. **Text**: title <= 40 (from the level), creator <= 24, description <= 200 characters; control characters removed; no links
   (`http`, `www.`, `x dot com`, `discord.gg`, common TLDs); no word from `server/badwords.txt` (letter swaps and spacing
   like `f.u.c.k`, `sh1t` are caught; `=word` entries only match whole words so "Peacock" passes). Rejected, not silently changed.
4. **Duplicate**: refused (409) when the same level already exists (canonical hash; the same level as MVR1 and MVR2 is one level).
5. **Clear proof** (below). Required unless the server runs with `--no-proof` (tests only).
6. **Update only**: `edit_key` must match (constant-time compare; 10 wrong keys/hour per IP, then 429).

## Clear proof (Mario Maker style clear check)
The creator must beat the current version of the level start to goal before uploading or updating. The game keeps that result per exact
level (`MyLevels/.online.json`, keyed by the code's CRC), so any edit makes it useless and the Upload button locks again.
```
"proof": {
  "level_crc": "0a1b2c3d",   // 8 hex digits: the CRC32 at the start of the code being uploaded (first 4 bytes after "MVR2-", little endian)
  "clear_ms": 41250,         // 1 s .. 1 h
  "frames": 2475,            // fixed steps played; must equal clear_ms * fps / 1000 (+-2% or 250 ms)
  "fps": 60,                 // 24..120
  "replay": "<base64>",      // optional: base64(zlib(one input-bitmask byte per frame)); inflated length must equal `frames`, not all zero
                             // the game records L=1 R=2 U=4 D=8 Run=16 Jump=32 per 60 Hz tick (game/levels/ClearReplay.h)
  "replay_version": 1,
  "always_run": true         // optional (N-28): played with Options > Always run; the replay holds the raw buttons, so a re-run
                             // turns Always run on (verifyReplay's alwaysRun). Missing = false (every older replay)
}
```
The server checks consistency only: right version (CRC), plausible time, frame count matches time, replay length matches frames, replay has
button presses. **It cannot re-run the game**, so a forged but consistent proof passes; the second line of defence is `impossible` reports
(auto-hide) and moderator review. `proof.verified` is stored as 0; `mvr_server/proof.py:verify_replay` is the hook for a future headless
engine check that re-plays the replay.

The game's clear check (LEVELS > My levels > the level > "Clear check") records one byte per tick while the creator plays the level once from
the very start (dying restarts it), then re-plays the recording itself (`verifyReplay`: it must reach the goal on exactly the last tick)
before it keeps the proof. `mvr_clear_tests` shows the sim replays deterministically. A headless `verify` for the server is possible
(the viewer needs only a software renderer) but is not built.

## Preview pictures
`thumbnail` is an optional base64 PNG sent with an upload or update (the game sends its 104x60 level card). Accepted: 8..416 x 8..240
pixels, at most 60 KB, a plain PNG only. The server checks the signature, header, every chunk CRC, a whitelist of chunks (`IHDR PLTE IDAT IEND
tRNS gAMA sRGB pHYs cHRM sBIT bKGD`; text, EXIF and profile chunks are refused), that the pixels inflate to exactly the size the header
promises (no decompression bombs) and that nothing follows `IEND`. It never decodes or resizes it. A bad picture rejects the whole upload
(400, "The preview picture ..."). It is served with `nosniff` and follows the level's visibility. An update replaces it, or removes it when
none is sent (the old one would show a stale level). Same rate limits as any upload.

## Creator icon
`creator_icon` is the uploader's profile picture as the game stores it: `base64(zlib(RGBA))` of exactly 16 x 16 pixels (1024 bytes); `creator_bg`
is its background colour as `0xAARRGGBB` (0 = none; the game's `profile::kAvatarBgs`). Both are optional; a bad icon rejects the upload
(400 "The creator icon ..."). Meta carries `has_creator_icon` and `creator_bg`; the icon data itself (`creator_icon`) comes with a single
level, a code lookup, or `GET /api/levels?icons=1` (the game's list), not with the default list. An update that sends none keeps the
earlier icon. `GET /api/levels/<id>/creator.png` draws it for the web page. The icon follows the level's visibility.

## The web page
`https://<server>/` is a small level browser: Newest and Popular tabs, search by name or author, a style filter, a card per level with
preview (or our own placeholder art), author, style / theme, likes, plays, date, the short code with a Copy button, "Copy full level code" (for
the game's Level codes box), and Report (the same `report` route; "can't be beaten" / "not appropriate" / "something else"). Plain files in
`server/web/`: no frameworks, no web fonts, no cookies, no tracking, nothing loaded from other sites. Replies carry a strict
`Content-Security-Policy` (`default-src 'none'; script-src 'self'; style-src 'self'; img-src 'self' data:; connect-src 'self'`), so there is no
inline script or style, and the page puts server text in with `textContent` only. Only approved levels show (the browse list).

## The update notice (`/version.json`)
`GET /version.json` (also `/api/version`) is the game's update check: a tiny file, so a release puts **no game files on this server**; the
downloads live on GitHub Releases, Drive, MediaFire and so on. It answers 404 when there is no notice (the game then shows nothing).
```
{"Version": "1.0 Beta 4", "Build": 412, "Date": "2026-11-30", "Title": "Classic Adventure",
 "Changes": ["short line", "..."],                       // at most 12 lines of 90 characters; same shape as data/ours/changelog.json
 "Page": "https://github.com/OWNER/REPO/releases/latest", // the download page the game opens
 "Downloads": {"windows": "https://...", "android": "https://...", "wiiu": "https://..."}}   // optional, per platform
```
The file is `version.json` next to the database (`--version-file` to move it). Only https links on an allow-listed host are accepted
(`github.com`, `githubusercontent.com`, `drive.google.com`, `mediafire.com`, `antonretro.com`, `anthonymicallef.ca`, `itch.io`, `gamejolt.com`,
`archive.org`; the game checks the same list before it opens anything). A broken or non-allowed file is never served. Bump it on the server with
`admin.py version set --version "1.0 Beta 4" --build 412 --date 2026-11-30 --title "Classic Adventure" --page URL --download windows=URL
--change "line" ...` (or `version import FILE.json`, `version show`, `version clear`); nothing needs a restart. Replies carry
`Cache-Control: public, max-age=300`.

## Update behaviour
`POST /api/levels/<id>/update` replaces the level and keeps its id, share code, likes and downloads; `version` goes up by one and `updated`
changes. The previous version is kept in `level_versions` (admin can roll back). Without the right key: 403.

## Moderation CLI (run on the server)
`python3 server/admin.py [--db PATH] <command>`
`pending` (the quiet new-levels list), `review` (reported or auto-hidden, most reports first), `list [N]`, `show ID`, `approve ID`,
`hide ID` / `unhide ID`, `remove ID`, `versions ID`, `rollback ID VERSION` (back to `pending`), `ban-ip IP` / `unban-ip IP`,
`ban-creator NAME` / `unban-creator NAME` (the creator name is self-declared: a speed bump, not an identity).

## Data (SQLite)
`levels` (id, public_code, content_hash, title, creator, description, game_theme, theme, code, level_crc, **creator_id (NULL until accounts)**,
edit_key_hash, version, clear_ms, proof, status, likes, downloads, created, updated, uploader_ip), `level_versions`, `likes (level_id, ip)`,
`reports (level_id, ip, kind, reason)`, `events` (rate limiting, pruned after 2 days), `bans`. Only a hash of the edit key is stored.
Old dev databases are upgraded in place on start (columns added, old levels approved and given codes).

## Not here yet
Accounts, comments, ratings, the original-client e2x `/rpc` (`docs/server_protocol.md`), server-side replay re-verification.
