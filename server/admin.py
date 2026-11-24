"""Admin CLI: python server/admin.py [--db PATH] list | reports | hide ID | unhide ID | ban-ip IP | ban-creator NAME | unban-ip IP | unban-creator NAME"""
import argparse
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from mvr_server.db import Store  # noqa: E402

p = argparse.ArgumentParser()
p.add_argument("--db", default=os.path.join(os.path.dirname(os.path.abspath(__file__)), "data", "levels.db"))
p.add_argument("cmd", choices=["list", "reports", "hide", "unhide", "ban-ip", "unban-ip", "ban-creator", "unban-creator"])
p.add_argument("arg", nargs="?")
a = p.parse_args()
s = Store(a.db)
if a.cmd == "list":
    levels, bans = s.admin_list()
    for l in levels:
        print(f"{l['id']:>6} {'HIDDEN' if l['hidden'] else '      '} likes={l['likes']} dl={l['downloads']} {l['title']!r} by {l['creator']!r}")
    for b in bans:
        print(f"BAN {b['kind']}: {b['value']}")
    sys.exit(0)
if a.cmd == "reports":
    for r in s.admin_reports():
        print(f"{r['id']:>6} reports={r['n']} {'HIDDEN' if r['hidden'] else '      '} {r['title']!r} by {r['creator']!r} reason={r['reason']!r}")
    sys.exit(0)
if not a.arg:
    p.error("this command needs an argument")
if a.cmd in ("hide", "unhide"):
    ok = s.set_hidden(int(a.arg), a.cmd == "hide")
    print("done" if ok else "no such level")
    sys.exit(0 if ok else 1)
kind = "ip" if a.cmd.endswith("ip") else "creator"
s.ban(kind, a.arg, on=a.cmd.startswith("ban"))
print("done")
