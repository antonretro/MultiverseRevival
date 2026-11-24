"""Run: python server/run.py [--host 127.0.0.1] [--port 8080] [--db server/data/levels.db] [--origin *]"""
import argparse
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from mvr_server.app import make_server  # noqa: E402
from mvr_server.db import Store  # noqa: E402

p = argparse.ArgumentParser()
p.add_argument("--host", default="127.0.0.1")
p.add_argument("--port", type=int, default=8080)
p.add_argument("--db", default=os.path.join(os.path.dirname(os.path.abspath(__file__)), "data", "levels.db"))
p.add_argument("--origin", default="*", help="CORS Access-Control-Allow-Origin")
p.add_argument("--trust-proxy", action="store_true", help="use X-Forwarded-For (only behind Caddy)")
a = p.parse_args()
os.makedirs(os.path.dirname(a.db), exist_ok=True)
srv, _ = make_server(a.host, a.port, Store(a.db), a.origin, a.trust_proxy)
print(f"MVR server on http://{a.host}:{a.port}")
srv.serve_forever()
