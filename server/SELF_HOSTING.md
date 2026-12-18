# Run your own Multiverse Revival level server

Anyone can host levels for the game. If the official server (`https://levels.antonretro.com`) ever goes away, players keep their levels by
switching to a community server in **Options > Server**. Nothing here needs a database server, a package manager or an account: it is
Python's standard library and one SQLite file.

## 1. Try it in one minute (your own computer)
```
python run_server.py                  # Python 3.9+; http://localhost:8080, data in ./mvr-data
```
Open `http://localhost:8080` in a browser: that is the level browser. In the game: **Options > Server > custom address**, type
`http://localhost:8080`, press **Test** (it should say OK), then upload a level from the editor (File > Upload level online) after you have
beaten it once (LEVELS > your level > Clear check).

Friends on the same network: start it with `--public` and give them the `http://<your-LAN-address>:8080` line it prints.

### Optional friend rooms (experimental)

Run `python run_server.py --friend-rooms` to enable the room signaling API on this server.
The same flag works with run.py. In Docker Compose add `"--friend-rooms"` to the mvr
service command array. Omit the flag to keep a level-only server.

Check `/api/health` for `"friendRooms": 2` and `"maxPlayers": 4`. Everyone opens
**Options > Server > Custom address**, enters the same base address without /api and
selects **Test**. Test checks reachability. With WebRTC enabled, choose Multiplayer →
Host a room, pick a stage and choose two to four players. Friends select Join a friend
and type the code. Everyone needs the same stage installed.

Only test on localhost over HTTP. Put remote signaling behind HTTPS. Anyone with the code
can claim an open guest slot, so share it privately. The server sees connection descriptions,
which can include network addresses. They stay in memory, expire after three minutes and are
cleared when the host closes the room. Use one process. A restart drops pending invites.
Game traffic and relay hosting are separate from this service.

## 2. A real server on the internet
You need a machine that is on all the time (a small VPS is plenty: levels are about 8 KB; 10,000 levels are well under 100 MB), a domain name
and HTTPS. Plain `http://` works in the PC, 3DS and Wii U builds but **Android blocks it**, and anything on the internet should be https anyway.

### Easiest: Docker + Caddy (automatic HTTPS)
```
cd server
echo DOMAIN=levels.example.com > .env          # your domain; its DNS A record must point at this machine; open ports 80 and 443
docker compose up -d
```
Caddy fetches and renews the certificate by itself. The game address is `https://levels.example.com`. (Docker files were written for
this repository but could not be run on the author's machine: if something is off, `docker compose logs` shows why, and an issue / pull request is welcome.)

### Without Docker: systemd + nginx + certbot (what the official server does)
`server/deploy/` has the kit: `deploy/README.md`, `install.sh` (user, service, nightly backup timer, nginx site), `mvr.service`, `nginx-site.conf`.
Short version on Ubuntu: copy `server/` to the machine, `sudo bash deploy/install.sh levels.example.com 8091`, `sudo systemctl reload nginx`,
`sudo certbot --nginx -d levels.example.com`. It runs the app on `127.0.0.1` only, with `--trust-proxy` behind nginx.
(If you serve the old Wii U, use an **RSA** certificate: `certbot ... --key-type rsa`, and keep AES-CBC ciphers for that site.)

## 3. Everyday running

| What | How |
|---|---|
| Start | `python run_server.py --data /var/lib/mvr --public --trust-proxy` (behind a proxy) |
| New levels | public at once; add `--moderate` to hold them until you approve (`admin.py pending`, `approve ID`) |
| Admin tool | `python admin.py --db <data>/levels.db <command>`; `--help` lists everything |
| Hide / remove / ban | `hide ID`, `unhide ID`, `remove ID`, `ban-ip IP`, `ban-creator NAME` (and `unban-...`) |
| Reports | players' reports hide a level after `--hide-after 4` different people (or `--impossible-after 3` "cannot be beaten"); `admin.py review` lists them; `approve ID` puts one back |
| Word filter | edit `server/badwords.txt` (restart) |
| Release notice | `admin.py version set --version "1.0 Beta 5" --page https://github.com/... --change "..."`: the game then shows "Update available" on the title |
| Limits | per IP: 5 uploads/hour, 20/day, 40 tries/hour; 60 code lookups/minute with a brute-force guard; 3 MB per request. Change them in `Settings` in `mvr_server/app.py` |

### Backups
Everything is `levels.db` (and `version.json`) in the data folder. A safe copy while the server runs:
```
python -c "import sqlite3; s=sqlite3.connect('mvr-data/levels.db'); d=sqlite3.connect('backup.db'); s.backup(d)"
```
`deploy/backup.py` does this nightly with the systemd timer (14 days kept).

### Moving levels to another server (or saving them as a file)
```
python admin.py --db old/levels.db export levels.json.gz               # all approved levels: text, level code, preview, icon, share code
python admin.py --db new/levels.db import levels.json.gz               # validated again by the new server; safe to repeat
```
Options: `export --with-keys` also writes the hash of each level's secret edit key, and `import --with-keys` keeps it, so creators can keep
updating their levels on the new server with the key their game already holds (only the hash travels). `import --pending` holds the
levels for approval, `--keep-stats` keeps like and download counts. Share codes are kept unless the new server already uses them.
Players then point their game at the new address (Options > Server); level files they downloaded keep working offline.

## 4. Getting into the in-game server list
Options > Server lists known servers. To be added, open an issue or pull request on the project page with: the server name, its `https://`
address, who runs it, and a note that you will keep it up. The list is the `servers.json` file shipped with the game (`data/ours/servers.json`);
the entry looks like `{"Name": "My Community", "Url": "https://levels.example.com"}`. Players can also type any address themselves, and
a `servers.json` placed next to the game's `config.json` adds entries for just that install.

## 5. The API and what is stored
`docs/server_api.md` is the full API (uploads with a clear proof, edit keys, share codes, reports, the web page, the update notice).
A level is stored as the game's level code (`MVR2-...`) plus its checked metadata; the server never runs level content. Only the IP of a
visitor is used for limits and one-like-per-level; no accounts, cookies or tracking exist.

## 6. Connecting over the internet

Set the server environment variable MVR_FRIEND_STUN to a STUN URI you operate or have
permission to use, such as `stun:stun.example.com:3478`. Without STUN or TURN the peers
only gather local candidates. For networks that block direct connections, provision a
separate TURN UDP service and set MVR_TURN on clients using short-lived credentials.
See [Friend play](../docs/Friend-play.md).
