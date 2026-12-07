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
  u32 nmesh ; per mesh (one material of one model): i32 texAlbedo, i32 texNormal, i32 texEmission, u32 flags (1 blend, 2 additive, 4 cloud/soft, 8 double sided),
        f32 uvScrollX, f32 uvScrollY (per second), f32 mp[8] (const_color0 rgb, emissionK, alphaRef, 3 spare), u32 nverts, u32 ntris,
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
    intensity, 44 rim power, 45-47 shadow AO colour, 48 bloom threshold, 49 bloom intensity, 50 GI intensity. CONFIRMED values; the shader's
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


def png_bytes(arr: np.ndarray) -> tuple[bytes, int, int]:
    from PIL import Image
    im = Image.fromarray((arr.clip(0, 1) * 255).astype(np.uint8), "RGBA")
    if LOWPOLY:
        im = im.resize((pot(im.width, LOW_MAX_TEX), pot(im.height, LOW_MAX_TEX)), Image.LANCZOS)
    elif max(im.size) > MAX_TEX:
        s = MAX_TEX / max(im.size)
        im = im.resize((max(1, int(im.width * s)), max(1, int(im.height * s))), Image.LANCZOS)
    b = io.BytesIO()
    im.save(b, "PNG", optimize=True)
    return b.getvalue(), im.width, im.height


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
        if theme == "Overworld" and ("Karikomi" in g or g.startswith("Cloud")):
            # Overworld look fixes (Anthony, vs the game): the flower-star hedge sits at the course start (x 4.8, z -50) and fills the
            # sky of the sample view; the flat Cloud* cards read as pasted 2D sprites. The renderer's soft procedural clouds replace them.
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
    tex_list, tex_ids = [], {}
    meshes, model_pieces, model_ids = [], [], {}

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
        tex_ids[key] = len(tex_list)
        tex_list.append(png_bytes(rgba) + (0,))
        return tex_ids[key]

    def tex_extra(key, arr, kind):
        if arr is None:
            return -1
        if key in tex_ids:
            return tex_ids[key]
        rgba = np.ones(arr.shape[:2] + (4,))
        rgba[..., :3] = arr[..., :3]
        tex_ids[key] = len(tex_list)
        tex_list.append(png_bytes(rgba) + (kind,))
        return tex_ids[key]

    def lod_of(g, T):
        if LOWPOLY:
            return 1 if low_level else 0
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
            if lod and len(tris) > (24 if LOWPOLY else 600):
                nn4 = np.concatenate([nn, tan], 1)                       # thin() carries normals; tangents ride along
                p, nn4, uv, tris = thin(p, nn4, uv, tris, 2 ** low_level if LOWPOLY else LOD_K[lod])
                nn, tan = nn4[:, :3], nn4[:, 3:]
            if theme == "Overworld" and "JimenHana" in model and len(tris) > 300:   # the pink-white noise wall: scatter the flower cards (1 in 12)
                nn4 = np.concatenate([nn, tan], 1)
                p, nn4, uv, tris = thin(p, nn4, uv, tris, 12)
                nn, tan = nn4[:, :3], nn4[:, 3:]
            sea = theme == "Overworld" and ("Umi" in model or model.endswith(("FarGroundA", "FarGroundB")))   # all Ground* use the blue wave-sheet texture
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
            t = tex_for((model, si), mat.get("alb"), alpha, mat.get("tint", (1, 1, 1)))
            col = np.concatenate([np.clip(lit, 0, 1), np.ones((len(lit), 1))], 1)
            tn = -1 if LOWPOLY else tex_extra((model, si, "n"), ex["nmap"], 1)     # 3DS: albedo + baked vertex light only
            te = -1 if LOWPOLY else tex_extra((model, si, "e"), ex["emi"], 2)
            mp = [*ex["cc0"], ex["emi_k"], ex["alpha_ref"], 0.0, 0.0, 0.0]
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
    w(struct.pack("<I", len(insts)))
    for model, T, Rr, S in insts:
        drift = DRIFT_UNITS_PER_S if model.startswith("Cloud") else 0.0   # DVBasePosLocator TimeScrollRateX, clouds only (guess)
        M = skeletal.euler(*Rr) @ np.diag(S)
        w(struct.pack("<I", model_ids[(model, lod_of(model, T))]) + struct.pack("<9f", *M.flatten()) + struct.pack("<3f", *T) + struct.pack("<f", drift))
    out_dir = out_dir / "Backdrop3D"
    out_dir.mkdir(parents=True, exist_ok=True)
    path = out_dir / (f"{theme}.3ds.mvb3" if LOWPOLY else f"{theme}.mvb3")
    path.write_bytes(blob.getvalue())
    nv = sum(len(m[5]) for m in meshes)
    nt = sum(len(m[10]) for m in meshes)
    print(f"{theme}: course {n}, palette {base}, {len(insts)} instances, {len(model_pieces)} models, {len(meshes)} meshes, "
          f"{nv} verts, {nt} tris, {len(tex_list)} textures -> {path} ({path.stat().st_size // 1024} KB)")
    return path


def main() -> int:
    global LOWPOLY
    LOWPOLY = "--lowpoly" in sys.argv
    args = [a for a in sys.argv[1:] if not a.startswith("--")]
    out = Path(r"C:\Users\Anthony\Downloads\Multiverse Revival\Data\Wonder\Resources\GameThemes\Wonder")
    if "--out" in sys.argv:
        out = Path(sys.argv[sys.argv.index("--out") + 1])
        args = [a for a in args if a != str(out)]
    if "--all" in sys.argv:
        tmp = HERE.parents[1] / "tmp"
        tmp.mkdir(exist_ok=True)
        env = dict(os.environ, TEMP=str(tmp), TMP=str(tmp))
        import subprocess
        for name in MB.THEMES:
            if MB.free_gb() < 3.0:
                print("  ! less than 3 GB RAM free, stopping before", name)
                return 1
            r = subprocess.run([sys.executable, "-I", __file__, name, "--out", str(out)] + (["--lowpoly"] if LOWPOLY else []), env=env)
            print("  ", name, "ok" if r.returncode == 0 else f"FAILED {r.returncode}")
        return 0
    export(args[0], out)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
