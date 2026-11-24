# MVR level-sharing server

Python 3.12 stdlib only (no install, no venv). SQLite store. CORS on every reply (`--origin` to restrict), so a browser build can call it.

```
python server/run.py --port 8080          # data in server/data/levels.db
python -I -m unittest discover -s server/tests
```

## API (JSON)

| Call | Result |
|---|---|
| `POST /api/levels` body `{"code":"MVR2-..."}` or the code as `text/plain` | `201 {id,new,title}` (`200 new:false` if the same code exists) |
| `GET /api/levels?q=&sort=new\|likes\|downloads&limit=50&offset=0` | `{levels:[meta]}` |
| `GET /api/levels/<id>` | meta (`id title creator game_theme theme version likes downloads created code_chars`) |
| `GET /api/levels/<id>/code` | the code, `text/plain` (counts a download) |
| `POST /api/levels/<id>/like` | `{likes}`; one per client IP |
| `GET /api/health` | `{ok:true}` |

Errors: `{"error": "..."}` with 400 (bad code), 404, 413 (body > 6 MB or code > 2 MB chars), 429 (20 uploads/day/IP).

## Validation (mirrors `game/levels/LevelCode.cpp`)

Whitespace stripped; `MVR1-`/`MVR2-` header; strict base64url; 4-byte LE CRC32 + zlib, inflated with a 16 MB cap (zip-bomb safe); CRC checked;
MVR1 must carry the `Neoarc's bJson|` header; payload read by a bounded msgpack decoder (depth 32, item cap). Needs a text `TileData`
(or binary in MVR2) and string `Title`/`Creator`/`GameTheme`/`Theme`. Levels are never executed, only stored.

Not done: accounts, e2x `/rpc` for original 7.8 clients (see `docs/server_protocol.md`, `tools/server_mock/codec.py`), tile-grid size checks.
Behind Caddy start with `--trust-proxy` so limits use the visitor IP. Admin: `python server/admin.py list|hide|ban-ip|ban-creator`. Deploy: `server/deploy/README.md`. API: `docs/server_api.md`.
