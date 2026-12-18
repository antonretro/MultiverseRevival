"""Exercise loopback LAN discovery, joining and read-only spectators without a room service."""
import concurrent.futures
import subprocess
import sys


def run(count):
    children = []

    def launch(role):
        child = subprocess.Popen([sys.argv[1], "loopback", str(count), role],
                                 text=True, stdout=subprocess.PIPE)
        children.append(child)
        return child

    def expect(child, line):
        with concurrent.futures.ThreadPoolExecutor(1) as pool:
            try:
                actual = pool.submit(child.stdout.readline).result(timeout=15)
                assert actual.strip() == line, (line, actual)
            except BaseException:
                child.kill()
                raise

    try:
        expect(launch("host"), "LAN")
        viewer = launch("watch")
        expect(viewer, "127.0.0.1")
        expect(viewer, "WATCHING")
        for _ in range(count - 1):
            launch("play")
        slots, checks, rosters = set(), set(), set()
        for child in children:
            lines = child.communicate(timeout=40)[0].splitlines()
            assert child.returncode == 0, (child.returncode, lines)
            result, slot, checksum = lines[-1].split()
            assert result == "PASS"
            slots.add(int(slot))
            checks.add(checksum)
            rosters.add(tuple(lines[-count-1:-1]))
        assert slots == {-1, *range(count)}
        assert len(checks) == len(rosters) == 1
        print(f"PASS LAN: {count} players + spectator, 360 frames, checksum {checks.pop()}", flush=True)
    finally:
        for child in children:
            if child.poll() is None:
                child.kill()
            child.wait()


if __name__ == "__main__":
    for players in (2, 3, 4):
        run(players)
