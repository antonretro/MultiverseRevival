"""Race three host-only stages on two to four isolated desktop instances."""
import argparse
import base64
import json
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import zlib

root = Path(__file__).resolve().parents[1]


def script(slot, count, built_in, knockout):
    grid = {2: "ChallengeTwo", 3: "ChallengeThree", 4: "ChallengeFour"}[count]
    walk = """key Escape
until Title 300
wait 50
press Right
press Right
press Right
press Right
wait 15
shot title
press A
until Challenge 200
wait 25
shot setup
press Left
press A
until LanMenu 180
key M
shot pool
press A
""" if slot == 0 else """key F9
until LanRooms 1800
press Down
shot rooms
press A
"""
    if built_in:
        walk = walk.replace("key M\n", "")
        walk += f"until {grid} 1800\nwait 15\nshot built-in\npress A\nuntil ChallengePlay 1200\nshot running\n"
        if slot == 0:
            walk += "wait 90\nkey Escape\nwait 10\npress Right\npress A\n"
        return walk + "until LanMenu 900\nshot returned\n"
    for planet in range(1, 2 if knockout else 4):
        walk += f"""until {grid} 1800
wait 12
shot grid{planet}
press A
until ChallengeCountdown 1200
shot countdown{planet}
until ChallengePlay 1200
wait {slot * 24 + 4}
shot racers{planet}
"""
        if knockout:
            if slot != count - 1:
                walk += "hold Right 95\nwait 40\n" * 3
        else:
            walk += "hold Right 90\n"
    walk += """until ChallengeResults 1800
shot results
press A
"""
    walk += f"""until {grid} 900
shot replay
"""
    if slot == 0:
        walk += "wait 100\npress Right\npress A\n"
    return walk + "until LanMenu 900\nshot returned\n"


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("game", type=Path)
    parser.add_argument("pack", type=Path)
    parser.add_argument("--players", type=int, choices=(2, 3, 4), default=3)
    variant = parser.add_mutually_exclusive_group()
    variant.add_argument("--knockout", action="store_true", help="Everyone except one guest falls three times")
    variant.add_argument("--built-in", action="store_true", help="Check the default game pool through the first start")
    args = parser.parse_args()
    work = Path(tempfile.mkdtemp(prefix="challenge-", dir=args.game.resolve().parent))
    print("Profiles and screenshots in", work, flush=True)
    env = dict(os.environ, SDL_VIDEODRIVER="dummy", SDL_AUDIODRIVER="dummy",
               SDL_GAMECONTROLLER_IGNORE_DEVICES_EXCEPT="0x0000/0x0000",
               SDL_XINPUT_ENABLED="0", SDL_DIRECTINPUT_ENABLED="0",
               SDL_JOYSTICK_HIDAPI="0", SDL_JOYSTICK_RAWINPUT="0",
               MVR_LAN_LOOPBACK_ONLY="1", MVR_ONLINE_SERVER="http://127.0.0.1:1")
    course = json.loads((root / "data/ours/Tutorial/Tutorial.map").read_text(encoding="utf8"))
    if args.knockout:
        tiles = bytearray(zlib.decompress(base64.b64decode(course["TileData"])))
        for row in range(13, 16):
            start = (row * 128 + 5) * 2
            tiles[start:start+40] = bytes(40)
        course.update(InitialLifeCount=-1, TileData=base64.b64encode(zlib.compress(tiles)).decode("ascii"))
    processes = {}
    try:
        for slot in range(args.players):
            folder = work / str(slot)
            folder.mkdir()
            shutil.copy2(args.game, folder / args.game.name)
            os.link(args.pack.resolve(), folder / "MultiverseRevival.pak")
            (folder / "race.walk").write_text(script(slot, args.players, args.built_in, args.knockout), encoding="ascii")
            (folder / "config.json").write_text(json.dumps({"Character": ["Mario", "Luigi", "Toad", "YellowToad"][slot]}))
            if slot == 0 and not args.built_in:
                maps = folder / "MyLevels"
                maps.mkdir()
                for i in range(3):
                    course.update(Title=f"Sprint {i+1}", Time=100, Enemy=[], Item=[],
                                  EventObject=[] if args.knockout else [dict(Type=6001, X=126+16*i, Y=208)])
                    (maps / f"Race{i}.map").write_text(json.dumps(course), encoding="utf8")
            with (folder / "game.log").open("wb") as log:
                processes[folder] = subprocess.Popen(
                    [str(folder / args.game.name), "--hidden", "--levels", "2", "--size", "832x480",
                     "--pad-script", "race.walk"], cwd=folder, env=env, stdout=log, stderr=subprocess.STDOUT)
        for process in processes.values():
            process.wait(timeout=150)
    finally:
        for process in processes.values():
            if process.poll() is None:
                process.terminate()
                process.wait(timeout=10)
    for folder, process in processes.items():
        log = (folder / "race.walk.log").read_text(encoding="utf8")
        if process.returncode or "0 failed" not in log or "FAIL" in log:
            raise SystemExit(f"Racer {folder.name} failed\n{log}")
        if (folder / "challenge_records.json").exists():
            raise SystemExit("A LAN race wrote a solo Challenge record")
        print(folder.name, log.splitlines()[-1])


if __name__ == "__main__":
    main()
