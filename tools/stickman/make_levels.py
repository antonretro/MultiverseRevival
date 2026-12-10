#!/usr/bin/env python3
"""The Stickman style's own two demo levels (ORIGINAL levels, ours): data/ours/Resources/Map/StickmanMeadow.map and
StickmanCave.map, in the original's map format. They play without any Nintendo data and are what the README screenshots show.
Each is 8 pages (128 tiles, 2048 px): intro, teach, twist, middle, harder end, then a clean goal run-up: the flagpole stands
on its own base block, 5 tiles of open ground, then the castle.
    python -I tools/stickman/make_levels.py"""
import array
import base64
import json
import zlib
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent.parent
OUT = ROOT / "data" / "ours" / "Resources" / "Map"
W, H = 128, 16
GROUND, BRICK, QBLOCK, HARD = 121, 1, 2, 6
APPLE, COIN_ITEM = 2002, 2001                              # the mushroom is the apple in the Stickman style
POLE = 112                                                 # flagpole tile column; its base block is at (POLE, 12)
CASTLE_X = POLE * 16 + 136                                 # castle centre: 5 open tiles between the pole and its left wall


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
        objs["Item"].append({"Index": y * W + x, "Type": COIN_ITEM})

    def enemy(kind, x):
        objs["Enemy"].append({"Type": kind, "X": x * 16, "Y": 208})

    def pipe(x, top):
        objs["MapObject"].append({"Direction": 0, "Length": 0, "Type": 1001, "X": x, "Y": top})

    build(tile, block, coin, enemy, pipe, objs)
    # the goal: pole on its own base block, then the castle after open ground
    tile(POLE, 12, HARD)
    objs["EventObject"] += [{"Type": 6001, "X": POLE * 16, "Y": 192}, {"IsBigCastle": False, "Type": 6002, "X": CASTLE_X, "Y": 208}]
    return {
        "Creator": "Multiverse Revival", "CustomEnemyTemplate": None,
        "Design": {"Camera": {"X": 0.0, "Y": 0.0}, "PlayBot": {"X": 40.0, "Y": 208.0}},
        "Enemy": objs["Enemy"] or None, "EventObject": objs["EventObject"], "GameTheme": "Stickman", "Helmet": None,
        "Item": objs["Item"], "MapObject": objs["MapObject"], "MaxPage": W // 16, "MaxVerticalPage": 1,
        "NextStageName": "", "SubStage": None, "Theme": theme,
        "TileData": base64.b64encode(zlib.compress(t.tobytes(), 9)).decode(), "Time": 400, "Title": title,
        "Texture": None, "Vehicle": None, "Version": "Neoarc's Mario Map v2.4",
    }


def ground(tile, pits, ceiling=False):
    for x in range(W):
        for y in (13, 14, 15):
            if not any(a <= x <= b for a, b in pits):
                tile(x, y, GROUND)
        if ceiling:
            tile(x, 0, BRICK)


def stairs_up(block, x0, n):
    for i in range(n):
        for h in range(i + 1): block(x0 + i, 12 - h, HARD)


def meadow(tile, block, coin, enemy, pipe, objs):
    ground(tile, [(40, 42), (62, 65), (80, 82), (92, 94)])
    objs["MapObject"].append({"Type": 1003, "X": 2, "Y": 12})
    # intro (0-30): flat, an apple block, one goomba, coins to grab
    block(9, 9, BRICK); block(10, 9, QBLOCK, APPLE); block(11, 9, BRICK)
    for x in range(13, 18): coin(x, 6)
    enemy(3001, 22); enemy(3001, 28)
    # teach (30-45): a pipe, a koopa, the first small pit with a coin arc
    pipe(32, 11); enemy(3002, 37)
    for x in range(39, 44): coin(x, 8)
    # middle (45-60): a block row, a taller pipe, goombas around it
    block(48, 9, QBLOCK, COIN_ITEM); block(49, 9, BRICK); block(50, 9, QBLOCK, APPLE); block(51, 9, BRICK); block(52, 9, QBLOCK, COIN_ITEM)
    enemy(3001, 47); enemy(3001, 54); pipe(57, 10)
    # twist (62-78): a 4-wide pit with two bricks to hop on, then a small stair up and down
    block(63, 10, BRICK); block(64, 10, BRICK)
    for x in (62, 63, 64, 65): coin(x, 8)
    enemy(3002, 69); enemy(3001, 71)
    for i, h in enumerate((1, 2, 3, 3, 2, 1)):
        for k in range(h): block(73 + i, 12 - k, HARD)
    # harder (78-100): pits, a block row full of goombas, a pipe, a spiny
    for x in range(85, 90): block(x, 9, BRICK)
    block(87, 9, QBLOCK, APPLE)
    enemy(3001, 85); enemy(3001, 88); enemy(3002, 91); pipe(97, 10); enemy(3018, 99)
    for x in range(83, 90): coin(x, 6)
    # end: five steps up, then a clean run-up to the pole
    stairs_up(block, 101, 5)
    for x in range(106, 112): coin(x, 10)


def cave(tile, block, coin, enemy, pipe, objs):
    ground(tile, [(40, 42), (60, 62), (92, 94)], ceiling=True)
    objs["MapObject"].append({"Type": 1003, "X": 2, "Y": 12})
    # intro: bricks to bump, an apple, two goombas
    for i in range(5): block(10 + i, 9, BRICK)
    block(12, 9, QBLOCK, APPLE)
    for x in range(10, 15): coin(x, 6)
    enemy(3001, 21); enemy(3001, 25)
    # teach: a ? row and a step, the first pit
    block(29, 9, QBLOCK, COIN_ITEM); block(30, 9, BRICK); block(31, 9, QBLOCK, COIN_ITEM)
    for x in range(39, 44): coin(x, 8)
    # middle: bricks overhead and a spiny
    for x in range(45, 51): block(x, 9, BRICK)
    block(47, 9, QBLOCK, APPLE)
    enemy(3001, 47); enemy(3018, 54)
    # twist: a 4-wide pit with two stepping bricks
    for x in range(59, 64): coin(x, 8)
    # the low tunnel: a brick roof 3 tiles over the floor, enemies inside
    for x in range(68, 84): block(x, 8, BRICK)
    enemy(3001, 71); enemy(3001, 75); enemy(3002, 79)
    for x in range(70, 82, 2): coin(x, 11)
    # harder: a pit after two bricks, a spiny after it
    block(88, 10, BRICK); block(89, 10, BRICK)
    enemy(3018, 100)
    # end: five steps up, then the run-up
    stairs_up(block, 101, 5)
    for x in range(106, 112): coin(x, 10)


def main():
    OUT.mkdir(parents=True, exist_ok=True)
    j = level("Stickman Meadow", "Overworld", meadow)
    (OUT / "StickmanMeadow.map").write_text(json.dumps(j, indent=1, sort_keys=True), encoding="utf-8", newline="\n")
    j = level("Stickman Cave", "Underground", cave)
    (OUT / "StickmanCave.map").write_text(json.dumps(j, indent=1, sort_keys=True), encoding="utf-8", newline="\n")
    print("wrote", OUT / "StickmanMeadow.map", OUT / "StickmanCave.map")


if __name__ == "__main__":
    main()
