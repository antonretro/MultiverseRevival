# MVR level-sharing server

Python 3.12 stdlib only (no install, no venv). SQLite store. CORS on every reply (`--origin` to restrict), so a browser build can call it.

```
python server/run.py --port 8080                 # data in server/data/levels.db
python -I -m unittest discover -s server/tests   # ~25 s
```

Run options: `--moderate` (new levels wait in the quiet "new" list until `admin.py approve`; default: public at once, protected by
the clear proof, the text filter, report auto-hide and `admin.py`; `--auto-approve` is still accepted and does nothing),
`--trust-proxy` (behind nginx: take the visitor IP from `X-Forwarded-For`), `--hide-after N` (4), `--impossible-after N` (3),
`--origin URL`, `--db PATH`. Limits and thresholds live in `Settings` in `mvr_server/app.py`.

The API, anti-spam rules, share codes, edit keys and the clear proof are in **`docs/server_api.md`**. The short version: no accounts yet;
anonymous per-IP limits; level, text (links, bad words, lengths), duplicate and clear-proof checks on every upload and update; a creator
updates a level with a secret edit key; levels get a random `XXX-XXX-XXX` share code; reports auto-hide a level until a moderator reviews it.

## Moderation (on the server)
`python3 server/admin.py --db /opt/mvr/data/levels.db <command>`: `pending`, `review`, `list`, `show ID`, `approve ID`, `hide ID`, `unhide ID`,
`remove ID`, `versions ID`, `rollback ID VERSION`, `ban-ip`, `unban-ip`, `ban-creator`, `unban-creator`. Run `admin.py --help` for the list.
Edit `server/badwords.txt` to change the word filter (restart the service).

## Files
`web/` the public level browser page (served at `/`; also neoarc's Discord levels through the read-only cached proxy `mvr_server/discord.py`, `GET /api/discord/stages[/ID/thumb|level]`), `mvr_server/thumb.py` preview picture checks, `mvr_server/levelcode.py` level code + level validation, `content.py` text rules, `proof.py` clear proof, `db.py` data and limits,
`app.py` HTTP, `msgpack_lite.py` bounded decoder, `admin.py` moderation CLI, `deploy/` nginx + systemd kit.

Not done: accounts, the original-client e2x `/rpc` (see `docs/server_protocol.md`), server-side replay re-verification (the proof is
sanity-checked only, see `docs/server_api.md`).
