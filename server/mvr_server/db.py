import hashlib
import hmac
import json
import secrets
import sqlite3
import threading
import time

from . import levelcode

# Share codes (like Mario Maker's): 9 characters shown XXX-XXX-XXX, random, no 0 O 1 I L so they survive being read aloud.
CODE_ALPHABET = "23456789ABCDEFGHJKMNPQRSTUVWXYZ"
CODE_LEN = 9

# A level's moderation state. Public browsing lists only 'approved'; 'pending' levels show in the quiet "new" list and
# open by code; the rest answer "level not available".
PENDING, APPROVED, HIDDEN, AUTO_HIDDEN, REMOVED = "pending", "approved", "hidden", "auto_hidden", "removed"
VISIBLE_BY_CODE = (PENDING, APPROVED)

SCHEMA = """
CREATE TABLE IF NOT EXISTS levels(
  id INTEGER PRIMARY KEY AUTOINCREMENT,
  public_code TEXT UNIQUE,         -- XXX-XXX-XXX with dashes removed; never changes, also after updates
  content_hash TEXT,               -- canonical level hash of the CURRENT version (duplicate check)
  title TEXT, creator TEXT, description TEXT DEFAULT '',
  game_theme TEXT, theme TEXT, code_version INTEGER,
  code TEXT,                       -- the MVR level code of the current version
  level_crc TEXT,
  creator_id TEXT,                 -- NULL until accounts exist; an account then owns the level and edit_key_hash is retired
  edit_key_hash TEXT,              -- sha256 of the secret edit key given to the uploader on first upload
  version INTEGER DEFAULT 1,
  clear_ms INTEGER, proof TEXT,    -- the clear proof of the current version (json)
  status TEXT DEFAULT 'pending',
  likes INTEGER DEFAULT 0, downloads INTEGER DEFAULT 0,
  created REAL, updated REAL, uploader_ip TEXT
);
CREATE TABLE IF NOT EXISTS level_versions(     -- every replaced version, for the admin to roll back to
  level_id INTEGER, version INTEGER, code TEXT, content_hash TEXT, level_crc TEXT, clear_ms INTEGER, proof TEXT, at REAL,
  PRIMARY KEY(level_id, version));
CREATE TABLE IF NOT EXISTS likes(level_id INTEGER, ip TEXT, PRIMARY KEY(level_id, ip));
CREATE TABLE IF NOT EXISTS reports(level_id INTEGER, ip TEXT, kind TEXT, reason TEXT, at REAL, PRIMARY KEY(level_id, ip));
CREATE TABLE IF NOT EXISTS events(kind TEXT, ip TEXT, at REAL);   -- rate limiting: upload / lookup / miss
CREATE INDEX IF NOT EXISTS events_idx ON events(kind, ip, at);
CREATE TABLE IF NOT EXISTS thumbs(level_id INTEGER PRIMARY KEY, png BLOB);   -- validated preview PNG (mvr_server/thumb.py)
CREATE TABLE IF NOT EXISTS creator_icons(level_id INTEGER PRIMARY KEY, data TEXT, bg INTEGER);  -- the uploader's 16x16 profile icon (avatar.py)
CREATE TABLE IF NOT EXISTS bans(kind TEXT, value TEXT, at REAL, PRIMARY KEY(kind, value));
CREATE TABLE IF NOT EXISTS stagepacks(            -- Beta 7: stage packs on the levels server (Anthony, Dec 14)
  id INTEGER PRIMARY KEY AUTOINCREMENT, name TEXT, creator TEXT, description TEXT DEFAULT '',
  collection TEXT UNIQUE,          -- set for the game's own stages (admin.py import-official), NULL for player packs
  edit_key_hash TEXT, status TEXT DEFAULT 'pending', downloads INTEGER DEFAULT 0,
  created REAL, updated REAL, uploader_ip TEXT, uploader_id TEXT);
CREATE TABLE IF NOT EXISTS stagepack_levels(pack_id INTEGER, level_id INTEGER, ord INTEGER, PRIMARY KEY(pack_id, level_id));
CREATE TABLE IF NOT EXISTS reserved_owners(name_key TEXT PRIMARY KEY, name TEXT, uploader_id TEXT, at REAL);  -- admin.py reserve-owner
"""

META = ("id,public_code,title,creator,description,game_theme,theme,version,likes,downloads,created,updated,"
        "length(code) AS code_chars,clear_ms,status,collection,source,collection_order,created_approx,"
        "EXISTS(SELECT 1 FROM thumbs t WHERE t.level_id=levels.id) AS has_thumb,"
        "EXISTS(SELECT 1 FROM creator_icons c WHERE c.level_id=levels.id) AS has_creator_icon,"
        "(SELECT c.bg FROM creator_icons c WHERE c.level_id=levels.id) AS creator_bg,"
        "(SELECT c.data FROM creator_icons c WHERE c.level_id=levels.id) AS creator_icon")


def format_code(c):
    return f"{c[0:3]}-{c[3:6]}-{c[6:9]}"


def normalise_code(text):
    """'abc-def ghj' -> 'ABCDEFGHJ'; None when it cannot be a share code."""
    if not isinstance(text, str) or len(text) > 32:
        return None
    c = "".join(ch for ch in text.upper() if ch not in "- \t\r\n_.")
    if len(c) != CODE_LEN or any(ch not in CODE_ALPHABET for ch in c):
        return None
    return c


def key_hash(key):
    return hashlib.sha256(key.encode()).hexdigest()


class Store:
    def __init__(self, path=":memory:"):
        self.db = sqlite3.connect(path, check_same_thread=False)
        self.db.row_factory = sqlite3.Row
        self.lock = threading.RLock()
        self.db.executescript(SCHEMA)
        self._migrate()

    def _columns(self, table):
        return {r["name"] for r in self.db.execute(f"PRAGMA table_info({table})")}

    def _migrate(self):
        """Upgrades a database made by an older server (the first deployed one, 8e071f8, and the dev builds before the
        moderation work): new level columns, the `reports` and `likes` tables keyed by IP, hidden -> status, a share code and a
        content hash for every old level. Safe to run on a current database (it does nothing)."""
        have = self._columns("levels")
        add = {"public_code": "TEXT", "content_hash": "TEXT", "description": "TEXT DEFAULT ''", "level_crc": "TEXT",
               "creator_id": "TEXT", "edit_key_hash": "TEXT", "version": "INTEGER DEFAULT 1", "clear_ms": "INTEGER",
               "proof": "TEXT", "status": "TEXT DEFAULT 'approved'", "updated": "REAL", "uploader_ip": "TEXT",
               "code_version": "INTEGER", "uploader_id": "TEXT",
               # Beta 7: the game's own stages, moved out of the game (Anthony, Dec 14): which stage pack, from which version
               "collection": "TEXT", "source": "TEXT", "collection_order": "INTEGER",
               # Dec 16 (Anthony: "their dates from when they were created"): 1 = the date is the version's build date
               "created_approx": "INTEGER DEFAULT 0"}
        for col, typ in add.items():
            if col not in have:
                self.db.execute(f"ALTER TABLE levels ADD COLUMN {col} {typ}")
        if "version" in have and "code_version" not in have:  # the old column "version" meant the MVR code version
            self.db.execute("UPDATE levels SET code_version=version, version=1")
        if "status" not in have and "hidden" in have:  # old moderation flag: a hidden level stays hidden
            self.db.execute("UPDATE levels SET status=? WHERE hidden=1", (HIDDEN,))
        # reports (level_id, who, reason, at) -> (level_id, ip, kind, reason, at); likes (level_id, who) -> (level_id, ip)
        if "ip" not in self._columns("reports"):
            self.db.execute("ALTER TABLE reports RENAME TO reports_old")
            self.db.execute("CREATE TABLE reports(level_id INTEGER, ip TEXT, kind TEXT, reason TEXT, at REAL, PRIMARY KEY(level_id, ip))")
            self.db.execute("INSERT OR IGNORE INTO reports SELECT level_id, who, 'other', reason, at FROM reports_old")
            self.db.execute("DROP TABLE reports_old")
        if "ip" not in self._columns("likes"):
            self.db.execute("ALTER TABLE likes RENAME TO likes_old")
            self.db.execute("CREATE TABLE likes(level_id INTEGER, ip TEXT, PRIMARY KEY(level_id, ip))")
            self.db.execute("INSERT OR IGNORE INTO likes SELECT level_id, who FROM likes_old")
            self.db.execute("DROP TABLE likes_old")
        for r in self.db.execute("SELECT id FROM levels WHERE public_code IS NULL").fetchall():
            self.db.execute("UPDATE levels SET public_code=?, updated=created WHERE id=?", (self._new_code(), r["id"]))
        self.db.execute("UPDATE levels SET updated=created WHERE updated IS NULL")
        # the duplicate check needs every level's content hash; levels whose code no longer parses keep none
        for r in self.db.execute("SELECT id, code FROM levels WHERE content_hash IS NULL AND code IS NOT NULL").fetchall():
            try:
                info = levelcode.parse(r["code"])
            except levelcode.LevelCodeError:
                continue
            self.db.execute("UPDATE levels SET content_hash=?, level_crc=? WHERE id=?", (info.content_hash, info.level_crc, r["id"]))
        self.db.execute("CREATE UNIQUE INDEX IF NOT EXISTS levels_public_code ON levels(public_code)")
        self.db.execute("CREATE INDEX IF NOT EXISTS levels_hash ON levels(content_hash)")
        self.db.commit()

    def _new_code(self):
        while True:
            c = "".join(secrets.choice(CODE_ALPHABET) for _ in range(CODE_LEN))
            if not self.db.execute("SELECT 1 FROM levels WHERE public_code=?", (c,)).fetchone():
                return c

    # ---- rate limits (sliding windows on the events table) ----
    def hit(self, kind, ip, per, limit, record=True):
        """True when `ip` has done `kind` fewer than `limit` times in the last `per` seconds; then records one more."""
        now = time.time()
        with self.lock:
            self.db.execute("DELETE FROM events WHERE at<?", (now - 2 * 86400,))
            n = self.db.execute("SELECT COUNT(*) FROM events WHERE kind=? AND ip=? AND at>?", (kind, ip, now - per)).fetchone()[0]
            if n >= limit:
                return False
            if record:
                self.db.execute("INSERT INTO events VALUES(?,?,?)", (kind, ip, now))
            self.db.commit()
            return True

    def record(self, kind, ip):
        with self.lock:
            self.db.execute("INSERT INTO events VALUES(?,?,?)", (kind, ip, time.time()))
            self.db.commit()

    def count(self, kind, ip, per):
        with self.lock:
            return self.db.execute("SELECT COUNT(*) FROM events WHERE kind=? AND ip=? AND at>?", (kind, ip, time.time() - per)).fetchone()[0]

    # ---- bans ----
    def ban(self, kind, value, on=True):
        with self.lock:
            if on:
                self.db.execute("INSERT OR REPLACE INTO bans VALUES(?,?,?)", (kind, value, time.time()))
            else:
                self.db.execute("DELETE FROM bans WHERE kind=? AND value=?", (kind, value))
            self.db.commit()

    def is_banned(self, ip, creator):
        with self.lock:
            return self.db.execute(
                "SELECT 1 FROM bans WHERE (kind='ip' AND value=?) OR (kind='creator' AND lower(value)=lower(?))", (ip, creator)).fetchone() is not None

    # ---- levels ----
    def set_dates(self, lid, created, approx=False):
        """An official level's creation date (import-official): created, and updated with it, nothing else changes."""
        with self.lock:
            self.db.execute("UPDATE levels SET created=?, updated=?, created_approx=? WHERE id=?",
                            (float(created), float(created), 1 if approx else 0, lid))
            self.db.commit()

    def fill_game_theme(self, lid, style):
        """Sets game_theme only where it is empty (set-meta: official levels with no GameTheme). True when it changed."""
        with self.lock:
            cur = self.db.execute("UPDATE levels SET game_theme=? WHERE id=? AND (game_theme IS NULL OR game_theme='')",
                                  (style, lid))
            self.db.commit()
            return cur.rowcount > 0

    def find_duplicate(self, content_hash, exclude_id=None):
        with self.lock:
            r = self.db.execute("SELECT id, public_code FROM levels WHERE content_hash=? AND status!=? AND id IS NOT ?",
                                (content_hash, REMOVED, exclude_id)).fetchone()
        return dict(r) if r else None

    def add(self, info, description, proof, ip, status, uploader_id=None):
        """Creates a level; returns (id, public_code, edit_key). The edit key is shown once and only its hash is kept."""
        key = secrets.token_urlsafe(24)
        now = time.time()
        with self.lock:
            code = self._new_code()
            cur = self.db.execute(
                "INSERT INTO levels(public_code,content_hash,title,creator,description,game_theme,theme,code_version,code,level_crc,"
                "edit_key_hash,version,clear_ms,proof,status,created,updated,uploader_ip,uploader_id) VALUES(?,?,?,?,?,?,?,?,?,?,?,1,?,?,?,?,?,?,?)",
                (code, info.content_hash, info.title, info.creator, description, info.game_theme, info.theme, info.version, info.code,
                 info.level_crc, key_hash(key), proof["clear_ms"], json.dumps(proof), status, now, now, ip, uploader_id))
            self.db.commit()
            return cur.lastrowid, code, key

    def import_level(self, info, description, proof, status, wanted_code=None, created=None, updated=None, version=None,
                     edit_key_hash=None, likes=0, downloads=0):
        """Adds a level that came from another server (transfer.py). Keeps its share code when free, else makes a new one.
        With no edit_key_hash nobody can update the level (it has no owner key here). Returns (id, public_code, None)."""
        now = time.time()
        with self.lock:
            code = wanted_code if wanted_code and not self.db.execute("SELECT 1 FROM levels WHERE public_code=?", (wanted_code,)).fetchone() else self._new_code()
            cur = self.db.execute(
                "INSERT INTO levels(public_code,content_hash,title,creator,description,game_theme,theme,code_version,code,level_crc,"
                "edit_key_hash,version,clear_ms,proof,status,likes,downloads,created,updated,uploader_ip) VALUES(?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?)",
                (code, info.content_hash, info.title, info.creator, description, info.game_theme, info.theme, info.version, info.code, info.level_crc,
                 edit_key_hash, int(version) if isinstance(version, int) and version > 0 else 1, proof.get("clear_ms", 0), json.dumps(proof), status,
                 int(likes or 0), int(downloads or 0), float(created) if isinstance(created, (int, float)) else now,
                 float(updated) if isinstance(updated, (int, float)) else now, "import"))
            self.db.commit()
            return cur.lastrowid, code, None

    def status_of(self, lid):
        with self.lock:
            r = self.db.execute("SELECT status FROM levels WHERE id=?", (lid,)).fetchone()
        return r["status"] if r else None

    def same_content(self, lid, content_hash):
        with self.lock:
            r = self.db.execute("SELECT 1 FROM levels WHERE id=? AND content_hash=?", (lid, content_hash)).fetchone()
        return r is not None

    def check_key(self, lid, key):
        """True when `key` is the level's edit key (constant-time compare)."""
        if not isinstance(key, str) or not 8 <= len(key) <= 128:
            return False
        with self.lock:
            r = self.db.execute("SELECT edit_key_hash FROM levels WHERE id=? AND status!=?", (lid, REMOVED)).fetchone()
        return bool(r and r["edit_key_hash"] and hmac.compare_digest(r["edit_key_hash"], key_hash(key)))

    def update(self, lid, info, description, proof, status):
        """Replaces the level's content, keeping id, public code, likes and downloads. The old version is kept for rollback."""
        now = time.time()
        with self.lock:
            old = self.db.execute("SELECT * FROM levels WHERE id=?", (lid,)).fetchone()
            self.db.execute("INSERT OR REPLACE INTO level_versions VALUES(?,?,?,?,?,?,?,?)",
                            (lid, old["version"], old["code"], old["content_hash"], old["level_crc"], old["clear_ms"], old["proof"], now))
            self.db.execute(
                "UPDATE levels SET content_hash=?,title=?,creator=?,description=?,game_theme=?,theme=?,code_version=?,code=?,level_crc=?,"
                "version=version+1,clear_ms=?,proof=?,status=?,updated=? WHERE id=?",
                (info.content_hash, info.title, info.creator, description, info.game_theme, info.theme, info.version, info.code,
                 info.level_crc, proof["clear_ms"], json.dumps(proof), status, now, lid))
            self.db.commit()
            return old["version"] + 1

    def _vis(self, statuses):
        return "(" + ",".join(f"'{s}'" for s in statuses) + ")"

    def set_collection(self, lid, collection, source, order):
        with self.lock:
            self.db.execute("UPDATE levels SET collection=?, source=?, collection_order=? WHERE id=?", (collection, source, order, lid))
            self.db.commit()

    def collections(self):
        """The official stage collections (the game's former built-in stages): [{collection, count, source}]."""
        with self.lock:
            rows = self.db.execute(
                f"SELECT collection, COUNT(*) AS count, MIN(source) AS source FROM levels WHERE status IN {self._vis((APPROVED,))} "
                "AND collection IS NOT NULL GROUP BY collection ORDER BY collection COLLATE NOCASE").fetchall()
        return [dict(r) for r in rows]

    # ---- stage packs (Beta 7) ----
    def add_stagepack(self, name, creator, description, level_ids, status, ip=None, uploader_id=None, collection=None):
        """A stage pack over levels already on the server, in play order (the first is where it starts).
        Returns (id, edit_key); the key is shown once, like a level's."""
        key = secrets.token_urlsafe(24)
        now = time.time()
        with self.lock:
            cur = self.db.execute(
                "INSERT INTO stagepacks(name,creator,description,collection,edit_key_hash,status,created,updated,uploader_ip,uploader_id) "
                "VALUES(?,?,?,?,?,?,?,?,?,?)", (name, creator, description, collection, key_hash(key), status, now, now, ip, uploader_id))
            pid = cur.lastrowid
            self.db.executemany("INSERT OR IGNORE INTO stagepack_levels VALUES(?,?,?)", [(pid, lid, i) for i, lid in enumerate(level_ids)])
            self.db.commit()
            return pid, key

    def stagepack_by_collection(self, collection):
        with self.lock:
            r = self.db.execute("SELECT id FROM stagepacks WHERE collection=?", (collection,)).fetchone()
        return r["id"] if r else None

    def add_to_stagepack(self, pid, lid):
        with self.lock:
            n = self.db.execute("SELECT COALESCE(MAX(ord), -1) + 1 FROM stagepack_levels WHERE pack_id=?", (pid,)).fetchone()[0]
            self.db.execute("INSERT OR IGNORE INTO stagepack_levels VALUES(?,?,?)", (pid, lid, n))
            self.db.commit()

    def _pack_out(self, r):
        """A pack row for the game: only its public levels count (a pack never shows a hidden or pending level)."""
        d = {k: r[k] for k in ("id", "name", "creator", "description", "downloads", "created", "updated")}
        d["official"] = r["collection"] is not None
        levels = self.db.execute(
            f"SELECT l.id, l.game_theme, EXISTS(SELECT 1 FROM thumbs t WHERE t.level_id=l.id) AS has_thumb FROM stagepack_levels s "
            f"JOIN levels l ON l.id=s.level_id WHERE s.pack_id=? AND l.status IN {self._vis((APPROVED,))} ORDER BY s.ord", (r["id"],)).fetchall()
        d["levels"] = len(levels)
        styles = []
        for lv in levels:
            if lv["game_theme"] and lv["game_theme"] not in styles:
                styles.append(lv["game_theme"])
        d["styles"] = styles
        d["thumb_level"] = next((lv["id"] for lv in levels if lv["has_thumb"]), None)  # its picture: /levels/<id>/thumb.png
        return d

    def stagepacks(self, q="", limit=50, offset=0, sort="new"):
        """Approved packs with at least one public level, newest first (or "popular": most downloads)."""
        order = "downloads DESC, id DESC" if sort == "popular" else ("name COLLATE NOCASE, id" if sort == "name" else "created DESC, id DESC")
        like = f"%{q}%"
        # Paged in SQL (Beta 7 review): only packs with a public level, and only this page is expanded (_pack_out).
        with self.lock:
            rows = self.db.execute(
                f"SELECT * FROM stagepacks p WHERE status=? AND (name LIKE ? OR creator LIKE ?) AND EXISTS("
                f"SELECT 1 FROM stagepack_levels s JOIN levels l ON l.id=s.level_id WHERE s.pack_id=p.id "
                f"AND l.status IN {self._vis((APPROVED,))}) ORDER BY {order} LIMIT ? OFFSET ?",
                (APPROVED, like, like, limit, offset)).fetchall()
            return [self._pack_out(r) for r in rows]

    def in_approved_stagepack(self, lid):
        """True when the level is part of an approved stage pack (an edit to it then goes back to review)."""
        with self.lock:
            return self.db.execute("SELECT 1 FROM stagepack_levels s JOIN stagepacks p ON p.id=s.pack_id WHERE s.level_id=? "
                                   "AND p.status=? LIMIT 1", (lid, APPROVED)).fetchone() is not None

    def stagepack(self, pid, count_download=False):
        """One approved pack and its public levels in play order (level metadata, as /levels/<id> gives it), or None."""
        with self.lock:
            r = self.db.execute("SELECT * FROM stagepacks WHERE id=? AND status=?", (pid, APPROVED)).fetchone()
            if not r:
                return None
            d = self._pack_out(r)
            if d["levels"] == 0:
                return None
            # One query for every stage (Beta 7 review: no N+1 while holding the lock).
            d["stages"] = [self._out(x) for x in self.db.execute(
                f"SELECT {META} FROM levels JOIN stagepack_levels s ON s.level_id=levels.id WHERE s.pack_id=? "
                f"AND levels.status IN {self._vis((APPROVED,))} ORDER BY s.ord", (pid,))]
            if count_download:
                self.db.execute("UPDATE stagepacks SET downloads=downloads+1 WHERE id=?", (pid,))
                self.db.commit()
        return d

    def stagepack_admin(self, status=None):
        with self.lock:
            q = "SELECT id,name,creator,status,collection,created FROM stagepacks" + (" WHERE status=?" if status else "") + " ORDER BY id DESC"
            return [dict(r) for r in self.db.execute(q, (status,) if status else ())]

    def set_stagepack_status(self, pid, status):
        with self.lock:
            c = self.db.execute("UPDATE stagepacks SET status=?, updated=? WHERE id=?", (status, time.time(), pid)).rowcount
            self.db.commit()
        return c > 0

    def level_id_by_code(self, code9):
        with self.lock:
            r = self.db.execute("SELECT id FROM levels WHERE public_code=? AND status!=?", (code9, REMOVED)).fetchone()
        return r["id"] if r else None

    def list(self, q="", limit=50, offset=0, sort="new", include_pending=False, style="", icons=False, collection=""):
        order = {"new": "created DESC, id DESC", "updated": "updated DESC, id DESC", "likes": "likes DESC, id DESC",
                 "downloads": "downloads DESC, id DESC",
                 "popular": "likes DESC, downloads DESC, id DESC"}.get(sort, "created DESC, id DESC")
        vis = self._vis(VISIBLE_BY_CODE if include_pending else (APPROVED,))
        like = f"%{q}%"
        with self.lock:
            rows = self.db.execute(
                f"SELECT {META} FROM levels WHERE status IN {vis} AND (title LIKE ? OR creator LIKE ? OR description LIKE ?) "
                f"AND (?='' OR game_theme=?) AND (?='' OR collection=?) ORDER BY {'collection_order, id' if collection else order} "
                "LIMIT ? OFFSET ?", (like, like, like, style, style, collection, collection, limit, offset)).fetchall()
        return [self._out(r, icons) for r in rows]

    def _out(self, r, icons=False):
        d = dict(r)
        d["code"] = format_code(d.pop("public_code"))
        d["created"], d["updated"] = d.get("created"), d.get("updated") or d.get("created")
        d.pop("status", None)
        d["has_thumb"] = bool(d.get("has_thumb"))
        d["has_creator_icon"] = bool(d.get("has_creator_icon"))
        d["creator_bg"] = d.get("creator_bg") or 0
        if not icons:  # the icon data itself only goes to callers that ask (list ?icons=1, by-code, one level)
            d.pop("creator_icon", None)
        return d

    def styles(self):
        """The game styles of the public levels, most used first: [{style, count}]."""
        with self.lock:
            rows = self.db.execute("SELECT game_theme AS style, COUNT(*) AS count FROM levels WHERE status=? AND game_theme!='' "
                                   "GROUP BY game_theme ORDER BY count DESC, game_theme LIMIT 100", (APPROVED,)).fetchall()
        return [dict(r) for r in rows]

    def set_icon(self, lid, data, bg):
        """Keeps the uploader's icon; None leaves an earlier one alone (an update from a client that sends none)."""
        if data is None:
            return
        with self.lock:
            self.db.execute("INSERT OR REPLACE INTO creator_icons VALUES(?,?,?)", (lid, data, bg))
            self.db.commit()

    def icon(self, lid):
        with self.lock:
            r = self.db.execute(f"SELECT data, bg FROM creator_icons WHERE level_id=? AND level_id IN "
                                f"(SELECT id FROM levels WHERE status IN {self._vis(VISIBLE_BY_CODE)})", (lid,)).fetchone()
        return (r["data"], r["bg"]) if r else None

    def set_thumb(self, lid, png):
        with self.lock:
            if png:
                self.db.execute("INSERT OR REPLACE INTO thumbs VALUES(?,?)", (lid, png))
            else:
                self.db.execute("DELETE FROM thumbs WHERE level_id=?", (lid,))
            self.db.commit()

    def thumb(self, lid):
        with self.lock:
            r = self.db.execute(f"SELECT png FROM thumbs WHERE level_id=? AND level_id IN "
                                f"(SELECT id FROM levels WHERE status IN {self._vis(VISIBLE_BY_CODE)})", (lid,)).fetchone()
        return bytes(r["png"]) if r else None

    def meta(self, lid):
        with self.lock:
            r = self.db.execute(f"SELECT {META} FROM levels WHERE id=? AND status IN {self._vis(VISIBLE_BY_CODE)}", (lid,)).fetchone()
        return self._out(r, True) if r else None

    def meta_by_code(self, code9):
        with self.lock:
            r = self.db.execute(f"SELECT {META} FROM levels WHERE public_code=? AND status IN {self._vis(VISIBLE_BY_CODE)}", (code9,)).fetchone()
        return self._out(r, True) if r else None

    def code(self, lid):
        with self.lock:
            r = self.db.execute(f"SELECT code FROM levels WHERE id=? AND status IN {self._vis(VISIBLE_BY_CODE)}", (lid,)).fetchone()
            if r:
                self.db.execute("UPDATE levels SET downloads=downloads+1 WHERE id=?", (lid,))
                self.db.commit()
        return r["code"] if r else None

    def like(self, lid, ip):
        """One like per IP per level. Returns the like count, or None when the level is not available."""
        with self.lock:
            if not self.db.execute(f"SELECT 1 FROM levels WHERE id=? AND status IN {self._vis(VISIBLE_BY_CODE)}", (lid,)).fetchone():
                return None
            try:
                self.db.execute("INSERT INTO likes VALUES(?,?)", (lid, ip))
                self.db.execute("UPDATE levels SET likes=likes+1 WHERE id=?", (lid,))
                self.db.commit()
            except sqlite3.IntegrityError:
                pass
            return self.db.execute("SELECT likes FROM levels WHERE id=?", (lid,)).fetchone()[0]

    def report(self, lid, ip, kind, reason, hide_after, impossible_after):
        """One report per IP per level (a repeat replaces it). Auto-hides the level at the thresholds.
        Returns (total reports, impossible reports, auto_hidden_now) or None when the level is not available."""
        with self.lock:
            r = self.db.execute(f"SELECT status FROM levels WHERE id=? AND status IN {self._vis(VISIBLE_BY_CODE)}", (lid,)).fetchone()
            if not r:
                return None
            self.db.execute("INSERT OR REPLACE INTO reports VALUES(?,?,?,?,?)", (lid, ip, kind, reason, time.time()))
            total = self.db.execute("SELECT COUNT(*) FROM reports WHERE level_id=?", (lid,)).fetchone()[0]
            imp = self.db.execute("SELECT COUNT(*) FROM reports WHERE level_id=? AND kind='impossible'", (lid,)).fetchone()[0]
            hidden = False
            if total >= hide_after or imp >= impossible_after:
                self.db.execute("UPDATE levels SET status=? WHERE id=?", (AUTO_HIDDEN, lid))
                hidden = True
            self.db.commit()
            return total, imp, hidden

    # ---- admin ----
    def admin_rows(self, where="1=1", args=(), limit=100):
        with self.lock:
            rows = self.db.execute(
                f"SELECT l.id,l.public_code,l.title,l.creator,l.status,l.version,l.likes,l.downloads,l.clear_ms,l.created,l.uploader_id,"
                f"(SELECT COUNT(*) FROM reports r WHERE r.level_id=l.id) AS reports,"
                f"(SELECT COUNT(*) FROM reports r WHERE r.level_id=l.id AND r.kind='impossible') AS impossible "
                f"FROM levels l WHERE {where} ORDER BY l.id DESC LIMIT ?", (*args, limit)).fetchall()
        return [dict(r) for r in rows]

    # --- reserved owners: a name only one uploader may publish under (names.creator_for_upload) ---
    def reserve_owner(self, name, uploader_id, name_key):
        with self.lock:
            self.db.execute("INSERT OR REPLACE INTO reserved_owners VALUES(?,?,?,?)", (name_key, name, uploader_id, time.time()))
            self.db.commit()

    def unreserve_owner(self, name_key):
        with self.lock:
            c = self.db.execute("DELETE FROM reserved_owners WHERE name_key=?", (name_key,)).rowcount
            self.db.commit()
        return c > 0

    def reserved_owners(self):
        """{name_key: uploader_id}"""
        with self.lock:
            return {r["name_key"]: r["uploader_id"] for r in self.db.execute("SELECT name_key, uploader_id FROM reserved_owners")}

    def reserved_rows(self):
        with self.lock:
            return [dict(r) for r in self.db.execute("SELECT name, uploader_id, at FROM reserved_owners ORDER BY name")]

    def set_creator(self, lid, name):
        """The creator shown for a level (admin.py set-creator): metadata only, the level code keeps its own field."""
        with self.lock:
            c = self.db.execute("UPDATE levels SET creator=? WHERE id=?", (name, lid)).rowcount
            self.db.commit()
        return c > 0

    def set_status(self, lid, status, clear_reports=False):
        with self.lock:
            c = self.db.execute("UPDATE levels SET status=? WHERE id=?", (status, lid)).rowcount
            if clear_reports:
                self.db.execute("DELETE FROM reports WHERE level_id=?", (lid,))
            self.db.commit()
        return c > 0

    def report_rows(self, lid):
        with self.lock:
            return [dict(r) for r in self.db.execute("SELECT kind,reason,at FROM reports WHERE level_id=? ORDER BY at", (lid,))]

    def versions(self, lid):
        with self.lock:
            cur = self.db.execute("SELECT version,updated,clear_ms FROM levels WHERE id=?", (lid,)).fetchone()
            old = self.db.execute("SELECT version,at AS updated,clear_ms FROM level_versions WHERE level_id=? ORDER BY version", (lid,)).fetchall()
        return [dict(r) for r in old] + ([dict(cur)] if cur else [])

    def rollback(self, lid, version):
        """Makes an old version current again (the replaced one goes to the history). The level returns to 'pending'."""
        with self.lock:
            v = self.db.execute("SELECT * FROM level_versions WHERE level_id=? AND version=?", (lid, version)).fetchone()
            cur = self.db.execute("SELECT * FROM levels WHERE id=?", (lid,)).fetchone()
            if not v or not cur:
                return False
            self.db.execute("INSERT OR REPLACE INTO level_versions VALUES(?,?,?,?,?,?,?,?)",
                            (lid, cur["version"], cur["code"], cur["content_hash"], cur["level_crc"], cur["clear_ms"], cur["proof"], time.time()))
            self.db.execute("UPDATE levels SET code=?,content_hash=?,level_crc=?,clear_ms=?,proof=?,version=version+1,status=?,updated=? WHERE id=?",
                            (v["code"], v["content_hash"], v["level_crc"], v["clear_ms"], v["proof"], PENDING, time.time(), lid))
            self.db.commit()
        return True
