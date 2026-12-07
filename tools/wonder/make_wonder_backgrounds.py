#!/usr/bin/env python3
"""The REAL far layers of every Wonder theme, from YOUR OWN Super Mario Bros. Wonder game card dump (Beta 5.5).

Each theme takes one course of the game whose distant view is that world (THEMES: theme -> course number) and renders the
course map's own distant-view pieces (DV* / Cloud* models, placed where the course puts them) through scene3d.panorama,
the same route as the W1-1 background. Camera x is the middle of the pieces; sky / haze colours are ours (guess, picked by
eye per world). Output: tools/wonder/cache/Wonder/Sprite/FarBackground<Theme>(.png|@2x.png), then
`make_wonder_themes.py --install <Data/Wonder>` copies them in.

    python -I tools/wonder/make_wonder_backgrounds.py [Theme ...]
"""
from __future__ import annotations

import sys
from pathlib import Path

import numpy as np

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import make_wonder_style as M  # noqa: E402
import actors  # noqa: E402
import scene3d  # noqa: E402

# theme -> (course number, sky top, sky horizon, haze colour, camera height, vertical fov, exposure)
THEMES = {
    "Forest": (2, (70, 150, 120), (190, 228, 170), (170, 214, 170), 8, 26, 1.15),
    "Beach": (12, (60, 170, 246), (200, 240, 255), (190, 230, 250), 8, 26, 1.15),
    "Underground": (14, (14, 22, 50), (44, 60, 100), (40, 60, 100), 8, 26, 1.0),
    "Desert": (36, (240, 170, 100), (255, 228, 170), (250, 215, 170), 8, 26, 1.15),
    "DesertCave": (39, (60, 34, 28), (120, 78, 50), (110, 76, 56), 8, 26, 1.0),
    "Castle": (150, (30, 20, 46), (84, 46, 70), (70, 44, 70), 8, 26, 1.0),
    "AirShip": (100, (60, 88, 150), (176, 196, 226), (160, 180, 220), 8, 26, 1.15),
    "GhostHouse": (49, (28, 26, 58), (84, 70, 120), (70, 62, 110), 8, 26, 1.0),
    "Volcano": (57, (110, 30, 22), (250, 130, 50), (200, 90, 50), 8, 26, 1.1),
    "Snow": (20, (150, 196, 240), (230, 244, 255), (220, 236, 252), 8, 26, 1.2),
    "Mountain": (21, (100, 164, 236), (214, 234, 250), (200, 224, 248), 8, 26, 1.15),
    "IceCave": (22, (56, 86, 150), (150, 190, 236), (130, 170, 226), 8, 26, 1.1),
    "Underwater": (310, (20, 90, 186), (80, 180, 230), (60, 150, 220), 8, 26, 1.1),
    "Sewer": (854, (50, 64, 56), (110, 130, 96), (90, 110, 86), 8, 26, 1.0),
    "SkyLand": (10, (90, 170, 250), (220, 240, 255), (210, 234, 252), 8, 26, 1.15),
    "Autumn": (3, (236, 176, 108), (255, 232, 170), (248, 214, 160), 8, 26, 1.15),
    "Overworld": (1, (48, 136, 236), (170, 218, 248), (190, 228, 248), 8, 26, 1.15),   # W1-1 Pipe-Rock Plateau (the first overworld theme)
    "Mushroom": (46, (130, 110, 196), (230, 200, 240), (210, 180, 230), 8, 26, 1.15),
    "Tower": (61, (28, 42, 38), (76, 96, 80), (60, 80, 70), 8, 26, 1.0),
}


def course_path(n: int) -> Path:
    return M.RAW / "BancMapUnit" / f"Course{n:03d}_Main.bcett.byml.zs"


# per-world camera overrides (z of the camera, vertical fov, height offset), tuned by eye
ADJ: dict = {}


def render(name: str, k: int, over=None) -> "Image.Image":  # noqa: F821
    n, sky, low, haze, cy, fov, expo = THEMES[name]
    course = course_path(n)
    actors.RAW = M.RAW
    xs = [t[0] for _, t, _, _ in scene3d.instances(course)]
    cx = float(np.median(xs)) if xs else 100.0
    ys = [t[1] for _, t, _, _ in scene3d.instances(course)]
    if ys:                      # courses sit at different heights: the camera follows the low end of the pieces (W1-1: 10 above)
        cy = float(np.percentile(ys, 10)) + 10.0
    cz, fov, dy = over or ADJ.get(name, (30.0, fov, 0.0))
    cy += dy
    scene3d.SKY = (sky, low)
    # panorama() reads module globals SKY / FOG; render() takes haze from its own default, so pass it through a wrapper
    orig = scene3d.render

    def wrapped(*a, **kw):
        kw["haze"] = haze
        kw["sky"] = (sky, low)
        kw["exposure"] = expo
        return orig(*a, **kw)
    scene3d.render = wrapped
    try:
        # no W1 clouds: the world's own cloud models are in its course when it has them
        import types
        src = scene3d.panorama
        im = src(course, k, cam=(cx, float(cy), float(cz)), fov_v=float(fov))
    finally:
        scene3d.render = orig
    return im


def free_gb() -> float:
    import ctypes

    class MS(ctypes.Structure):
        _fields_ = [("l", ctypes.c_ulong), ("load", ctypes.c_ulong), ("tp", ctypes.c_ulonglong), ("ap", ctypes.c_ulonglong),
                    ("tv", ctypes.c_ulonglong), ("av", ctypes.c_ulonglong), ("a", ctypes.c_ulonglong),
                    ("b", ctypes.c_ulonglong), ("c", ctypes.c_ulonglong)]
    m = MS()
    m.l = ctypes.sizeof(MS)
    ctypes.windll.kernel32.GlobalMemoryStatusEx(ctypes.byref(m))
    return m.ap / 2 ** 30


def one(name: str) -> int:
    """One theme in this process: render at 1x (small arrays), upscale for the @2x file, save, free."""
    import gc
    from PIL import Image
    sprite = M.OUT / "Sprite"
    sprite.mkdir(parents=True, exist_ok=True)
    im = render(name, 1)
    im.save(sprite / f"FarBackground{name}.png", optimize=True)
    im.resize((im.width * 2, im.height * 2), Image.LANCZOS).save(sprite / f"FarBackground{name}@2x.png", optimize=True)
    del im
    gc.collect()
    return 0


def main() -> int:
    import os
    import subprocess
    args = [a for a in sys.argv[1:] if not a.startswith("-")]
    if "--try" in sys.argv:       # --try Name z fov dy out.png
        n, z, f, dy, out = args
        render(n, 1, (float(z), float(f), float(dy))).convert("RGB").save(out)
        return 0
    if "--one" in sys.argv:
        return one(args[0])
    tmp = Path(__file__).resolve().parents[2] / "tmp"
    tmp.mkdir(exist_ok=True)
    env = dict(os.environ, TEMP=str(tmp), TMP=str(tmp))
    for name in THEMES:
        if args and name not in args:
            continue
        if free_gb() < 3.0:
            print("  ! less than 3 GB RAM free, stopping before", name)
            return 1
        r = subprocess.run([sys.executable, "-I", __file__, "--one", name], env=env)   # one process per theme: memory is freed
        print("  ", name, "ok" if r.returncode == 0 else f"FAILED {r.returncode}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
