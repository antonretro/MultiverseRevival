# Writes the data-driven world map definition "smbdx" from the rip (stitch.json + world<N>[_done].png):
#   <out>/map.json + world<N>.png + world<N>_done.png   (Nintendo art: a game data folder, never git)
# Generic format (game/levels/WorldMap.h): areas with an Image drawn at ImageScale on the map canvas at cell (ImageX, ImageY);
# nodes / paths in canvas cells (16 px = one 8 px GBC tile at 2x). Node -> level slots via "Course" (our course stems).
import json, os, shutil, sys
from collections import deque
from PIL import Image
SRC = r"C:\mvr_tmp\smbdx"
OUT = sys.argv[1] if len(sys.argv) > 1 else r"C:\Users\Anthony\Downloads\Multiverse Revival\Data\Demo 2.1\WorldMaps\smbdx"
os.makedirs(OUT, exist_ok=True)
SAND = (255, 230, 123)
IX, IY = 3, 3  # the picture's top-left cell on the 26 x 13 canvas below the HUD
st = json.load(open(SRC + r"\stitch.json"))
areas = []
for w in st:
    n = w["world"]
    img = Image.open(rf"{SRC}\world{n}.png").convert("RGB"); px = img.load()
    shutil.copy(rf"{SRC}\world{n}.png", rf"{OUT}\world{n}.png"); shutil.copy(rf"{SRC}\world{n}_done.png", rf"{OUT}\world{n}_done.png")
    WATER = {(106, 74, 255), (123, 156, 255)}
    sand = {}; water = {}
    for cy in range(8):
        for cx in range(20):
            p = [px[cx*8+x, cy*8+y] for y in range(8) for x in range(8)]
            sand[(cx, cy)] = sum(1 for c in p if c == SAND); water[(cx, cy)] = sum(1 for c in p if c in WATER)
    levels = [{c for c in sand if sand[c] >= 10}, {c for c in sand if sand[c] >= 3}, {c for c in sand if water[c] < 24}]
    cells = [(min(19, x // 8), min(7, y // 8)) for x, y in w["nodes"]]
    nodes = []
    for k, (cx, cy) in enumerate(cells):
        nodes.append({"Id": f"{n}-{k+1}", "Type": "Castle" if k == 3 else "Level", "Course": f"{n}-{k+1}", "X": IX + cx, "Y": IY + cy})
    paths = []
    def bfs(a, b, walk):
        ok = walk | {a, b}; prev = {a: None}; q = deque([a])
        while q:
            c = q.popleft()
            if c == b: break
            for d in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                nb = (c[0] + d[0], c[1] + d[1])
                if nb in ok and nb not in prev: prev[nb] = c; q.append(nb)
        if b not in prev: return None
        out = []; c = prev[b]
        while c is not None and c != a: out.append(c); c = prev[c]
        return list(reversed(out))
    for k in range(3):
        mid = None
        for lv in levels:
            mid = bfs(cells[k], cells[k + 1], lv)
            if mid is not None: break
        if mid is None:  # no sand route found: an L-shaped walk
            (ax, ay), (bx, by) = cells[k], cells[k + 1]; sx = 1 if bx > ax else -1; sy = 1 if by > ay else -1
            mid = [(x, ay) for x in range(ax + sx, bx + sx, sx)] if ax != bx else []
            mid += [(bx, y) for y in range(ay + sy, by, sy)] if ay != by else []
            if mid and tuple(mid[-1]) == (bx, by): mid.pop()
            print("world", n, "path", k, "fallback")
        paths.append({"Id": f"p{k+1}", "From": f"{n}-{k+1}", "To": f"{n}-{k+2}", "Cells": [[IX + x, IY + y] for x, y in mid],
                      "Unlock": {"Node": f"{n}-{k+1}", "Exit": "Normal"}})
    if n < 8:  # the way on: an exit just right of the castle, to the next world's first level
        cx, cy = cells[3]
        nodes.append({"Id": "next", "Type": "Pipe", "X": IX + cx + 1, "Y": IY + cy, "To": f"{n}:{n+1}-1", "Hidden": True})
        paths.append({"Id": "pn", "From": f"{n}-4", "To": "next", "Cells": [], "Unlock": {"Node": f"{n}-4", "Exit": "Normal"}})
    areas.append({"World": n, "Name": f"World {n}", "Image": f"world{n}.png", "DoneImage": f"world{n}_done.png",
                  "ImageX": IX, "ImageY": IY, "ImageScale": 2, "Cols": 26, "Rows": 13, "Nodes": nodes, "Paths": paths})
    print("world", n, "nodes", [(d["Id"], d["X"], d["Y"]) for d in nodes[:4]], "path lens", [len(p["Cells"]) for p in paths])
json.dump({"MapId": "smbdx", "Name": "Super Mario Bros. Deluxe", "Version": 1,
           "Comment": "Ripped from the player's own SMB Deluxe ROM by tools/worldmap/smbdx_rip (never in git).", "Areas": areas},
          open(rf"{OUT}\map.json", "w"), indent=1)
print("wrote", OUT)
