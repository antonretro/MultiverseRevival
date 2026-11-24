# Level-sharing server API

Code: `server/` (Python stdlib, SQLite). Run and deploy: `server/README.md`, `server/deploy/README.md`.
All replies are JSON unless noted, UTF-8, with `Access-Control-Allow-Origin: *` (or `--origin`). `OPTIONS` answers `204` for preflight.
Errors are `{"error": "<message>"}`.

| Method and path | Body / query | Success | Errors |
|---|---|---|---|
| `POST /api/levels` | `{"code":"MVR2-..."}` (`application/json`) or the code as `text/plain` | `201 {id,new:true,title}`; `200 {…new:false}` if that exact code is already stored | 400 invalid code (message says why), 403 uploader banned, 413 too big, 429 over 20 uploads/day/IP |
| `GET /api/levels` | `q` (title or creator contains), `sort` = `new`\|`likes`\|`downloads`, `limit` 1-100 (50), `offset` | `{levels:[meta]}` | 400 bad number |
| `GET /api/levels/<id>` | | meta | 404 |
| `GET /api/levels/<id>/code` | | the code, `text/plain`; counts one download | 404 |
| `POST /api/levels/<id>/like` | | `{likes}`; one like per client IP, repeats do nothing | 404 |
| `GET /api/health` | | `{ok:true}` | |

**meta** = `{id, title, creator, game_theme, theme, version, likes, downloads, created (unix s), code_chars}`.
Hidden levels answer 404 everywhere and are left out of lists.

## What counts as a valid code
Same rules as `game/levels/LevelCode.cpp`: whitespace ignored; `MVR1-` or `MVR2-` (higher = newer game, refused); strict base64url; 4-byte
little-endian CRC32 then a zlib stream; inflated size <= 16 MB; CRC must match; MVR1 body starts `Neoarc's bJson|`; the msgpack must be a map with
`TileData` (non-empty text or binary) and text (or missing) `Title`, `Creator`, `GameTheme`, `Theme`. Title is cut to 200 chars, Creator,
GameTheme and Theme to 64. The server never runs level content. It does not check tile-grid size or object ids; the game still validates on load.

## Limits
Request body 6 MB; code 2M chars; 20 uploads/day/IP (counted when a code passes validation); list page 100.

## Moderation (admin CLI, run on the server)
`python3 server/admin.py --db <db> list | hide ID | unhide ID | ban-ip IP | unban-ip IP | ban-creator NAME | unban-creator NAME`.
Creator bans match the `Creator` field case-insensitively (it is self-declared, so they are a speed bump, not identity).

## Not here yet
Accounts, delete by owner, comments, ratings, reports, the original-client e2x `/rpc` (`docs/server_protocol.md`). Likes and rate limits key on IP
(read from `X-Forwarded-For` only when started with `--trust-proxy`).
