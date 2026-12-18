"""Run: python server/run.py [--host 127.0.0.1] [--port 8080] [--db server/data/levels.db] [--origin *]"""
import argparse
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from mvr_server.app import Settings, make_server  # noqa: E402
from mvr_server.db import Store  # noqa: E402

p = argparse.ArgumentParser()
p.add_argument("--host", default="127.0.0.1")
p.add_argument("--port", type=int, default=8080)
p.add_argument("--friend-rooms", action="store_true", help="enable experimental two-player room signaling (use HTTPS)")
p.add_argument("--db", default=os.path.join(os.path.dirname(os.path.abspath(__file__)), "data", "levels.db"))
p.add_argument("--origin", default="*", help="CORS Access-Control-Allow-Origin")
p.add_argument("--trust-proxy", action="store_true", help="use X-Forwarded-For (only behind Caddy)")
p.add_argument("--moderate", action="store_true", help="new levels wait in the quiet new list for admin.py approve (default: public at once)")
p.add_argument("--auto-approve", action="store_true", help="kept for old service files: public at once is the default now")
p.add_argument("--no-proof", action="store_true", help="do not require a clear proof (tests only)")
p.add_argument("--version-file", default=None, help="the update notice served at /version.json (default: version.json next to the database)")
p.add_argument("--hide-after", type=int, default=4, help="distinct reporters that auto-hide a level")
p.add_argument("--impossible-after", type=int, default=3, help="distinct 'impossible' reports that auto-hide a level")
a = p.parse_args()
os.makedirs(os.path.dirname(a.db), exist_ok=True)
cfg = Settings(auto_approve=not a.moderate, require_proof=not a.no_proof, hide_after=a.hide_after,
               impossible_after=a.impossible_after, friend_rooms=a.friend_rooms)
srv, _ = make_server(a.host, a.port, Store(a.db), a.origin, a.trust_proxy, cfg,
                      version_file=a.version_file or os.path.join(os.path.dirname(os.path.abspath(a.db)), "version.json"))
print(f"MVR server on http://{a.host}:{a.port}")
srv.serve_forever()
