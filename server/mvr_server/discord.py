"""Read-only cached proxy of neoarc's Discord level list (the Demo 2.1 stage server).

Why: that server is plain http, and this page is https, so a browser would block it. The upstream gives one JSON array (stages.json,
see docs/neoarc_server.md); level files and pictures are Discord CDN links that expire after about a day. We keep the list for a few
minutes (and keep serving the old copy if neoarc's server is down), fetch pictures and level files only from the Discord CDN hosts,
with a timeout and a size limit, and cache what we fetched in a small bounded cache. Nothing is ever sent upstream except GETs.
Creator names go through the same text filter as our own levels; nothing else from a post (description, avatar) is shown.
"""
import json
import threading
import time
import urllib.error
import urllib.request
from urllib.parse import urlparse

NEOARC_BASE = "http://146.56.38.22:20000"
CDN_HOSTS = ("cdn.discordapp.com", "media.discordapp.net")
MAX_LIST_BYTES = 8 << 20
MAX_LEVEL_BYTES = 1 << 20
MAX_PICTURE_BYTES = 2 << 20
MIN_FETCH_GAP = 60      # seconds between any two upstream list fetches, across all visitors (forced ones too)
BLOB_CAP = 50
NEG_TTL = 300           # a picture / level that failed is not asked for again for 5 minutes
DISCORD_EPOCH_MS = 1420070400000


class _NoRedirect(urllib.request.HTTPRedirectHandler):
    def redirect_request(self, *a, **k):
        return None  # a redirect is an error reply (3xx), never followed: a CDN host must not bounce us elsewhere


_OPENER = urllib.request.build_opener(_NoRedirect)


def http_get(url, timeout, limit=MAX_LIST_BYTES):
    """(status, bytes, content type); raises OSError on a network problem. No redirects; reads at most limit + 1 bytes."""
    req = urllib.request.Request(url, headers={"User-Agent": "MultiverseRevival-web/1.0"})
    try:
        with _OPENER.open(req, timeout=timeout) as r:
            return r.status, r.read(limit + 1), r.headers.get("Content-Type", "")
    except urllib.error.HTTPError as e:
        return e.code, b"", ""
    except (urllib.error.URLError, TimeoutError, ValueError) as e:
        raise OSError(str(e))


def _cdn_ok(url, hosts):
    u = urlparse(url)
    return u.scheme == "https" and (u.hostname or "") in hosts if hosts else u.scheme in ("http", "https")


def _jump(reactions):
    if isinstance(reactions, str):
        try:
            reactions = json.loads(reactions)
        except ValueError:
            return 0
    n = reactions.get("jump") if isinstance(reactions, dict) else 0
    return max(0, min(1000000, n)) if isinstance(n, int) and not isinstance(n, bool) else 0


class DiscordProxy:
    def __init__(self, base=NEOARC_BASE, fetch=None, ttl=300, timeout=8, cdn_hosts=CDN_HOSTS, text_filter=None, clock=time.time):
        self.base, self.fetch, self.ttl, self.timeout = base.rstrip("/"), fetch or http_get, ttl, timeout
        self.hosts, self.flt, self.clock = cdn_hosts, text_filter, clock
        self.lock = threading.Lock()
        self.entries = []      # public records, newest first
        self.urls = {}         # id -> (map url, picture url)
        self.fetched = None
        self.blobs = {}        # (id, kind) -> (time, ctype, bytes); small, bounded
        self.fails = 0
        self.busy = False      # one list refresh at a time

    # ---- the list ----
    def _clean(self, text, maxlen):
        text = "".join(c for c in str(text or "") if c >= " ")[:maxlen].strip()
        if self.flt:
            try:
                self.flt.clean(text, "name", maxlen)
            except ValueError:
                return ""
        return text

    def refresh(self, force=False):
        """Fetches the list when it is stale (or force), at most one at a time and at most once per MIN_FETCH_GAP seconds.
        The network call happens outside the lock; callers that cannot refresh get the cached list at once."""
        with self.lock:
            now = self.clock()
            have = bool(self.entries)
            if self.busy:
                return have
            if have and not force and now - self.fetched < self.ttl:
                return True
            if self.fetched is not None and now - self.fetched < MIN_FETCH_GAP:
                return have
            self.busy, self.fetched = True, now
        entries = urls = None
        try:
            status, body, _ = self.fetch(self.base + "/stages.json", self.timeout, MAX_LIST_BYTES)
            if status != 200 or len(body) > MAX_LIST_BYTES:
                raise OSError("bad reply")
            raw = json.loads(body.decode("utf-8", "replace"))
            if not isinstance(raw, list):
                raise ValueError("not a list")
            entries, urls = self._parse(raw)
        except (OSError, ValueError):
            pass
        with self.lock:
            self.busy = False
            if entries is None:
                self.fails += 1
                return bool(self.entries)  # keep serving the old list
            self.fails = 0
            self.entries, self.urls = entries, urls
            return True

    def _parse(self, raw):
        out, urls = [], {}
        for t in raw:
            if not isinstance(t, dict):
                continue
            tid, murl = str(t.get("thread_id", "")), str(t.get("main_map_file_url", ""))
            if not tid.isdigit() or not _cdn_ok(murl, self.hosts):
                continue
            purl = str(t.get("main_image_url", ""))
            purl = purl if _cdn_ok(purl, self.hosts) else ""
            title = self._clean(t.get("title"), 64) or "Untitled level"
            out.append({"id": tid, "title": title, "creator": self._clean(t.get("author_name"), 32),
                        "creator_id": str(t.get("author_id", ""))[:24], "has_thumb": bool(purl), "likes": _jump(t.get("reactions")),
                        "created": ((int(tid) >> 22) + DISCORD_EPOCH_MS) // 1000})
            urls[tid] = (murl, purl)
        return out, urls

    def list(self, q="", sort="new", limit=24, offset=0):
        self.refresh()
        with self.lock:
            rows = self.entries
        q = q.strip().lower()
        if q:
            rows = [e for e in rows if q in e["title"].lower() or q in e["creator"].lower()]
        if sort == "popular":
            rows = sorted(rows, key=lambda e: (-e["likes"], -e["created"]))
        return {"levels": rows[offset:offset + limit], "total": len(rows), "available": bool(self.entries)}

    # ---- pictures and level files ----
    def blob(self, lid, kind):
        """(content type, bytes) of the picture ('thumb') or level file ('level'), or None. A failure is remembered for NEG_TTL
        seconds; an expired Discord link triggers one (rate-limited) list refresh and a retry."""
        key = (lid, kind)
        with self.lock:
            hit = self.blobs.get(key)
            if hit and self.clock() - hit[0] < (3600 if hit[2] is not None else NEG_TTL):
                return (hit[1], hit[2]) if hit[2] is not None else None
        self.refresh()
        limit = MAX_LEVEL_BYTES if kind == "level" else MAX_PICTURE_BYTES
        result = None
        for attempt in (0, 1):
            with self.lock:
                u = self.urls.get(lid)
            url = u[0 if kind == "level" else 1] if u else ""
            if not url:
                break
            try:
                status, data, ctype = self.fetch(url, self.timeout, limit)
            except OSError:
                break
            if status == 200 and 0 < len(data) <= limit:
                if kind == "thumb":
                    ctype = ctype.split(";")[0].strip().lower()
                    if ctype not in ("image/png", "image/jpeg", "image/gif", "image/webp"):
                        break
                else:
                    ctype = "application/octet-stream"
                result = (ctype, data)
                break
            if attempt == 0 and status in (403, 404):  # link expired: neoarc's list has a fresh one (if the gap allows a fetch)
                self.refresh(force=True)
                continue
            break
        with self.lock:
            if len(self.blobs) >= BLOB_CAP:
                self.blobs.pop(next(iter(self.blobs)))
            self.blobs[key] = (self.clock(), result[0] if result else None, result[1] if result else None)
        return result
