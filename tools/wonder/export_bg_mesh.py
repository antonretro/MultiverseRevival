#!/usr/bin/env python3
"""Export a Wonder world's real 3D background (the course map's DV* / Cloud* / Sky* models, placed where the course puts
them) as ONE extra file the Multiverse Revival engine draws live (game/render/Backdrop3D.*): <Data/Wonder>/Backdrop3D/<Theme>.mvb3.

Backward compatibility (Anthony's rule): this file is an EXTRA. The theme's original-format files (FarBackground<Theme>.png,
ThemeSettings.json, ...) are never touched; the original Mario Multiverse ignores Backdrop3D/ and still loads the theme.

    python -I tools/wonder/export_bg_mesh.py <Theme> [--out <Data/Wonder dir>]     # one theme per process (RAM < 1 GB)
    python -I tools/wonder/export_bg_mesh.py --all [--out ...]

File layout (little endian), version 2:
  "MVB3" u32 version
  f32 params[48]   (see PARAMS below)
  f32 env[64]      (the palette as is, for the GPU shader: ENV below)
  u32 ntex ; per texture: u32 w, u32 h, u32 kind (0 albedo, 1 normal map, 2 emission), u32 pngBytes, png bytes
  u32 nmesh ; per mesh (one material of one model): i32 texAlbedo, i32 texNormal, i32 texEmission, u32 flags (1 blend, 2 additive, 4 cloud/soft, 8 double sided, 256 light: vertex colour = its fade),
        f32 uvScrollX, f32 uvScrollY (per second), f32 mp[8] (const_color0 rgb, emissionK, alphaRef, self-lit gain, wind, 1 + texture of roughness / metal / shade), u32 nverts, u32 ntris,
        verts[n] (52 B): f32 x y z, f32 nx ny nz, f32 tx ty tz tw, f32 u v, u8 r g b a (baked light, CPU path),
        tris[ntris]: u32 a b c
  u32 nmodel ; per model: u32 npieces, u32 mesh index each
  u32 ninst  ; per instance: u32 model, f32 M[9] (row major, rotation * scale), f32 T[3], f32 layerBias
Status labels: positions / UVs / textures / placements / palette colours = CONFIRMED (read from the dump); light model and
camera distance / FOV = GUESS (the game's camera FOV is not in the course data; see notes b55_wonder3d_notes.md).
"""
from __future__ import annotations

import io
import os
import struct
import sys
from pathlib import Path

import numpy as np

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import actors  # noqa: E402
import byml  # noqa: E402
import make_wonder_backgrounds as MB  # noqa: E402
import render3d  # noqa: E402
import scene3d  # noqa: E402
import skeletal  # noqa: E402

RAW = HERE / "cache" / "raw"
MAX_TEX = 256
NEAR_Z_MAX = 60.0            # DV pieces in front of the play plane (drawn behind the tiles in Revival)
LOD_K = {1: 6, 2: 20}         # far instances keep 1/3 or 1/8 of a heavy mesh
DRIFT_UNITS_PER_S = -0.025 * 60.0   # DVBasePosLocator TimeScrollRateX -0.025 (per frame, GUESS: per 1/60 s), applied to clouds


def thin(p, nn, uv, tris, k):
    """A coarser copy of a heavy mesh: many small cards (flower fields) keep every k-th card; one big surface is vertex-clustered."""
    nv = len(p)
    parent = list(range(nv))

    def find(x):
        while parent[x] != x:
            parent[x] = parent[parent[x]]
            x = parent[x]
        return x
    for a, b, c in tris:
        ra, rb, rc = find(a), find(b), find(c)
        parent[rb] = ra
        parent[find(rc)] = ra
    root = np.array([find(i) for i in range(nv)])
    comps = np.unique(root)
    if len(comps) >= 40:
        keep = set(comps[::k].tolist())
        sel = np.array([root[t[0]] in keep for t in tris])
        tris = tris[sel]
    else:
        lo, hi = p.min(0), p.max(0)
        diag = float(np.linalg.norm(hi - lo)) or 1.0
        for g in (64, 48, 32, 24, 16, 12, 8, 6, 4):
            cell = diag / g
            key = np.floor((p - lo) / cell).astype(np.int64)
            _, first, inv = np.unique(key, axis=0, return_index=True, return_inverse=True)
            t2 = inv.reshape(-1)[tris]
            ok = (t2[:, 0] != t2[:, 1]) & (t2[:, 1] != t2[:, 2]) & (t2[:, 0] != t2[:, 2])
            if ok.sum() <= len(tris) / k:
                break
        p, nn, uv, tris = p[first], nn[first], uv[first], t2[ok]
        return p, nn, uv, tris
    used = np.unique(tris)
    remap = np.zeros(nv, np.int64)
    remap[used] = np.arange(len(used))
    return p[used], nn[used], uv[used], remap[tris]
PARAMS = ["version", "course", "viewHeightUnits(15.5 confirmed)", "camDist(guess)", "fovDeg(derived)", "camYOffset",
          "skyTopR", "skyTopG", "skyTopB", "skyLowR", "skyLowG", "skyLowB",
          "fogR", "fogG", "fogB", "fogStart", "fogEnd", "fogMax", "scrollRateX", "xBase", "xMin", "xMax", "yMin", "yMax", "skyMidR", "skyMidG", "skyMidB", "fogDamp"]


def pal_color(c):
    return (c["R"], c["G"], c["B"])


def read_palette(course: int):
    area = byml.load(RAW / "Stage" / "AreaParam" / f"Course{course:03d}_Main.game__stage__AreaParam.bgyml")
    base = area["EnvPaletteSetting"]["InitPaletteBaseName"]
    return base, byml.load(RAW / "Gyml" / "Gfx" / "EnvPaletteParam" / f"{base}.game__gfx__EnvPaletteParam.bgyml")


def dir_of(lat, lon):
    la, lo = np.radians(lat), np.radians(lon)
    return (np.cos(la) * np.cos(lo), np.sin(la), np.cos(la) * np.sin(lo))


def env_from_palette(p):
    """The DvLight set of the course's palette, in render3d.env_light's form (normalised hues, as the W1 layers used)."""
    dv = p["DvLight"]
    lights = []
    for k, toon in (("Main", True), ("SubDiff0", False), ("SubDiff1", False), ("SubDiff2", False)):
        L = dv[k]
        c = pal_color(L["Color"])
        lights.append((dir_of(L["Latitude"], L["Longitude"]), c, min(L["Intensity"], 8.0) * 0.14, toon))
    hemi = dv["Hemi"]
    rim = p["Rim"]
    return dict(relative=True, hemi=(pal_color(hemi["Sky"]), pal_color(hemi["Ground"]), 0.36 * 2.0 / max(hemi["Intensity"], 1.0)),
                lights=lights, rim=(pal_color(rim["Color"]), rim["IntensityDV"] * 0.3, rim["Power"]), exposure=1.0,
                ao_col=pal_color(p["Shadow"]["AOColor"]))


def env_block(pal):
    """The palette's DvLight set as raw numbers for the shader (f32[64]): 0-2 hemi sky, 3-5 hemi ground, 6 hemi intensity; lights k = 0..3
    (Main, SubDiff0-2) at 8 + 8k: dir xyz (lat/lon, scene3d's fitted convention), colour rgb, intensity, 0; 40-42 rim colour, 43 rim DV
    intensity, 44 rim power, 45-47 shadow AO colour, 48 bloom threshold, 49 bloom intensity, 50 GI intensity, 51-54 haze. CONFIRMED values; the shader's
    use of them is ours."""
    e = [0.0] * 64
    dv = pal["DvLight"]
    e[0:3], e[3:6], e[6] = pal_color(dv["Hemi"]["Sky"]), pal_color(dv["Hemi"]["Ground"]), dv["Hemi"]["Intensity"]
    for k, name in enumerate(("Main", "SubDiff0", "SubDiff1", "SubDiff2")):
        L = dv[name]
        e[8 + 8 * k:11 + 8 * k] = dir_of(L["Latitude"], L["Longitude"])
        e[11 + 8 * k:14 + 8 * k] = pal_color(L["Color"])
        e[14 + 8 * k] = L["Intensity"]
    r = pal["Rim"]
    e[40:43], e[43], e[44] = pal_color(r["Color"]), r["IntensityDV"], r["Power"]
    e[45:48] = pal_color(pal["Shadow"]["AOColor"])
    e[48], e[49], e[50] = pal["Bloom"]["Threshold"], pal["Bloom"]["Intensity"], pal["GI"]["Intensity"]
    f = pal["Fog"]
    if f["Option"]["SkyColorRatio"] >= 0.5:               # 51-53: the haze is the sky times this (1-1: 1.3, 1, 1 = pinker), 54 how much of it only lightens
        e[51:54], e[54] = pal_color(f["Main"]["Color"]), f["Option"]["LightenRatio"]
    c = pal["CloudLight"]                                 # 55-57 sky fill, 58-60 ground fill, 61-63 lamp direction (its colour: params 44-46)
    e[55:58] = [v * c["Hemi"]["Intensity"] for v in pal_color(c["Hemi"]["Sky"])]
    e[58:61] = [v * c["Hemi"]["Intensity"] for v in pal_color(c["Hemi"]["Ground"])]
    e[61:64] = dir_of(c["Main"]["Latitude"], c["Main"]["Longitude"])
    return e


LOWPOLY = False               # --lowpoly (3DS): <= 4000 triangles in view, textures <= 128 px and power of two, no normal / emission maps
LOW_TRIS = 4000
LOW_WINDOW = 100.0            # world units along x that can be on screen at once (the far layers are the widest)
LOW_MAX_TEX = 128


def pot(n: int, cap: int) -> int:
    """Nearest power of two, at most cap (3DS GPU textures: 8 .. 1024, power of two)."""
    n = max(8, min(n, cap))
    lo = 1 << (n.bit_length() - 1)
    return lo if n - lo < (lo * 2 - n) else min(lo * 2, cap)


def low_budget(insts, counts):
    """Chooses the thinning level (k = 2**level for every heavy piece) and drops instances until the worst x window shows <= LOW_TRIS
    triangles. counts[model][level] = triangles of the model at that level. Returns (level, kept instances)."""
    def worst(level, items):
        xs = sorted(items, key=lambda i: i[1][0])
        best, lo, run = 0, 0, 0
        for hi in range(len(xs)):
            run += counts[xs[hi][0]][level]
            while xs[hi][1][0] - xs[lo][1][0] > LOW_WINDOW:
                run -= counts[xs[lo][0]][level]
                lo += 1
            best = max(best, run)
        return best
    level = 0
    while level < len(next(iter(counts.values()))) - 1 and worst(level, insts) > LOW_TRIS:
        level += 1
    items = list(insts)
    dropped = 0
    while items and worst(level, items) > LOW_TRIS:   # still too heavy at the coarsest level: drop the heaviest instance of the worst window
        xs = sorted(items, key=lambda i: i[1][0])
        best, bl, bh, lo, run = 0, 0, 0, 0, 0
        for hi in range(len(xs)):
            run += counts[xs[hi][0]][level]
            while xs[hi][1][0] - xs[lo][1][0] > LOW_WINDOW:
                run -= counts[xs[lo][0]][level]
                lo += 1
            if run > best:
                best, bl, bh = run, lo, hi
        victim = max(xs[bl:bh + 1], key=lambda i: counts[i[0]][level])
        items.remove(victim)
        dropped += 1
    return level, items, dropped


HAZE_DIST = 43.0              # distance of the play plane for the haze (GUESS, from the rock world's capture)
# A course whose camera starts at another height than its layers' base point: (camera bottom at the start, ground height there), both read
# from the course (CameraArea / PlayerLocator). 1-1: the base is at -1.5, the camera at 0.5, the ground at 3.
START = {"Overworld": (0.5, 3.0)}
MEASURED = {"DVHajimariSougenMiddleKarikomiA": (-0.66, 0.19)}   # where a real shot of 1-1 shows it, against its stored place (GUESS why)
HIDDEN = 1.0                  # a level is 16 rows, the screen 15: at a level's start one row of ground lies below the screen
OUR_GROUND = (2 + HIDDEN) * 15.5 / 15.0   # our levels' ground (two rows seen, one below the screen), in the course's units
FULL = False                  # --full: textures up to 1024 px, no thinned shapes, the light pieces with their own fade


def png_bytes(arr: np.ndarray) -> tuple[bytes, int, int]:
    from PIL import Image
    im = Image.fromarray((arr.clip(0, 1) * 255).astype(np.uint8), "RGBA")
    if LOWPOLY:
        im = im.resize((pot(im.width, LOW_MAX_TEX), pot(im.height, LOW_MAX_TEX)), Image.LANCZOS)
    elif max(im.size) > MAX_TEX:
        s = MAX_TEX / max(im.size)
        im = im.resize((max(1, int(im.width * s)), max(1, int(im.height * s))), Image.LANCZOS)
    b = io.BytesIO()
    im.save(b, "PNG", **(dict(compress_level=6) if FULL else dict(optimize=True)))
    return b.getvalue(), im.width, im.height


def layer_rates(theme, roots, loc):
    """(model, position) -> its layer's scroll speed (CONFIRMED: every actor's Layer x the course's DVLayerParamTable)."""
    table = Path(str((loc[0].get("Dynamic") or {}).get("DVLayerParamName", ""))).name.replace(".gyml", ".bgyml") if loc else ""
    path_t = RAW / "Layer" / "DVLayerParamTable" / table
    if not table or not path_t.exists():              # none named: the default one (which of the two defaults: GUESS)
        path_t = RAW / "Layer" / "DVLayerParamTable" / f"{'DefaultScrollV0' if theme in START else 'DefaultScrollBig'}.game__actor__DVLayerParamTable.bgyml"
    rates = byml.load(path_t)["LayerParams"]
    lay = {(a["Gyaml"][4:] if a["Gyaml"].startswith("Rich") else a["Gyaml"], tuple(round(float(v), 4) for v in a["Translate"])): a.get("Layer", "")
           for a in roots}
    for (g, t), _ in list(lay.items()):               # a front half moved to its back half slides with it
        if g in scene3d.FRONT_HALF:
            z = scene3d.FRONT_HALF[g]
            lay[(g, (t[0], t[1], round(z + 0.05, 4)))] = next((l for (_, u), l in lay.items() if u == (t[0], t[1], z)), "")
    return lambda model, T: rates.get(lay.get((model, tuple(round(float(v), 4) for v in T)), ""), {"X": 1.0, "Y": 1.0})


def export(theme: str, out_dir: Path) -> Path:
    n = MB.THEMES[theme][0]
    course = MB.course_path(n)
    actors.RAW = RAW
    base, pal = read_palette(n)
    env = env_from_palette(pal)
    fog = pal["Fog"]["Main"]
    def wanted(i):
        g, T = i[0], i[1]
        if g.startswith("Sky") or "Effect" in g:   # sky dome = screen-space gradient (params); wonder-effect stars only in Wonder mode
            return False
        return T[2] <= -20.0 or ((g.startswith("DV") or g.startswith("Cloud")) and T[2] <= NEAR_Z_MAX)   # near layer: DV pieces only
    insts = sorted((i for i in scene3d.instances(course, zmax=NEAR_Z_MAX) if wanted(i)), key=lambda i: i[1][2])
    low_level = 0
    if LOWPOLY:   # 3DS: pick the thinning level + drop instances so that any screen-wide window shows <= LOW_TRIS triangles
        counts = {}
        for model in {i[0] for i in insts}:
            pcs = list(scene3d.piece(model))
            row = []
            for lvl in range(7):
                tot = 0
                for (p, nrm, uv, tris, mat, alpha) in pcs:
                    tris = np.asarray(tris, np.int64)
                    tot += len(thin(p, nrm, uv, tris, 2 ** lvl)[3]) if lvl and len(tris) > 24 else len(tris)
                row.append(tot)
            counts[model] = row
        n0 = len(insts)
        low_level, insts, dropped = low_budget(insts, counts)
        print(f"  lowpoly: thinning level {low_level} (k={2 ** low_level}), {dropped} of {n0} instances dropped")
    tex_list, tex_ids, by_pic = [], {}, {}
    meshes, model_pieces, model_ids = [], [], {}
    wmeshes = []                  # --shaders: per mesh (same order as meshes) model, material, extra vertex streams

    def add_tex(key, rec):                                # the same picture once, however many materials use it
        tex_ids[key] = by_pic.setdefault(rec, len(tex_list)) if FULL else len(tex_list)
        if tex_ids[key] == len(tex_list):
            tex_list.append(rec)
        return tex_ids[key]

    def tex_for(key, alb, alpha, tint):
        if key in tex_ids:
            return tex_ids[key]
        if alb is None:                                   # flat colour; clouds keep their own alpha mask (not a grey square)
            shape = alpha.shape if alpha is not None else (2, 2)
            rgba = np.ones(shape + (4,))
            rgba[..., :3] = tint
            if alpha is not None:
                rgba[..., 3] = alpha
        else:
            rgba = np.ones(alb.shape[:2] + (4,))
            rgba[..., :3] = alb
            if alpha is not None:
                a = alpha
                if a.shape != alb.shape[:2]:
                    from PIL import Image
                    a = np.asarray(Image.fromarray((a * 255).astype(np.uint8)).resize(alb.shape[1::-1])).astype(float) / 255
                rgba[..., 3] = a
        return add_tex(key, png_bytes(rgba) + (0,))

    def tex_extra(key, arr, kind):
        if arr is None:
            return -1
        if key in tex_ids:
            return tex_ids[key]
        rgba = np.ones(arr.shape[:2] + (4,))
        rgba[..., :3] = arr[..., :3]
        return add_tex(key, png_bytes(rgba) + (kind,))

    def lod_of(g, T):
        if LOWPOLY:
            return 1 if low_level else 0
        if FULL:
            return 0
        z = T[2]
        return 0 if z > -70 else (1 if z > -160 else 2)

    for model, lod in sorted({(i[0], lod_of(i[0], i[1])) for i in insts}):
        pieces = []
        gpu = scene3d.piece_gpu(model)
        for si, (p, nrm, uv, tris, mat, alpha) in enumerate(scene3d.piece(model)):
            nn = nrm / np.maximum(np.linalg.norm(nrm, axis=1, keepdims=True), 1e-6)
            tris = np.asarray(tris, np.int64)
            ex = gpu[si]
            tan = ex["tan"]
            # the bring-your-own shader streams (uv1, uv2, vertex colour; uv0 / white when the shape has none), thinned with the mesh
            nv0 = len(p)
            u1 = ex["u1"][:, :2] if ex.get("u1") is not None else uv
            u2 = ex["u2"][:, :2] if ex.get("u2") is not None else uv
            c0 = ex["c0"][:, :4] if ex.get("c0") is not None else np.ones((nv0, 4))
            extra = np.concatenate([u1, u2, c0], 1) if len(u1) == len(u2) == len(c0) == nv0 else np.c_[uv, uv, np.ones((nv0, 4))]
            if lod and len(tris) > (24 if LOWPOLY else 600):
                nn4 = np.concatenate([nn, tan, extra], 1)                # thin() carries normals; tangents + extra streams ride along
                p, nn4, uv, tris = thin(p, nn4, uv, tris, 2 ** low_level if LOWPOLY else LOD_K[lod])
                nn, tan, extra = nn4[:, :3], nn4[:, 3:7], nn4[:, 7:]
            sea = not FULL and theme == "Overworld" and ("Umi" in model or model.endswith(("FarGroundA", "FarGroundB")))   # all Ground* use the blue wave-sheet texture
            if SHADERS is not None:
                sea = False   # exact mode: the real program draws the real sea material; no stand-in texture
                wmeshes.append(dict(model=model, material=ex.get("material"), extra=extra.astype(np.float32)))
            if sea:   # Wonder's sea is smooth turquoise water with a soft highlight, not the striped wave sheet: our own smooth texture (GUESS look)
                yy, xx = np.mgrid[0:64, 0:64] / 63.0
                water = np.array([0.10, 0.72, 0.80]) * (1 - yy[..., None]) + np.array([0.45, 0.88, 0.90]) * yy[..., None]
                glow = np.exp(-(((xx - 0.5) / 0.35) ** 2 + ((yy - 0.55) / 0.12) ** 2))[..., None]
                mat = dict(mat, alb=np.clip(water + 0.22 * glow, 0, 1))
                ex = dict(ex, nmap=None, emi=None)
                nn = np.tile(np.array([0.0, 1.0, 0.0], np.float32), (len(nn), 1))   # flat normals: smooth water, no wave facets
                tan = np.tile(np.array([1.0, 0.0, 0.0, 1.0], np.float32), (len(nn), 1))
            if mat.get("cloud"):                          # CloudLight: white tops, blue-grey undersides (scene3d's cloud look)
                tt = np.clip(0.55 + 0.5 * nn[:, 1], 0, 1)[:, None]
                lit = np.array([0.69, 0.77, 0.90]) * (1 - tt) + np.array([1.0, 1.0, 1.0]) * tt
            else:
                lit = render3d.env_light(env, nn, np.ones((len(nn), 3)), 1.0, 1.0)
            flags = 8 if alpha is not None else 0
            if mat.get("cloud"):
                flags |= 4 | 1
            elif alpha is not None:
                flags |= 1
            if FULL and ex["lamp_off"]:
                flags |= 512                              # the main lamp does not reach it (CONFIRMED: its material switches it off)
            light = FULL and any(k in ex["material"] for k in scene3d.LIGHT)
            if light:                                     # a light piece is only its picture: the albedo, or the glow map when it has no albedo
                mat = dict(mat, alb=mat.get("alb") if mat.get("alb") is not None else ex["emi"])
                ex, alpha = dict(ex, nmap=None, emi=None), None
                act = scene3d._file_actor(scene3d._index()[model])
                albs = [x for x in dict.fromkeys(act.refs.get(ex["material"], [])) if "_Alb" in x]
                if len(albs) == 2 and act.tex[albs[0]].shape == act.tex[albs[1]].shape:   # water light: stripes x ripples (4 to 1 as the
                    second = act.tex[albs[1]][..., :3]                                    # material's tex_srt1 says; that they multiply: GUESS)
                    mat["alb"] = act.tex[albs[0]][..., :3] * second[:, np.arange(second.shape[1]) * 4 % second.shape[1]]
            t = tex_for((model, si), mat.get("alb"), alpha, mat.get("tint", (1, 1, 1)))
            col = np.concatenate([np.clip(lit, 0, 1), np.ones((len(lit), 1))], 1)
            if FULL and mat.get("cloud") and ex.get("c0") is not None:   # streaks fade out at their ends (their own vertex alpha)
                col[:, 3] = np.clip(np.asarray(ex["c0"], float)[:, 3], 0, 1)
            if FULL and mat.get("cloud"):                 # how solid the material says this cloud is (the front one 0.3: the sky shows through)
                col[:, 3] *= ex["cloud_a"]
            if light:   # light: its own vertex colour is the fade (CONFIRMED: 0 at the ends)
                flags = 256
                col[:] = 1.0
                if ex.get("c0") is not None:
                    c0v = np.clip(np.asarray(ex["c0"], float), 0, 1)
                    col = np.c_[c0v[:, :3] * c0v[:, 3:4], np.ones(len(c0v))]
            tn = -1 if LOWPOLY else tex_extra((model, si, "n"), ex["nmap"], 1)     # 3DS: albedo + baked vertex light only
            te = -1 if LOWPOLY else tex_extra((model, si, "e"), ex["emi"], 2)
            tm = -1 if LOWPOLY or light else tex_extra((model, si, "m"), ex["mix"], 3)
            mp = [*ex["cc0"], ex["emi_k"], ex["alpha_ref"], 0.0 if light else ex["self_lit"], ex["wind"], tm + 1.0]
            meshes.append((t, tn, te, flags, mp, p.astype(np.float32), nn.astype(np.float32), tan.astype(np.float32), uv.astype(np.float32),
                           (col * 255).astype(np.uint8), np.asarray(tris, np.uint32)))
            pieces.append(len(meshes) - 1)
        model_ids[(model, lod)] = len(model_pieces)
        model_pieces.append(pieces)

    xs = [i[1][0] for i in insts] or [0.0]
    ys = [i[1][1] for i in insts] or [0.0]
    view_h = 15.5
    dist = 110.0
    fov = float(np.degrees(2 * np.arctan(view_h / 2 / dist)))
    # Sky colours from the palette (confirmed values; how they are mixed is a GUESS). Fog in the sky colour when SkyColorRatio is 1.
    from material_params import srgb
    # The palette's EnvMap gives the sky's own look (Horizon = the bright warm band, Sky0 / Sky1 = the colours above it): the
    # four Sky LUTs alone gave a grey-lilac sky that does not match the game's thumbnail (checked against it, Mushroom).
    em = pal["EnvMap"]
    sky_low = tuple(srgb(pal_color(em["Horizon"]["Color"])))
    sky_top = tuple(0.5 * np.array(srgb(pal_color(em["Sky1"]["Color"]))) + 0.5 * np.array(sky_low))
    sky_mid = tuple(0.5 * np.array(sky_top) + 0.5 * np.array(sky_low))
    fog_col = sky_low if pal["Fog"]["Option"]["SkyColorRatio"] >= 0.5 else tuple(srgb(pal_color(fog["Color"])))
    roots = byml.load(course)["Actors"]
    loc = [a for a in roots if a["Gyaml"] == "DVBasePosLocator"]
    y_base = float(loc[0]["Translate"][1]) - 0.5 if loc else 0.0   # the course's start height (cave worlds sit at y 100+): level y 0 <-> this
    x_base = float(loc[0]["Translate"][0]) - 14.0 if loc else 0.0   # the DV scene starts at the locator: level x 14 <-> locator x (Mushroom 14.3)
    prm = [1, n, view_h, dist, fov, y_base, *sky_top, *sky_low, *fog_col, fog["Start"], fog["End"], fog["Color"]["A"],
           0.0, x_base, min(xs), max(xs), min(ys), max(ys), *sky_mid, fog.get("Damp", 1.0)]
    prm += [0.0] * (48 - len(prm))
    prm[44:47] = [v * pal["CloudLight"]["Main"]["Intensity"] for v in pal_color(pal["CloudLight"]["Main"]["Color"])]

    blob = io.BytesIO()
    w = blob.write
    w(b"MVB3" + struct.pack("<I", 2) + struct.pack("<48f", *prm))
    w(struct.pack("<64f", *env_block(pal)))
    w(struct.pack("<I", len(tex_list)))
    for (png, tw, th, kind) in tex_list:
        w(struct.pack("<IIII", tw, th, kind, len(png)) + png)
    w(struct.pack("<I", len(meshes)))
    for t, tn, te, flags, mp, p, nn, tan, uv, col, tris in meshes:
        w(struct.pack("<iiiIff", t, tn, te, flags, 0.0, 0.0) + struct.pack("<8f", *mp) + struct.pack("<II", len(p), len(tris)))
        rec = np.zeros(len(p), dtype=[("p", "<f4", 3), ("n", "<f4", 3), ("t", "<f4", 4), ("uv", "<f4", 2), ("c", "u1", 4)])
        rec["p"], rec["n"], rec["t"], rec["uv"], rec["c"] = p, nn, tan, uv, col
        w(rec.tobytes())
        w(tris.astype("<u4").tobytes())
    w(struct.pack("<I", len(model_pieces)))
    for pcs in model_pieces:
        w(struct.pack(f"<I{len(pcs)}I", len(pcs), *pcs))
    rate_of = layer_rates(theme, roots, loc) if FULL else None
    if FULL and theme in START:
        rise = START[theme][0] - float(loc[0]["Translate"][1]) - HIDDEN
        insts = [(m, np.array([T[0], T[1] + (1.0 - rate_of(m, T)["Y"]) * rise, T[2]]) + np.array([*MEASURED.get(m, (0, 0)), 0]), Rr, S, T) for m, T, Rr, S in insts]
    else:
        insts = [(m, T, Rr, S, T) for m, T, Rr, S in insts]
    w(struct.pack("<I", len(insts)))
    for model, T, Rr, S, _ in insts:
        drift = DRIFT_UNITS_PER_S if model.startswith("Cloud") else 0.0   # DVBasePosLocator TimeScrollRateX, clouds only (guess)
        M = skeletal.euler(*Rr) @ np.diag(S)
        w(struct.pack("<I", model_ids[(model, lod_of(model, T))]) + struct.pack("<9f", *M.flatten()) + struct.pack("<3f", *T) + struct.pack("<f", drift))
    if FULL:   # LAYR block (CONFIRMED: every actor's Layer x the course's DVLayerParamTable; the rates match a real capture: 5 % and 17 %)
        base_y = float(loc[0]["Translate"][1]) if loc else 0.5
        if theme in START:                                 # the slide up to the camera's start is already in the pieces (rise, below)
            base_y = START[theme][1] - OUR_GROUND
        w(b"LAYR" + struct.pack("<I", 1) + struct.pack("<4f", float(loc[0]["Translate"][0]) if loc else 14.0, base_y, view_h, HAZE_DIST))
        for model, _, Rr, S, T in insts:
            r = rate_of(model, T)
            w(struct.pack("<2f", r["X"], r["Y"]))
        import sky_lut
        w(b"SKYG" + struct.pack("<I", 1) + sky_lut.grid(pal["Sky"], theme=theme).tobytes())      # the course's own sky
    out_dir = out_dir / "Backdrop3D"
    out_dir.mkdir(parents=True, exist_ok=True)
    path = out_dir / (f"{theme}.3ds.mvb3" if LOWPOLY else f"{theme}.mvb3")
    path.write_bytes(blob.getvalue())
    if SHADERS is not None and not LOWPOLY:
        write_shaders(theme, pal, wmeshes, out_dir / f"{theme}.wshader")
    nv = sum(len(m[5]) for m in meshes)
    nt = sum(len(m[10]) for m in meshes)
    print(f"{theme}: course {n}, palette {base}, {len(insts)} instances, {len(model_pieces)} models, {len(meshes)} meshes, "
          f"{nv} verts, {nt} tris, {len(tex_list)} textures -> {path} ({path.stat().st_size // 1024} KB)")
    return path


SHADERS = None                # --shaders <out dir>: the player's Ryujinx GLSL dump (tools/wonder/wonder_shaders.py)
BFSHA = None                  # --bfsha <SecredUber...bfsha.zs>: the player's own shader archive -> exact program + c1 per material
TEX_KIND = {"srgb": 0, "unorm": 1, "snorm": 2}


def write_shaders(theme: str, pal: dict, wmeshes: list, to: Path) -> None:
    """Bring-your-own shaders: per mesh, the Wonder program its material uses (wonder_shaders.match), adapted to GL 3.3 / ES 3.0,
    with its textures at the program's handles, its material block, the palette's env block per light class, the two run-time
    cube maps and the extra vertex streams. Written next to the .mvb3 on the player's machine only (never into git). Manifest:
    <Theme>.wshader/wshader.txt (read by game/render/Backdrop3DGL.cpp; no file / any failure = the generic shader)."""
    import bntx
    import material_params as MP
    import wonder_shaders as WS
    d = WS.Dump(SHADERS)
    ex = WS.Exact(d, BFSHA) if BFSHA is not None else None
    bprog = {}
    to.mkdir(parents=True, exist_ok=True)
    lines = ["wshader 1"]
    progs, feats, chosen, texfiles = {}, {}, {}, {}
    bfres = {}
    for i, wm in enumerate(wmeshes):
        model, mat = wm["model"], wm["material"]
        if model not in feats:
            feats[model] = dict(WS.material_features(model))
            f = scene3d._index()[model]
            raw = bntx.load(RAW / "Model" / f)
            bfres[model] = (MP.data_blocks(raw), scene3d._file_actor(f))
            feats[model]["_render"] = MP.render_state(raw)
        feat = feats[model].get(mat)
        if feat is None:
            continue
        if mat not in chosen:
            bp, pid = ex.program(feat["opts"], feats[model]["_render"].get(mat)) if ex else (None, None)
            if pid is not None:
                chosen[mat], bprog[pid] = pid, bp
                print(f"  {mat}: program {pid} (archive program {bp}: exact)")
            else:
                best = WS.match(d, feat, top=1)
                chosen[mat] = best[0][1] if best else None
                print(f"  {mat}: program {chosen[mat]}" + (f" (score {best[0][0]:.1f}, GUESS" + (f"; archive program {bp} not "
                      "in the dump)" if bp is not None else ")") if best else " (no match: generic shader)"))
        pid = chosen[mat]
        if pid is None:
            continue
        if pid not in progs:
            try:
                progs[pid] = WS.write_program(d, pid, to, ex, bprog.get(pid))
            except ValueError as e:
                print(f"  ! p{pid}: {e} (generic shader for its meshes)")
                progs[pid] = None
            if progs[pid]:
                info = progs[pid]
                lines.append(f"program {pid} p{pid:04d}")
                for name, kind in info["blocks"].items():
                    lines.append(f"block {pid} {name} {kind}")
                for name, typ, handle, bank in info["samplers"]:
                    lines.append(f"sampler {pid} {name} {typ} {handle} {bank}")
                for stage in ("vs", "fs"):
                    if stage in info["const"]:
                        fn = f"c{pid:04d}_{stage}.bin"
                        (to / fn).write_bytes(struct.pack(f"<{len(info['const'][stage])}f", *info["const"][stage]))
                        lines.append(f"const {pid} {stage} {fn}")
                st = info["state"]
                lines.append(f"state {pid} {st['blend'].replace(' ', '')} {st['depth_write']} {st['cull']} {st['a2c']}")
        if not progs[pid]:
            continue
        blocks, actor = bfres[model]
        data, srt = blocks.get(mat, (b"", {}))
        prm = dict(actor.params.get(mat, {}))
        prm.update(srt)
        mb = WS.material_block(data, prm)
        (to / f"m{i:04d}.bin").write_bytes(struct.pack(f"<{len(mb)}f", *mb))
        ext = np.ascontiguousarray(wm["extra"], np.float32)
        (to / f"v{i:04d}.bin").write_bytes(ext.astype("<f4").tobytes())
        cls = "cloud" if str(feat["opts"].get("i_category")) == "7" else "dv"
        lines.append(f"mesh {i} {pid} {cls} m{i:04d}.bin v{i:04d}.bin")
        fmts = dict(feat["textures"])
        for handle, tname in sorted(WS.texture_handles(d, pid, feat).items()):
            if tname not in texfiles:
                img = actor.tex.get(tname)
                if img is None:
                    continue
                fmt = fmts.get(tname, "")
                kind = "srgb" if "Srgb" in fmt else ("snorm" if "Snorm" in fmt else "unorm")
                a8 = (np.clip(img, 0, 1) * 255 + 0.5).astype(np.uint8)
                if fmt.startswith("Bc4"):   # one channel: (r, 0, 0, 1) as the GPU returns it
                    a8[..., 1:3] = 128 if kind == "snorm" else 0
                    a8[..., 3] = 255
                elif fmt.startswith("Bc5"):  # two channels: (r, g, 0, 1)
                    a8[..., 2] = 128 if kind == "snorm" else 0
                    a8[..., 3] = 255
                from PIL import Image
                fn = f"t{len(texfiles):04d}.png"
                Image.fromarray(a8, "RGBA").save(to / fn)
                texfiles[tname] = (fn, kind)
            fn, kind = texfiles[tname]
            lines.append(f"mtex {i} {handle} {fn} {TEX_KIND[kind]}")
    for cls in ("dv", "cloud"):
        e = WS.env_rows(pal, cls)
        (to / f"env_{cls}.bin").write_bytes(struct.pack(f"<{len(e)}f", *e))
        irr, refl = WS.cube_faces(pal, cls)
        for nm, faces in (("irr", irr), ("refl", refl)):
            arr = np.stack(faces).astype("<f4")
            (to / f"cube_{nm}_{cls}.bin").write_bytes(struct.pack("<I", arr.shape[1]) + arr.tobytes())
        lines.append(f"env {cls} env_{cls}.bin cube_irr_{cls}.bin cube_refl_{cls}.bin")
    (to / "wshader.txt").write_text("\n".join(lines) + "\n", encoding="utf-8", newline="\n")
    print(f"  shaders: {sum(1 for p in progs.values() if p)} programs, {sum(1 for l in lines if l.startswith('mesh '))} of "
          f"{len(wmeshes)} meshes, {len(texfiles)} textures -> {to}")


def main() -> int:
    global LOWPOLY, SHADERS, BFSHA, FULL, MAX_TEX
    LOWPOLY = "--lowpoly" in sys.argv
    if "--full" in sys.argv:
        FULL = scene3d.FULL = True
        MAX_TEX = 1024
    if "--shaders" in sys.argv:
        SHADERS = Path(sys.argv[sys.argv.index("--shaders") + 1])
    args = [a for a in sys.argv[1:] if not a.startswith("--")]
    out = Path(r"C:\Users\Anthony\Downloads\Multiverse Revival\Data\Wonder\Resources\GameThemes\Wonder")
    if "--out" in sys.argv:
        out = Path(sys.argv[sys.argv.index("--out") + 1])
        args = [a for a in args if a != str(out)]
    if SHADERS is not None:
        args = [a for a in args if a != str(SHADERS) and a != sys.argv[sys.argv.index("--shaders") + 1]]
    if "--bfsha" in sys.argv:
        BFSHA = sys.argv[sys.argv.index("--bfsha") + 1]
        args = [a for a in args if a != BFSHA]
    if "--all" in sys.argv:
        tmp = HERE.parents[1] / "tmp"
        tmp.mkdir(exist_ok=True)
        env = dict(os.environ, TEMP=str(tmp), TMP=str(tmp))
        import subprocess
        for name in MB.THEMES:
            if MB.free_gb() < 3.0:
                print("  ! less than 3 GB RAM free, stopping before", name)
                return 1
            r = subprocess.run([sys.executable, "-I", __file__, name, "--out", str(out)] + (["--lowpoly"] if LOWPOLY else []) + (["--full"] if FULL else [])
                               + (["--shaders", str(SHADERS)] if SHADERS is not None else [])
                               + (["--bfsha", BFSHA] if BFSHA is not None else []), env=env)
            print("  ", name, "ok" if r.returncode == 0 else f"FAILED {r.returncode}")
        return 0
    export(args[0], out)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
