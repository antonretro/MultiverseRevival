"""Start your own Multiverse Revival level server with one command (Python 3.9 or newer, nothing to install):

    python run_server.py                       # http://localhost:8080, data in ./mvr-data
    python run_server.py --port 9000 --moderate
    python run_server.py --public              # listen on every network interface (LAN / a server with a public address)

Then type the printed address into the game: Options > Server > custom address. For the internet put it behind HTTPS (Caddy / nginx /
certbot, see SELF_HOSTING.md) and add --trust-proxy.

Differences from run.py (the production entry point): it makes the data folder for you, new levels are public at once unless you pass
--moderate (a small community server usually does not want an approval queue), and it prints the address and the admin commands.
"""
import argparse
import os
import socket
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from mvr_server.app import Settings, make_server  # noqa: E402
from mvr_server.db import Store  # noqa: E402


def lan_address():
    """The address other computers on this network can use, or None."""
    try:
        with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as s:
            s.connect(("10.255.255.255", 1))  # no packet is sent: this only picks the outgoing interface
            ip = s.getsockname()[0]
        return None if ip.startswith("127.") else ip
    except OSError:
        return None


def main():
    p = argparse.ArgumentParser(description="Run a Multiverse Revival level server.")
    p.add_argument("--data", default=os.path.join(os.getcwd(), "mvr-data"), help="folder for the database and version.json (default ./mvr-data)")
    p.add_argument("--port", type=int, default=8080)
    p.add_argument("--friend-rooms", action="store_true", help="enable experimental two-player room signaling (use HTTPS)")
    p.add_argument("--public", action="store_true", help="listen on all interfaces instead of only this computer")
    p.add_argument("--host", default=None, help="a specific address to listen on (overrides --public)")
    p.add_argument("--moderate", action="store_true", help="new levels wait for `admin.py approve` instead of going public at once")
    p.add_argument("--trust-proxy", action="store_true", help="behind nginx / Caddy: take visitor addresses from X-Forwarded-For")
    p.add_argument("--origin", default="*", help="CORS Access-Control-Allow-Origin for a web page on another site")
    p.add_argument("--hide-after", type=int, default=4, help="distinct reporters that hide a level until you review it")
    p.add_argument("--impossible-after", type=int, default=3)
    p.add_argument("--no-proof", action="store_true", help="do not require a clear proof on upload (only for private servers)")
    a = p.parse_args()

    os.makedirs(a.data, exist_ok=True)
    db = os.path.join(a.data, "levels.db")
    host = a.host or ("0.0.0.0" if a.public else "127.0.0.1")
    cfg = Settings(auto_approve=not a.moderate, require_proof=not a.no_proof, hide_after=a.hide_after,
                   impossible_after=a.impossible_after, friend_rooms=a.friend_rooms)
    srv, _ = make_server(host, a.port, Store(db), a.origin, a.trust_proxy, cfg, version_file=os.path.join(a.data, "version.json"))

    print("Multiverse Revival level server")
    print(f"  data     : {a.data}")
    print(f"  new levels: {'wait for approval (admin.py approve)' if a.moderate else 'public at once'}")
    print(f"  on this computer : http://localhost:{a.port}")
    if host == "0.0.0.0":
        lan = lan_address()
        if lan:
            print(f"  on your network  : http://{lan}:{a.port}")
    print("  In the game: Options > Server > custom address, then Test.")
    print(f"  Browse levels in a web browser at the same address. Admin: python admin.py --db \"{db}\" --help")
    print("  Stop with Ctrl+C.")
    try:
        srv.serve_forever()
    except KeyboardInterrupt:
        print("\nstopped")


if __name__ == "__main__":
    main()
