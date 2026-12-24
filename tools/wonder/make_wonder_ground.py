#!/usr/bin/env python3
"""Wonder's real ground from YOUR OWN dump: Ground<Theme>.png, an add-on sheet next to Tile<Theme>.png (older games ignore it).

A world's Unit<World> model carries no shapes, only the parts its ground is put together from (CONFIRMED, read from the file):
    AZenKabeMat   the wall, 1024 px = 8 x 8 tiles (so it repeats every 8 tiles, not every tile), times const_color1
    AZenObiMat    the grass / sand / snow band: a stack of 105 pages, one per ground shape; its picture is a mask that picks
                  const_color0 (white), const_color1 (grey) or const_color2 (black)
    AHan...       the same for one-way platforms (33 pages: 0 middle, 1 left end, 2 right end of the top band, then slopes)
    AZenFuchiMat  the border's soft dark edge, the same 105 pages
The page order is the game's own; which page belongs to which neighbours is read off the pictures (0 inside, 1-4 outer corners,
5-8 edges, 9-12 inner corners, 13-20 / 33-48 slopes, 73-104 four-tile clusters). The light is fitted to a capture (GUESS).

Sheet: cells of 64 px (one 16 px tile, 4x) with a 2 px rim, 15 per row: 105 pages, then from row 7 the 8 x 8 wall cells, from row 12 the one-way platforms' 8 x 8
wall cells and after them their three top bands.

    python -I make_wonder_ground.py <out dir> [Theme ...]
"""
import sys
from pathlib import Path

import numpy as np
from PIL import Image

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import bntx  # noqa: E402
import material_params  # noqa: E402

RAW = HERE / "cache" / "raw"
NSMBU = Path.home() / "Downloads" / "Multiverse Revival" / "Data" / "v7.8" / "Resources" / "GameThemes" / "NSMBU" / "Sprite"
CELL, RIM, COLS = 64, 2, 15             # 15 x 68 = 1020: inside every device's 1024 limit
PITCH = CELL + 2 * RIM
LIGHT = np.array([-0.30, 0.78, 0.55])
LIGHT = LIGHT / np.linalg.norm(LIGHT)
GAIN, AMBIENT = 1.9, 0.40                # GUESS: fitted to the rock world's capture
UNITS = {"Overworld": "HajimariSougen", "Autumn": "SavannaHeigen", "Forest": "HajimariMori", "Beach": "HajimariKaigan", "Underground": "HajimariChika",
         "Desert": "SabakuChijou", "DesertCave": "SabakuChika", "Castle": "CastleSiro", "AirShip": "CommonSenkan", "GhostHouse": "CommonYashiki",
         "Volcano": "NettaiYogan", "Snow": "YamaTijyo", "Mountain": "YamaJyoku", "IceCave": "YamaDokutu", "Underwater": "WaKaigan",
         "Sewer": "KinSlime", "SkyLand": "CommonSora", "Mushroom": "KinMori", "Tower": "CastleFactory"}


def lin(a):
    a = np.asarray(a, np.float32)
    return np.where(a <= 0.04045, a / 12.92, ((a + 0.055) / 1.055) ** 2.4)


def srgb(a):
    a = np.clip(a, 0, 1)
    return np.where(a <= 0.0031308, a * 12.92, 1.055 * a ** (1 / 2.4) - 0.055)


def normal(im, k=1.0):
    a = np.asarray(im.convert("RGB")).astype(np.float32)[..., :2] / 127.5 - 1
    a = a * k
    return np.dstack([a, np.sqrt(np.clip(1 - (a ** 2).sum(-1), 0.04, 1))])


COURSE = None                            # the world's own FieldLight (palette of its course), or None: the rock world's fitted light


def course_light(world):
    """The course palette's FieldLight as a function of the normal (CONFIRMED values: hemisphere + Main + the SubDiffs; how they add up and
    the exposure are ours). 1-1: a high warm sun over a blue fill from below."""
    import export_bg_mesh as X
    import make_wonder_backgrounds as MB
    f = X.read_palette(MB.THEMES[world][0])[1]["FieldLight"]
    rgb = lambda c: np.array([c["R"], c["G"], c["B"]], np.float32)
    ls = [(np.array(X.dir_of(v["Latitude"], v["Longitude"]), np.float32), rgb(v["Color"]) * v["Intensity"] * (SUN if k == "Main" else 1))
          for k, v in f.items() if k == "Main" or "SubDiff" in k]
    sky, gnd = rgb(f["Hemi"]["Sky"]) * f["Hemi"]["Intensity"], rgb(f["Hemi"]["Ground"]) * f["Hemi"]["Intensity"]

    def at(n):
        t = 0.5 + 0.5 * n[..., 1:2]
        out = gnd * (1 - t) + sky * t
        for d, c in ls:
            out = out + np.clip(n @ d, 0, 1)[..., None] * c
        return out
    soft = lambda x: np.where(x < 1.2, x, 1.2 + (1 - np.exp(-(x - 1.2) / 0.9)) * 0.9)    # the sunny tops do not burn out
    return lambda n: soft(at(n) * EXPOSURE)


# Measured on two real shots of 1-1 (wall and grass, sampled against the file's own colours): how much of the sun reaches the ground's
# front, the exposure, the sheen on what faces up, the faint haze on the wall; shade goes to the palette's AO colour, not to black.
SUN, EXPOSURE, SHEEN, WALL_HAZE = 0.17, 2.6, np.array([0.21, 0.27, 0.12], np.float32), 0.012
WALL_TINT = np.array([1.2, 0.82, 0.93], np.float32)      # what is left between our wall and the one on those shots
AO_COLOUR = np.array([0.0, 0.048, 0.133], np.float32)


def lit(n):
    if COURSE is not None:
        return COURSE(n)
    return (AMBIENT + (1 - AMBIENT) * np.clip(n @ LIGHT, 0, 1) / LIGHT[2])[..., None] * GAIN


def occlusion(im, size):                 # the combined map (roughness, -, -, occlusion); mix_ocl = 1 in the materials
    if im is None:
        return np.ones((size[1], size[0], 1), np.float32)
    return np.asarray(im.resize(size).getchannel(3)).astype(np.float32)[..., None] / 255


class Ground:
    def __init__(self, unit, kind="AZen"):
        d = bntx.load(RAW / "Model" / f"Unit{unit}.bfres.zs")
        par = material_params.params(d)
        tex = {n: im for n, im, _ in bntx.textures(d)}
        k = f"Unit{unit}{kind}"
        pk, po = par[k + "KabeMat"], par[k + "ObiMat"]
        alb = lin(np.asarray(tex[k + "KabeMat_Alb"].convert("RGB")) / 255.0)
        n = normal(tex[k + "KabeMat_Nrm"])
        if min(tex.get(k + "KabeMat_02_Nrm", tex[k + "KabeMat_Nrm"]).size) > 8 and k + "KabeMat_02_Nrm" in tex:
            n[..., :2] += normal(tex[k + "KabeMat_02_Nrm"].resize(tex[k + "KabeMat_Nrm"].size))[..., :2] * pk["const_float0"][0]
            n /= np.linalg.norm(n, axis=-1, keepdims=True)
        g = f"_g3d_{k}_{k}"
        ao = occlusion(tex.get(g + "KabeMat__mix0"), tex[k + "KabeMat_Alb"].size)
        rgb = alb * np.array(pk["const_color1"][:3]) * lit(n) * ao
        if COURSE is not None:
            rgb = rgb * WALL_TINT + WALL_HAZE
        if k + "KabeMat_Emi" in tex:
            rgb = rgb + lin(np.asarray(tex[k + "KabeMat_Emi"].convert("RGB")) / 255.0)
        self.wall = Image.fromarray((srgb(rgb) * 255).round().astype(np.uint8)).resize((8 * CELL, 8 * CELL), Image.LANCZOS)
        cols = [np.array(po[f"const_color{i}"][:3]) for i in range(3)]
        obi = [bntx.pages(d, f"{k}ObiMat_{t}") for t in ("Alb", "Nrm", "OP")]
        obi = [[im if im.size == (128, 128) else im.resize((128, 128)) for im in t] for t in obi]        # flat ones are stored as 4 x 4
        ocl = bntx.pages(d, f"{k}FuchiMat_Ocl")
        mix = bntx.pages(d, g + "ObiMat__mix0")
        self.pages = []
        for i in range(len(obi[0]) if kind == "AZen" else 3):
            m = np.asarray(obi[0][i].convert("RGB")).astype(np.float32)[..., :1] / 255
            c = np.where(m > 0.87, cols[0], np.where(m > 0.37, cols[1], cols[2]))        # hard picks, smoothed by the 2:1 shrink
            nb, sh = normal(obi[1][i]), occlusion(mix[i] if i < len(mix) else None, obi[0][i].size)
            c = c * lit(nb) * sh
            if COURSE is not None:
                c = c + (SHEEN * np.clip(nb[..., 1:2] * 1.5 + 0.12, 0, 1) ** 1.3 + AO_COLOUR * 0.5 * (1 - sh)) * np.clip(sh, 0.15, 1)
            a = np.asarray(obi[2][i].getchannel(0)).astype(np.float32) / 255
            o = 0 * a if kind != "AZen" else 1 - np.asarray(ocl[i].resize(obi[2][i].size).getchannel(0)).astype(np.float32) / 255
            out_a = a + o * (1 - a)                                                       # the border's shade under the band
            rgb = np.where(a[..., None] > 0, c, 0) * a[..., None] / np.maximum(out_a, 1e-4)[..., None]
            im = Image.fromarray((np.dstack([srgb(rgb) * out_a[..., None], out_a]) * 255).round().astype(np.uint8), "RGBA").resize((CELL, CELL), Image.BOX)
            q = np.asarray(im).astype(np.float32)
            q = np.dstack([q[..., :3] / np.maximum(q[..., 3:], 1) * 255, q[..., 3:]]).clip(0, 255).round().astype(np.uint8)
            self.pages.append(Image.fromarray(q, "RGBA"))

    def sheet(self, half=None):              # half: the one-way platforms' Ground
        S = Image.new("RGBA", (COLS * PITCH, 17 * PITCH))
        for i, p in enumerate(self.pages):
            e = np.pad(np.asarray(p), ((RIM, RIM), (RIM, RIM), (0, 0)), mode="edge")
            S.paste(Image.fromarray(e, "RGBA"), (i % COLS * PITCH, i // COLS * PITCH))
        for g, row in ((self, 7), (half, 12)):
            if g is None:
                continue
            w = np.pad(np.asarray(g.wall.convert("RGBA")), ((RIM, RIM), (RIM, RIM), (0, 0)), mode="wrap")
            for i in range(64):
                x, y = i % 8 * CELL, i // 8 * CELL
                S.paste(Image.fromarray(w[y:y + PITCH, x:x + PITCH]), (i % COLS * PITCH, (row + i // COLS) * PITCH))
        for i, p in enumerate(half.pages[:3] if half else ()):
            e = np.pad(np.asarray(p), ((RIM, RIM), (RIM, RIM), (0, 0)), mode="edge")
            S.paste(Image.fromarray(e, "RGBA"), ((4 + i) * PITCH, 16 * PITCH))
        return S


def half(unit):
    try:
        return Ground(unit, "AHan")
    except (KeyError, IndexError) as e:      # a world without one-way pieces
        print(f"  {unit}: no AHan ({e})")
        return None


if __name__ == "__main__":
    out = Path(sys.argv[1])
    out.mkdir(parents=True, exist_ok=True)
    for name in sys.argv[2:] or UNITS:
        COURSE = course_light(name) if name in ("Overworld",) else None      # checked against a real shot so far
        g = Ground(UNITS[name])
        g.sheet(half(UNITS[name])).save(out / f"Ground{name}.png")
        print(name, len(g.pages), "pages")
