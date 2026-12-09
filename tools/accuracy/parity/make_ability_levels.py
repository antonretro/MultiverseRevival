"""Builds the three tiny levels used by ability_watch.py to test the sub-stage AbilityFlag rule in Demo 2.1.

Main stage: flat ground, the player starts standing on a down pipe (PipeType 4 = SubStage -> "Sub1", Direction 1 = opening
up; Sub1 has the matching exit pipe UseAsExitIndex 0). Sub1: flat ground with a pit at columns 20-22 (the default ability_watch script walks
into it, so death/restart is covered too).
  ab_A: main AbilityFlag 0, Sub1 has no AbilityFlag key (what every shipped/uploaded level does)
  ab_B: main AbilityFlag 0, Sub1 AbilityFlag 0x4 (AutoAccel, read by Mario physics FUN_005d80a0 via HasAbility) -- only the sub-stage differs
  ab_C: main AbilityFlag 0x4 (AutoAccel), Sub1 no key -- control: proves the test notices a flag that IS used
Usage: python -I make_ability_levels.py <out_dir>
"""
import base64
import os
import struct
import sys
import zlib

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "..", "..", "recovery", "tools"))
import sfmb_map  # noqa: E402

W, H = 64, 15
GROUND = 121


def tiles(gap=()):
    g = [[0] * W for _ in range(H)]
    for x in range(W):
        if x not in gap:
            for y in (13, 14):
                g[y][x] = GROUND
    flat = [v for row in g for v in row]
    return base64.b64encode(zlib.compress(struct.pack(f"<{W * H}H", *flat))).decode("ascii")


def stage(title, mos, spawn, gap=(), extra=None):
    s = {"BackgroundColor": -9401345, "Design": {"Camera": {"X": 0.0, "Y": 0.0},
                                                 "PlayBot": {"X": spawn[0] * 16 + 8.0, "Y": spawn[1] * 16 + 15.0}},
         "Enemy": None, "EventObject": None, "Helmet": None, "InitialShape": -1, "Item": None,
         "MapObject": [{"Type": 1003, "X": spawn[0], "Y": spawn[1]}] + mos, "MaxPage": W // 16, "Theme": "Overworld",
         "TileData": tiles(gap), "Vehicle": None, "Version": "Neoarc's Mario Map v2.4"}
    if title:
        s.update({"Title": title, "Creator": "PARITY", "CanGoBack": True, "NextStageName": "", "Texture": None,
                  "CustomEnemyTemplate": None})
    s.update(extra or {})
    return s


def build(main_flag, sub_flag):
    exitp = {"Type": 1001, "X": 3, "Y": 11, "Direction": 1, "Length": 2, "Color": 0, "UseAsExitIndex": 0}
    sub = stage(None, [exitp], (8, 12), gap=(20, 21, 22), extra={"Name": "Sub1", "SubStage": None, "Theme": "Underground"})
    if sub_flag is not None:
        sub["AbilityFlag"] = sub_flag
    pipe = {"Type": 1001, "X": 3, "Y": 11, "Direction": 1, "Length": 2, "Color": 0, "PipeType": 4,
            "StageName": "Sub1", "ExitIndex": 0}
    main = stage("ability_test", [pipe], (3, 10), extra={"AbilityFlag": main_flag})
    main["SubStage"] = [sub]
    return main


def main():
    out = sys.argv[1]
    os.makedirs(out, exist_ok=True)
    for name, mf, sf in (("ab_A", 0, None), ("ab_B", 0, 0x4), ("ab_C", 0x4, None)):
        sfmb_map.save_bjson(build(mf, sf), os.path.join(out, name + ".sfmb_map"))
        print(name, "main", mf, "sub", sf)


if __name__ == "__main__":
    main()
