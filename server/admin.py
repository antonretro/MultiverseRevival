"""Moderation CLI (run on the server, as the service user).

  python3 server/admin.py [--db PATH] COMMAND [ARG...]

  pending                 the quiet "new levels" list: levels waiting for approval (newest first)
  review                  levels that were reported or auto-hidden, most reports first
  list [N]                the latest N levels (default 50) with status, reports and bans
  show ID                 one level: status, versions, reports
  approve ID              show it in the public list (clears its reports)
  hide ID / unhide ID     hide it (owner cannot update it) / back to approved
  remove ID               take it down for good (code and id answer "level not available")
  versions ID             version history;  rollback ID VERSION  puts an old version back (goes to pending)
  ban-ip IP / unban-ip IP / ban-creator NAME / unban-creator NAME
"""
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
s = dbm.Store(path)
cmd, rest = args[0], args[1:]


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
else:
    print(__doc__)
    sys.exit(2)
