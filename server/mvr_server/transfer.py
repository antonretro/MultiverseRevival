"""Export / import levels between level servers, so a community server can take over if another one goes away.

  admin.py export FILE.json[.gz]  [--with-keys] [--all]     all approved levels (or every non-removed one with --all)
  admin.py import FILE.json[.gz]  [--pending] [--with-keys] [--keep-stats]

The file is one JSON document ("mvr-export-1"). Each level carries what players see (title, creator, description, style, theme, the share
code, the level code, preview picture, creator icon, dates) and what the server checked (clear proof). Likes, downloads and who liked
are NOT carried unless --keep-stats (counts only). `--with-keys` also carries the hash of each level's secret edit key, so the creators can
keep updating their levels on the new server with the key they already hold (only the hash travels, never a key).

Importing is safe to repeat: a level whose content already exists on the target is skipped, a share code that is already taken is replaced
by a fresh one (reported), and every level is validated again with the target's own checks (level code, text rules, preview, icon, proof
shape) before it is stored.
"""
import base64
import gzip
import json
import time

from . import avatar as avatarmod, content, db as dbm, levelcode, proof as proofmod, thumb as thumbmod

FORMAT = "mvr-export-1"


def _open(path, mode):
    if path.endswith(".gz"):
        return gzip.open(path, mode + "t", encoding="utf-8")
    return open(path, mode, encoding="utf-8", newline="\n")


def export_levels(store, path, with_keys=False, include_hidden=False):
    """Writes the levels to `path`; returns how many."""
    where = "status IN ('approved','pending','hidden','auto_hidden')" if include_hidden else "status='approved'"
    with store.lock:
        rows = [dict(r) for r in store.db.execute(f"SELECT * FROM levels WHERE {where} ORDER BY id")]
        thumbs = {r["level_id"]: bytes(r["png"]) for r in store.db.execute("SELECT level_id, png FROM thumbs")}
        icons = {r["level_id"]: (r["data"], r["bg"]) for r in store.db.execute("SELECT level_id, data, bg FROM creator_icons")}
    levels = []
    for r in rows:
        rec = {
            "code": dbm.format_code(r["public_code"]), "title": r["title"], "creator": r["creator"], "description": r["description"] or "",
            "game_theme": r["game_theme"], "theme": r["theme"], "level_code": r["code"], "level_crc": r["level_crc"],
            "version": r["version"], "clear_ms": r["clear_ms"], "proof": json.loads(r["proof"]) if r["proof"] else None,
            "created": r["created"], "updated": r["updated"], "likes": r["likes"], "downloads": r["downloads"], "status": r["status"],
        }
        if r["id"] in thumbs:
            rec["thumbnail"] = base64.b64encode(thumbs[r["id"]]).decode()
        if r["id"] in icons:
            rec["creator_icon"], rec["creator_bg"] = icons[r["id"]]
        if with_keys and r["edit_key_hash"]:
            rec["edit_key_hash"] = r["edit_key_hash"]
        levels.append(rec)
    doc = {"format": FORMAT, "exported": time.strftime("%Y-%m-%d %H:%M:%S"), "count": len(levels), "levels": levels}
    with _open(path, "w") as f:
        json.dump(doc, f, ensure_ascii=False)
    return len(levels)


class ImportReport:
    def __init__(self):
        self.imported = 0
        self.duplicates = 0
        self.rejected = []      # (title, reason)
        self.new_codes = 0      # share codes that were taken, so the level got a new one

    def __str__(self):
        s = f"imported {self.imported}, skipped {self.duplicates} already present, rejected {len(self.rejected)}"
        if self.new_codes:
            s += f", {self.new_codes} got a new share code (theirs was taken)"
        for t, why in self.rejected[:20]:
            s += f"\n  rejected {t!r}: {why}"
        return s


def import_levels(store, path, status=dbm.APPROVED, with_keys=False, keep_stats=False, text_filter=None):
    """Reads an export file into `store`; returns an ImportReport. Never raises for a bad level, only for an unreadable file."""
    flt = text_filter or content.Filter()
    with _open(path, "r") as f:
        doc = json.load(f)
    if not isinstance(doc, dict) or doc.get("format") != FORMAT or not isinstance(doc.get("levels"), list):
        raise ValueError(f"not a {FORMAT} file")
    rep = ImportReport()
    for rec in doc["levels"]:
        title = rec.get("title", "?") if isinstance(rec, dict) else "?"
        try:
            if not isinstance(rec, dict):
                raise ValueError("not an object")
            info = levelcode.parse(rec.get("level_code"))
            info.title = flt.clean(info.title, "title", content.MAX_TITLE, allow_empty=False)
            info.creator = flt.clean(info.creator, "creator name", content.MAX_CREATOR)
            desc = flt.clean(rec.get("description", ""), "description", content.MAX_DESCRIPTION)
            pr = rec.get("proof")
            try:  # the level was accepted by the server it comes from; keep its proof when it still checks out, else just its time
                pr = proofmod.check(pr, info.level_crc)
            except proofmod.ProofError:
                pr = {"clear_ms": int(rec.get("clear_ms") or 0), "level_crc": info.level_crc, "verified": 0, "imported": True}
            png = thumbmod.check_b64(rec["thumbnail"]) if rec.get("thumbnail") else None
            icon, bg = avatarmod.check(rec.get("creator_icon"), rec.get("creator_bg"))
        except (levelcode.LevelCodeError, content.TextError, proofmod.ProofError, thumbmod.ThumbError, avatarmod.AvatarError,
                ValueError, TypeError, KeyError) as e:
            rep.rejected.append((title, str(e)))
            continue
        if store.find_duplicate(info.content_hash):
            rep.duplicates += 1
            continue
        want = dbm.normalise_code(rec.get("code")) if isinstance(rec.get("code"), str) else None
        lid, code9, _key = store.import_level(info, desc, pr, status, wanted_code=want, created=rec.get("created"), updated=rec.get("updated"),
                                             version=rec.get("version"), edit_key_hash=rec.get("edit_key_hash") if with_keys else None,
                                             likes=rec.get("likes") if keep_stats else 0, downloads=rec.get("downloads") if keep_stats else 0)
        if want and code9 != want:
            rep.new_codes += 1
        store.set_thumb(lid, png)
        store.set_icon(lid, icon, bg)
        rep.imported += 1
    return rep
