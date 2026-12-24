#!/usr/bin/env python3
"""The Overworld's ground plants (the level's Background sheet: Bush1-3, Flower1-3) rendered from YOUR OWN dump's plant models, with the
same light as the enemies. Until 23 December they were cut-outs of the raw leaf textures: flat, unlit and cut off at the sides.

    # needs: switch_romfs.py extract <dump> cache/raw 'Model/MapObjHajimariSougen.bfres.zs'
    python -I make_wonder_plants.py sheet <out.png>                       # every plant in the file, to choose from
    python -I make_wonder_plants.py <GameThemes/Wonder of the installed style> <out GameThemes/Wonder>     # after make_wonder_style.py
"""
import json
import sys
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import actors  # noqa: E402
import bfres_mesh  # noqa: E402
import bntx  # noqa: E402
import render3d  # noqa: E402

actors.RAW = HERE / "cache" / "raw"
FILE = "MapObjHajimariSougen"
WANT = "KazariJimen"
LOOK = dict(ambient=.55, diffuse=.68, rim=.06, spec=.05, shininess=12, bands=0, outline_px=0, key=(0, .5, .85), tone=(1.12, 1.1, .93))  # make_wonder_library.LOOK


def load(file=FILE, want=WANT):
    """An Actor with only the plants' pieces and pictures (the whole file is over 1 GB unpacked)."""
    tex, mesh = bntx.textures, bfres_mesh.meshes
    bntx.textures = lambda d: ((n, im, x) for n, im, x in tex(d) if want in n)
    bfres_mesh.meshes = lambda d: [m for m in mesh(d) if want in m["model"]]
    try:
        return actors.Actor(file, yaw=0)
    finally:
        bntx.textures, bfres_mesh.meshes = tex, mesh


def plant(a, model, sway=0.0, scale=1.0, dx=0.0, flip=False, at=0):
    """(parts, materials, see-through maps) of one model. sway: how far its top leans, as a share of its height (roots stay).
    at: number of its first material (several plants in one picture)."""
    parts, mats, alphas = [], {}, {}
    pieces = []
    for m in a.shapes:
        if m["model"] == model and "hadow" not in m["material"]:
            sk, at_ = a.skel_of(m), m["attrs"]
            p, n = sk.skin(at_, sk.world({}), m["palette"], m["skin"])
            _, t = sk.skin({**at_, "_n0": at_["_t0"][:, :3]}, sk.world({}), m["palette"], m["skin"])
            w = at_["_t0"][:, 3] if at_["_t0"].shape[1] > 3 else np.ones(len(p))
            pieces.append((m, p * scale, n, np.c_[t, np.where(w < 0, -1.0, 1.0)]))
    top = max(p[:, 1].max() for _, p, _, _ in pieces)
    for i, (m, p, n, t) in enumerate(pieces, at):
        if flip:
            p, n, t = p * [-1, 1, 1], n * [-1, 1, 1], t * [-1, 1, 1, -1]
        up = np.clip(p[:, 1] / top, 0, 1)
        p[:, 0] += sway * top * up ** 1.5 + dx
        refs = a.refs.get(m["material"], [])
        al = next((a.tex[x][..., 3] for x in refs if "_Alb" in x and a.tex[x][..., 3].min() < .5), None)
        if al is None:
            al = next((a.tex[x][..., 0] for x in refs if "_OP" in x), None)
        if al is not None:
            alphas[i] = al
        parts.append((p, n, m["attrs"]["_u0"][:, :2], t, m["tris"], i))     # the tangents travel as the colour
        mats[i] = dict(alb=a._albedo(m["material"]), tint=(1, 1, 1),
                       relief=next((a.tex[x][..., :2] for x in refs if "_Nrm" in x), None))
    return parts, mats, alphas


def box(parts):
    q = np.concatenate([p[0] for p in parts])
    return q[:, 0].min(), q[:, 1].min(), q[:, 0].max(), q[:, 1].max()


def draw(pl, b, ppu, ss=3):
    parts, mats, alphas = pl
    g = render3d.rasterize(parts, b, ppu, ss, alphas)
    for mid, m in mats.items():                                             # the material's own relief map, through the model's tangents
        sel = g["mat"] == mid
        if m["relief"] is None or not sel.any():
            continue
        unit = lambda v: v / np.maximum(np.linalg.norm(v, axis=1, keepdims=True), 1e-6)
        n, t = unit(g["nrm"][sel]), g["col"][sel]
        T = unit(t[:, :3] - n * (n * t[:, :3]).sum(1, keepdims=True))
        B = np.cross(n, T) * np.sign(t[:, 3:])
        xy = render3d._sample(m["relief"], g["uv"][sel]) * 2 - 1
        g["nrm"][sel] = T * xy[:, :1] + B * xy[:, 1:] + n * np.sqrt(np.clip(1 - (xy ** 2).sum(1, keepdims=True), 0, 1))
    n = g["nrm"]
    n[n[..., 2] < 0] *= -1                                                  # a leaf card is lit on the side we see
    return render3d.shade(g, mats, **LOOK)


def sheet(out):
    a = load()
    names = sorted({m["model"] for m in a.shapes})
    im = Image.new("RGB", (1500, 250 * ((len(names) + 5) // 6)), (190, 215, 235))
    dr = ImageDraw.Draw(im)
    for k, n in enumerate(names):
        pl = plant(a, n)
        b = box(pl[0])
        w, h = b[2] - b[0], b[3] - b[1]
        s = draw(pl, b, min(230 / w, 190 / h), 2)
        x, y = k % 6 * 250 + 10, k // 6 * 250 + 10
        im.paste(s, (x, y + 195 - s.height), s)
        dr.text((x, y + 200), f"{n.replace(FILE, '')}\n{w:.2f} x {h:.2f}, from y {b[1]:.2f}, {sum(len(p[4]) for p in pl[0])} tris", fill=(0, 0, 0))
        print(n, round(w, 2), round(h, 2), [m["material"] for m in a.shapes if m["model"] == n], flush=True)
    im.save(out)


# Which plant stands where the base style's levels put theirs, at the size the course has it (1 unit = 1 square); only the big hedge
# is a little smaller, so it stays on its own ground. (model, x, size, mirrored) each, the sway, and game ticks per picture.
N = 8
PLANTS = {
    "Bush1": ([("HanaA01", 0, 1, False)], .02, 12),
    "Bush2": ([("Kusa", -.95, 1, False), ("Kusa", .95, 1, True)], .07, 12),
    "Bush3": ([("Sigemi", 0, .8, False)], .012, 14),
    "Flower1": ([("Kusa1", 0, 1, False)], .07, 12),
    "Flower2": ([("HanaC01", 0, 1, False)], .04, 12),
    "Flower3": ([("Kusa1", 0, 1, True)], .07, 12),
}


def main(style, out):
    sd, od = Path(style) / "Sprite", Path(out) / "Sprite"
    meta = json.loads((sd / "Background.sprite").read_text(encoding="utf-8-sig"))
    old1, old2 = (Image.open(sd / f"Background{x}.png").convert("RGBA") for x in ("", "@2x"))
    a, rows = load(), []
    for name, (what, sway, delay) in PLANTS.items():
        def scene(k):
            all_ = ([], {}, {})
            for m, x, s, f in what:
                p, mt, al = plant(a, FILE + WANT + m, sway * np.sin(2 * np.pi * k / N), s, x, f, at=len(all_[1]))
                all_[0].extend(p); all_[1].update(mt); all_[2].update(al)
            return all_
        scenes = [scene(k) for k in range(N)]
        b = np.array([box(s[0]) for s in scenes])
        x1, y1 = np.ceil(max(-b[:, 0].min(), b[:, 2].max()) * 16) / 16 + 1 / 16, np.ceil(b[:, 3].max() * 16) / 16 + 1 / 16
        y0 = max(np.floor(b[:, 1].min() * 16) / 16, -.375)                  # the roots: behind the ground's grass edge
        rows.append((name, delay, x1, y1, [draw(s, (-x1, y0, x1, y1), 16 * HD, 2) for s in scenes]))
        print(name, "x".join(str(v // HD) for v in rows[-1][4][0].size), flush=True)
    W, y = old1.width, old1.height + 2
    place = []
    for name, delay, x1, y1, ims in rows:
        w, h = (v // HD for v in ims[0].size)
        x = 2
        for im in ims:
            if x + w + 2 > W:
                x, y = 2, y + h + 2
            place.append((name, delay, x1, y1, im, x, y, w, h))
            x += w + 2
        y += h + 2
    big = Image.new("RGBA", (W * HD, y * HD))
    big.paste(old2.resize((old1.width * HD, old1.height * HD), Image.NEAREST), (0, 0))
    small = Image.new("RGBA", (W, y))
    small.paste(old1, (0, 0))
    use = {}
    for name, delay, x1, y1, im, x, py, w, h in place:
        big.paste(im, (x * HD, py * HD))
        small.paste(im.resize((w, h), Image.BOX), (x, py))
        use.setdefault(name, []).append(len(meta["Frames"]))
        meta["Frames"].append({"Offset": f"{x1 * 16:.1f} {y1 * 16:.1f}", "Rect": f"{x} {py} {x + w} {py + h}"})
    for an in meta["NamedAnimations"]:
        if an["Name"] == "Fruit":                                           # the base style's apple on the big bush: Wonder has none
            an["Frames"] = ""
        if an["Name"] in use:
            an["Frames"] = ",".join(map(str, use[an["Name"]]))
            an["Delay"] = PLANTS[an["Name"]][2]
    od.mkdir(parents=True, exist_ok=True)
    big.save(od / "Background@2x.png", optimize=True)
    small.save(od / "Background.png", optimize=True)
    (od / "Background.sprite").write_text(json.dumps(meta, indent="\t"), encoding="utf-8")
    print("sheet", small.size, big.size)


HD = 4

if __name__ == "__main__":
    if sys.argv[1] == "sheet":
        sheet(sys.argv[2])
    else:
        main(sys.argv[1], sys.argv[2])
