#!/usr/bin/env python3
"""Make SM64-style copies of a few Demo levels (tall ones, pipe-heavy ones) for eyeballing the style with --snapshot.

    python -I tools/sm64/make_polish_levels.py <Data/Demo 2.1> <out data folder>
then   MultiverseRevival.exe <Demo 2.1> <Data/SM64> <out data folder> --snapshot <dir>

Nothing Nintendo-derived is written to git; the output folder is a scratch test folder.
"""
import json
import sys
from pathlib import Path

import msgpack

# Demo level title -> SM64 course to draw it in.
PICKS = [("1-1,but you are turtle(auto don't move)", "BobombBattlefield"),
         ("Autumn Mario Bro", "CoolCoolMountain"),
         ("Sunrise Skies", "RainbowRide"),
         ("Invinsible", "ShiftingSandLand"),
         ("1-4", "HazyMazeCave"),
         ("Brothers Super", "WhompsFortress"),
         ("Brothers Super", "JollyRogerBay"),
         ("Brothers Super", "PeachsCastle")]


def main(demo: Path, out: Path) -> None:
    maps = {}
    for p in (demo / "Resources" / "Map").rglob("*.sfmb_map"):
        d = p.read_bytes()
        try:
            lv = msgpack.unpackb(d[d.index(b"|") + 1:], raw=False)
        except Exception:
            continue
        maps.setdefault(str(lv.get("Title", "")).strip(), lv)
    dst = out / "Resources" / "Map"
    dst.mkdir(parents=True, exist_ok=True)
    # A pipe test: every orientation and several sizes on one screen (ground rows 14-15 of a 16 tall level).
    base = maps.get("Brothers Super")
    if base is not None:
        lv = dict(base)
        pipes = [dict(Type=1001, X=2, Y=12, Length=2), dict(Type=1001, X=5, Y=11, Length=3),
                 dict(Type=1001, X=8, Y=10, Length=4), dict(Type=1001, X=11, Y=6, Length=5, Direction=4),
                 dict(Type=1001, X=14, Y=3, Length=5, Direction=2), dict(Type=1001, X=24, Y=6, Length=5, Direction=5),
                 dict(Type=1009, X=14, Y=7, Length=4), dict(Type=1009, X=20, Y=10, Length=4, UpToDown=False),
                 dict(Type=1001, X=21, Y=3, Length=3, Color=1)]
        lv.update({"MapObject": pipes, "Enemy": [], "Item": [], "GameTheme": "SM64", "Theme": "WhompsFortress",
                   "Title": "PX pipes", "UniqueId": "sm64polish-pipes"})
        (dst / "PX.map").write_text(json.dumps(lv, ensure_ascii=False), encoding="utf-8")
        print("wrote PX pipes")
    for i, (title, course) in enumerate(PICKS):
        lv = maps.get(title)
        if lv is None:
            print("missing", title)
            continue
        lv = dict(lv)
        lv.update({"GameTheme": "SM64", "Theme": course, "Title": f"P{i} {title} [{course}]",
                   "UniqueId": f"sm64polish-{i}"})
        (dst / f"P{i}.map").write_text(json.dumps(lv, ensure_ascii=False), encoding="utf-8")
        print("wrote", f"P{i}", title, course)


if __name__ == "__main__":
    main(Path(sys.argv[1]), Path(sys.argv[2]))
