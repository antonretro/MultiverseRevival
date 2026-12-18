"""Run the native room client as 2, 3 and 4 processes on a local private signaling server."""
import concurrent.futures
from pathlib import Path
import subprocess
import threading
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "server"))
from mvr_server.app import Settings, make_server

def run(count, url):
    clients = []
    def launch(arg):
        child = subprocess.Popen([sys.argv[1], url, str(count), arg], stdout=subprocess.PIPE, text=True)
        clients.append(child)
        return child
    try:
        host = launch("host")
        with concurrent.futures.ThreadPoolExecutor(1) as pool:
            future = pool.submit(host.stdout.readline)
            try:
                code = future.result(timeout=30).strip()
            except BaseException:
                host.kill()
                raise
        if len(code) != 10:
            raise RuntimeError("Host did not create a room")
        for _ in range(count-1):
            launch(code)
        slots, hashes = set(), set()
        for p in clients:
            text = p.communicate(timeout=55)[0].splitlines()
            if p.returncode or not text or not text[-1].startswith("PASS "):
                raise RuntimeError(f"room failed, exit {p.returncode}")
            _, slot, digest = text[-1].split()
            slots.add(int(slot))
            hashes.add(digest)
        assert slots == set(range(count)) and len(hashes)==1
        print(f"PASS {count} clients, unique slots, matching 240-frame input streams", flush=True)
    finally:
        for p in clients:
            if p.poll() is None:
                p.kill()
            p.wait()

if __name__ == "__main__":
    server, store = make_server(port=0, settings=Settings(friend_rooms=True))
    threading.Thread(target=server.serve_forever, daemon=True).start()
    try:
        for count in (2,3,4):
            run(count, f"http://127.0.0.1:{server.server_port}")
    finally:
        server.shutdown()
        server.server_close()
        store.db.close()
