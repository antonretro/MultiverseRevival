"""Run real 2.0 LAN races with separate SDL clients and host-only Stickman stages."""
import argparse
import base64
import json
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import time
import zlib

root = Path(__file__).resolve().parents[1]


def script(slot, count, mode, drop):
    challenge = mode == "challenge"
    watching = slot == count
    steps = ["until Title 900", "press A", "wait 60"]
    if slot == 0 and challenge:
        steps += ["press Right", "press Right", "wait 20", "press A", "until Challenge 240",
                  "wait 35", "press Left", "shot setup", "press A", "wait 20", "shot course"]
    else:
        steps += ["press Left", "wait 25", "press A", "wait 20"]
        if slot == 0:
            steps += ["press Right", "press A", "wait 25", "press A", "wait 15",
                      "press Left", "press A", "wait 10", "press Left", "press A", "shot setup"]
        else:
            steps += ["press Left", "press A", "wait 12", "press Left" if watching else "press Right", "press A",
                      "until LanFound 1200", "wait 10", "shot found", "press A"]
    if slot == 0:
        steps += ["press Right"] * (count - 2) + ["press A", "wait 20", "shot room"]
    if watching:
        steps += ["until LanWatching 1200", "shot watching"]
    else:
        steps += ["until CharacterSelect 1800", "wait 20", "shot ready", "press A"]
    for planet in range(3 if challenge else 1):
        steps += ["until FriendPlaying 1800", "wait 6", f"shot start{planet}"]
        if drop:
            break  # Finishing the script closes this guest during gameplay.
        if watching:
            steps += ["press Right"]
        elif mode == "knockout":
            if slot != count - 1:
                steps += ["hold Right 85", "wait 30"] * 3
        elif challenge or slot == count - 1:
            steps += [f"wait {5 + (count - slot - 1) * 20}", "hold Right 85"]
        target = "LanNext" if challenge and planet < 2 else "LanResult"
        steps += [f"until {target} 1800", "wait 12", f"shot board{planet}"]
        if not watching:
            steps += ["press A"]
        steps += ["wait 40"]
    if not drop:
        steps += ["until FriendPlaying 1800", "wait 15", "shot replay", "wait 40"]
    return "\n".join(steps) + "\n"


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("game", type=Path)
    parser.add_argument("mode", choices=("royale", "knockout", "challenge"))
    parser.add_argument("--players", type=int, choices=(2, 3, 4), default=2)
    parser.add_argument("--spectator", action="store_true")
    parser.add_argument("--drop", action="store_true", help="one guest leaves during gameplay")
    args = parser.parse_args()
    if args.drop and args.players < 3:
        parser.error("--drop needs at least three players for a replay")
    work = Path(tempfile.mkdtemp(prefix="room-" + args.mode + "-", dir=args.game.resolve().parent))
    print("Test output", work, flush=True)
    stage = json.loads((root / "data/ours/Tutorial/Tutorial.map").read_text(encoding="utf8"))
    stage.update(GameTheme="Stickman", Time=100, InitialLifeCount=-1, Enemy=[], Item=[])
    if args.mode == "knockout":
        tiles = bytearray(zlib.decompress(base64.b64decode(stage["TileData"])))
        for row in range(13, 16):
            pos = (row * 128 + 5) * 2
            tiles[pos:pos + 40] = bytes(40)
        stage.update(TileData=base64.b64encode(zlib.compress(tiles)).decode("ascii"))
    clients = {}
    try:
        order = [0, args.players] if args.spectator else [0]
        for slot in order + list(range(1, args.players)):
            folder = work / str(slot)
            folder.mkdir()
            game = folder / args.game.name
            shutil.copy(args.game, game)
            data = folder / "Ours" / "Resources"
            for part in ("GameThemes", "Font", "Sprite"):
                shutil.copytree(root / "data/ours/Resources" / part, data / part)
            maps = data / "Map"
            maps.mkdir()
            if not slot:
                for i in range(3):
                    stage.update(Title=f"Sprint {i+1}", EventObject=[] if args.mode == "knockout"
                                 else [dict(Type=6001, X=126+16*i, Y=208)])
                    (maps / f"Race{i}.map").write_text(json.dumps(stage), encoding="utf8")
            (folder / "config.json").write_text(json.dumps({"Language": "English",
                "Profile": {"Name": ("Sky", "Ash", "Jo", "Cal", "Lee")[slot]}, "MenuTourDone": True}), encoding="utf8")
            (folder / "race.walk").write_text(script(slot, args.players, args.mode, args.drop and slot == 1), encoding="ascii")
            env = dict(os.environ, SDL_VIDEODRIVER="dummy", SDL_AUDIODRIVER="dummy",
                       SDL_RENDER_DRIVER="software", TEMP=str(folder), TMP=str(folder),
                       APPDATA=str(folder), LOCALAPPDATA=str(folder))
            with (folder / "game.log").open("wb") as log:
                clients[folder] = subprocess.Popen([str(game), "--hidden", "--size", "624x360",
                    "--pad-script", "race.walk"], cwd=folder, env=env, stdout=log, stderr=subprocess.STDOUT)
            if slot == args.players:
                # The last player closes discovery, so admit the spectator first.
                deadline = time.monotonic() + 60
                while not (folder / "race.walk.watching.bmp").exists():
                    if clients[folder].poll() is not None or time.monotonic() > deadline:
                        raise RuntimeError("Spectator could not join the race")
                    time.sleep(.1)
        deadline = time.monotonic() + 240
        while True:
            done = True
            for folder, p in clients.items():
                trace = folder / "race.walk.log"
                log = trace.read_text(errors="replace") if trace.exists() else ""
                status = p.poll()
                if "FAIL" in log or status not in (0, None) or time.monotonic() > deadline:
                    raise RuntimeError(f"{folder.name}: {status} {log[-400:]}")
                if status is None:
                    done = False
                else:
                    departed = args.drop and folder.name == "1"
                    expected = ["start0.bmp"] if departed else ["reached LanResult", "replay.bmp"]
                    if "0 failed" not in log or any(item not in log for item in expected):
                        raise RuntimeError(log[-400:])
            if done:
                break
            time.sleep(.25)
        detail = (" + spectator" if args.spectator else "") + (" with guest dropout" if args.drop else "")
        print(f"PASS {args.mode}, {args.players} players{detail}, results and replay", flush=True)
    finally:
        for p in clients.values():
            if p.poll() is None:
                p.kill()
            p.wait()


if __name__ == "__main__":
    main()
