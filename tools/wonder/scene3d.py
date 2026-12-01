#!/usr/bin/env python3
"""Render a Wonder course's background as the game places it: every distant-view piece the course map lists
(BancMapUnit/<course>_Main.bcett.byml: Gyaml model name + Translate / Rotate / Scale), seen through a perspective
camera, with alpha-cut cards (atlas alpha or the material's _OP mask), the shared lit look (render3d.shade) and depth
haze toward the horizon colour. Used for the Wonder style's far background layer.
"""
from __future__ import annotations

import json
from functools import lru_cache
from pathlib import Path

import numpy as np
from PIL import Image

import actors
import byml
import render3d
import skeletal

HERE = Path(__file__).resolve().parent
SKIP = ("SpotLight", "Hikari", "EDV")              # light shafts / sparkles / tiny background extras


@lru_cache(maxsize=None)
def _index():
    """FMDL name -> model file, over every extracted model (built once into cache/fmdl_index.json)."""
    path = HERE / "cache" / "fmdl_index.json"
    raw = HERE / "cache" / "raw" / "Model"
    if path.exists():
        idx = json.loads(path.read_text())
        if all((raw / f).exists() for f in set(idx.values())):
            return idx
    import struct
    import bntx
    idx = {}
    for f in sorted(raw.glob("*.bfres.zs")):
        if "Anm" in f.name:
            continue
        d = bntx.load(f)
        o = struct.unpack_from("<Q", d, 0x28)[0]
        while d[o:o + 4] == b"FMDL":
            n = struct.unpack_from("<Q", d, o + 8)[0]
            idx[d[n + 2:n + 2 + struct.unpack_from("<H", d, n)[0]].decode()] = f.name
            o += 0x78
    path.write_text(json.dumps(idx, indent=0))
    return idx


@lru_cache(maxsize=None)
def _file_actor(fname: str):
    return actors.Actor(fname.replace(".bfres.zs", ""), yaw=0)


@lru_cache(maxsize=None)
def piece(model: str):
    """Bind-pose geometry of one FMDL: list of (pos, nrm, uv, tris, material dict, alpha map)."""
    a = _file_actor(_index()[model])
    out = []
    for m in a.shapes:
        if m["model"] != model:
            continue
        sk = a.skel_of(m)
        p, n = sk.skin(m["attrs"], sk.world({}), m["palette"], m["skin"])
        mat = m["material"]
        if "hadow" in mat or "AlphaBlend" in mat:     # translucent shadow / blend overlays: not drawn
            continue
        alb = a._albedo(mat)
        alpha = None
        refs = a.refs.get(mat, []) or [nm for nm in sorted(a.tex) if nm.startswith(mat)]
        for nm in refs:
            if "_Alb" in nm and a.tex[nm].shape[-1] == 4 and a.tex[nm][..., 3].min() < 0.5:
                alpha = a.tex[nm][..., 3]
                break
        if alpha is None and "Ground" not in mat:         # the ground's _OP is a dither fade mask, not a cut-out
            op = [nm for nm in refs if "_OP" in nm]
            if op:
                alpha = a.tex[op[0]][..., 0]
        tint = (1, 1, 1)
        alb = _ramp(alb, a.params.get(mat, {}))
        if alb is not None and "Ground" in mat:          # the strata texture is fine noise: smooth it like the game's
            from PIL import ImageFilter                  # mip-mapped far view
            im = Image.fromarray((alb * 255).clip(0, 255).astype(np.uint8))
            im = im.resize((48, 48), Image.BOX).resize(im.size, Image.BICUBIC).filter(ImageFilter.GaussianBlur(4))
            alb = np.asarray(im).astype(float) / 255.0
        if alb is None:
            c0 = a.params.get(mat, {}).get("const_color0")
            from material_params import srgb
            tint = tuple(srgb(c0)) if c0 is not None and max(c0[:3]) > 0.02 else (1, 1, 1)
        warm = any(k in mat for k in ("Ground", "Yama", "Iwa", "Ki"))   # the warm DV light: land, not flowers / clouds
        out.append((p, n, m["attrs"]["_u0"][:, :2], m["tris"], dict(alb=alb, tint=tint, warm=warm), alpha))
    return out


def _ramp(alb, params):
    """Grey detail albedos (the distant ground's strata, the flower fields) get their colour from the material's
    const_color ramp: the darkest colour at black, the lightest at white (the shader's gradient map, inferred)."""
    if alb is None:
        return None
    from material_params import srgb
    sat = (alb.max(-1) - alb.min(-1)).mean()
    cols = [srgb(params[k]) for k in ("const_color0", "const_color1", "const_color2", "const_color3", "const_color4")
            if k in params and len(params[k]) >= 3]
    cols = [c for c in cols if not np.allclose(c, 1.0)]
    if sat > 0.08 or len(cols) < 2:
        return alb
    cols.sort(key=lambda c: c.mean())
    lum = alb.mean(-1)
    lum = (lum - lum.min()) / max(lum.max() - lum.min(), 1e-6)
    pos = lum * (len(cols) - 1)
    i = np.clip(pos.astype(int), 0, len(cols) - 2)
    t = (pos - i)[..., None]
    C = np.array(cols)
    return C[i] * (1 - t) + C[i + 1] * t


def instances(course_main: Path, zmax=-20.0):
    root = byml.load(course_main)
    idx = _index()
    for a in root["Actors"]:
        g = a.get("Gyaml", "")
        g = g[4:] if g.startswith("Rich") else g
        t = a.get("Translate", [0, 0, 0])
        if t[2] > zmax or g not in idx or any(s in g for s in SKIP):
            continue
        yield g, np.array(t, float), np.array(a.get("Rotate", [0, 0, 0]), float), np.array(a.get("Scale", [1, 1, 1]), float)


# W1 grassland environment palette (Gyml/Gfx/EnvPaletteParam/AA_Hajimari_Sougen_Hare): the distant-view light is warm
# (DvLight Main colour (1.0, 0.746, 0.418), intensity 3.5) - it turns the blue far ground mint green, as in the game;
# the main fog starts at 180 and ends at 550 units, at most 0.85, in the sky colour (Fog Main / SkyColorRatio 1).
DV_LIGHT = (1.0, 0.746, 0.418)
FOG = (180.0, 550.0, 0.85)


def render(course_main: Path, cam, size, fov_v_deg, haze=(205, 234, 244), haze_dist=None,
           sky=((110, 186, 246), (205, 234, 244)), ss=2, light=DV_LIGHT, exposure=1.2, yc=0.5):
    """cam = (x, y, z) looking down -Z. Returns an RGBA picture of size (W, H)."""
    W, H = size
    Ws, Hs = W * ss, H * ss
    f = (Hs / 2) / np.tan(np.radians(fov_v_deg) / 2)
    cx, cy, cz = cam
    depth = np.full((Hs, Ws), -np.inf)
    nrm = np.zeros((Hs, Ws, 3)); uvb = np.zeros((Hs, Ws, 2)); matb = np.full((Hs, Ws), -1, int)
    mats, mid_of = {}, {}
    inst = sorted(instances(course_main), key=lambda i: i[1][2])
    for model, T, Rr, S in inst:
        R = skeletal.euler(*Rr)
        for si, (p, n, uv, tris, mat, alpha) in enumerate(piece(model)):
            key = (model, si)
            if key not in mid_of:
                mid_of[key] = len(mid_of)
                mats[mid_of[key]] = mat
            mid = mid_of[key]
            wp = (p * S) @ R.T + T
            wn = n @ R.T
            dz = cz - wp[:, 2]
            if (dz <= 1).any():
                continue
            sx = Ws / 2 + (wp[:, 0] - cx) * f / dz
            sy = Hs * yc - (wp[:, 1] - cy) * f / dz          # yc: where the camera's centre lands (off-centre lens)
            if sx.max() < 0 or sx.min() > Ws or sy.max() < 0 or sy.min() > Hs:
                continue
            ah, aw = (alpha.shape if alpha is not None else (1, 1))
            for a_, b_, c_ in tris:
                xs, ys = sx[[a_, b_, c_]], sy[[a_, b_, c_]]
                x0, x1 = max(int(np.floor(xs.min())), 0), min(int(np.ceil(xs.max())), Ws - 1)
                y0, y1 = max(int(np.floor(ys.min())), 0), min(int(np.ceil(ys.max())), Hs - 1)
                if x1 < x0 or y1 < y0:
                    continue
                den = (ys[1] - ys[2]) * (xs[0] - xs[2]) + (xs[2] - xs[1]) * (ys[0] - ys[2])
                if abs(den) < 1e-9:
                    continue
                gx, gy = np.meshgrid(np.arange(x0, x1 + 1) + 0.5, np.arange(y0, y1 + 1) + 0.5)
                w0 = ((ys[1] - ys[2]) * (gx - xs[2]) + (xs[2] - xs[1]) * (gy - ys[2])) / den
                w1 = ((ys[2] - ys[0]) * (gx - xs[2]) + (xs[0] - xs[2]) * (gy - ys[2])) / den
                w2 = 1 - w0 - w1
                ins = (w0 >= -1e-6) & (w1 >= -1e-6) & (w2 >= -1e-6)
                if not ins.any():
                    continue
                zz = w0 * wp[a_, 2] + w1 * wp[b_, 2] + w2 * wp[c_, 2]
                sub = depth[y0:y1 + 1, x0:x1 + 1]
                win = ins & (zz > sub)
                if not win.any():
                    continue
                W3 = np.stack([w0[win], w1[win], w2[win]], 1)
                u = W3 @ uv[[a_, b_, c_]]
                if alpha is not None:                     # alpha-cut cards: keep only the drawn part
                    ax = np.mod(np.floor(u[:, 0] * aw).astype(int), aw)
                    ay = np.mod(np.floor(u[:, 1] * ah).astype(int), ah)
                    keep = alpha[ay, ax] > 0.5
                    if not keep.any():
                        continue
                    yy, xx = np.nonzero(win)
                    yy, xx, W3, u = yy[keep], xx[keep], W3[keep], u[keep]
                else:
                    yy, xx = np.nonzero(win)
                zsel = zz[yy, xx]
                yy = yy + y0
                xx = xx + x0
                depth[yy, xx] = zsel
                nrm[yy, xx] = W3 @ wn[[a_, b_, c_]]
                uvb[yy, xx] = u
                matb[yy, xx] = mid
    g = dict(depth=depth, nrm=nrm, uv=uvb, col=np.ones((Hs, Ws, 4)), mat=matb, ss=ss)
    img = render3d.shade(g, mats, ambient=0.75, diffuse=0.4, rim=0.15, spec=0.05, outline_px=0)
    # sky behind, haze by distance
    t = np.linspace(0, 1, H)[:, None, None] ** 1.2
    skyimg = np.array(sky[0], float) * (1 - t) + np.array(sky[1], float) * t
    out = np.repeat(skyimg, W, 1)
    a = np.asarray(img).astype(float)
    dist = cz - depth
    f0, f1, fmax = FOG if haze_dist is None else (*haze_dist, 0.85)
    fog = np.clip((dist - f0) / (f1 - f0), 0, 1) ** 0.8 * fmax
    fog = np.where(np.isfinite(fog), fog, 0)
    fog = np.asarray(Image.fromarray((fog * 255).astype(np.uint8)).resize((W, H), Image.BOX)).astype(float)[..., None] / 255
    wm = np.isin(matb, [k for k, m in mats.items() if m.get("warm")]).astype(np.uint8) * 255
    wm = np.asarray(Image.fromarray(wm).resize((W, H), Image.BOX)).astype(float)[..., None] / 255
    warm = 1 + wm * (0.7 * (np.array(light) - 1))         # warm distant-view light on the land only
    rgb = a[..., :3] * warm * exposure
    rgb = rgb * (1 - fog) + np.array(haze, float) * fog
    al = a[..., 3:] / 255.0
    out = out * (1 - al) + rgb * al
    return Image.fromarray(np.dstack([out, np.full((H, W), 255.0)]).clip(0, 255).astype(np.uint8), "RGBA")


def panorama(course_main: Path, k: int = 1, cam=(100.0, 13.0, 140.0), fov_v=18.0, size=(1024, 432), fade=96, yc=0.68):
    """The far layer: one wide telephoto view of the course's distant scene (the game's DV pieces, palette light and
    fog), its two ends cross-faded so it tiles. Camera picked to match a W1-1 screenshot (guess, not read)."""
    W, H = size[0] * k, size[1] * k
    im = np.asarray(render(course_main, cam, (W, H), fov_v, yc=yc)).astype(float)
    # big soft clouds in the upper sky (W1-1 has them close to the camera; ours: placed by eye, Wonder's cloud mask)
    cloud_png = HERE / "cache" / "tex" / "CloudHajimariSougenA" / "CloudHajimariSougenAMat_OP.png"
    if cloud_png.exists():
        m = Image.open(cloud_png).getchannel("R")
        m = m.crop(m.getbbox())
        pic = Image.fromarray(im.clip(0, 255).astype(np.uint8), "RGBA")
        for cx, cy, sc in ((40, 30, 0.42), (330, 70, 0.3), (560, 20, 0.36), (800, 60, 0.3)):
            mm = m.resize((int(m.width * sc * k), int(m.height * sc * k)), Image.LANCZOS)
            g = np.linspace(1.0, 0.9, mm.height)[:, None]
            a = np.asarray(mm, float) * 0.95
            rgb = np.dstack([np.full(a.shape, 255.0) * g, np.full(a.shape, 255.0) * g, np.full(a.shape, 255.0) * (0.04 + 0.96 * g)])
            pic.alpha_composite(Image.fromarray(np.dstack([rgb, a]).clip(0, 255).astype(np.uint8), "RGBA"), (cx * k, cy * k))
        im = np.asarray(pic).astype(float)
    f = fade * k
    t = np.linspace(0, 1, f)[None, :, None]
    im[:, :f] = im[:, :f] * t + im[:, W - f:] * (1 - t)
    return Image.fromarray(im[:, : W - f].clip(0, 255).astype(np.uint8), "RGBA")
