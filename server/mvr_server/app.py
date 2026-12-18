import json
import re
from dataclasses import dataclass
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from urllib.parse import parse_qs, unquote, urlparse

import os

from . import avatar as avatarmod, content, discord as discordmod, db as dbm, levelcode, names, proof as proofmod, thumb as thumbmod, version as versionmod
from .db import Store
from .rooms import Rooms

MAX_BODY = 3 << 20  # raw HTTP body; a code is at most levelcode.MAX_CODE_CHARS
WEB_DIR = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "web")
STATIC = {"app.js": "text/javascript", "style.css": "text/css", "placeholder.svg": "image/svg+xml"}
# The page is plain files from server/web/: no inline script or style, nothing loaded from other sites, no cookies, no tracking.
PAGE_HEADERS = {
    "Content-Security-Policy": "default-src 'none'; script-src 'self'; style-src 'self'; img-src 'self' data:; connect-src 'self'; "
                              "base-uri 'none'; form-action 'none'; frame-ancestors 'none'",
    "X-Content-Type-Options": "nosniff",
    "Referrer-Policy": "no-referrer",
}


@dataclass
class Settings:
    uploads_per_hour: int = 5         # successful uploads and updates, per IP
    uploads_per_day: int = 20
    attempts_per_hour: int = 40       # any upload/update try, even a rejected one (stops CPU abuse)
    lookups_per_minute: int = 60      # GET by-code, per IP
    misses_per_minute: int = 10       # by-code lookups that found nothing, per IP: the brute-force guard
    misses_per_hour: int = 40
    bad_keys_per_hour: int = 10       # wrong edit keys, per IP
    writes_per_minute: int = 30       # likes and reports, per IP
    hide_after: int = 4               # distinct reporters that auto-hide a level
    impossible_after: int = 3         # distinct "impossible" reports that auto-hide it
    # True (Anthony, Beta 5): new levels are public at once, protected by the clear proof, the text filter, report auto-hide
    # and admin.py. False (run.py --moderate): they wait in the quiet "new" list until a moderator approves them.
    auto_approve: bool = True
    update_needs_review: bool = True  # an update sends an approved level back to pending (stops approve-then-swap)
    require_proof: bool = True        # clear proof required on upload and update
    friend_rooms: bool = False       # enable behind HTTPS with an encrypted game client


def make_server(host="127.0.0.1", port=8080, store=None, allow_origin="*", trust_proxy=False, settings=None, text_filter=None,
                version_file=None, discord=None):
    store = store or Store()
    cfg = settings or Settings()
    rooms = Rooms() if cfg.friend_rooms else None
    flt = text_filter or content.Filter()
    ver = versionmod.VersionFile(version_file) if version_file else None
    dsc = discord or discordmod.DiscordProxy(text_filter=flt)

    class H(BaseHTTPRequestHandler):
        server_version = "MVRServer/2"

        def log_message(self, *a):
            pass

        # ---- plumbing ----
        def _send(self, status, body, ctype="application/json", headers=None):
            if isinstance(body, bytes):
                data = body
            elif isinstance(body, str):
                data = body.encode()
            else:
                data = json.dumps(body).encode()
            self.send_response(status)
            self.send_header("Content-Type", ctype + "; charset=utf-8")
            self.send_header("Content-Length", str(len(data)))
            self.send_header("Access-Control-Allow-Origin", allow_origin)
            self.send_header("Access-Control-Allow-Methods", "GET, POST, OPTIONS")
            self.send_header("Access-Control-Allow-Headers", "Content-Type, X-Device-Key")
            self.send_header("Access-Control-Max-Age", "86400")
            for k, v in (headers or {}).items():
                self.send_header(k, v)
            self.end_headers()
            self.wfile.write(data)

        def _err(self, status, msg, **extra):
            self._send(status, {"error": msg, **extra})

        def do_OPTIONS(self):
            self._send(204, b"")

        def _ip(self):
            if trust_proxy:  # only behind our own nginx, which appends the visitor to X-Forwarded-For
                xf = self.headers.get("X-Forwarded-For", "")
                if xf:
                    return xf.split(",")[-1].strip()[:64]
            return self.client_address[0]

        def _json(self, limit=MAX_BODY):
            try:
                n = int(self.headers.get("Content-Length", "0"))
            except ValueError:
                self._err(400, "bad length")
                return None
            if n < 0 or n > limit:
                self._err(413, "That is too big to upload.")
                return None
            raw = self.rfile.read(n)
            try:
                j = json.loads(raw or b"{}")
            except ValueError:
                self._err(400, "bad json")
                return None
            if not isinstance(j, dict):
                self._err(400, "bad json")
                return None
            return j

        # ---- GET ----
        def do_GET(self):
            u = urlparse(self.path)
            path = u.path[4:] if u.path.startswith("/api/") else u.path  # "/levels/by-code/X" works with or without /api
            q = parse_qs(u.query)
            ip = self._ip()
            if path == "/health":
                info = {"ok": True}
                if rooms:
                    info.update(friendRooms=2, maxPlayers=4)
                    stun = os.environ.get("MVR_FRIEND_STUN", "")
                    if re.fullmatch(r"stun:[A-Za-z0-9.-]{1,253}:[0-9]{1,5}", stun):
                        info["stun"] = stun
                return self._send(200, info)
            if u.path == "/version.json" or path == "/version":  # the update notice: a tiny file, no game files live here
                body = ver.body() if ver else None
                if not body:
                    return self._err(404, "no release notice")
                return self._send(200, body, "application/json", {"Cache-Control": "public, max-age=300"})
            if u.path in ("/", "/index.html"):
                return self._file("index.html", "text/html")
            if u.path.startswith("/static/"):
                name = u.path[len("/static/"):]
                return self._file(name, STATIC[name]) if name in STATIC else self._err(404, "not found")
            if path == "/discord/stages":  # neoarc's Discord levels, read-only and cached (see discord.py)
                try:
                    limit = max(1, min(100, int(q.get("limit", ["24"])[0])))
                    offset = max(0, int(q.get("offset", ["0"])[0]))
                except ValueError:
                    return self._err(400, "bad number")
                return self._send(200, dsc.list(q.get("q", [""])[0][:100], q.get("sort", ["new"])[0], limit, offset),
                                  headers={"Cache-Control": "public, max-age=60"})
            m = re.fullmatch(r"/discord/stages/(\d{1,24})/(thumb|level)", path)
            if m:
                if not store.hit("discord", ip, 60, 240):
                    return self._err(429, "Too many requests. Wait a minute.")
                got = dsc.blob(m.group(1), m.group(2))
                if not got:
                    return self._err(404, "Level not available.")
                hd = {"Cache-Control": "public, max-age=300", "X-Content-Type-Options": "nosniff"}
                if m.group(2) == "level":
                    hd["Content-Disposition"] = 'attachment; filename="discord-level-%s.sfmb_map"' % m.group(1)
                return self._send(200, got[1], got[0], hd)
            if path == "/styles":
                return self._send(200, {"styles": store.styles()})
            if path == "/stagepacks" or path.startswith("/stagepacks/"):
                if not store.hit("packlookup", ip, 60, cfg.lookups_per_minute):
                    return self._err(429, "Too many requests. Wait a minute.")
            if path == "/stagepacks":  # Beta 7: "Find a stage pack" (name, creator, levels, styles needed, thumb_level)
                try:
                    limit = max(1, min(100, int(q.get("limit", ["50"])[0])))
                    offset = max(0, int(q.get("offset", ["0"])[0]))
                except ValueError:
                    return self._err(400, "bad number")
                return self._send(200, {"stagepacks": store.stagepacks(q.get("q", [""])[0][:100], limit, offset, q.get("sort", ["new"])[0])})
            m = re.fullmatch(r"/stagepacks/(\d+)", path)
            if m:  # one pack + its levels in play order; ?install=1 counts a download (the game then fetches each /levels/<id>/code)
                pid = int(m.group(1))
                # One counted install per IP, pack and day (Beta 7 review): repeat installs do not pump the count.
                count = q.get("install", ["0"])[0] == "1" and store.hit(f"packdl{pid}", ip, 86400, 1)
                sp = store.stagepack(pid, count)
                return self._send(200, sp) if sp else self._err(404, "Stage pack not available.")
            if path == "/collections":  # the game's former built-in stage packs (admin.py import-official)
                return self._send(200, {"collections": store.collections()}, headers={"Cache-Control": "public, max-age=300"})
            if path == "/levels":
                try:
                    limit = max(1, min(100, int(q.get("limit", ["50"])[0])))
                    offset = max(0, int(q.get("offset", ["0"])[0]))
                except ValueError:
                    return self._err(400, "bad number")
                quiet = q.get("list", ["browse"])[0] == "new"  # the quiet list: approved + waiting-for-review levels
                return self._send(200, {"levels": store.list(q.get("q", [""])[0][:100], limit, offset, q.get("sort", ["new"])[0], quiet,
                                                             q.get("style", [""])[0][:64], q.get("icons", ["0"])[0] == "1",
                                                             q.get("collection", [""])[0][:64])})
            m = re.fullmatch(r"/levels/by-code/([^/]{1,40})", path)
            if m:
                return self._by_code(ip, unquote(m.group(1)))
            m = re.fullmatch(r"/levels/(\d+)/creator\.png", path)
            if m:  # the uploader's 16x16 icon drawn on its background colour, for the web page
                ic = store.icon(int(m.group(1)))
                if not ic:
                    return self._err(404, "Level not available.")
                return self._send(200, avatarmod.png(*ic), "image/png", {"Cache-Control": "public, max-age=300", "X-Content-Type-Options": "nosniff"})
            m = re.fullmatch(r"/levels/(\d+)/thumb\.png", path)
            if m:
                png = store.thumb(int(m.group(1)))
                if not png:
                    return self._err(404, "Level not available.")
                return self._send(200, png, "image/png", {"Cache-Control": "public, max-age=300", "X-Content-Type-Options": "nosniff"})
            m = re.fullmatch(r"/levels/(\d+)(/code)?", path)
            if m:
                lid = int(m.group(1))
                if m.group(2):
                    c = store.code(lid)
                    return self._send(200, c, "text/plain") if c else self._err(404, "Level not available.")
                meta = store.meta(lid)
                return self._send(200, meta) if meta else self._err(404, "Level not available.")
            self._err(404, "not found")

        def _file(self, name, ctype):
            try:
                with open(os.path.join(WEB_DIR, name), "rb") as f:
                    data = f.read()
            except OSError:
                return self._err(404, "not found")
            self._send(200, data, ctype, dict(PAGE_HEADERS, **{"Cache-Control": "public, max-age=300"}))

        def _by_code(self, ip, text):
            if not store.hit("lookup", ip, 60, cfg.lookups_per_minute):
                return self._err(429, "Too many lookups. Wait a minute.")
            if store.count("miss", ip, 60) >= cfg.misses_per_minute or store.count("miss", ip, 3600) >= cfg.misses_per_hour:
                return self._err(429, "Too many wrong codes. Wait a while.")
            code9 = dbm.normalise_code(text)
            meta = store.meta_by_code(code9) if code9 else None
            if not meta:
                store.record("miss", ip)
                return self._err(404, "Level not available.")
            self._send(200, meta)

        # ---- POST ----
        def do_POST(self):
            u = urlparse(self.path)
            path = u.path[4:] if u.path.startswith("/api/") else u.path
            ip = self._ip()
            if rooms is not None and path in ("/rooms/create", "/rooms/join", "/rooms/answer", "/rooms/poll", "/rooms/close"):
                action = path.rsplit("/", 1)[1]
                if not rooms.allow(action, ip):
                    return self._err(429, "Slow down.")
                payload = self._json(65536 if action == "create" else 32768)
                if payload is None:
                    return
                status, body = rooms.exchange(action, payload)
                return self._send(status, body, headers={"Cache-Control": "no-store"})
            if path == "/levels":
                return self._upload(ip, None)
            if path == "/stagepacks":
                return self._upload_pack(ip)
            m = re.fullmatch(r"/levels/(\d+)/update", path)
            if m:
                return self._upload(ip, int(m.group(1)))
            m = re.fullmatch(r"/levels/(\d+)/report", path)
            if m:
                return self._report(ip, int(m.group(1)))
            m = re.fullmatch(r"/levels/(\d+)/like", path)
            if m:
                if not store.hit("write", ip, 60, cfg.writes_per_minute):
                    return self._err(429, "Slow down.")
                likes = store.like(int(m.group(1)), ip)  # one like per IP per level
                return self._send(200, {"likes": likes}) if likes is not None else self._err(404, "Level not available.")
            self._err(404, "not found")

        def _report(self, ip, lid):
            j = self._json()
            if j is None:
                return
            if not store.hit("write", ip, 60, cfg.writes_per_minute):
                return self._err(429, "Slow down.")
            kind = j.get("kind", "other")
            if kind not in ("impossible", "inappropriate", "other"):
                return self._err(400, "kind must be impossible, inappropriate or other")
            reason = j.get("reason", "")
            reason = reason[:200] if isinstance(reason, str) else ""
            r = store.report(lid, ip, kind, reason, cfg.hide_after, cfg.impossible_after)
            if r is None:
                return self._err(404, "Level not available.")
            self._send(200, {"reported": True})  # never tell the reporter whether it tipped the level over

        def _upload_pack(self, ip):
            """POST /stagepacks {"name", "description"?, "player_name"?, "levels": [{"code", "edit_key"}, ...]}: a stage pack over
            levels the uploader already put on the server (their edit keys prove it), in play order. Reviewed like a level."""
            j = self._json()
            if j is None:
                return
            if not store.hit("attempt", ip, 3600, cfg.attempts_per_hour):
                return self._err(429, "Too many tries. Wait a while.")
            if store.is_banned(ip, ""):
                return self._err(403, "Uploads are blocked for you.")
            lv = j.get("levels")
            if not isinstance(lv, list) or not 1 <= len(lv) <= 200:
                return self._err(400, 'Send {"name": "...", "levels": [{"code": "XXX-XXX-XXX", "edit_key": "..."}, ...]} (1 to 200 levels).')
            try:
                name = flt.clean(j.get("name", ""), "pack name", content.MAX_TITLE, allow_empty=False)
                desc = flt.clean(j.get("description", ""), "description", content.MAX_DESCRIPTION)
                player = j.get("player_name") if isinstance(j.get("player_name"), str) else ""
                try:
                    player = flt.clean(player, "player name", content.MAX_CREATOR)
                except content.TextError:
                    player = ""
            except content.TextError as e:
                return self._err(400, str(e))
            uploader = names.uploader_id(self.headers.get("X-Device-Key"))
            creator = names.creator_for_upload("", player, uploader, store.reserved_owners())
            if store.is_banned(ip, creator):
                return self._err(403, "Uploads are blocked for this user.")
            ids = []
            for e in lv:
                code9 = dbm.normalise_code(e.get("code", "")) if isinstance(e, dict) and isinstance(e.get("code"), str) else None
                lid = store.level_id_by_code(code9) if code9 else None
                if lid is None or not store.check_key(lid, e.get("edit_key")):
                    store.record("badkey", ip)
                    return self._err(403, "Every level in a stage pack must be one you uploaded (its code and edit key).")
                if lid in ids:
                    return self._err(400, "A level is in the pack twice.")
                ids.append(lid)
            if not store.hit("packupload", ip, 86400, 10):
                return self._err(429, "Too many stage pack uploads today. Try again tomorrow.")
            st = dbm.APPROVED if cfg.auto_approve else dbm.PENDING
            pid, key = store.add_stagepack(name, creator, desc, ids, st, ip, uploader)
            self._send(201, {"id": pid, "edit_key": key, "name": name, "status": st, "levels": len(ids)})

        def _upload(self, ip, lid):
            """POST /levels (new) or /levels/<id>/update (replace, needs the edit key)."""
            j = self._json()
            if j is None:
                return
            if not store.hit("attempt", ip, 3600, cfg.attempts_per_hour):
                return self._err(429, "Too many tries. Wait a while.")
            if store.is_banned(ip, ""):
                return self._err(403, "Uploads are blocked for you.")
            code = j.get("code")
            if not isinstance(code, str) or len(code) > levelcode.MAX_CODE_CHARS * 2:
                return self._err(400, 'Send {"code": "MVR2-...", "proof": {...}}.')
            if lid is not None:
                if store.count("badkey", ip, 3600) >= cfg.bad_keys_per_hour:
                    return self._err(429, "Too many wrong edit keys. Wait a while.")
                status = store.status_of(lid)
                if status is None or status == dbm.REMOVED or not store.check_key(lid, j.get("edit_key")):
                    store.record("badkey", ip)
                    return self._err(403, "Wrong edit key, or that level is gone.")
                if status in (dbm.HIDDEN, dbm.AUTO_HIDDEN):
                    return self._err(403, "This level is under review and cannot be changed right now.")
            try:
                info = levelcode.parse(code)
                title = flt.clean(info.title, "title", content.MAX_TITLE, allow_empty=False)
                # The creator shown online (Beta 5, Anthony): a level file's "Creator" can be anything ("Nintendo" in a remake).
                # Names follow the game's NameFilter rules (names.py); one that fails becomes the uploader's player name, or
                # "Player". The level itself is never refused for its creator name.
                file_creator = info.creator
                try:
                    creator = flt.clean(info.creator, "creator name", content.MAX_CREATOR)
                except content.TextError:
                    creator = ""
                player = j.get("player_name") if isinstance(j.get("player_name"), str) else ""
                try:
                    player = flt.clean(player, "player name", content.MAX_CREATOR)
                except content.TextError:
                    player = ""
                uploader = names.uploader_id(self.headers.get("X-Device-Key"))
                creator = names.creator_for_upload(creator, player, uploader, store.reserved_owners())
                desc = flt.clean(j.get("description", ""), "description", content.MAX_DESCRIPTION)
                png = thumbmod.check_b64(j["thumbnail"]) if j.get("thumbnail") else None
                icon, icon_bg = avatarmod.check(j.get("creator_icon"), j.get("creator_bg"))
                info.title, info.creator = title, creator
                if store.is_banned(ip, creator) or (file_creator and store.is_banned(ip, file_creator)):
                    return self._err(403, "Uploads are blocked for this user.")
                if cfg.require_proof:
                    pr = proofmod.check(j.get("proof"), info.level_crc)
                else:
                    pr = {"clear_ms": 0}
            except (levelcode.LevelCodeError, content.TextError, proofmod.ProofError, thumbmod.ThumbError, avatarmod.AvatarError) as e:
                return self._err(400, str(e))
            dup = store.find_duplicate(info.content_hash, exclude_id=lid)
            if dup:
                return self._err(409, "That level has already been uploaded.")
            if lid is not None and store.same_content(lid, info.content_hash):
                return self._err(409, "Nothing changed since the last version.")
            if not (store.hit("upload", ip, 3600, cfg.uploads_per_hour, record=False)
                    and store.hit("upload", ip, 86400, cfg.uploads_per_day, record=False)):
                return self._err(429, "Too many uploads. Try again later.")
            store.record("upload", ip)
            if lid is None:
                new_id, code9, key = store.add(info, desc, pr, ip, dbm.APPROVED if cfg.auto_approve else dbm.PENDING, uploader)
                store.set_thumb(new_id, png)
                store.set_icon(new_id, icon, icon_bg)
                st = dbm.APPROVED if cfg.auto_approve else dbm.PENDING
                return self._send(201, {"id": new_id, "code": dbm.format_code(code9), "edit_key": key, "title": info.title,
                                        "version": 1, "status": st})
            keep = store.status_of(lid)
            st = dbm.APPROVED if cfg.auto_approve else (dbm.PENDING if cfg.update_needs_review else keep)
            if not cfg.auto_approve and store.in_approved_stagepack(lid):
                st = dbm.PENDING  # Beta 7 review: an approved pack must not change under its players without a look

            version = store.update(lid, info, desc, pr, st)
            store.set_icon(lid, icon, icon_bg)  # a client that sends none keeps the earlier icon
            store.set_thumb(lid, png)  # the level changed: a new picture, or none (the old one would show a stale level)
            meta = store.meta(lid) or {}
            self._send(200, {"id": lid, "code": meta.get("code"), "title": info.title, "version": version, "status": st})

    return ThreadingHTTPServer((host, port), H), store
