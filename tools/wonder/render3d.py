#!/usr/bin/env python3
"""A tiny software renderer for Wonder's BFRES meshes: orthographic front view (camera looking down -Z, Y up),
supersampled, deferred shading with a Wonder-like light rig (soft top-left key, sky ambient, rim, specular) and the
material's own albedo / normal / occlusion textures. Used to bake the Wonder style's pipes and blocks to tiles.
"""
from __future__ import annotations

import numpy as np
from PIL import Image

KEY = np.array([-0.35, 0.75, 0.55])
KEY = KEY / np.linalg.norm(KEY)


def _sample(tex: np.ndarray, uv: np.ndarray) -> np.ndarray:
    """Bilinear-free nearest sample with wrap; tex HxWxC float, uv Nx2."""
    h, w = tex.shape[:2]
    x = np.mod(np.floor(uv[:, 0] * w).astype(int), w)
    y = np.mod(np.floor(uv[:, 1] * h).astype(int), h)
    return tex[y, x]


def rasterize(parts, box, px_per_unit: float, ss: int = 4, alphas=None):
    """parts: list of (positions Nx3, normals Nx3, uv Nx2, colour Nx4, tris Mx3, material id).
    box = (x0, y0, x1, y1) world units. Returns G-buffer dict at supersampled size.
    alphas: material id -> see-through map (HxW) of a leaf card: only its covered part is drawn."""
    x0, y0, x1, y1 = box
    s = px_per_unit * ss
    W, H = int(round((x1 - x0) * s)), int(round((y1 - y0) * s))
    depth = np.full((H, W), -np.inf)
    nrm = np.zeros((H, W, 3))
    uv = np.zeros((H, W, 2))
    col = np.ones((H, W, 4))
    mat = np.full((H, W), -1, int)
    for pos, n, t, c, tris, mid in parts:
        sx = (pos[:, 0] - x0) * s
        sy = (y1 - pos[:, 1]) * s
        z = pos[:, 2]
        for a, b, cc in tris:
            xs, ys = sx[[a, b, cc]], sy[[a, b, cc]]
            bx0, bx1 = max(int(np.floor(xs.min())), 0), min(int(np.ceil(xs.max())), W - 1)
            by0, by1 = max(int(np.floor(ys.min())), 0), min(int(np.ceil(ys.max())), H - 1)
            if bx1 < bx0 or by1 < by0:
                continue
            den = (ys[1] - ys[2]) * (xs[0] - xs[2]) + (xs[2] - xs[1]) * (ys[0] - ys[2])
            if abs(den) < 1e-12:
                continue
            gx, gy = np.meshgrid(np.arange(bx0, bx1 + 1) + 0.5, np.arange(by0, by1 + 1) + 0.5)
            w0 = ((ys[1] - ys[2]) * (gx - xs[2]) + (xs[2] - xs[1]) * (gy - ys[2])) / den
            w1 = ((ys[2] - ys[0]) * (gx - xs[2]) + (xs[0] - xs[2]) * (gy - ys[2])) / den
            w2 = 1 - w0 - w1
            inside = (w0 >= -1e-6) & (w1 >= -1e-6) & (w2 >= -1e-6)
            if not inside.any():
                continue
            zz = w0 * z[a] + w1 * z[b] + w2 * z[cc]
            sub = depth[by0:by1 + 1, bx0:bx1 + 1]
            win = inside & (zz > sub)
            if not win.any():
                continue
            W3 = np.stack([w0[win], w1[win], w2[win]], 1)
            ys_, xs_ = np.nonzero(win)
            al = alphas.get(mid) if alphas else None
            if al is not None:
                keep = _sample(al, W3 @ t[[a, b, cc]]) > 0.5
                W3, ys_, xs_ = W3[keep], ys_[keep], xs_[keep]
            sub[ys_, xs_] = zz[ys_, xs_]
            ys_ += by0
            xs_ += bx0
            nrm[ys_, xs_] = W3 @ n[[a, b, cc]]
            uv[ys_, xs_] = W3 @ t[[a, b, cc]]
            col[ys_, xs_] = W3 @ c[[a, b, cc]]
            mat[ys_, xs_] = mid
    return dict(depth=depth, nrm=nrm, uv=uv, col=col, mat=mat, ss=ss)


def env_light(env, n, alb, occ=1.0, vc=1.0):
    """Albedo lit by a game palette light set (Wonder EnvPaletteParam): hemisphere sky/ground + directional lights
    (colour * intensity * max(n.l, 0), the key one with soft toon steps) + rim, then exposure and a filmic curve
    (linear with a soft shoulder). env = dict(hemi=(sky, ground, I), lights=[(dir, colour, I, toon)], rim=(colour, I, power), exposure,
    ao_col). Status: the palette's numbers are the game's; the light model around them is ours (no engine shaders)."""
    sky, gnd, hi = env["hemi"]
    t = (0.5 + 0.5 * n[:, 1])[:, None]
    L = (np.array(gnd) * (1 - t) + np.array(sky) * t) * hi
    for d, col, inten, toon in env["lights"]:
        ndl = np.clip(n @ np.array(d), 0, 1)
        if toon:
            q = ndl * 3
            ndl = (np.floor(q) + np.clip((q - np.floor(q) - 0.5) * 5 + 0.5, 0, 1)) / 3   # crisper steps
        c = np.array(col)
        if env.get("relative"):
            c = 1 + env.get("hue", 0.35) * (c / max(c.mean(), 1e-6) - 1)   # a part of the light's hue, not its brightness
        L = L + c * inten * ndl[:, None]
    ao = (occ if np.ndim(occ) == 0 else occ[:, None]) * (vc if np.ndim(vc) == 0 else (0.2 + 0.8 * vc))
    if np.ndim(ao) == 1:
        ao = ao[:, None]
    rc, ri, rp = env["rim"]
    rim = (1 - np.clip(n[:, 2], 0, 1)) ** rp * ri
    x = alb * L * ao * env["exposure"] + np.array(rc) * rim[:, None] * 0.6
    k = 0.78 if env.get("relative") else 0.8               # linear, then a soft shoulder (bright flowers keep hue)
    rgb = np.where(x < k, x, k + (1 - k) * (1 - np.exp(-(x - k) / (1 - k))))
    aoc = np.array(env.get("ao_col", (0, 0, 0)))
    return rgb + (aoc - rgb) * (1 - np.clip(ao, 0, 1)) * 0.25         # creases lean to the palette's AO colour


def shade(g, materials, ambient=0.62, diffuse=0.55, rim=0.35, spec=0.3, shininess=28.0, bands=3,
          outline=(0.12, 0.10, 0.10), outline_px=1, env=None, key=None, tone=(1, 1, 1)) -> Image.Image:
    """materials[mid] = dict(alb=HxWx3 float 0..1 or None, tint=(r,g,b) 0..1, nrm=HxWx3 tangent normal map or None,
    occ=HxW or None, uv_scale=(su, sv))."""
    H, W = g["mat"].shape
    out = np.zeros((H, W, 4))
    for mid, m in materials.items():
        sel = g["mat"] == mid
        if not sel.any():
            continue
        uv = g["uv"][sel] * np.array(m.get("uv_scale", (1.0, 1.0)))
        n = g["nrm"][sel]
        n = n / np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-6)
        if m.get("nrm") is not None:                        # tangent space ~ world X / Y on front faces
            tn = _sample(m["nrm"], uv) * 2 - 1
            tz = np.sqrt(np.clip(1 - tn[:, 0] ** 2 - tn[:, 1] ** 2, 0, 1))
            front = n[:, 2] > 0.7
            pn = np.stack([tn[:, 0], tn[:, 1], tz], 1)            # green = up
            n = np.where(front[:, None], pn, n)
            n = n / np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-6)
        alb = _sample(m["alb"], uv)[:, :3] if m.get("alb") is not None else np.ones((len(uv), 3))
        alb = alb * np.array(m.get("tint", (1, 1, 1)))
        occ = _sample(m["occ"], uv) if m.get("occ") is not None else 1.0
        vc = g["col"][sel][:, :1] if m.get("vcol_ao") else 1.0
        K = KEY if key is None else np.array(key) / np.linalg.norm(key)
        ndl = n @ K
        d = np.clip((ndl + 0.35) / 1.35, 0, 1)             # wrapped diffuse: soft, never black
        if bands:                                          # Wonder's toon-ish look: soft steps, not a smooth ramp
            q = d * bands
            d = (np.floor(q) + np.clip((q - np.floor(q) - 0.5) * 4 + 0.5, 0, 1)) / bands
        sky = 0.5 + 0.5 * n[:, 1]                          # hemisphere ambient: lighter from above
        r = (1 - np.clip(n[:, 2], 0, 1)) ** 3 * rim
        h = K + np.array([0, 0, 1.0])
        h = h / np.linalg.norm(h)
        sp = np.clip(n @ h, 0, 1) ** shininess * spec
        if env is not None:                                # a game palette's lights (scene3d.env_lights)
            rgb = env_light(env, n, alb, occ, vc)
        else:
            light = (ambient * (0.75 + 0.25 * sky) + diffuse * d) * (occ if np.ndim(occ) == 0 else occ[:, None].squeeze())
            if np.ndim(light) == 1:
                light = light[:, None]
            rgb = alb * np.array(tone) * light * (vc if np.ndim(vc) == 0 else (0.55 + 0.45 * vc)) + r[:, None] * 0.9 + sp[:, None]
        if m.get("emi") is not None:                       # the material's emissive map (glow)
            rgb = rgb + _sample(m["emi"], uv)[:, :3] * m.get("emi_k", 0.35)
        out[sel, :3] = rgb
        out[sel, 3] = 1
    ss = g["ss"]
    if outline_px:                                         # thin dark outline on the silhouette (Wonder's objects)
        a = out[..., 3] > 0
        w = outline_px * ss
        grow = a.copy()
        for dy in range(-w, w + 1):
            for dx in range(-w, w + 1):
                if dx * dx + dy * dy <= w * w:
                    grow |= np.roll(np.roll(a, dy, 0), dx, 1)
        edge = a & ~np.all([np.roll(np.roll(a, dy, 0), dx, 1) for dy in (-w, 0, w) for dx in (-w, 0, w)], 0)
        out[edge, :3] = out[edge, :3] * 0.45 + np.array(outline) * 0.55
    img = Image.fromarray((out.clip(0, 1) * 255).astype(np.uint8), "RGBA")
    return img.resize((W // ss, H // ss), Image.BOX)
