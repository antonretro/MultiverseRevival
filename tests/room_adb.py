"""Run with the Windows mvr_cross_test, Android mvr_cross_test and adb paths.
Use only with a connected device authorized for temporary native testing.
"""
import concurrent.futures
import secrets
import subprocess
import sys
import threading
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "server"))
from mvr_server.app import Settings, make_server


def test(count, url, pc, android, android_host=False):
    print("Starting", count, "players with", "Android" if android_host else "Windows", "host", flush=True)
    children = []

    def launch(cmd, arg):
        child = subprocess.Popen([*cmd, url, str(count), arg], text=True, stdout=subprocess.PIPE)
        children.append(child)
        return child

    try:
        host = launch(android if android_host else pc, "host")
        with concurrent.futures.ThreadPoolExecutor(1) as pool:
            future = pool.submit(host.stdout.readline)
            try:
                code = future.result(timeout=70).strip()
            except BaseException:
                host.kill()
                raise
        if len(code) != 10:
            raise RuntimeError("Could not create test room")
        for i in range(1, count):
            launch(android if i == 1 and not android_host else pc, code)
        slots, hashes, rosters = set(), set(), set()
        for child in children:
            lines = child.communicate(timeout=85)[0].splitlines()
            if child.returncode or not lines or not lines[-1].startswith("PASS "):
                raise RuntimeError(f"Crossplay client failed, exit {child.returncode}")
            _, slot, digest = lines[-1].split()
            slots.add(int(slot))
            hashes.add(digest)
            rosters.add(tuple(lines[-count-1:-1]))
        assert slots == set(range(count)) and len(hashes) == 1 and len(rosters) == 1
        roster = rosters.pop()
        changes = ("Mario -> Luigi", "Luigi -> Mario", "YellowToad -> Toad", "Toad -> YellowToad")
        assert len(roster) == count
        assert sum("Android" in x for x in roster) == 1
        assert sum("Windows" in x for x in roster) == count - 1
        assert ("Android" in roster[0]) == android_host
        assert all(line.endswith(changes[i] + " ready") for i, line in enumerate(roster))
        print("PASS", ", ".join(roster), "360 simulation frames, checksum", hashes.pop(), flush=True)
    finally:
        for child in children:
            if child.poll() is None:
                child.kill()
            child.wait()


def run(pc, binary, adb):
    # Only the rendezvous server uses the reverse mapping. ICE selects the actual peer path.
    server, store = make_server(port=0, settings=Settings(friend_rooms=True))
    original = server.RequestHandlerClass.do_POST
    def traced(handler):
        if not handler.path.endswith("/poll"):
            print("Signaling", handler.path, flush=True)
        return original(handler)
    server.RequestHandlerClass.do_POST = traced
    threading.Thread(target=server.serve_forever, daemon=True).start()
    port = "tcp:" + str(server.server_port)
    folder = "/data/local/tmp/mvr-room-" + secrets.token_hex(8)
    remote = folder + "/peer"
    mapped = created = False

    def device(*args):
        subprocess.run([adb, *args], check=True, timeout=30)

    try:
        device("reverse", "--no-rebind", port, port)
        mapped = True
        device("shell", "mkdir", folder)
        created = True
        device("push", binary, remote)
        device("shell", "chmod", "700", remote)
        url = f"http://127.0.0.1:{server.server_port}"
        for n, host in ((2, False), (3, False), (4, False), (2, True), (3, True), (4, True)):
            test(n, url, [pc], [adb, "shell", remote], android_host=host)
    finally:
        try:
            if created:
                device("shell", "rm", "-f", remote)
                device("shell", "rmdir", folder)
        finally:
            if mapped:
                device("reverse", "--remove", port)
            server.shutdown()
            server.server_close()
            store.db.close()


if __name__ == "__main__":
    run(*sys.argv[1:])
