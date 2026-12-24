#!/usr/bin/env python3
"""A Wonder course's nearest layers (DvNear1 / DvNear2: flowers in front of the ground), as one extra picture + list the engine slides over
the level: <Backdrop3D>/<Theme>.front.png + <Theme>.front.json. The game keeps these layers flat (no perspective) and out of focus, so one
blurred picture per model, moved at the layer's own stored speed, is the same thing at almost no cost.

    python -I make_wonder_front.py <Theme> <out Backdrop3D dir>
"""
from __future__ import annotations

import json
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import numpy as np  # noqa: E402
from PIL import Image  # noqa: E402

import actors  # noqa: E402
import byml  # noqa: E402
import export_bg_mesh as X  # noqa: E402
import make_wonder_backgrounds as MB  # noqa: E402
import make_wonder_plants as P  # noqa: E402
import scene3d  # noqa: E402

PPU = 48           # picture pixels per unit at scale 1
BLUR = 0.09        # units on screen (measured by eye on a real shot of 1-1: GUESS)
NEAR = 40.0
GAIN = np.array([1.2, 1.2, 2.0], np.float32)


def soft(a, sigma):
    r = int(3 * sigma) + 1
    k = np.exp(-(np.arange(-r, r + 1) / sigma) ** 2 / 2)
    k /= k.sum()
    for axis in (0, 1):
        a = np.apply_along_axis(np.convolve, axis, a, k, "same")
    return a


def main() -> int:
    theme, out = sys.argv[1], Path(sys.argv[2])
    X.FULL = scene3d.FULL = True
    actors.RAW = X.RAW
    course = MB.course_path(MB.THEMES[theme][0])
    roots = byml.load(course)["Actors"]
    loc = [a for a in roots if a["Gyaml"] == "DVBasePosLocator"]
    rate_of = X.layer_rates(theme, roots, loc)
    rise = X.START[theme][0] - float(loc[0]["Translate"][1]) - X.HIDDEN if theme in X.START else 0.0
    insts = sorted((i for i in scene3d.instances(course, zmax=1e9, zmin=NEAR) if i[0].startswith("DV")), key=lambda i: i[1][2])
    pics, atlas_h = {}, 0
    for model in sorted({i[0] for i in insts}):
        a = scene3d._file_actor(scene3d._index()[model])
        pl = P.plant(a, model)
        for mid, m in enumerate(x for x in a.shapes if x["model"] == model and "hadow" not in x["material"]):   # this model's own colours
            alb = scene3d._ramp(a._albedo(m["material"]), scene3d._own(a.params, model, m["material"], {}))
            if alb is not None:
                pl[1][mid]["alb"] = alb
        x0, y0, x1, y1 = P.box(pl[0])
        s = float(np.median([i[3][0] for i in insts if i[0] == model]))
        m = 3 * BLUR / s
        b = (x0 - m, y0 - m, x1 + m, y1 + m)
        im = P.draw(pl, b, PPU, 2)
        pre = np.asarray(im).astype(np.float32) / 255
        pre[..., :3] = 1 - (1 - pre[..., :3].clip(0, 1)) ** GAIN              # the sun shines through the petals (fitted on a real shot of 1-1)
        pre[..., :3] *= pre[..., 3:]                                         # blur without a dark rim
        ch = [soft(pre[..., c], BLUR / s * PPU) for c in range(4)]
        al = np.maximum(ch[3], 1e-4)
        q = np.stack([ch[0] / al, ch[1] / al, ch[2] / al, ch[3]], -1)
        pics[model] = (Image.fromarray((q.clip(0, 1) * 255 + .5).astype(np.uint8), "RGBA"), b, atlas_h)
        atlas_h += im.height + 2
        print(model, im.size, "box", [round(float(v), 2) for v in b])
    if not pics:
        return 0
    sheet = Image.new("RGBA", (max(p[0].width for p in pics.values()), atlas_h))
    for im, _, y in pics.values():
        sheet.paste(im, (0, y))
    rows = []
    for model, T, R, S in insts:
        im, b, y = pics[model]
        r = rate_of(model, T)
        rows.append(dict(src=[0, y, im.width, im.height], box=[round(float(v), 4) for v in b], scale=round(float(S[0]), 4),
                         rot=round(float(R[2]), 4), x=round(float(T[0]), 4), y=round(float(T[1]) + (1 - r["Y"]) * rise, 4),
                         rate=[round(r["X"], 4), round(r["Y"], 4)]))
    out.mkdir(parents=True, exist_ok=True)
    sheet.save(out / f"{theme}.front.png", optimize=True)
    (out / f"{theme}.front.json").write_text(json.dumps(dict(pieces=rows), indent=0), encoding="utf-8")
    print(theme, len(rows), "pieces", sheet.size, (out / f"{theme}.front.png").stat().st_size // 1024, "KB")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
