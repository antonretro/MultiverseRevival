#!/usr/bin/env python3
"""Lit Wonder art (2026-12-01 pass 2, after Anthony: the flat first sample "looks a little weird ... maybe because it
doesn't need the lighting"). Pipes, bricks and ? blocks are rendered from the game's own 3D models (tools/wonder/
bfres_mesh.py + render3d.py) with their own albedo and normal maps under a soft Wonder-like light; the ground is W1-1's
blue flower wall (UnitHajimariSougenAZenKabe) lit by its own normal map under the leafy grass edge; the far layer is
built from the distant-view atlases. Colour targets were measured on a W1-1 ("Welcome to the Flower Kingdom!")
screenshot: sky (132,207,241) top / (199,231,241) horizon, wall (65,141,192), grass top (156,210,103), pipe
(154,250,149) light / (49,180,59) mid / (30,124,30) dark, brick (216,107,75) / (248,144,108), mortar (116,63,57).
Shader colours we cannot read yet are matched to those (labelled guess in the numbers below).
"""
from __future__ import annotations

from functools import lru_cache

import numpy as np
from PIL import Image, ImageDraw, ImageFilter

import bfres_mesh
import bntx
import material_params
import render3d

TEX = None           # set by make_wonder_style: tex(model, name) -> RGBA Image
RAW = None           # cache/raw path

PPU_SS = 4           # supersampling of the 3D renders


def _arr(model, name, size=None):
    im = TEX(model, name)
    if size:
        im = im.resize(size, Image.LANCZOS)
    return np.asarray(im).astype(float) / 255.0


@lru_cache(maxsize=None)
def _parts(model, want=None):
    d = bntx.load(RAW / "Model" / f"{model}.bfres.zs")
    out = []
    for m in bfres_mesh.meshes(d):
        if want and m["model"] != want:
            continue
        a = m["attrs"]
        n = len(a["_p0"])
        out.append((a["_p0"][:, :3], a["_n0"][:, :3], a["_u0"][:, :2], a.get("_c0", np.ones((n, 4))), m["tris"], 0))
    return tuple(out)


@lru_cache(maxsize=None)
def _colour(model, mat, key):
    """A material colour from the model's shader parameters (material_params.py), sRGB 0..1. Confirmed values."""
    return tuple(material_params.srgb(material_params.params(bntx.load(RAW / "Model" / f"{model}.bfres.zs"))[mat][key]))


def _render(model, want, box, ppu, mats, **light):
    return render3d.shade(render3d.rasterize(list(_parts(model, want)), box, ppu, PPU_SS), mats, **light)


def _fit(im: Image.Image, k: int, w: int, h: int) -> Image.Image:
    """To the pixel grid: the render is made at 4x the tile size, so a box filter gives clean pixels at 1x."""
    return im.resize((w, h), Image.BOX if k == 1 else Image.LANCZOS)


def bevel(im, k, hi=90, lo=110):
    im = im.copy()
    d = ImageDraw.Draw(im)
    T = im.width
    E = T - 1
    d.rectangle([0, 0, E, k - 1], fill=(255, 255, 255, hi))
    d.rectangle([0, k, k - 1, E], fill=(255, 255, 255, hi // 2))
    d.rectangle([k, T - k, E, E], fill=(0, 0, 0, lo))
    d.rectangle([T - k, k, E, T - k - 1], fill=(0, 0, 0, lo))
    return im


# ------------------------------------------------------------------------------------------------ blocks
def q_block(k, shine=1.0):
    T = 16 * k
    panel = _arr("ObjectBlockHatena", "BlockHatenaAMat_Alb")
    alb = panel[..., :3] * np.array(_colour("ObjectBlockHatena", "BlockHatenaAMat", "const_color0")) * shine
    q1 = _arr("ObjectBlockHatena", "BlockHatenaAMat_Alb.1", panel.shape[1::-1])
    lum, qa = q1[..., :3].mean(-1), q1[..., 3]
    wht = (np.clip((lum - 0.6) / 0.3, 0, 1) * qa)[..., None]
    shd = (np.clip((0.25 - lum) / 0.2, 0, 1) * qa)[..., None]
    alb = alb * (1 - wht) + wht
    alb = alb * (1 - 0.55 * shd) + 0.55 * shd * np.array(_colour("ObjectBlockHatena", "BlockHatenaAMat", "const_color3"))
    n0 = _arr("ObjectBlockHatena", "BlockHatenaAMat_Nrm.0")[..., :3]
    n1 = _arr("ObjectBlockHatena", "BlockHatenaAMat_Nrm.1", n0.shape[1::-1])[..., :3]
    nm = np.where(np.abs(n1[..., :2] - 0.5).sum(-1, keepdims=True) > 0.04, n1, n0)
    im = _render("ObjectBlockHatena", "BlockHatena", (-0.5, -0.5, 0.5, 0.5), T, {0: dict(alb=alb, nrm=nm, emi=_arr("ObjectBlockHatena", "BlockHatenaAMat_Emi") * np.array([1, 0.9, 0.5, 1]), emi_k=0.12)},
                 ambient=0.6, diffuse=0.55, spec=0.35)
    return _fit(im, k, T, T)


def used_block(k):
    T = 16 * k
    panel = _arr("ObjectBlockHatena", "BlockHatenaAMat_Alb")
    alb = panel[..., :3] * np.array([0.62, 0.40, 0.22])                # guess: Wonder's spent-block brown
    im = _render("ObjectBlockHatena", "BlockHatena", (-0.5, -0.5, 0.5, 0.5), T,
                 {0: dict(alb=alb, nrm=_arr("ObjectBlockHatena", "BlockHatenaAMat_Nrm.0")[..., :3])},
                 ambient=0.6, diffuse=0.5, spec=0.15)
    return _fit(im, k, T, T)


def brick(k):
    T = 16 * k
    im = _render("ObjectBlockRenga", None, (-0.5, -0.5, 0.5, 0.5), T,
                 {0: dict(alb=_arr("ObjectBlockRenga", "BlockRengaBaseMat_Alb"), tint=(1.08, 1.0, 1.0),
                          nrm=_arr("ObjectBlockRenga", "BlockRengaBaseMat_Nrm")[..., :3])},
                 ambient=0.55, diffuse=0.6, spec=0.2)
    return _fit(im, k, T, T)


def hard_block(k):
    T = 16 * k
    # the hard block's albedo is white; its colour is the material's const_color0 (111, 93, 200) (confirmed)
    alb = _arr("ObjectBlockHard", "ObjectBlockHardMat_Alb")[..., :3] * np.array(_colour("ObjectBlockHard", "ObjectBlockHardMat", "const_color0"))
    nrm = None
    try:
        nrm = _arr("ObjectBlockHard", "ObjectBlockHardMat_Nrm")[..., :3]
    except Exception:  # noqa: BLE001
        pass
    im = _render("ObjectBlockHard", "ObjectBlockHard", (-0.5, -0.5, 0.5, 0.5), T,
                 {0: dict(alb=alb, nrm=nrm)}, ambient=0.62, diffuse=0.55, spec=0.2)
    if nrm is None:
        im = bevel(im, k)
    return _fit(im, k, T, T)


# ------------------------------------------------------------------------------------------------ pipes
PIPE_GREEN = (0.2, 0.72, 0.24)       # guess, matched to the W1-1 pipe
PIPE_LIGHT = dict(ambient=0.42, diffuse=0.85, rim=0.25, spec=0.45, shininess=12)


@lru_cache(maxsize=None)
def _pipe_strip(k, part):
    """A 2-tile-wide strip of the real pipe: 'head' = the top tile of DokanTop (the lip), 'body' = DokanMiddle."""
    T = 16 * k
    # the pipe material blends const_color0 (dark) -> const_color3 (light) by its band texture (confirmed colours)
    band = _arr("ObjectDokan", "DokanBodyMat_Alb")[..., :1]
    c0 = np.array(_colour("ObjectDokan", "DokanBodyMat", "const_color0"))
    c3 = np.array(_colour("ObjectDokan", "DokanBodyMat", "const_color3"))
    alb = c0 + (c3 - c0) * (0.25 + 0.5 * band)
    mats = {0: dict(alb=alb, vcol_ao=True)}
    if part == "head":
        im = _render("ObjectDokan", "DokanTop", (-1.1, 1.0, 1.1, 2.0), T, mats, **PIPE_LIGHT)
    else:
        im = _render("ObjectDokan", "DokanMiddle", (-1.1, 0.0, 1.1, 1.0), T, mats, **PIPE_LIGHT)
    return _fit(im, k, 2 * T, T)


def pipe_tile(tid, k):
    T = 16 * k
    V = {14: ("head", 0), 15: ("head", 1), 30: ("body", 0), 31: ("body", 1), 46: ("head", 0), 47: ("head", 1)}
    H = {11: ("head", 0), 12: ("body", 0), 13: ("head", 0), 27: ("head", 1), 28: ("body", 1), 29: ("head", 1),
         143: ("body", 0), 159: ("body", 1)}
    if tid in V:
        part, half = V[tid]
        im = _pipe_strip(k, part).crop((half * T, 0, half * T + T, T))
        return im.transpose(Image.FLIP_TOP_BOTTOM) if tid in (46, 47) else im
    if tid in H:
        part, half = H[tid]
        im = _pipe_strip(k, part).crop((half * T, 0, half * T + T, T)).transpose(Image.TRANSPOSE)
        return im.transpose(Image.FLIP_LEFT_RIGHT) if tid in (13, 29) else im
    return None


# ------------------------------------------------------------------------------------------------ ground
WALL_MEAN = np.array([58, 133, 175], float)       # measured W1-1 wall (two samples averaged)


@lru_cache(maxsize=None)
def _wall_cell(k, vk):
    """One tile of the blue flower wall: the albedo graded to the measured colour, lit by its own normal map, plus its
    emissive sparkles. Cells: 128 texels (the small flowers sit on a 128 grid; W1-1 shows them about a tile wide)."""
    T = 16 * k
    cell = [(0, 0), (128, 384), (512, 128), (640, 640)][vk]
    box = (cell[0], cell[1], cell[0] + 128, cell[1] + 128)
    alb = np.asarray(TEX("UnitHajimariSougen", "UnitHajimariSougenAZenKabeMat_Alb").crop(box)).astype(float)[..., :3]
    alb = alb * (WALL_MEAN / alb.reshape(-1, 3).mean(0))
    nrm = np.asarray(TEX("UnitHajimariSougen", "UnitHajimariSougenAZenKabeMat_Nrm").crop(box)).astype(float)[..., :3]
    n = nrm / 255 * 2 - 1
    n[..., 2] = np.sqrt(np.clip(1 - n[..., 0] ** 2 - n[..., 1] ** 2, 0, 1))
    light = 0.95 + 0.35 * (n @ render3d.KEY - render3d.KEY[2])
    emi = np.asarray(TEX("UnitHajimariSougen", "UnitHajimariSougenAZenKabeMat_Emi").crop(box)).astype(float)[..., :3]
    rgb = alb * light[..., None] + emi * 0.8
    im = Image.fromarray(np.dstack([rgb.clip(0, 255), np.full(rgb.shape[:2], 255)]).astype(np.uint8), "RGBA")
    return _fit(im, k, T, T)


@lru_cache(maxsize=None)
def _fringe(k):
    T = 16 * k
    src = TEX("MapObjHajimariSougen", "MapObjHajimariSougenKazariObiAMat_Alb").crop((0, 0, 256, 150))
    return _fit(src, k, T, max(1, round(T * 150 / 256)))


def ground(k, role, vk=0):
    T = 16 * k
    E = T - 1
    im = _wall_cell(k, vk).copy()
    if "top" in role:
        # contact shadow of the grass edge on the wall (ambient occlusion), then the leaves, then the lit top
        a = np.asarray(im).astype(float)
        y = np.arange(T)[:, None, None]
        a[..., :3] *= 1 - 0.45 * np.clip(1 - (y - 6 * k) / (6.0 * k), 0, 1)
        im = Image.fromarray(a.clip(0, 255).astype(np.uint8), "RGBA")
        im.alpha_composite(_fringe(k), (0, k))
        d = ImageDraw.Draw(im)
        d.rectangle([0, 0, E, 2 * k - 1], fill=(120, 190, 70, 255))
        d.rectangle([0, 0, E, k - 1], fill=(170, 222, 112, 255))
    a = np.asarray(im).astype(float)
    if "left" in role:
        a[:, :2 * k, :3] *= 0.7
    if "right" in role:
        a[:, T - 2 * k:, :3] *= 0.7
    if "bottom" in role:
        a[T - 2 * k:, :, :3] *= 0.7
    return Image.fromarray(a.clip(0, 255).astype(np.uint8), "RGBA")


# ------------------------------------------------------------------------------------------------ far layer
SKY_TOP, SKY_LOW = (110, 186, 246), (205, 234, 244)      # measured W1-1 sky, top / horizon


def _cut(name, box, h, k, erase=()):
    im = TEX("DVHajimariSougen", name).copy()
    for e in erase:
        im.paste((0, 0, 0, 0), e)
    im = im.crop(box)
    im = im.crop(im.getbbox())
    return im.resize((max(1, round(im.width * h * k / im.height)), h * k), Image.LANCZOS)


def _grade(im, mul=(1, 1, 1), add=(0, 0, 0), haze=0.0, hz=(205, 234, 244)):
    a = np.asarray(im).astype(float)
    a[..., :3] = a[..., :3] * np.array(mul) + np.array(add)
    a[..., :3] = a[..., :3] * (1 - haze) + np.array(hz, float) * haze
    return Image.fromarray(a.clip(0, 255).astype(np.uint8), "RGBA")


def wrap_composite(im: Image.Image, top: Image.Image, xy) -> None:
    """alpha_composite that wraps sideways: a far layer is tiled side by side in the game (Backdrop::drawLayers), so a
    piece hanging over one edge must come back in at the other, or the tiles show a hard seam (b6: Wonder Autumn's
    cut cloud at x 0)."""
    x, y = int(xy[0]) % im.width, int(xy[1])
    im.alpha_composite(top, (x, y))                                # clipped at the right edge
    if x + top.width > im.width:
        im.alpha_composite(top, (0, y), (im.width - x, 0))         # the overhang comes back in at the left


def _hills(W, H, k, y0, amp, col_top, col_low, seed, step):
    rng = np.random.default_rng(seed)
    xs = np.arange(W)
    top = np.full(W, float(y0))
    for c in range(-step, W + step, step):
        r = step * rng.uniform(0.7, 1.1)
        h = amp * rng.uniform(0.6, 1.0)
        dx = (xs - c + W / 2) % W - W / 2   # wrapped distance: the hill line is periodic, so tiled copies meet (b6 seam)
        bump = h * np.sqrt(np.clip(1 - (dx / r) ** 2, 0, 1))
        top = np.minimum(top, y0 - bump)
    yy = np.arange(H)[:, None]
    inside = yy >= top[None, :]
    t = np.clip((yy - top[None, :]) / max(1.0, amp * 1.5), 0, 1)[..., None]
    rgb = np.array(col_top, float) * (1 - t) + np.array(col_low, float) * t
    rim = np.clip(1 - (yy - top[None, :]) / (2.0 * k), 0, 1)[..., None]       # lit crest
    rgb = rgb * (1 - 0.5 * rim) + 255 * 0.5 * rim
    a = np.dstack([rgb, inside * 255.0])
    return Image.fromarray(a.clip(0, 255).astype(np.uint8), "RGBA")


def far_background(k):
    """W1-1's real background (scene3d.panorama: the course map's distant-view pieces, palette light and fog);
    the hand-made layer below if the course map is not there."""
    course = RAW.parent / "raw" / "BancMapUnit" / "Course001_Main.bcett.byml.zs"
    if course.exists():
        import actors
        import scene3d
        actors.RAW = RAW
        return scene3d.panorama(course, k)
    return far_background_simple(k)


def far_background_simple(k):
    W, H = 512 * k, 432 * k
    t = np.linspace(0, 1, H)[:, None, None] ** 1.2
    sky = np.array(SKY_TOP, float) * (1 - t) + np.array(SKY_LOW, float) * t
    im = Image.fromarray(np.dstack([np.repeat(sky, W, 1), np.full((H, W), 255.0)]).astype(np.uint8), "RGBA")

    # big soft clouds (CloudHajimariSougenA mask), lit from above
    m = TEX("CloudHajimariSougenA", "CloudHajimariSougenAMat_OP").getchannel("R")
    m = m.crop(m.getbbox())
    for cx, cy, s in ((-30, 150, 0.36), (300, 175, 0.26), (150, 40, 0.16), (420, 20, 0.2)):
        mm = m.resize((int(m.width * s * k), int(m.height * s * k)), Image.LANCZOS)
        g = np.linspace(1.0, 0.86, mm.height)[:, None]
        rgb = np.dstack([np.full(mm.size[::-1], 255.0) * g, np.full(mm.size[::-1], 255.0) * g,
                         np.full(mm.size[::-1], 255.0) * (0.03 + g * 0.97)])
        cl = Image.fromarray(np.dstack([rgb, np.asarray(mm, float)]).clip(0, 255).astype(np.uint8), "RGBA")
        wrap_composite(im, cl, (cx * k, cy * k))

    ground_y = H - 34 * k
    # distant pipe-rock plateaus (MiddleIwaB, grey in the file): pastel pink-lilac, lit top, hazed (guess vs W1-1)
    pil = _cut("DVHajimariSougenMiddleIwaBMat_Alb", (16, 76, 556, 1024), 100, k)
    a = np.asarray(pil).astype(float)
    g = np.linspace(1.12, 0.86, a.shape[0])[:, None, None]
    a[..., :3] = (a[..., :3] / 180.0) * np.array([226, 190, 212], float) * g
    pil = _grade(Image.fromarray(a.clip(0, 255).astype(np.uint8), "RGBA"), haze=0.35)
    pil2 = pil.resize((pil.width * 2 // 3, pil.height * 2 // 3), Image.LANCZOS)
    for x in (150, 470):
        wrap_composite(im, pil2, (x * k, ground_y - pil2.height + 4 * k))
    for x in (300, -20):
        wrap_composite(im, pil, (x * k, ground_y - pil.height + 10 * k))
    # rolling hills: far pale mint, near grass green (ours, coloured from the W1-1 hills)
    im.alpha_composite(_hills(W, H, k, ground_y - 6 * k, 46 * k, (170, 222, 196), (130, 200, 170), 3, 90 * k))
    im.alpha_composite(_hills(W, H, k, ground_y + 6 * k, 30 * k, (150, 214, 110), (96, 176, 80), 7, 70 * k))
    # flower field (ours, coloured like W1-1's white / blue / pink field): soft dots on a pale band
    d = ImageDraw.Draw(im)
    d.rectangle([0, ground_y, W, H], fill=(214, 236, 238, 255))
    rng = np.random.default_rng(11)
    for _ in range(900):
        x, y = rng.uniform(0, W), ground_y - 4 * k + rng.uniform(0, 30 * k)
        r = rng.uniform(1.0, 2.4) * k
        c = [(255, 255, 255), (170, 200, 255), (255, 205, 230), (235, 245, 255)][rng.integers(4)]
        d.ellipse([x - r, y - r * 0.7, x + r, y + r * 0.7], fill=c + (255,))
    return im.filter(ImageFilter.SMOOTH) if k == 2 else im


def platform_body(k):
    a = np.asarray(_wall_cell(k, 1)).astype(float)
    a[..., :3] *= 1.12
    return Image.fromarray(a.clip(0, 255).astype(np.uint8), "RGBA")


# ------------------------------------------------------------------------------------------------ ground decorations
# The ground decorations (bushes / flowers the theme scatters on the ground, Backdrop "Background" set) in Wonder art:
# NSMBU's Background.sprite rects (the BaseTheme's, so every decoration name still resolves) repainted with the
# Grassland's own decoration textures (MapObjHajimariSougenKazariJimen*). 2026-12-01: NSMBU's big bright leafy plant
# hid small Mario at the 1-1 start; Wonder's bushes are darker, a bit smaller and sit behind him.
_DECO_TEX = "MapObjHajimariSougenKazariJimen"
DECO = {  # animation -> (texture suffix, texel box, height fraction of the rect, brightness)
    "Bush1": ("SigemiMat_Alb", (0, 0, 512, 512), 0.72, 1.55),   # the raw leaf albedo is unlit: lit here (Anthony:
    "Bush3": ("SigemiBMat_Alb", (232, 280, 488, 480), 0.5, 1.4),  # the 0.85 bush read almost black in game)
    "Bush2": ("HanaCMat_Alb", (248, 338, 498, 448), 0.95, 0.9),
    "Flower1": ("HanaAMat_Alb", (16, 20, 126, 130), 0.8, 1.0),
    "Flower2": ("HanaAMat_Alb", (166, 260, 276, 390), 0.8, 1.0),
    "Flower3": ("HanaCMat_Alb", (36, 120, 124, 192), 0.8, 1.0),
}


def _deco_piece(name, w, h, frame_i, k):
    suf, box, hf, bright = DECO[name]
    src = TEX("MapObjHajimariSougen", _DECO_TEX + suf).crop(box)
    src = src.crop(src.getbbox())
    th = max(2, round(h * hf))
    tw = min(w - 4, round(src.width * th / src.height))      # room for the sway
    th = round(src.height * tw / src.width)
    im = src.resize((max(1, tw), max(1, th)), Image.LANCZOS)
    a = np.asarray(im).astype(float)
    a[..., :3] *= bright
    if name.startswith("Bush"):                               # lit from above, like the game's light: bright top
        g = np.linspace(1.18, 0.8, a.shape[0])[:, None, None]
        a[..., :3] *= g
    im = Image.fromarray(a.clip(0, 255).astype(np.uint8), "RGBA")
    sway = np.sin(frame_i / 6.0 * 2 * np.pi) * 0.06           # a gentle sway across the animation frames
    im = im.transform(im.size, Image.AFFINE, (1, sway, -sway * im.height, 0, 1, 0), Image.BICUBIC)
    out = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    out.alpha_composite(im, ((w - im.width) // 2, h - im.height))
    return out


def decorations(nsmbu_sprite_dir, out_dir):
    import json
    from pathlib import Path
    nd, od = Path(nsmbu_sprite_dir), Path(out_dir)
    meta = json.loads((nd / "Background.sprite").read_text(encoding="utf-8-sig"))
    rects = [tuple(map(int, f["Rect"].split())) for f in meta["Frames"]]
    anims = {a["Name"]: [int(x) for x in a["Frames"].split(",")] for a in meta.get("NamedAnimations", [])}
    for k, suffix in ((1, ""), (2, "@2x")):
        src = nd / f"Background{suffix}.png"
        if not src.exists():
            continue
        sheet = Image.open(src).convert("RGBA")
        s = sheet.width / Image.open(nd / "Background.png").width
        for name in DECO:
            for i, f in enumerate(anims.get(name, [])):
                x0, y0, x1, y1 = (round(v * s) for v in rects[f])
                sheet.paste((0, 0, 0, 0), (x0, y0, x1, y1))
                sheet.alpha_composite(_deco_piece(name, x1 - x0, y1 - y0, i, k), (x0, y0))
        sheet.save(od / f"Background{suffix}.png", optimize=True)
    (od / "Background.sprite").write_text(json.dumps(meta, indent="\t"), encoding="utf-8")
