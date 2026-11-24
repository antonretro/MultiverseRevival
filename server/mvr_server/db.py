import hashlib
import sqlite3
import threading
import time


class Store:
    def __init__(self, path=":memory:"):
        self.db = sqlite3.connect(path, check_same_thread=False)
        self.db.row_factory = sqlite3.Row
        self.lock = threading.Lock()
        self.db.executescript("""
        CREATE TABLE IF NOT EXISTS levels(
          id INTEGER PRIMARY KEY AUTOINCREMENT, hash TEXT UNIQUE, title TEXT, creator TEXT,
          game_theme TEXT, theme TEXT, version INTEGER, code TEXT, likes INTEGER DEFAULT 0,
          downloads INTEGER DEFAULT 0, created REAL, hidden INTEGER DEFAULT 0);
        CREATE TABLE IF NOT EXISTS bans(kind TEXT, value TEXT, at REAL, PRIMARY KEY(kind, value));
        CREATE TABLE IF NOT EXISTS likes(level_id INTEGER, who TEXT, PRIMARY KEY(level_id, who));
        CREATE TABLE IF NOT EXISTS reports(level_id INTEGER, who TEXT, reason TEXT, at REAL, PRIMARY KEY(level_id, who));
        CREATE TABLE IF NOT EXISTS uploads(who TEXT, at REAL);
        """)

    def rate_ok(self, who, per_day):
        with self.lock:
            n = self.db.execute("SELECT COUNT(*) FROM uploads WHERE who=? AND at>?", (who, time.time() - 86400)).fetchone()[0]
            if n >= per_day:
                return False
            self.db.execute("INSERT INTO uploads VALUES(?,?)", (who, time.time()))
            self.db.commit()
            return True

    def add(self, info):
        h = hashlib.sha256(info.code.encode()).hexdigest()
        with self.lock:
            row = self.db.execute("SELECT id FROM levels WHERE hash=?", (h,)).fetchone()
            if row:
                return row["id"], False
            cur = self.db.execute(
                "INSERT INTO levels(hash,title,creator,game_theme,theme,version,code,created) VALUES(?,?,?,?,?,?,?,?)",
                (h, info.title, info.creator, info.game_theme, info.theme, info.version, info.code, time.time()))
            self.db.commit()
            return cur.lastrowid, True

    META = "id,title,creator,game_theme,theme,version,likes,downloads,created,length(code) AS code_chars"

    def list(self, q="", limit=50, offset=0, sort="new"):
        order = {"new": "id DESC", "likes": "likes DESC, id DESC", "downloads": "downloads DESC, id DESC"}.get(sort, "id DESC")
        like = f"%{q}%"
        with self.lock:
            rows = self.db.execute(
                f"SELECT {self.META} FROM levels WHERE hidden=0 AND (title LIKE ? OR creator LIKE ?) ORDER BY {order} LIMIT ? OFFSET ?",
                (like, like, limit, offset)).fetchall()
        return [dict(r) for r in rows]

    def meta(self, lid):
        with self.lock:
            r = self.db.execute(f"SELECT {self.META} FROM levels WHERE id=? AND hidden=0", (lid,)).fetchone()
        return dict(r) if r else None

    def code(self, lid):
        with self.lock:
            r = self.db.execute("SELECT code FROM levels WHERE id=? AND hidden=0", (lid,)).fetchone()
            if r:
                self.db.execute("UPDATE levels SET downloads=downloads+1 WHERE id=?", (lid,))
                self.db.commit()
        return r["code"] if r else None

    def like(self, lid, who):
        with self.lock:
            if not self.db.execute("SELECT 1 FROM levels WHERE id=? AND hidden=0", (lid,)).fetchone():
                return None
            try:
                self.db.execute("INSERT INTO likes VALUES(?,?)", (lid, who))
                self.db.execute("UPDATE levels SET likes=likes+1 WHERE id=?", (lid,))
                self.db.commit()
            except sqlite3.IntegrityError:
                pass
            return self.db.execute("SELECT likes FROM levels WHERE id=?", (lid,)).fetchone()[0]

    def report(self, lid, who, reason):
        """One report per (level, reporter). Returns the level's report count, or None if it does not exist."""
        with self.lock:
            if not self.db.execute("SELECT 1 FROM levels WHERE id=? AND hidden=0", (lid,)).fetchone():
                return None
            self.db.execute("INSERT OR REPLACE INTO reports VALUES(?,?,?,?)", (lid, who, reason, time.time()))
            self.db.commit()
            return self.db.execute("SELECT COUNT(*) FROM reports WHERE level_id=?", (lid,)).fetchone()[0]

    def admin_reports(self, limit=50):
        with self.lock:
            rows = self.db.execute("""SELECT l.id, l.title, l.creator, l.hidden, COUNT(*) AS n, MAX(r.reason) AS reason
              FROM reports r JOIN levels l ON l.id=r.level_id GROUP BY l.id ORDER BY n DESC, l.id DESC LIMIT ?""", (limit,)).fetchall()
        return [dict(r) for r in rows]

    # ---- admin ----
    def set_hidden(self, lid, hidden):
        with self.lock:
            c = self.db.execute("UPDATE levels SET hidden=? WHERE id=?", (1 if hidden else 0, lid)).rowcount
            self.db.commit()
        return c > 0

    def ban(self, kind, value, on=True):
        with self.lock:
            if on:
                self.db.execute("INSERT OR REPLACE INTO bans VALUES(?,?,?)", (kind, value, time.time()))
            else:
                self.db.execute("DELETE FROM bans WHERE kind=? AND value=?", (kind, value))
            self.db.commit()

    def is_banned(self, ip, creator):
        with self.lock:
            return self.db.execute("SELECT 1 FROM bans WHERE (kind='ip' AND value=?) OR (kind='creator' AND lower(value)=lower(?))",
                                   (ip, creator)).fetchone() is not None

    def admin_list(self, limit=50):
        with self.lock:
            rows = self.db.execute("SELECT id,title,creator,likes,downloads,hidden FROM levels ORDER BY id DESC LIMIT ?", (limit,)).fetchall()
            bans = self.db.execute("SELECT kind,value FROM bans").fetchall()
        return [dict(r) for r in rows], [dict(b) for b in bans]
