import json
import re
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from urllib.parse import parse_qs, urlparse

from . import levelcode
from .db import Store

MAX_BODY = 6 << 20          # upload cap (raw HTTP body)
MAX_CODE_CHARS = 2 << 20    # a shared level code is far smaller than the 4 MB the game tolerates
UPLOADS_PER_DAY = 20


def make_server(host="127.0.0.1", port=8080, store=None, allow_origin="*", trust_proxy=False):
    store = store or Store()

    class H(BaseHTTPRequestHandler):
        server_version = "MVRServer/1"

        def log_message(self, *a):
            pass

        def _send(self, status, body, ctype="application/json"):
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
            self.end_headers()
            self.wfile.write(data)

        def _err(self, status, msg):
            self._send(status, {"error": msg})

        def do_OPTIONS(self):
            self._send(204, b"")

        def _ip(self):
            if trust_proxy:  # only behind our own Caddy, which sets the header
                xf = self.headers.get("X-Forwarded-For", "")
                if xf:
                    return xf.split(",")[-1].strip()[:64]
            return self.client_address[0]

        def _who(self):
            """Likes and reports: the game's random device key when it sends a sane one, else the IP."""
            k = self.headers.get("X-Device-Key", "")
            if 16 <= len(k) <= 64 and re.fullmatch(r"[A-Za-z0-9_-]+", k):
                return "dev:" + k
            return self._ip()

        def do_GET(self):
            u = urlparse(self.path)
            q = parse_qs(u.query)
            if u.path == "/api/health":
                return self._send(200, {"ok": True})
            if u.path == "/api/levels":
                try:
                    limit = max(1, min(100, int(q.get("limit", ["50"])[0])))
                    offset = max(0, int(q.get("offset", ["0"])[0]))
                except ValueError:
                    return self._err(400, "bad number")
                return self._send(200, {"levels": store.list(q.get("q", [""])[0][:100], limit, offset, q.get("sort", ["new"])[0])})
            m = re.fullmatch(r"/api/levels/(\d+)(/code)?", u.path)
            if m:
                lid = int(m.group(1))
                if m.group(2):
                    c = store.code(lid)
                    return self._send(200, c, "text/plain") if c else self._err(404, "no such level")
                meta = store.meta(lid)
                return self._send(200, meta) if meta else self._err(404, "no such level")
            self._err(404, "not found")

        def do_POST(self):
            u = urlparse(self.path)
            try:
                n = int(self.headers.get("Content-Length", "0"))
            except ValueError:
                return self._err(400, "bad length")
            if n > MAX_BODY:
                return self._err(413, "body too big")
            raw = self.rfile.read(n)
            if u.path == "/api/levels":
                ctype = self.headers.get("Content-Type", "")
                try:
                    text = json.loads(raw)["code"] if "json" in ctype else raw.decode("utf-8")
                except (ValueError, KeyError, TypeError, UnicodeDecodeError):
                    return self._err(400, 'send {"code": "MVR2-..."} or the code as plain text')
                if not isinstance(text, str) or len(text) > MAX_CODE_CHARS:
                    return self._err(413, "code too long")
                try:
                    info = levelcode.parse(text)
                except levelcode.LevelCodeError as e:
                    return self._err(400, str(e))
                if store.is_banned(self._ip(), info.creator):
                    return self._err(403, "uploads are blocked for this user")
                if not store.rate_ok(self._ip(), UPLOADS_PER_DAY):
                    return self._err(429, "too many uploads today")
                lid, new = store.add(info)
                return self._send(201 if new else 200, {"id": lid, "new": new, "title": info.title})
            m = re.fullmatch(r"/api/levels/(\d+)/report", u.path)
            if m:
                reason = ""
                try:
                    j = json.loads(raw or b"{}")
                    reason = str(j.get("reason", "")) if isinstance(j, dict) else ""
                except ValueError:
                    return self._err(400, "bad json")
                n = store.report(int(m.group(1)), self._who(), reason[:200])
                return self._send(200, {"reported": True}) if n is not None else self._err(404, "no such level")
            m = re.fullmatch(r"/api/levels/(\d+)/like", u.path)
            if m:
                likes = store.like(int(m.group(1)), self._who())
                return self._send(200, {"likes": likes}) if likes is not None else self._err(404, "no such level")
            self._err(404, "not found")

    return ThreadingHTTPServer((host, port), H), store
