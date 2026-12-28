#!/usr/bin/env python3
"""Writes "Track Ride", a short level that shows every piece of the track system (game/objects/TrackRail.h).

  python tools/make_track_demo.py <out.sfmb_map> [style] [theme]
A lift that waits for you on lines, curves and a square corner; a circle with three lifts; a Grinder on a square loop; and
two open ends where the lift flies off and lands on the next track. Ours, no original data in it.
"""
import base64, sys, zlib
import msgpack

PAGES, H, TOP = 7, 16, 13          # TOP: the ground's first row
W = PAGES * 16
ev, en, item = [], [], []


def track(x, y, **k): ev.append(dict(Type=6049, X=x * 16.0 + 8, Y=(y + 1) * 16.0, **k))
def line(x, y, dx, dy): track(x, y, Shape=0, DX=dx, DY=dy)
def curve(x, y, dx, dy, bend): track(x, y, Shape=1, DX=dx, DY=dy, Bend=bend)
def stop(x, y): track(x, y, Shape=3)
def lift(x, y, **k): ev.append(dict(Type=6003, X=x * 16.0 + 8, Y=(y + 1) * 16.0, BridgeType=0, Length=3, **k))
def coins(*cells): item.extend(dict(Type=2001, Index=y * W + x) for x, y in cells)


# 1. It waits until you stand on it: right, round a bend, up, over, a square corner down, right.
stop(13, 11); line(13, 11, 5, 0); curve(18, 11, 3, -3, 0); line(21, 8, 0, -1); curve(21, 7, 2, -2, 1); line(23, 5, 5, 0); line(28, 5, 0, 6); line(28, 11, 3, 0); stop(31, 11)
lift(13, 11, MVRTrackWait=True)
coins((15, 8), (16, 8), (17, 8), (24, 2), (25, 2), (26, 2), (28, 8))
# 2. The wheel.
track(47, 8, Shape=2, Radius=4)
for x, y in ((47, 4), (50, 10), (44, 10)): lift(x, y)
coins((46, 8), (47, 7), (48, 8), (47, 9))
# 3. A saw on a square loop.
line(57, 9, 4, 0); line(61, 9, 0, 3); line(61, 12, -4, 0); line(57, 12, 0, -3)
en.append(dict(Type=3048, X=57 * 16.0 + 8, Y=10 * 16.0))
coins((59, 10), (59, 11))
# 4. Open ends: it flies off and lands on the next one.
stop(65, 10); line(65, 10, 6, 0); line(71, 12, 8, 0); line(79, 12, 3, -3); line(82, 11, 7, 0); stop(89, 11)
lift(65, 10, MVRTrackWait=True)
coins((72, 9), (74, 9), (76, 9), (82, 6), (84, 8), (86, 8))

rows = [[0] * W for _ in range(H)]
for a, b in ((0, 12), (33, 40), (55, 63), (91, W)):
    for y in range(TOP, H):
        for x in range(a, b): rows[y][x] = 121
tiles = b"".join(v.to_bytes(2, "little") for r in rows for v in r)
ev.append(dict(Type=6029, X=104 * 16.0, Y=TOP * 16.0))
level = dict(Version="Neoarc's Mario Map v2.4", Title="Track Ride", Creator="Multiverse Revival",
             GameTheme=sys.argv[2] if len(sys.argv) > 2 else "SMW", Theme=sys.argv[3] if len(sys.argv) > 3 else "Overworld",
             MaxPage=PAGES, MaxVerticalPage=1, AbilityFlag=0, Time=300, TileData=base64.b64encode(zlib.compress(tiles, 9)).decode(),
             Item=item, Enemy=en, EventObject=ev, MapObject=[dict(Type=1003, X=3, Y=TOP - 1)])
open(sys.argv[1], "wb").write(b"Neoarc's bJson v0.1|" + msgpack.packb(level))
print(len(ev), "objects,", len(item), "coins")
