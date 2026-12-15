#!/usr/bin/env python3
"""The base game's title level (Beta 7, Anthony Dec 14: "Candy Arcade should be shown first... a simple Candy Arcade like
level"): data/ours/Resources/Map/CandyArcadeTitle.map, an ORIGINAL level of ours in the original map format. It names the
CandyArcade style (Gato's, in the base game) and uses only tiles, objects and enemies that style draws itself: ground, the
green / red / yellow cake platforms on striped stems, ? and note blocks, bricks, coins, its pipes and its own enemies. The
title screen pans across it peacefully (nobody walks or dies), so it is built to look good at every page rather than to be
hard. 7 pages (112 tiles).
    python -I tools/candyarcade/make_title_level.py"""
import array
import base64
import json
import zlib
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent.parent
OUT = ROOT / "tools" / "candyarcade" / "parked"  # parked Dec 14: Candy Nights 1-1 is the title level; back only if Anthony likes it
W, H = 112, 16
GROUND, BRICK, QBLOCK, NOTE, HARD = 121, 1, 2, 4, 6
CAKES = {"green": (35, 36, 37), "red": (51, 52, 53), "yellow": (67, 68, 69)}  # Mushroomhead / 2 / 3: left, centre, right
STEM_TOP, STEM = 54, 70                                                       # Mushroombody_t, Mushroombody_b
COIN_ITEM, MUSHROOM = 2001, 2002
GOOMBA, KOOPA = 3001, 3002
POLE = 100


def build():
    t = array.array("H", [0] * (W * H))
    objs = dict(Enemy=[], Item=[], MapObject=[], EventObject=[])

    def tile(x, y, v):
        if 0 <= x < W and 0 <= y < H:
            t[y * W + x] = v

    def block(x, y, v=BRICK, item=None):
        tile(x, y, v)
        if item:
            objs["Item"].append({"Index": y * W + x, "Type": item})

    def coin(x, y):
        objs["Item"].append({"Index": y * W + x, "Type": COIN_ITEM})

    def enemy(kind, x, y=208):
        objs["Enemy"].append({"Type": kind, "X": x * 16, "Y": y})

    def pipe(x, top):
        objs["MapObject"].append({"Direction": 0, "Length": 0, "Type": 1001, "X": x, "Y": top})

    def cake(x, y, w, colour, coins=False):
        """A cake platform `w` wide with its top at row y, on a striped stem down to the ground (row 12)."""
        l, c, r = CAKES[colour]
        tile(x, y, l)
        for i in range(1, w - 1):
            tile(x + i, y, c)
        tile(x + w - 1, y, r)
        mid = x + w // 2
        tile(mid, y + 1, STEM_TOP)
        for yy in range(y + 2, 13):
            tile(mid, yy, STEM)
        if coins:
            for i in range(1, w - 1):
                coin(x + i, y - 1)

    def hill(x0, x1, top):
        """Raised ground from column x0 to x1, its surface at row `top` (the ground auto-tiles its edges)."""
        for x in range(x0, x1 + 1):
            for y in range(top, 13):
                tile(x, y, GROUND)

    # ground everywhere but two small, coin-bridged gaps
    pits = [(44, 45), (74, 76)]
    for x in range(W):
        if not any(a <= x <= b for a, b in pits):
            for y in (13, 14, 15):
                tile(x, y, GROUND)
    objs["MapObject"].append({"Type": 1003, "X": 2, "Y": 12})  # the start sign

    # page 1: a welcome row of blocks and a short coin arc
    block(8, 9, BRICK); block(9, 9, QBLOCK, MUSHROOM); block(10, 9, NOTE); block(11, 9, QBLOCK, COIN_ITEM); block(12, 9, BRICK)
    for i, x in enumerate(range(14, 20)):
        coin(x, 7 if i in (2, 3) else 8)
    enemy(GOOMBA, 18)

    # page 2: three cake platforms rising (green, red, yellow) with coins on top
    cake(22, 10, 4, "green", coins=True)
    cake(27, 7, 5, "red", coins=True)
    cake(33, 4, 4, "yellow", coins=True)
    pipe(38, 10)

    # page 3: a hill, a note block bridge over the first gap
    hill(40, 43, 11)
    for x in range(44, 46):
        coin(x, 9)
    block(47, 8, NOTE); block(48, 8, NOTE); block(49, 8, QBLOCK, COIN_ITEM); block(50, 8, NOTE)
    enemy(KOOPA, 52)

    # page 4: a wide yellow cake over a red one, coins between
    cake(55, 9, 6, "red")
    cake(57, 5, 7, "yellow", coins=True)
    for x in range(63, 67):
        coin(x, 10)
    enemy(GOOMBA, 64); enemy(GOOMBA, 66)

    # page 5: block tower and the second gap with a coin bridge
    for y in (9, 10, 11, 12):
        block(69, y, HARD)
    block(70, 6, QBLOCK, MUSHROOM)
    for x in range(73, 78):
        coin(x, 9)
    cake(78, 9, 4, "green", coins=True)

    # page 6: two pipes with a cake between, a final coin row
    pipe(84, 10)
    cake(87, 8, 5, "red", coins=True)
    pipe(93, 9)

    # page 7: steps up to the pole, then the castle
    for i in range(4):
        for k in range(i + 1):
            block(95 + i, 12 - k, HARD)
    tile(POLE, 12, HARD)
    objs["EventObject"] += [{"Type": 6001, "X": POLE * 16, "Y": 192},
                            {"IsBigCastle": False, "Type": 6002, "X": POLE * 16 + 120, "Y": 208}]
    return {
        "Creator": "Multiverse Revival", "CustomEnemyTemplate": None,
        "Design": {"Camera": {"X": 0.0, "Y": 0.0}, "PlayBot": {"X": 40.0, "Y": 208.0}},
        "Enemy": objs["Enemy"], "EventObject": objs["EventObject"], "GameTheme": "CandyArcade", "Helmet": None,
        "Item": objs["Item"], "MapObject": objs["MapObject"], "MaxPage": W // 16, "MaxVerticalPage": 1,
        "NextStageName": "", "SubStage": None, "Theme": "Overworld",
        "TileData": base64.b64encode(zlib.compress(t.tobytes(), 9)).decode(), "Time": 400, "Title": "Candy Arcade",
        "Texture": None, "Vehicle": None, "Version": "Neoarc's Mario Map v2.4",
    }


def main():
    OUT.mkdir(parents=True, exist_ok=True)
    path = OUT / "CandyArcadeTitle.map"
    path.write_text(json.dumps(build(), indent=1, sort_keys=True), encoding="utf-8", newline="\n")
    print("wrote", path)


if __name__ == "__main__":
    main()
