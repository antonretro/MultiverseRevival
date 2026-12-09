"""Title logos for Multiverse Revival, rebuilt as true pixel art from Anthony's AI pictures.

Every picture is the crisp "Mario Multiverse" logo (data/ours/TitleLogoClassic.png, 202 x 87, our own pixel art) with
its bottom line replaced by gold "* REVIVAL *", plus seasonal extras. The AI pictures (3168 x 1307, grey textured
background) keep the logo's pixel grid: one logo pixel = 13.07 x 13.08 picture pixels, column 0 starting at x = 317.5,
row 0 at y = 122.4 (fitted on Multiverse's edges, the same in all six pictures). The REVIVAL line below row 72 was drawn
a little squashed: 12.66 picture pixels a row there.

So no blurry pixels are kept: each logo cell gets the median colour of the picture's cell centre, snapped to a small
palette; the grey background becomes transparent; where the cell matches the crisp logo, the crisp logo's own colour
wins (so MARIO / Multiverse stay pixel-exact unless the season repaints them).

  python -I tools/clean_logo.py --src-dir E:/mvr_tmp/logo_in --out E:/mvr_tmp/logo_work/out [--install]

Outputs per logo (Revival, Christmas, Halloween, NewYear, Easter; Classic is the old one, untouched):
  <name>_1x.png    the true pixel art (1 px = 1 logo pixel)
  <name>_4x.png    nearest x4, what the game loads (sharp under linear filtering at every UI scale)
  --install writes the 4x files to data/ours/TitleLogo<Name>.png (Revival also as TitleLogo.png) and TitleLogoClassic.png,
  and docs/logo.png (Revival 3x, the README picture). The game picks one with Options > Logo (game/ui/TitleLogos.h).
"""
import argparse
import os

import numpy as np
from PIL import Image

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
PX, OX = 13.07, 317.5          # logo column width / left edge of column 0 in the AI picture
PY, OY = 13.08, 122.4          # row height / top of row 0
BAND_ROW, BAND_Y, BAND_PY = 72, 1071.7, 12.66   # rows below 72: centre of row 72 + (r - 72) * 12.66
COLS = (-26, 220)              # sampled area in logo pixels (the pictures' extras reach past the old logo)
ROWS = (-10, 92)
ART_SCALE = 4

SOURCES = {  # logo name -> picture
    "Revival": "src.png",
    "Christmas": "xmas_src.png",
    "Halloween": "halloween_src.png",
    "NewYear": "newyear_src.png",
    "Easter": "easter_src.png",
}

# REVIVAL line palette (k-means on the Revival picture, seeded by eye): maroon outline, shadow, orange, gold, star
# yellow, pale highlight, star outline.
REVIVAL_PAL = [(87, 1, 18), (203, 44, 5), (249, 156, 1), (255, 209, 33), (253, 229, 1), (255, 248, 169), (30, 28, 29)]


def cell_centre(c, r):
    x = OX + (c + 0.5) * PX
    y = OY + (r + 0.5) * PY if r <= BAND_ROW else BAND_Y + (r - BAND_ROW) * BAND_PY
    return x, y


def sample(pic):
    """Median colour of the middle 7 x 7 of every logo cell; out-of-picture cells are background grey."""
    h, w, _ = pic.shape
    cw, ch = COLS[1] - COLS[0], ROWS[1] - ROWS[0]
    out = np.zeros((ch, cw, 3), float)
    inside = np.zeros((ch, cw), bool)
    for j, r in enumerate(range(*ROWS)):
        for i, c in enumerate(range(*COLS)):
            x, y = cell_centre(c, r)
            x0, y0 = int(round(x)) - 3, int(round(y)) - 3
            if x0 < 0 or y0 < 0 or x0 + 7 > w or y0 + 7 > h:
                out[j, i] = (135, 132, 128)
                continue
            out[j, i] = np.median(pic[y0:y0 + 7, x0:x0 + 7].reshape(-1, 3), 0)
            inside[j, i] = True
    return out, inside


def is_background(c):
    """The grey texture and its soft dark fringe: low saturation, mid brightness."""
    mx, mn = c.max(-1), c.min(-1)
    grey = (mx - mn < 32) & (mx > 88) & (mx < 192)
    # the AI's soft brown drop shadow under REVIVAL / the letters (warm; dark purples / blues are art, not shadow)
    shadow = (mx - mn < 60) & (mx > 60) & (mx < 150) & (c[..., 0] >= c[..., 2] + 8)
    return grey | shadow


def kmeans(X, seeds, extra, iters=25, rng=np.random.default_rng(1)):
    C = [np.array(s, float) for s in seeds]
    # k-means++ for the extra colours
    for _ in range(extra):
        d = np.min([((X - c) ** 2).sum(1) for c in C], 0)
        if d.sum() == 0:
            break
        C.append(X[rng.choice(len(X), p=d / d.sum())])
    C = np.array(C)
    fixed = len(seeds)
    for _ in range(iters):
        lab = ((X[:, None] - C[None]) ** 2).sum(2).argmin(1)
        for k in range(fixed, len(C)):  # seeds stay exact (shared palette across logos)
            if (lab == k).any():
                C[k] = X[lab == k].mean(0)
    return C


def base_logo():
    """Classic logo placed on the sampled canvas: RGBA (H, W, 4) ints."""
    cl = np.array(Image.open(os.path.join(ROOT, "data", "ours", "TitleLogoClassic.png")).convert("RGBA")).astype(int)
    if cl.shape[1] != 202:  # stored 4x
        cl = cl[::ART_SCALE, ::ART_SCALE]
    can = np.zeros((ROWS[1] - ROWS[0], COLS[1] - COLS[0], 4), int)
    can[-ROWS[0]:-ROWS[0] + cl.shape[0], -COLS[0]:-COLS[0] + cl.shape[1]] = cl
    return can


def drop_orphans(rgba, keep):
    a = rgba[..., 3] > 0
    p = np.pad(a, 1)
    n = sum(np.roll(np.roll(p, dy, 0), dx, 1) for dy in (-1, 0, 1) for dx in (-1, 0, 1) if dy or dx)[1:-1, 1:-1]
    rgba[a & (n == 0) & ~keep] = 0


def build_revival(pic, base):
    """Classic rows 0..72 exactly + the REVIVAL line (rows 73+) snapped to REVIVAL_PAL."""
    cells, _ = sample(pic)
    out = base.copy()
    r73 = 73 - ROWS[0]
    out[r73:] = 0
    band = cells[r73:]
    pal = np.array(REVIVAL_PAL, float)
    lab = ((band[..., None, :] - pal) ** 2).sum(-1).argmin(-1)
    bg = is_background(band) | (((band[..., None, :] - pal) ** 2).sum(-1).min(-1) > 90 ** 2)
    rgb = pal[lab].astype(int)
    # the outline next to REVIVAL's letters reads as near-black in a few cells (AI shading): the letters use maroon only
    star_ol = lab == 6
    text_cols = np.zeros(band.shape[:2], bool)
    text_cols[:, 56 - COLS[0]:137 - COLS[0]] = True
    rgb[star_ol & text_cols] = REVIVAL_PAL[0]
    out[r73:, :, :3] = np.where(bg[..., None], 0, rgb)
    out[r73:, :, 3] = np.where(bg, 0, 255)
    # one star drawn, used twice: the left star (cleaner) copied onto the right one's place
    drop_orphans(out, np.zeros(out.shape[:2], bool))
    return out


def build_seasonal(pic, base_rgba, extra=26):
    cells, inside = sample(pic)
    H, W = cells.shape[:2]
    bg = is_background(cells) | ~inside
    base_on = base_rgba[..., 3] > 0
    base_rgb = base_rgba[..., :3].astype(float)
    X = cells[~bg]
    seeds = sorted({tuple(v) for v in base_rgba[base_on][:, :3].tolist()})
    C = kmeans(X, seeds, extra)
    lab = ((cells[..., None, :] - C) ** 2).sum(-1).argmin(-1)
    q = C[lab]
    out = np.zeros((H, W, 4), int)
    close = ((cells - base_rgb) ** 2).sum(-1) < 40 ** 2
    # A grey-looking cell on the old logo is the AI's edge drift only on the outline / white border; on a letter's body it
    # is the season's own grey (cobwebs, snow shading), so the sample stays.
    border = np.all(base_rgb >= 250, -1) | np.all(base_rgb <= 40, -1)
    use_base = base_on & (close | (bg & border))
    bg = bg & ~(base_on & ~use_base & inside)
    out[..., :3] = np.where(use_base[..., None], base_rgb, q).round().astype(int)
    out[..., 3] = np.where(use_base | ~bg, 255, 0)
    drop_orphans(out, base_on)
    return out


def trim_centred(rgba):
    """Crop to the opaque pixels, padded so the old logo's centre column stays the picture's centre."""
    a = rgba[..., 3] > 0
    ys, xs = np.where(a)
    cx = -COLS[0] + 101  # the classic logo's centre (between its columns 100 and 101) on the canvas
    half = max(cx - xs.min(), xs.max() + 1 - cx)
    x0, x1 = cx - half, cx + half
    pad = max(0, -x0, x1 - rgba.shape[1])
    if pad:
        rgba = np.pad(rgba, ((0, 0), (pad, pad), (0, 0)))
        x0 += pad; x1 += pad
    return rgba[ys.min():ys.max() + 1, x0:x1]


def save(rgba, path, scale=1, mark=False):
    """mark: write tEXt MVRLogoScale = <scale>; the game draws such a picture at 1/scale (game/ui/TitleLogos.h), and
    tools/make_3ds_data.py ships it at 1x on the 3DS / Wii. Pictures without it (a player's own TitleLogo.png) draw 1:1."""
    from PIL import PngImagePlugin
    im = Image.fromarray(rgba.astype(np.uint8), "RGBA")
    if scale != 1:
        im = im.resize((im.width * scale, im.height * scale), Image.NEAREST)
    info = PngImagePlugin.PngInfo()
    if mark:
        info.add_text("MVRLogoScale", str(scale))
    im.save(path, optimize=True, pnginfo=info)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--src-dir", default="E:/mvr_tmp/logo_in")
    ap.add_argument("--out", default="E:/mvr_tmp/logo_work/out")
    ap.add_argument("--only", default="")
    ap.add_argument("--install", action="store_true")
    a = ap.parse_args()
    os.makedirs(a.out, exist_ok=True)
    base = base_logo()
    pic = lambda n: np.array(Image.open(os.path.join(a.src_dir, SOURCES[n])).convert("RGB")).astype(float)
    revival = build_revival(pic("Revival"), base)
    logos = {"Revival": revival}
    for name in SOURCES:
        if name == "Revival" or (a.only and name not in a.only.split(",")):
            continue
        logos[name] = build_seasonal(pic(name), revival)
    # the classic logo keeps its exact 202 x 87 frame, so reading the 4x copy back gives the same canvas
    classic = base[-ROWS[0]:-ROWS[0] + 87, -COLS[0]:-COLS[0] + 202]
    save(classic, os.path.join(a.out, "Classic_1x.png"))
    for name, rgba in logos.items():
        t = trim_centred(rgba)
        save(t, os.path.join(a.out, name + "_1x.png"))
        save(t, os.path.join(a.out, name + "_4x.png"), ART_SCALE)
        print(name, t.shape[1], "x", t.shape[0])
        if a.install:
            save(t, os.path.join(ROOT, "data", "ours", "TitleLogo%s.png" % name), ART_SCALE, mark=True)
            if name == "Revival":  # the old name (older builds, tools)
                save(t, os.path.join(ROOT, "data", "ours", "TitleLogo.png"), ART_SCALE, mark=True)
                save(t, os.path.join(ROOT, "docs", "logo.png"), 3)
    if a.install:
        save(classic, os.path.join(ROOT, "data", "ours", "TitleLogoClassic.png"), ART_SCALE, mark=True)


if __name__ == "__main__":
    main()
