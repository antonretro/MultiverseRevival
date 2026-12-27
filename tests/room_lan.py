"""Exercise loopback LAN discovery, joining and read-only spectators without a room service."""
import concurrent.futures
import subprocess
import sys
import time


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


def room(title, count, extra=(), leaver=False):
    """A full room of `count`; with `leaver`, somebody joins and quits while the host still waits."""
    def start(role):
        return subprocess.Popen([sys.argv[1], "loopback", str(count), role, *extra], text=True, stdout=subprocess.PIPE)

    children = [start("host")]
    try:
        if leaver:
            gone = start("play")
            time.sleep(2.5)
            gone.kill()
            gone.wait()
            time.sleep(.3)
        children += [start("play") for _ in range(count - 1)]
        results = [child.communicate(timeout=60)[0].splitlines()[-1:] for child in children]
        assert all(child.returncode == 0 for child in children), ([c.returncode for c in children], results)
        assert len({line[0].split()[2] for line in results}) == 1, results
        print("PASS LAN:", title, flush=True)
    finally:
        for child in children:
            if child.poll() is None:
                child.kill()
            child.wait()


if __name__ == "__main__":
    # One after the other on purpose: hosting again at once must work too.
    for players in (2, 3, 4):
        run(players)
    room("a player who leaves gives the place back", 3, leaver=True)
    room("200 ms hiccups do not leave the controls late", 2, extra=("hiccup",))
    room("a slow host does not make the controls late", 2, extra=("slow",))
