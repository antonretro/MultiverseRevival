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
FULL = False                                        # export_bg_mesh --full: everything the course places, as stored (light pieces, cloud
                                                    # streaks, unblurred ground, white clouds: the engine shades them from the relief map)
LIGHT = ("SpotLight", "Hikari", "Komorebi", "FarSuimen", "FarFarFog")         # light pieces: black / white picture, faded by the vertex colour


def _dropped(mat: str) -> bool:
    return "hadow" in mat or "AlphaBlend" in mat or ("Suji" in mat and not FULL)   # translucent overlays / cloud wind streaks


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


def _rest(a, model, sk):
    """How a model stands when nothing happens: the first frame of its own "Down" clip where it has one that moves its parts into place
    (the nine background pipes of 1-1 are all built on one spot), else as built."""
    if "WonderDokan" in model and a.anim is not None and "Down" in a.anim.by_name:
        return sk.world(a.anim.pose("Down", 0, sk))
    return sk.world({})


def _own(table, model, mat, none):
    """A model's own copy of a material (several models in one file can use the same material name with other colours)."""
    return table.get(f"{model}/{mat}") or table.get(mat, none)


@lru_cache(maxsize=None)
def piece(model: str):
    """Bind-pose geometry of one FMDL: list of (pos, nrm, uv, tris, material dict, alpha map)."""
    a = _file_actor(_index()[model])
    out = []
    for m in a.shapes:
        if m["model"] != model:
            continue
        sk = a.skel_of(m)
        p, n = sk.skin(m["attrs"], _rest(a, model, sk), m["palette"] or [m["bone"]], m["skin"])
        mat = m["material"]
        if _dropped(mat):
            continue
        alb = a._albedo(mat)
        alpha = None
        refs = _own(a.refs, model, mat, []) or [nm for nm in sorted(a.tex) if nm.startswith(mat)]
        for nm in refs:
            if "_Alb" in nm and a.tex[nm].shape[-1] == 4 and a.tex[nm][..., 3].min() < 0.5:
                alpha = a.tex[nm][..., 3]
                break
        if alpha is None and "Ground" not in mat:         # the ground's _OP is a dither fade mask, not a cut-out
            op = [nm for nm in refs if "_OP" in nm]
            if op:
                alpha = a.tex[op[0]][..., 0]
        tint = (1, 1, 1)
        prm = _own(a.params, model, mat, {})
        if FULL and "Ground" in mat and "const_color5" in prm:   # its two lit colours; 1 - 4 are the darker sides, which our light makes
            prm = {"const_color0": prm["const_color0"], "const_color1": prm["const_color5"]}   # (GUESS; fits a real shot of 1-1: soft stripes, pale green)
        alb = _ramp(alb, prm)
        if alb is not None and "Ground" in mat and not FULL:          # the strata texture is fine noise: smooth it like the game's
            from PIL import ImageFilter                  # mip-mapped far view
            im = Image.fromarray((alb * 255).clip(0, 255).astype(np.uint8))
            im = im.resize((48, 48), Image.BOX).resize(im.size, Image.BICUBIC).filter(ImageFilter.GaussianBlur(4))
            alb = np.asarray(im).astype(float) / 255.0
        if alb is None:
            c0 = _own(a.params, model, mat, {}).get("const_color0")
            from material_params import srgb
            tint = tuple(srgb(c0)) if c0 is not None and max(c0[:3]) > 0.02 else (1, 1, 1)
        warm = any(k in mat for k in ("Ground", "Yama", "Iwa", "Ki"))   # the warm DV light: land, not flowers / clouds
        cloud = "Cloud" in mat or (FULL and model.startswith("Cloud"))
        nmap = next((a.tex[t] for t in refs if "_Nrm" in t and "02" not in t), None) if cloud else None
        if cloud and alb is None and nmap is not None and not FULL:
            # The real cloud material: self-lit sprite. The _Nrm map is the puff's relief, lit from the upper left and mapped through
            # the const_color ramp (pale lit side -> mid blue -> deep blue shadow side); the _OP red channel is the soft alpha.
            from material_params import srgb
            pr = _own(a.params, model, mat, {})
            cols = [srgb(pr[k]) for k in ("const_color0", "const_color1", "const_color2") if k in pr and len(pr[k]) >= 3]
            if len(cols) == 3:
                tn = nmap[..., :3] * 2.0 - 1.0
                sh = np.clip(0.55 + 0.75 * tn[..., 1] - 0.35 * tn[..., 0], 0.0, 1.0)
                sh = sh[..., None]
                lo = cols[2] * (1 - sh / 0.5) + cols[1] * (sh / 0.5)
                hi = cols[1] * (1 - (sh - 0.5) / 0.5) + cols[0] * ((sh - 0.5) / 0.5)
                alb = np.where(sh < 0.5, lo, hi)
                nmap = None
        out.append((p, n, m["attrs"]["_u0"][:, :2], m["tris"],
                    dict(alb=alb, tint=(1, 1, 1) if cloud else tint, warm=warm, cloud=cloud, nmap=nmap,
                         clump="Hana" in mat), alpha))
    return out


@lru_cache(maxsize=None)
def piece_gpu(model: str):
    """Per shape of piece() (same filter, same order): what the GPU shader needs on top: tangents (x, y, z, handedness), the
    material's normal map and emission map, const_color0, emission intensity, alpha-test reference."""
    a = _file_actor(_index()[model])
    out = []
    for m in a.shapes:
        if m["model"] != model:
            continue
        mat = m["material"]
        if _dropped(mat):
            continue
        sk = a.skel_of(m)
        at = m["attrs"]
        n = len(at["_p0"])
        if "_t0" in at:
            at2 = dict(at)
            at2["_n0"] = at["_t0"][:, :3]
            _, t = sk.skin(at2, _rest(a, model, sk), m["palette"] or [m["bone"]], m["skin"])
            w = at["_t0"][:, 3] if at["_t0"].shape[1] > 3 else np.ones(n)
            w = np.where(w < 0, -1.0, 1.0)
        else:
            t, w = np.tile([1.0, 0.0, 0.0], (n, 1)), np.ones(n)
        refs = _own(a.refs, model, mat, []) or [nm for nm in sorted(a.tex) if nm.startswith(mat)]
        nmap = next((a.tex[x][..., :3] for x in refs if "_Nrm" in x and "02" not in x), None)
        emi = next((a.tex[x][..., :3] for x in refs if "_Emi" in x), None)
        if FULL and "WonderDokan" in model:               # the pipes' eyes only light up in a Wonder effect (none in real shots of 1-1)
            emi = None
        pr = _own(a.params, model, mat, {})
        # what the material switches on (CONFIRMED switches; 11 / 12 / 14 = red / green / alpha of its combined map, 500 = off, 600+ = its colour)
        op = _own(_options(_index()[model]), model, mat, {})
        cf = lambda k, d: float(pr.get(k, (d,))[0])
        mix = next((a.tex[x] for x in refs if "__mix0" in x), None) if op.get("enable_specular") or op.get("enable_ibl_specular") else None
        if mix is not None:
            one = np.ones(mix.shape[:2])
            shade = str(op.get("material_select_occlusion")) != "502" and mix.shape[-1] > 3      # 502: no shade map (its channel is empty: black)
            mix = np.dstack([mix[..., 0], mix[..., 1], mix[..., 3] if shade else one])
        self_lit = cf("const_float0", 1.0) if FULL and str(op.get("material_diffuse_color")) == "500" and str(op.get("material_emission_color")) == "600" \
            and cf("const_float0", 0.0) > 0 else 0.0
        if FULL and model.startswith("Cloud"):            # how glassy: how far the material bends what is behind it (0.24 the glass cloud, 0.02 the white ones)
            self_lit = float(np.clip(np.hypot(*pr.get("indirect_scale", (0.0, 0.0))[:2]) / 0.24, 0, 1)) if op.get("is_use_dst_tex") else 0.0
        lamp_off = str(op.get("enable_diffuse")) == "0" and str(op.get("material_diffuse_color")) == "600"   # Castle's "NoMainLight" gate
        out.append(dict(lamp_off=lamp_off, mix=mix, self_lit=self_lit, wind=cf("vtx_anm_wind_intensity", 0.0) if op.get("is_vtx_anm_wind") else 0.0,
                        cloud_a=cf("const_float1", 1.0) if model.startswith("Cloud") else 1.0, tan=np.c_[t, w], nmap=nmap, emi=emi, cc0=list(pr.get("const_color0", (1, 1, 1, 1)))[:3],
                        emi_k=float(pr.get("material_emission_intensity", (1.0,))[0]),
                        alpha_ref=float(pr.get("gsys_alpha_test_ref_value", (0.5,))[0]),
                        material=mat,   # for the bring-your-own shader export: the raw extra vertex streams (None when absent)
                        u1=at.get("_u1"), u2=at.get("_u2"), c0=at.get("_c0")))
    return out


@lru_cache(maxsize=None)
def _options(f: str) -> dict:
    """{material: its switches} of one model file."""
    import bntx
    import material_params
    return {m: v["options"] for m, v in material_params.shader_options(bntx.load(HERE / "cache" / "raw" / "Model" / f)).items()}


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


def _bleed(rgb: np.ndarray, alpha: np.ndarray, steps: int = 3) -> np.ndarray:
    """Colour of each not-fully-covered pixel <- mean of its fully covered neighbours (grown a few px)."""
    rgb = rgb.copy()
    solid = alpha >= 0.98
    for _ in range(steps):
        acc = np.zeros_like(rgb)
        cnt = np.zeros(alpha.shape)
        for dy in (-1, 0, 1):
            for dx in (-1, 0, 1):
                if dy == dx == 0:
                    continue
                s_ = np.roll(np.roll(solid, dy, 0), dx, 1)
                acc += np.roll(np.roll(rgb, dy, 0), dx, 1) * s_[..., None]
                cnt += s_
        grow = (~solid) & (cnt > 0)
        rgb[grow] = acc[grow] / cnt[grow][:, None]
        solid = solid | grow
    return rgb


# The castle's gate is two models at one spot: Mario walks in between the back half (z -35) and the front half (z 55). Drawn as one whole
# gate behind the level; the back half alone ends in a straight cut.
FRONT_HALF = {"DVCommonTorideMiddleMonAATemae": -35.0}


def instances(course_main: Path, zmax=-20.0, zmin=-1e9):
    root = byml.load(course_main)
    idx = _index()
    for a in root["Actors"]:
        g = a.get("Gyaml", "")
        g = g[4:] if g.startswith("Rich") else g
        t = a.get("Translate", [0, 0, 0])
        if g in FRONT_HALF:                               # its other half's place, a hair nearer
            t = [t[0], t[1], FRONT_HALF[g] + 0.05]
        if t[2] > zmax or t[2] <= zmin or g not in idx or any(s in g for s in (("EDV", "FarYamaMe") if FULL else SKIP)):
            continue
        sc = np.array(a.get("Scale", [1, 1, 1]), float)
        if g.startswith("DVCommonEnkei") and not FULL:                  # the far kingdom / mountains: x2 so they read at our camera
            sc = sc * 2.0                                  # (ours: the game's DV camera shows them bigger)
        yield g, np.array(t, float), np.array(a.get("Rotate", [0, 0, 0]), float), sc


# W1 grassland environment palette (Gyml/Gfx/EnvPaletteParam/AA_Hajimari_Sougen_Hare): the distant-view light is warm
# (DvLight Main colour (1.0, 0.746, 0.418), intensity 3.5) - it turns the blue far ground mint green, as in the game;
# the main fog starts at 180 and ends at 550 units, at most 0.85, in the sky colour (Fog Main / SkyColorRatio 1).
DV_LIGHT = (1.0, 0.746, 0.418)


def _dir(lat, lon):
    la, lo = np.radians(lat), np.radians(lon)
    return (np.cos(la) * np.cos(lo), np.sin(la), np.cos(la) * np.sin(lo))   # lon 90 = toward the camera (fitted)


# W1's distant-view lights, from AA_Hajimari_Sougen_Hare (DvLight / Rim / Shadow), as baked lighting (Anthony
# 2026-12-01: "very lifeless ... not shaded how it's supposed to"). Exposure ours (fitted by eye).
DV_ENV = dict(
    # Shape light on top of the tuned colour pipeline (ramps, warm land tint, saturation): the palette's sun and fill
    # directions with their colours normalised (hue shift on lit faces only), a soft hemisphere, the models' AO.
    # Used raw, the palette's Hemi (magenta / teal) and intensities turned the scene purple or washed it out.
    relative=True,
    hemi=((1.0, 1.0, 1.0), (0.62, 0.68, 0.80), 0.36),      # stronger pass (Anthony: "yes, stronger")
    lights=[(_dir(56.25, 78.75), (1.0, 0.746, 0.418), 0.74, True),      # Main (the sun)
            (_dir(20.0, 63.28), (1.0, 0.578, 0.341), 0.08, False),       # SubDiff0
            (_dir(12.6, -109.69), (0.469, 0.719, 1.0), 0.05, False),     # SubDiff1 (cool, from behind)
            (_dir(28.13, 135.0), (1.0, 0.937, 0.55), 0.14, False)],      # SubDiff2
    rim=((1.0, 0.844, 0.594), 0.5, 5.0),                                 # Rim Color / IntensityDV / Power
    exposure=1.0, ao_col=(0.0, 0.048, 0.133))                            # Shadow AOColor
FOG = (180.0, 550.0, 0.85)


SKY = ((48, 136, 236), (170, 218, 248))       # W1-1 screenshot: deep blue top, pale horizon (measured, deepened)
FOG = (250.0, 420.0, 0.55)                      # palette: 180..550 / 0.85; the relay asked for haze on the far layer only


def render(course_main: Path, cam, size, fov_v_deg, haze=(190, 228, 248), haze_dist=None,
           sky=SKY, ss=2, light=DV_LIGHT, exposure=1.15, yc=0.5, extra=(), saturation=1.4, zband=None, focal=None,
           transparent=False, zref=None, env=None, mag=1.0):
    """zband = (zmin, zmax): only that depth slice (one parallax layer); focal: px per unit at distance 1 (overrides
    the FOV); transparent: no sky behind, alpha = coverage (for layers drawn over each other)."""
    """cam = (x, y, z) looking down -Z. Returns an RGBA picture of size (W, H)."""
    W, H = size
    Ws, Hs = W * ss, H * ss
    f = focal * ss if focal else (Hs / 2) / np.tan(np.radians(fov_v_deg) / 2)
    cx, cy, cz = cam
    depth = np.full((Hs, Ws), -np.inf)
    nrm = np.zeros((Hs, Ws, 3)); uvb = np.zeros((Hs, Ws, 2)); matb = np.full((Hs, Ws), -1, int)
    hgt = np.ones((Hs, Ws))                                # height in its own piece, 0 = bottom .. 1 = top
    mats, mid_of = {}, {}
    zmin, zmax = zband if zband else (-1e9, -20.0)
    inst = sorted(list(instances(course_main, zmax, zmin)) + [e for e in extra if zmin < e[1][2] <= zmax],
                  key=lambda i: i[1][2])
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
            hv = (wp[:, 1] - wp[:, 1].min()) / max(float(np.ptp(wp[:, 1])), 1e-6)
            dz = cz - wp[:, 2]
            if (dz <= 1).any():
                continue
            # zref (depth layers): every piece seen from straight in front (camera over its anchor), then put where
            # the band's scroll puts it. One camera for the whole course saw far-off pieces from the side: skewed
            # shapes, the flowers slid off the topiary (Anthony 2026-12-01).
            shift = 0.0
            if zref is not None:
                dxw = T[0] - cx
                wp = wp.copy()
                wp[:, 0] -= dxw
                shift = dxw * f / (cz - zref)
            fs = f * (mag(model) if callable(mag) else mag)  # mag: size only (Wonder's DV camera shows far things big)
            sx = Ws / 2 + (wp[:, 0] - cx) * fs / dz + shift
            sy = Hs * yc - (wp[:, 1] - cy) * fs / dz         # yc: where the camera's centre lands (off-centre lens)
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
                hgt[yy, xx] = W3 @ hv[[a_, b_, c_]]
    g = dict(depth=depth, nrm=nrm, uv=uvb, col=np.ones((Hs, Ws, 4)), mat=matb, ss=ss)
    lit = env is not None
    img = render3d.shade(g, mats, ambient=0.75, diffuse=0.4, rim=0.15, spec=0.05, outline_px=0, env=env)
    # sky behind, haze by distance
    t = np.linspace(0, 1, H)[:, None, None] ** 1.2
    skyimg = np.array(sky[0], float) * (1 - t) + np.array(sky[1], float) * t
    out = np.repeat(skyimg, W, 1)
    a = np.asarray(img).astype(float)
    dist = cz - depth
    f0, f1, fmax = FOG if haze_dist is None else (*haze_dist, 0.4)
    fog = np.clip((dist - f0) / (f1 - f0), 0, 1) ** 1.2 * fmax
    fog = np.where(np.isfinite(fog), fog, 0)
    fog = np.asarray(Image.fromarray((fog * 255).astype(np.uint8)).resize((W, H), Image.BOX)).astype(float)[..., None] / 255

    def mask(flag):
        m = np.isin(matb, [k for k, mm in mats.items() if mm.get(flag)]).astype(np.uint8) * 255
        return np.asarray(Image.fromarray(m).resize((W, H), Image.BOX)).astype(float)[..., None] / 255
    wm, cm = mask("warm"), mask("cloud")
    if lit:                                                # flower clumps: shaded base, sunlit top (cards face us,
        cl = np.isin(matb, [k for k, mm in mats.items() if mm.get("clump")])   # so the sun alone can't shape them)
        f = np.where(cl, 0.66 + 0.34 * np.clip(hgt, 0, 1) ** 0.7, 1.0)
        f = np.asarray(Image.fromarray((f * 200).astype(np.uint8)).resize((W, H), Image.BOX)).astype(float) / 200
        a = a.copy()
        a[..., :3] = a[..., :3] * f[..., None]
    warm = 1 + wm * (0.9 * (np.array(light) - 1))         # warm distant-view light on the land only
    rgb = a[..., :3] * warm * exposure
    grey = rgb.mean(-1, keepdims=True)                     # vivid, like the game's tone mapping (W1-1 screenshots)
    rgb = grey + (rgb - grey) * (1 + (saturation - 1) * (1 - cm))
    # clouds: soft white tops, blue-grey undersides, from each cloud's own normal map (CloudLight: lit from above)
    lit = np.zeros((Hs, Ws))
    for k, mm in mats.items():
        if not mm.get("cloud") or mm.get("nmap") is None:
            continue
        sel = matb == k
        if not sel.any():
            continue
        nt = mm["nmap"]
        h_, w_ = nt.shape[:2]
        u = uvb[sel]
        tx = np.mod((u[:, 0] * w_).astype(int), w_)
        ty = np.mod((u[:, 1] * h_).astype(int), h_)
        lit[sel] = nt[ty, tx, 1]                          # the normal map's green: facing up
    lit = np.asarray(Image.fromarray((lit * 255).astype(np.uint8)).resize((W, H), Image.BOX).filter(
        __import__("PIL.ImageFilter", fromlist=["x"]).GaussianBlur(2 * ss))).astype(float)[..., None] / 255
    top, under = np.array((255, 255, 255), float), np.array((176, 196, 228), float)
    cloud_rgb = under + (top - under) * np.clip(lit * 1.3 - 0.1, 0, 1)
    rgb = rgb * (1 - cm) + cloud_rgb * cm
    rgb = rgb * (1 - fog) + np.array(haze, float) * fog
    al = a[..., 3:] / 255.0
    if transparent:
        # Edge pixels (part covered) carry colour averaged with the empty samples, a pale 1-px outline that showed as
        # rings around the hills / castle in game: give them the colour of their solid neighbours.
        rgb = _bleed(rgb, al[..., 0])
        return Image.fromarray(np.dstack([rgb, al[..., 0] * 255]).clip(0, 255).astype(np.uint8), "RGBA")
    out = out * (1 - al) + rgb * al
    return Image.fromarray(np.dstack([out, np.full((H, W), 255.0)]).clip(0, 255).astype(np.uint8), "RGBA")


def panorama(course_main: Path, k: int = 1, cam=(100.0, 8.0, 30.0), fov_v=26.0, size=(1024, 432), fade=96, yc=0.58):
    """The far layer: one wide view of the course's distant scene (the game's DV pieces placed by the course map, its
    palette light, the clouds' own shading), its two ends cross-faded so it tiles. Camera fitted by eye so the hills,
    flower field and castle come out about as big as in W1-1 screenshots (guess, not read from the course camera).
    Big near clouds: Wonder's cloud model, placed by us high in the sky."""
    W, H = size[0] * k, size[1] * k
    extra = [("CloudHajimariSougenA", np.array([x, y, z], float), np.zeros(3), np.array([s_, s_, s_], float))
             for x, y, z, s_ in ((60.0, 34.0, -170.0, 1.6), (150.0, 40.0, -200.0, 1.9), (105.0, 52.0, -300.0, 2.4))]
    im = np.asarray(render(course_main, cam, (W, H), fov_v, yc=yc, extra=extra)).astype(float)
    # Pits show the layer's bottom: below the lowest drawn land in each column, carry the land on down (darkening a
    # little), so a gap shows meadow, not a pale sky strip (2026-12-01 relay: "pits show stripes").
    t_sky = np.linspace(0, 1, H)[:, None] ** 1.2
    skyimg = np.array(SKY[0], float) * (1 - t_sky) + np.array(SKY[1], float) * t_sky
    diff = np.abs(im[..., :3] - skyimg[:, None, :] if skyimg.ndim == 2 else im[..., :3] - skyimg).sum(-1) > 24
    rows = np.arange(H)[:, None]
    lowest = np.where(diff.any(0), (rows * diff).max(0), H)
    band = 6 * k
    refs = np.array([im[max(0, int(lowest[x]) - band):int(lowest[x]) + 1, x, :3].mean(0) if lowest[x] < H - 1
                     else im[-1, x, :3] for x in range(W)])
    kern = np.ones(14 * k + 1) / (14 * k + 1)                      # smooth along x: no vertical streaks in the fill
    refs = np.stack([np.convolve(np.pad(refs[:, c], (7 * k, 7 * k), mode="edge"), kern, "valid")[:W] for c in range(3)], 1)
    for x in range(W):
        y0 = int(lowest[x])
        if y0 >= H - 1:
            continue
        ref = refs[x]
        im[y0 + 1:, x, :3] = ref * np.linspace(1.0, 0.82, H - (y0 + 1))[:, None]
    f = fade * k
    t = np.linspace(0, 1, f)[None, :, None]
    im[:, :f] = im[:, :f] * t + im[:, W - f:] * (1 - t)
    return Image.fromarray(im[:, : W - f].clip(0, 255).astype(np.uint8), "RGBA")


# ---------------------------------------------------------------------------------------------- depth layers
# Anthony (2026-12-01): one flat picture skews the 3D room ("the skewing scale of each part needs to be correct").
# The room is cut into depth bands, one parallax layer each, all through ONE camera: the play plane is 16 px per
# Wonder unit (one tile), so the camera's focal length is 16 * D px (D = its distance to the play plane) and a band at
# depth z shows at 16 * D / (D - z) px per unit and must scroll at D / (D - z) of the level: its ScrollRatio. The
# picture is a plain pinhole projection (planar, so no distortion along x), wide enough to cover the course.
CAM_D = 110.0                    # camera distance to the play plane (units; telephoto like Wonder, fitted by eye, guess)
CAM_Y = 7.0                      # camera height (units)
X_RANGE = (-24.0, 460.0)         # W1-1's x span
# Size boost per band (Anthony: far things "should be bigger, but still far"; the W1-1 frame shows the castle about
# half the screen tall): sizes only, the scroll ratio stays the band's depth. Fitted to that frame.
MAG = {"WonderFar": 2.0, "WonderMid": 1.4, "WonderNear": 1.0}
FLOWER_MAG = 0.75                # flower clumps: a fine carpet of small flowers in the W1-1 frame (Anthony: smaller)
BANDS = (  # name, z range (back, front], reference depth for the scroll ratio
    ("WonderFar", (-1e9, -230.0), -300.0),
    ("WonderMid", (-230.0, -110.0), -160.0),
    ("WonderNear", (-110.0, -20.0), -60.0),
)
CLOUDS = [("CloudHajimariSougenA", np.array([x, y, z], float), np.zeros(3), np.array([s_, s_, s_], float))
          for x, y, z, s_ in ((40.0, 40.0, -260.0, 2.0), (190.0, 46.0, -280.0, 2.4), (330.0, 42.0, -270.0, 2.2))]


def ratio(z_ref: float) -> float:
    return CAM_D / (CAM_D - z_ref)


# yc 0.667 -> 0.718 (+22 px at 1x): measured against a real W1-1 frame, the horizon sat ~0.34 screen heights above
# the ground (Wonder: ~0.24) and a green strip showed between the meadow and the ground (Anthony: "everything should
# be lowered quite a bit"). A planar pinhole picture: a pure shift, the same for every band.
def layer(course_main: Path, name: str, k: int = 1, H: int = 432, yc: float = 0.718):
    """One depth band as a transparent picture: (image, scroll ratio)."""
    for n, zb, zr in BANDS:
        if n == name:
            break
    else:
        raise KeyError(name)
    r = ratio(zr)
    x0, x1 = X_RANGE
    W = int((x1 - x0) * 16 * r * k)
    cx = (x0 + x1) / 2                                   # the camera in the middle: a planar picture, so x is linear
    extra = CLOUDS if name == "WonderFar" else ()
    im = render(course_main, (cx, CAM_Y, CAM_D), (W, H * k), 0, yc=yc, focal=16 * CAM_D * k, zband=zb,
                extra=extra, transparent=True, zref=zr, env=DV_ENV, mag=lambda m, b=MAG.get(name, 1.0): b * (FLOWER_MAG if "Hana" in m else 1.0))
    return post(im, name, k), r


# Baked "shader" touches (Anthony 2026-12-01: "if we can do all of that"); live shaders are a post-1.0 PC option.
DEPTH_BLUR = {"WonderFar": 0.8, "WonderMid": 0.4, "WonderNear": 0.0}   # px at 1x: Wonder softens its far view
BLOOM = (0.80, 5.0, 0.25)        # threshold (luma 0..1), radius (px at 1x), strength: soft glow from bright parts


def post(im: Image.Image, name: str, k: int) -> Image.Image:
    """Depth blur (premultiplied, so no dark fringes) and bloom for one background band."""
    from PIL import ImageFilter
    r = DEPTH_BLUR.get(name, 0.0) * k
    if r > 0:
        im = im.convert("RGBa").filter(ImageFilter.GaussianBlur(r)).convert("RGBA")
    thr, rad, amount = BLOOM
    a = np.asarray(im).astype(float) / 255.0
    lum = a[..., :3].mean(-1) * a[..., 3]
    bright = np.clip((lum - thr) / (1 - thr), 0, 1)[..., None] * a[..., :3]
    glow = Image.fromarray((np.dstack([bright, np.clip(bright.max(-1, keepdims=True) * 1.5, 0, 1)]) * 255).astype(np.uint8), "RGBA")
    glow = np.asarray(glow.convert("RGBa").filter(ImageFilter.GaussianBlur(rad * k)).convert("RGBA")).astype(float) / 255.0
    rgb = 1 - (1 - a[..., :3]) * (1 - glow[..., :3] * amount)          # screen blend
    alpha = a[..., 3]                                                  # glow stays inside the shapes: no halo arcs
    return Image.fromarray((np.dstack([rgb, alpha]) * 255).clip(0, 255).astype(np.uint8), "RGBA")


def sky(k: int = 1, H: int = 432, W: int = 256):
    """The sky layer behind everything: the measured W1-1 gradient (tiles across)."""
    t = np.linspace(0, 1, H * k)[:, None, None] ** 1.2
    g = np.array(SKY[0], float) * (1 - t) + np.array(SKY[1], float) * t
    return Image.fromarray(np.dstack([np.repeat(g, W * k, 1), np.full((H * k, W * k), 255.0)]).clip(0, 255).astype(np.uint8), "RGBA")
