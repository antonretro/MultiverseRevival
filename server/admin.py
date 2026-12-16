"""Moderation CLI (run on the server, as the service user).

  python3 server/admin.py [--db PATH] COMMAND [ARG...]

  pending                 the quiet "new levels" list: levels waiting for approval (newest first)
  review                  levels that were reported or auto-hidden, most reports first
  list [N]                the latest N levels (default 50) with status, reports and bans
  show ID                 one level: status, versions, reports
  approve ID              show it in the public list (clears its reports)
  hide ID / unhide ID     hide it (owner cannot update it) / back to approved
  remove ID               take it down for good (code and id answer "level not available")
  set-creator ID NAME     change the creator shown for a level (e.g. a file that said "Nintendo"); NAME must pass the name rules
                          except impersonation (admin only: "AntonRetro" is allowed here)
  reserve-owner NAME UPLOADER_ID   only that uploader may publish as NAME (e.g. AntonRetro); everyone else gets their player name
                          or "Player". UPLOADER_ID: `show ID` / `list` on one of their uploads, or on their PC in the game folder:
                          python -c "import hashlib,json;print(hashlib.sha256(json.load(open('config.json'))['DeviceKey'].encode()).hexdigest()[:16])"
  unreserve-owner NAME / reserved   remove one / list them
  versions ID             version history;  rollback ID VERSION  puts an old version back (goes to pending)
  ban-ip IP / unban-ip IP / ban-creator NAME / unban-creator NAME
  export FILE.json[.gz] [--with-keys] [--all]    dump every approved level (+ preview, icon, proof) for another server
  import FILE.json[.gz] [--pending] [--with-keys] [--keep-stats]    load such a dump here (validated again, safe to repeat)
  import-official LEVELS.jsonl [--dry-run] [--skip NAME,NAME]   the game's own stages (tools/make_level_upload.py): approved,
                          credited to each file's creator, tagged with collection + source version, and one stage pack per
                          collection (name/creator from collections.json beside it); a level already here is not added twice
  set-thumbs DIR [--levels LEVELS.jsonl] [--replace] [--dry-run]   attach previews: DIR/<sha1>.png (sha1 + code from the
                          levels file, default DIR/levels.jsonl) or DIR/<share code>.png; existing previews are kept unless --replace
  set-meta LEVELS.jsonl [--dry-run]   fill the style (game_theme) of levels already here that have none, matched by
                          each row's code: its own GameTheme, else SMB (the game's rule); a style already set is kept
  stagepacks [pending]    stage packs (Beta 7);  stagepack-approve ID / stagepack-hide ID
  version show | clear | import FILE.json | set --version "1.0 Beta 4" [--build N] [--date D] [--title T] [--page URL]
          [--download windows=URL ...] [--change "line" ...]   the update notice at /version.json (no game files live on the server)
"""
import datetime
import os
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from mvr_server import db as dbm  # noqa: E402

args = sys.argv[1:]
path = os.path.join(os.path.dirname(os.path.abspath(__file__)), "data", "levels.db")
if args[:1] == ["--db"] and len(args) >= 2:
    path, args = args[1], args[2:]
if not args or args[0] in ("-h", "--help"):
    print(__doc__)
    sys.exit(0 if args else 2)
cmd, rest = args[0], args[1:]
if cmd == "version":
    import argparse
    import json
    from mvr_server import version as versionmod
    vpath = os.path.join(os.path.dirname(os.path.abspath(path)), "version.json")
    sub = rest[0] if rest else "show"
    try:
        if sub == "show":
            print(open(vpath, encoding="utf-8").read() if os.path.exists(vpath) else "no version.json yet (the game then sees no update)")
        elif sub == "clear":
            if os.path.exists(vpath):
                os.remove(vpath)
            print("done: /version.json now answers 404")
        elif sub == "import":
            print(json.dumps(versionmod.write(vpath, json.load(open(rest[1], encoding="utf-8"))), indent=2))
        elif sub == "set":
            ap = argparse.ArgumentParser(prog="admin.py version set")
            ap.add_argument("--version", required=True)
            ap.add_argument("--build", type=int)
            ap.add_argument("--date", default="")
            ap.add_argument("--title", default="")
            ap.add_argument("--page", default="")
            ap.add_argument("--download", action="append", default=[], help="platform=URL, repeatable")
            ap.add_argument("--change", action="append", default=[], help="one changelog line, repeatable")
            o = ap.parse_args(rest[1:])
            doc = {"Version": o.version, "Date": o.date, "Title": o.title, "Changes": o.change, "Page": o.page,
                   "Downloads": dict(d.split("=", 1) for d in o.download)}
            if o.build is not None:
                doc["Build"] = o.build
            print(json.dumps(versionmod.write(vpath, doc), indent=2))
        else:
            print(__doc__)
            sys.exit(2)
    except (versionmod.VersionError, OSError, ValueError, IndexError) as e:
        print("error:", e)
        sys.exit(1)
    sys.exit(0)
s = dbm.Store(path)


def row(r):
    t = time.strftime("%Y-%m-%d", time.localtime(r["created"] or 0))
    clear = f"{(r['clear_ms'] or 0) / 1000:.1f}s" if r.get("clear_ms") else "-"
    return (f"{r['id']:>6} {dbm.format_code(r['public_code'])} {r['status']:<11} v{r['version']} likes={r['likes']} dl={r['downloads']} "
            f"reports={r['reports']}({r['impossible']} impossible) clear={clear} {t} {r['title']!r} by {r['creator']!r}")


def need_id():
    if not rest or not rest[0].isdigit():
        print("this command needs a level id (a number)")
        sys.exit(2)
    return int(rest[0])


if cmd == "pending":
    for r in s.admin_rows("l.status=?", (dbm.PENDING,)):
        print(row(r))
elif cmd == "review":
    for r in s.admin_rows("(SELECT COUNT(*) FROM reports x WHERE x.level_id=l.id)>0 OR l.status=?", (dbm.AUTO_HIDDEN,)):
        print(row(r))
elif cmd == "list":
    for r in s.admin_rows(limit=int(rest[0]) if rest and rest[0].isdigit() else 50):
        print(row(r))
    for b in s.db.execute("SELECT kind,value FROM bans"):
        print(f"BAN {b['kind']}: {b['value']}")
elif cmd == "show":
    lid = need_id()
    rows = s.admin_rows("l.id=?", (lid,))
    if not rows:
        print("no such level"); sys.exit(1)
    print(row(rows[0]))
    print(f"  uploader id: {rows[0].get('uploader_id') or '- (uploaded before uploader ids were kept, or no device key)'}")
    for v in s.versions(lid):
        print(f"  version {v['version']} at {time.strftime('%Y-%m-%d %H:%M', time.localtime(v['updated'] or 0))}")
    for r in s.report_rows(lid):
        print(f"  report [{r['kind']}] {r['reason']!r}")
elif cmd in ("approve", "hide", "unhide", "remove"):
    lid = need_id()
    status = {"approve": dbm.APPROVED, "hide": dbm.HIDDEN, "unhide": dbm.APPROVED, "remove": dbm.REMOVED}[cmd]
    ok = s.set_status(lid, status, clear_reports=cmd in ("approve", "unhide"))
    print("done" if ok else "no such level")
    sys.exit(0 if ok else 1)
elif cmd == "set-creator":
    from mvr_server import names
    if len(rest) < 2 or not rest[0].isdigit():
        print('usage: set-creator ID "NAME"'); sys.exit(2)
    name = " ".join(rest[1:])
    ok_name, why = names.check(name, allow_impersonation=True)
    if not ok_name:
        print(f"that name fails the name rules ({why})"); sys.exit(2)
    ok = s.set_creator(int(rest[0]), name.strip())
    print("done" if ok else "no such level")
    sys.exit(0 if ok else 1)
elif cmd in ("reserve-owner", "unreserve-owner", "reserved"):
    from mvr_server import names
    if cmd == "reserved":
        for r in s.reserved_rows():
            print(f"{r['name']!r} -> uploader {r['uploader_id']}")
        sys.exit(0)
    if not rest or (cmd == "reserve-owner" and len(rest) < 2):
        print("usage: reserve-owner NAME UPLOADER_ID  |  unreserve-owner NAME"); sys.exit(2)
    if cmd == "unreserve-owner":
        print("done" if s.unreserve_owner(names.normalise(" ".join(rest))) else "not reserved")
        sys.exit(0)
    name, uid = " ".join(rest[:-1]), rest[-1].lower()
    if not (len(uid) == 16 and all(c in "0123456789abcdef" for c in uid)):
        print("UPLOADER_ID is 16 hex digits"); sys.exit(2)
    if not names.check(name, allow_impersonation=True)[0]:
        print("that name fails the name rules"); sys.exit(2)
    s.reserve_owner(name.strip(), uid, names.normalise(name.strip()))
    print(f"done: only uploader {uid} may publish as {name.strip()!r}")
elif cmd == "versions":
    for v in s.versions(need_id()):
        print(f"version {v['version']} clear={(v['clear_ms'] or 0) / 1000:.1f}s")
elif cmd == "rollback":
    if len(rest) < 2 or not rest[0].isdigit() or not rest[1].isdigit():
        print("usage: rollback ID VERSION"); sys.exit(2)
    ok = s.rollback(int(rest[0]), int(rest[1]))
    print("done (level is pending again)" if ok else "no such version")
    sys.exit(0 if ok else 1)
elif cmd in ("ban-ip", "unban-ip", "ban-creator", "unban-creator"):
    if not rest:
        print("this command needs a value"); sys.exit(2)
    s.ban("ip" if cmd.endswith("ip") else "creator", rest[0], on=cmd.startswith("ban"))
    print("done")
elif cmd == "import-official":
    import json
    from mvr_server import levelcode
    skip_cols = set()
    if "--skip" in rest:
        i = rest.index("--skip")
        skip_cols = set((rest[i + 1] if i + 1 < len(rest) else "").split(","))
        rest = rest[:i] + rest[i + 2:]
    files = [a for a in rest if not a.startswith("--")]
    if len(files) != 1:
        print("usage: admin.py import-official LEVELS.jsonl [--dry-run] [--skip NAME,NAME]"); sys.exit(2)
    cols = {}
    try:
        cols = {c["id"]: c for c in json.load(open(os.path.join(os.path.dirname(os.path.abspath(files[0])), "collections.json"), encoding="utf-8"))}
    except (OSError, ValueError, KeyError, TypeError):
        pass
    packs = {}
    added = skipped = bad = 0
    dated = set()  # level ids whose dates this run set
    seen = set()  # the same level twice in the file (2.1 and 7.8 copies) counts once, also in a dry run
    for line in open(files[0], encoding="utf-8"):
        if not line.strip():
            continue
        r = json.loads(line)
        if r.get("collection") in skip_cols:
            continue
        if not r.get("code"):
            bad += 1
            continue
        try:
            info = levelcode.parse(r["code"])
        except levelcode.LevelCodeError as e:
            print(f"  bad {r.get('collection')}/{r.get('file')}: {e}")
            bad += 1
            continue
        dup = s.find_duplicate(info.content_hash)
        created = None  # the level's creation date (make_level_upload.py "created", Dec 16): new rows and existing ones
        if isinstance(r.get("created"), str):
            try:
                created = datetime.datetime.strptime(r["created"], "%Y-%m-%d").replace(
                    hour=12, tzinfo=datetime.timezone.utc).timestamp()
            except ValueError:
                created = None
        if dup and created is not None and dup["id"] not in dated:
            dated.add(dup["id"])
            if "--dry-run" not in rest:
                s.set_dates(dup["id"], created, bool(r.get("created_approx")))
        if info.content_hash in seen or dup:
            skipped += 1
            if dup and "--dry-run" not in rest and r.get("collection"):  # already here: still part of its stage pack
                packs.setdefault(r["collection"], []).append(dup["id"])
            continue
        seen.add(info.content_hash)
        info.title = (info.title or os.path.splitext(r.get("file", ""))[0])[:80]
        info.creator = (info.creator or "neoarc")[:40]
        info.game_theme = levelcode.resolved_style(info.game_theme)  # no GameTheme: SMB, as the game plays it
        if "--dry-run" in rest:
            added += 1
            continue
        lid, code, _ = s.import_level(info, "", {"clear_ms": 0, "official": True}, dbm.APPROVED, created=created,
                                      updated=created)
        if created is not None:
            s.set_dates(lid, created, bool(r.get("created_approx")))
            dated.add(lid)
        s.set_collection(lid, r.get("collection"), ",".join(r.get("sources") or []), int(r.get("order") or 0))
        if r.get("collection"):
            packs.setdefault(r["collection"], []).append(lid)
        added += 1
    made = 0
    for col, ids in packs.items():  # one stage pack per collection, in the file's order; repeating adds what is new
        c = cols.get(col, {})
        pid = s.stagepack_by_collection(col)
        if pid is None:
            pid, _ = s.add_stagepack((c.get("name") or col)[:40], (c.get("creator") or "neoarc")[:40], "", [], dbm.APPROVED,
                                     "import", None, col)
            made += 1
        for lid in ids:
            s.add_to_stagepack(pid, lid)
    print(f"{'would date' if '--dry-run' in rest else 'dated'} {len(dated)} level(s)")
    print(f"{'would add' if '--dry-run' in rest else 'added'} {added}, already here {skipped}, unreadable {bad}"
          + ("" if "--dry-run" in rest else f"; stage packs: {made} new, {len(packs)} filled"))
elif cmd == "set-thumbs":
    # Dec 16 (Anthony: "Many of them also don't have previews so fix"): attach preview PNGs to levels already here.
    # DIR/<sha1>.png (tools/make_level_upload.py sha1, matched through the level code in --levels LEVELS.jsonl, default
    # DIR/levels.jsonl) or DIR/<share code>.png. A level that already has a preview keeps it unless --replace.
    import json
    from mvr_server import levelcode, thumb
    levels_file = None
    if "--levels" in rest:
        i = rest.index("--levels")
        levels_file = rest[i + 1] if i + 1 < len(rest) else None
        rest = rest[:i] + rest[i + 2:]
    dirs = [a for a in rest if not a.startswith("--")]
    if len(dirs) != 1 or not os.path.isdir(dirs[0]):
        print("usage: admin.py set-thumbs DIR [--levels LEVELS.jsonl] [--replace] [--dry-run]"); sys.exit(2)
    levels_file = levels_file or os.path.join(dirs[0], "levels.jsonl")
    by_sha1 = {}
    if os.path.exists(levels_file):
        for line in open(levels_file, encoding="utf-8"):
            if line.strip():
                r = json.loads(line)
                if r.get("sha1") and r.get("code"):
                    by_sha1[r["sha1"].lower()] = r["code"]
    dry = "--dry-run" in rest
    done = kept = missing = bad = 0
    for name in sorted(os.listdir(dirs[0])):
        stem, ext = os.path.splitext(name)
        if ext.lower() != ".png":
            continue
        lid = None
        if stem.lower() in by_sha1:
            try:
                dup = s.find_duplicate(levelcode.parse(by_sha1[stem.lower()]).content_hash)
                lid = dup and dup["id"]
            except levelcode.LevelCodeError:
                lid = None
        elif dbm.normalise_code(stem):
            lid = s.level_id_by_code(dbm.normalise_code(stem))
        if not lid:
            missing += 1
            continue
        try:
            png = thumb.check(open(os.path.join(dirs[0], name), "rb").read())
        except thumb.ThumbError as e:
            print(f"  bad {name}: {e}")
            bad += 1
            continue
        if s.thumb(lid) and "--replace" not in rest:
            kept += 1
            continue
        if not dry:
            s.set_thumb(lid, png)
        done += 1
    print(f"{'would set' if dry else 'set'} {done} preview(s); kept {kept} existing; no such level {missing}; refused {bad}")
elif cmd == "set-meta":
    # Dec 16 (coordinator): official levels imported with no GameTheme showed no style badge and the style filter missed
    # them. Fills game_theme on levels already here, matched by the code of each LEVELS.jsonl row (make_level_upload.py,
    # one row per file sha1): the level's own GameTheme, else SMB (the game's rule). A style already set is never changed.
    import json
    from mvr_server import levelcode
    files = [a for a in rest if not a.startswith("--")]
    if len(files) != 1:
        print("usage: admin.py set-meta LEVELS.jsonl [--dry-run]"); sys.exit(2)
    dry = "--dry-run" in rest
    done = already = missing = bad = 0
    seen = set()
    for line in open(files[0], encoding="utf-8"):
        if not line.strip():
            continue
        r = json.loads(line)
        if not r.get("code"):
            bad += 1
            continue
        try:
            info = levelcode.parse(r["code"])
        except levelcode.LevelCodeError:
            bad += 1
            continue
        if info.content_hash in seen:  # the 2.1 and 7.8 copies of one level count once
            continue
        seen.add(info.content_hash)
        dup = s.find_duplicate(info.content_hash)
        if not dup:
            missing += 1
            continue
        style = levelcode.resolved_style(info.game_theme)
        if dry:
            row = s.db.execute("SELECT game_theme FROM levels WHERE id=?", (dup["id"],)).fetchone()
            changed = not (row and row["game_theme"])
        else:
            changed = s.fill_game_theme(dup["id"], style)
        if changed:
            done += 1
        else:
            already += 1
    print(f"{'would set' if dry else 'set'} {done} style(s); already set {already}; no such level {missing}; unreadable {bad}")
elif cmd == "stagepacks":
    for p in s.stagepack_admin(dbm.PENDING if rest[:1] == ["pending"] else None):
        print(f"{p['id']:5d}  {p['status']:9s} {p['name']!r} by {p['creator']!r}" + (f"  [official: {p['collection']}]" if p["collection"] else ""))
elif cmd in ("stagepack-approve", "stagepack-hide"):
    if not rest or not rest[0].isdigit():
        print(f"usage: admin.py {cmd} ID"); sys.exit(2)
    print("done" if s.set_stagepack_status(int(rest[0]), dbm.APPROVED if cmd.endswith("approve") else dbm.HIDDEN) else "no such stage pack")
elif cmd in ("export", "import"):
    from mvr_server import transfer
    flags = {a for a in rest if a.startswith("--")}
    files = [a for a in rest if not a.startswith("--")]
    if len(files) != 1:
        print(f"usage: admin.py {cmd} FILE.json[.gz] [--with-keys] " + ("[--all]" if cmd == "export" else "[--pending] [--keep-stats]"))
        sys.exit(2)
    try:
        if cmd == "export":
            n = transfer.export_levels(s, files[0], with_keys="--with-keys" in flags, include_hidden="--all" in flags)
            print(f"exported {n} levels to {files[0]}")
        else:
            print(transfer.import_levels(s, files[0], status=dbm.PENDING if "--pending" in flags else dbm.APPROVED,
                                         with_keys="--with-keys" in flags, keep_stats="--keep-stats" in flags))
    except (OSError, ValueError) as e:
        print("error:", e)
        sys.exit(1)
else:
    print(__doc__)
    sys.exit(2)
