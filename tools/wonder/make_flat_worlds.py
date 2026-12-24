"""Trims the strips of bake_layers.cpp and lays them out for a style folder (see Backdrop::useFlat):

    python make_flat_worlds.py <raw 1x folder> <raw 2x folder or -> <style folder>

<style>/Sprite/Layer3D_<Theme>_<n>.png (+ @2x) and <style>/Backdrop3D/<Theme>.layers.json. Pictures are trimmed at the top only: the
game stands them on their bottom edge.
"""
import json
import sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

import numpy as np
from PIL import Image

SCREEN_TOP = 512 - 256                      # the strip's row at the top of the screen when the camera is at the bottom of the level


def close_top(a, k):
    """The live 3D world mirrors a back wall that ends just below the screen top up to it (kCompFrag); the same here, for good."""
    solid = a[..., 3] > 200
    top = np.where(solid.any(0), solid.argmax(0), a.shape[0])
    edge = int(np.median(top))
    flat = (abs(top - edge) < 8 * k).mean()
    if not (SCREEN_TOP * k < edge < (SCREEN_TOP + 60) * k and flat > 0.6):
        return a
    e = edge + 6 * k                        # past the soft edge
    band = 24 * k
    a = a.copy()
    for y in range(e):
        d = (e - y) % (2 * band)
        src = a[e + (d if d < band else 2 * band - d)]
        over = a[y, :, 3:4].astype(float) / 255
        keep = (top < edge - 8 * k)[:, None]      # pieces that already reach higher stay as they are
        a[y] = np.where(keep & (over[..., :1] > 0.5), a[y], src)
    return a


def main():
    raw1, raw2, style = Path(sys.argv[1]), sys.argv[2], Path(sys.argv[3])
    (style / "Sprite").mkdir(parents=True, exist_ok=True)
    (style / "Backdrop3D").mkdir(exist_ok=True)

    def one(f):
        j = json.loads(f.read_text(encoding="utf-8"))
        size = 0
        for l in j["layers"]:
            a = np.asarray(Image.open(raw1 / (l["image"] + ".png")).convert("RGBA"))
            b = np.asarray(Image.open(Path(raw2) / (l["image"] + ".png")).convert("RGBA")) if raw2 != "-" and not l.get("fill") else None
            cut = 0
            if not l.get("fill"):
                if f.name.startswith("GhostHouse"):
                    a = close_top(a, 1)
                    b = close_top(b, 2) if b is not None else None
                rows = np.flatnonzero((a[..., 3] > 2).any(1))
                cut = max(0, int(rows[0]) - 1) // 2 * 2
            for pic, k, tail in ((a, 1, ""), (b, 2, "@2x")):
                if pic is None:
                    continue
                out = style / "Sprite" / (l["image"] + tail + ".png")
                Image.fromarray(pic[cut * k:]).save(out, optimize=True)
                size += out.stat().st_size
            l.pop("pieces", None)
            l.pop("z", None)
        (style / "Backdrop3D" / f.name).write_text(json.dumps(j, indent=1), encoding="utf-8")
        return f"{f.name.split('.')[0]}: {len(j['layers'])} pictures, {size / 1e6:.1f} MB"

    with ThreadPoolExecutor(4) as x:
        for line in x.map(one, sorted(raw1.glob("*.layers.json"))):
            print(line)


if __name__ == "__main__":
    main()
