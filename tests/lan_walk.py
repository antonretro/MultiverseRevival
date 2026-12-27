"""Play a full LAN round on two hidden game instances. See docs/lan_coop.md."""
import argparse
import base64
import zlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import tempfile

root = Path(__file__).resolve().parents[1]

# Both clients synchronize on the observed screens, never on one another's frame count.
host = """key F9
until LanMenu 300
press A
until LanPlay 900
wait 12
shot joined
"""
paused_host = """key Escape
until Pause 240
wait 15
shot pauseentry
key F9
until LanMenu 180
key Return
wait 20
shot hosting
key F9
until LanGuest 1200
shot guest
wait 90
key Escape
until LanPausedRunner 1800
shot guestfinished
key Return
wait 40
hold Right 90
"""
guest = """key F9
until LanRooms 900
key C
wait 15
press Down
shot listing
press A
until LanPlay 900
key F6
wait 10
shot joined
"""
winner = """hold Right 90
until LanFinish 1500
shot finish
press A
until LanSpectate 120
shot watching
"""
runner = """until LanRunner 1800
wait 45
hold Right 90
"""
vote = """until LanResults 2100
shot results
"""
first = """wait 60
press A
until LanVoted 180
shot vote
"""
second = """until LanVoted 600
wait 40
press A
"""
restart = """until LanPlay 600
wait 12
shot replay
"""
close = """wait 120
press Start
until LanPause 120
shot paused
press Right
press A
wait 100
"""
returned = """until LanMenu 600
shot returned
"""


def royale_walks(level, knockout, host_first, paused):
    # Sprint over a flat course or drop one runner into an actual pit three
    # times, including on an infinite-life stage. Only the host has the file.
    level.update(Title="Royale dash", InitialLifeCount=-1, Item=[])
    if knockout:
        tiles = bytearray(zlib.decompress(base64.b64decode(level["TileData"])))
        for row in range(13, 16):
            start = (row * 128 + 5) * 2
            tiles[start:start+40] = bytes(40)
        level.update(TileData=base64.b64encode(zlib.compress(tiles)).decode("ascii"), EventObject=[])
    create = """key F9
until LanMenu 300
key M
wait 12
shot mode
key Return
"""
    if paused:
        create = "key Escape\nuntil Pause 240\nwait 15\n" + create
    join = """key F9
until LanRooms 900
key C
press Down
shot listing
press A
"""
    ready = """until RaceGrid 900
wait 16
shot ready
press A
until RaceCountdown 900
shot count
until RacePlay 1200
wait 6
shot go
"""
    fall = """hold Right 95
until RaceTwo 360
shot two
hold Right 95
until RaceLast 360
shot last
hold Right 95
"""
    rematch = """wait 25
shot outcome
"""
    play_again = """until RaceCountdown 1200
until RacePlay 1200
wait 12
shot replay
"""
    scripts = {}
    for role, begin in (("host", create), ("guest", join)):
        win = (role == "host") == host_first
        run = ("" if win else fall) if knockout else ("hold Right 65\n" if win else "")
        result = "until RaceWin 2100\n" if win else "until RaceLoss 2100\n"
        # Each player must see the outcome before the first vote. The first
        # vote alone cannot restart. Both votes skip the second ready prompt.
        scripts[role] = (begin + ready + run + result + rematch +
                         (first + play_again + close if role == "host" else second + play_again + returned))
    return scripts


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("game", type=Path, help="Path to the compiled game executable")
    parser.add_argument("pack", type=Path, help="Path to MultiverseRevival.pak on the same disk")
    parser.add_argument("--host-first", action="store_true", help="Host finishes before guest")
    parser.add_argument("--paused", action="store_true", help="Open LAN from Pause while hosting a level")
    parser.add_argument("--royale", action="store_true", help="Royale goal win and rematch")
    parser.add_argument("--knockout", action="store_true", help="Royale elimination after three actual falls")
    args = parser.parse_args()
    race = args.royale or args.knockout
    if not race and args.paused and args.host_first:
        parser.error("--paused exercises a guest-first round")
    work = Path(tempfile.mkdtemp(prefix="lan-test-", dir=args.game.resolve().parent))
    print("Test files and screenshots in", work, flush=True)

    # Keep the test stage on the host only. Use a familiar flat section with a short run to the flag.
    level = json.loads((root / "data/ours/Tutorial/Tutorial.map").read_text(encoding="utf-8"))
    level.update(Title="LAN sprint", Time=90, Enemy=[],
                 EventObject=[dict(Type=6001, X=126, Y=208), dict(Type=6002, X=156, Y=208)],
                 Item=[dict(Index=12 * 128 + 6, Type=2037)])
    walks = {
        "host": host + (winner if args.host_first else runner) + vote + first + restart + close,
        "guest": guest + (runner if args.host_first else winner) + vote + second + restart + returned,
    }
    if race:
        walks = royale_walks(level, args.knockout, args.host_first, args.paused)
    elif args.paused:
        walks["host"] = paused_host + vote + first + restart + close
    # A controller in use elsewhere must not drive either hidden game during the walk.
    env = dict(os.environ, SDL_VIDEODRIVER="dummy", SDL_AUDIODRIVER="dummy",
               SDL_GAMECONTROLLER_IGNORE_DEVICES_EXCEPT="0x0000/0x0000",
               SDL_XINPUT_ENABLED="0", SDL_DIRECTINPUT_ENABLED="0",
               SDL_JOYSTICK_HIDAPI="0", SDL_JOYSTICK_RAWINPUT="0", MVR_LAN_LOOPBACK_ONLY="1",
               MVR_ONLINE_SERVER="http://127.0.0.1:1")
    processes = {}
    for role, walk in walks.items():
        folder = work / role
        folder.mkdir()
        shutil.copy2(args.game, folder / args.game.name)
        os.link(args.pack.resolve(), folder / "MultiverseRevival.pak")
        (folder / "lan.walk").write_text(walk, encoding="ascii")
        if role == "host":
            (folder / "sprint.map").write_text(json.dumps(level), encoding="utf-8")

    try:
        for role in walks:
            folder = work / role
            mode = ["--play-level", "sprint.map"] if role == "host" else ["--levels", "2"]
            with (folder / "game.log").open("wb") as log:
                processes[role] = subprocess.Popen(
                    [str(folder / args.game.name), "--hidden", *mode, "--pad-script", "lan.walk"],
                    cwd=folder, env=env, stdout=log, stderr=subprocess.STDOUT)
        for process in processes.values():
            process.wait(timeout=100)
    finally:
        for process in processes.values():
            if process.poll() is None:
                process.terminate()
                process.wait(timeout=10)

    for role, process in processes.items():
        folder = work / role
        log = (folder / "lan.walk.log").read_text(encoding="utf-8")
        if process.returncode or "0 failed" not in log or "FAIL" in log:
            raise SystemExit(f"{role} failed\n{log}")
        config = json.loads((folder / "config.json").read_text(encoding="utf-8"))
        if role == "guest" and config.get("Character") != "Luigi":
            raise SystemExit("Guest did not retain the LAN character choice")
        expected = 0 if race else 10  # the co-op course has one 10-coin per runner
        actual = config.get("Stats", {}).get("Coins", 0)
        if actual != expected:
            raise SystemExit(f"{role} received {actual} Shop coins, expected {expected}")
        print(role, log.splitlines()[-1], actual, "Shop coins")
    if not race and not (work / "guest/MyLevels/LAN sprint.sfmb_map").is_file():
        raise SystemExit("The guest's level copy is missing")


if __name__ == "__main__":
    main()
