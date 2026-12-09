#!/usr/bin/env python3
"""The Stickman style's own demo level (ORIGINAL level, ours): data/ours/Resources/Map/StickmanMeadow.map, in the original's
map format. It plays without any Nintendo data and is what the README screenshots show.
    python -I tools/stickman/make_levels.py"""
import array
import base64
import json
import zlib
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent.parent
OUT = ROOT / "data" / "ours" / "Resources" / "Map"
W, H = 64, 16
GROUND, BRICK, QBLOCK, HARD = 121, 1, 2, 6


def level(title, theme, build):
    t = array.array("H", [0] * (W * H))
    objs = dict(Enemy=[], Item=[], MapObject=[], EventObject=[])

    def tile(x, y, v):
        t[y * W + x] = v

    def block(x, y, v=BRICK, item=None):
        tile(x, y, v)
        if item:
            objs["Item"].append({"Index": y * W + x, "Type": item})

    def coin(x, y):
        objs["Item"].append({"Index": y * W + x, "Type": 2001})

    build(tile, block, coin, objs)
    return {
        "Creator": "Multiverse Revival", "CustomEnemyTemplate": None,
        "Design": {"Camera": {"X": 0.0, "Y": 0.0}, "PlayBot": {"X": 40.0, "Y": 208.0}},
        "Enemy": objs["Enemy"] or None, "EventObject": objs["EventObject"], "GameTheme": "Stickman", "Helmet": None,
        "Item": objs["Item"], "MapObject": objs["MapObject"], "MaxPage": W // 16, "MaxVerticalPage": 1,
        "NextStageName": "", "SubStage": None, "Theme": theme,
        "TileData": base64.b64encode(zlib.compress(t.tobytes(), 9)).decode(), "Time": 300, "Title": title,
        "Texture": None, "Vehicle": None, "Version": "Neoarc's Mario Map v2.4",
    }


def meadow(tile, block, coin, objs):
    for x in range(W):
        for y in (13, 14, 15):
            if not (37 <= x <= 39):                   # a pit to jump
                tile(x, y, GROUND)
    objs["MapObject"].append({"Type": 1003, "X": 2, "Y": 12})
    block(12, 9, QBLOCK, 2002)                        # ? blocks: mushroom, coins
    for x in (14, 16): block(x, 9, BRICK)
    block(15, 9, QBLOCK, 2001)
    block(26, 9, QBLOCK, 2001); block(27, 9, BRICK); block(28, 9, QBLOCK, 2002)
    for x in range(14, 17): coin(x, 6)
    for x in (30, 31, 32): coin(x, 10)
    for x in range(36, 41): coin(x, 8)               # coin arc over the pit
    objs["MapObject"].append({"Direction": 0, "Length": 0, "Type": 1001, "X": 20, "Y": 11})
    objs["MapObject"].append({"Direction": 0, "Length": 0, "Type": 1001, "X": 46, "Y": 10})
    objs["Enemy"] += [{"Type": 3001, "X": 24 * 16, "Y": 208}, {"Type": 3001, "X": 34 * 16, "Y": 208},
                      {"Type": 3002, "X": 42 * 16, "Y": 208}, {"Type": 3001, "X": 50 * 16, "Y": 208}]
    for i in range(4): block(52 + i, 12 - i, HARD)     # stairs
    for i in range(3): block(56, 12 - i, HARD)
    tile(59, 12, HARD)                                 # the flagpole's base block (the pole stands on it)
    objs["EventObject"] += [{"Type": 6001, "X": 59 * 16, "Y": 192}, {"IsBigCastle": False, "Type": 6002, "X": 62 * 16, "Y": 208}]


def cave(tile, block, coin, objs):
    for x in range(W):
        for y in (13, 14, 15):
            if not (30 <= x <= 33):
                tile(x, y, GROUND)
        for y in (0,):                                    # a brick ceiling
            tile(x, y, BRICK)
    objs["MapObject"].append({"Type": 1003, "X": 2, "Y": 12})
    for i in range(5): block(10 + i, 9, BRICK)
    block(12, 9, QBLOCK, 2002)
    for x in range(10, 15): coin(x, 6)
    block(20, 10, QBLOCK, 2001); block(22, 10, BRICK); block(23, 10, QBLOCK, 2001)
    for i in range(3): block(26 + i, 12 - i, HARD)
    for x in (30, 31, 32, 33): coin(x, 9)
    for x in range(37, 41): block(x, 10, BRICK)
    tile(59, 12, HARD)                                 # the flagpole's base block (the pole stands on it)
    objs["MapObject"].append({"Direction": 0, "Length": 0, "Type": 1001, "X": 44, "Y": 11})
    objs["Enemy"] += [{"Type": 3001, "X": 17 * 16, "Y": 208}, {"Type": 3001, "X": 24 * 16, "Y": 208},
                      {"Type": 3018, "X": 38 * 16, "Y": 208}, {"Type": 3001, "X": 48 * 16, "Y": 208}]
    objs["EventObject"] += [{"Type": 6001, "X": 59 * 16, "Y": 192}, {"IsBigCastle": False, "Type": 6002, "X": 62 * 16, "Y": 208}]


def main():
    OUT.mkdir(parents=True, exist_ok=True)
    j = level("Stickman Meadow", "Overworld", meadow)
    (OUT / "StickmanMeadow.map").write_text(json.dumps(j, indent=1, sort_keys=True), encoding="utf-8", newline="\n")
    j = level("Stickman Cave", "Underground", cave)
    (OUT / "StickmanCave.map").write_text(json.dumps(j, indent=1, sort_keys=True), encoding="utf-8", newline=chr(10))
    print("wrote", OUT / "StickmanMeadow.map", OUT / "StickmanCave.map")


if __name__ == "__main__":
    main()
