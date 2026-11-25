"""SM64 style: 64-textured versions of the game's other object sheets (MapObject, Enemy, Bullet, Vehicle, Helmet,
Effect, NPC, Etc), so nothing in this style draws SMB pixels (Anthony: "no SMB art").

    python -I tools/sm64/make_sm64_sheets.py <Demo 2.1 Resources/Sprite folder>

For each sheet the Demo's .sprite (rects, offsets, names) is kept as it is; the picture is rebuilt frame by frame from
the SHAPE only: every pixel is sorted into one of a few colour regions (smoothed, so the SMB pixel detail does not
come across), each region is filled with the 64 texture whose colour is closest, tinted towards the region's colour,
then lit with a soft bevel and outlined. The things 64 really has get their own art elsewhere (items, enemies); these
cover the rest so an old level never shows SMB art. 1x and an HD partner (2x, smooth). Output: tools/sm64/cache/SM64
(env SM64_OUT), git-ignored.
"""
import json, os, sys
import numpy as np
from PIL import Image, ImageFilter

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import rom  # noqa: E402

OUT = os.environ.get('SM64_OUT', os.path.join(HERE, 'cache', 'SM64'))
# sheet name -> the image its .sprite draws (the Demo's plain / Overworld picture); written under the same name
SHEETS = {'MapObject': 'MapObject', 'Enemy': 'EnemyOverworld', 'Bullet': 'Bullet', 'Vehicle': 'Vehicle',
          'Helmet': 'Helmet', 'Effect': 'EffectOverworld', 'NPC': 'NPC', 'Etc': 'Etc'}
# 64 surfaces the regions are made of (texture, the colour family they stand for)
SURFACES = ['textures/generic/bob_textures.05800.rgba16.png',     # grass green
            'actors/warp_pipe/warp_pipe_side.rgba16.png',          # pipe green
            'textures/snow/ccm_textures.08000.rgba16.png',         # wood brown
            'textures/generic/bob_textures.01000.rgba16.png',      # red-brown checker
            'textures/fire/lll_textures.09800.rgba16.png',         # lava red / orange
            'textures/generic/bob_textures.0A800.rgba16.png',      # gold
            'textures/sky/rr_textures.07000.rgba16.png',           # white
            'textures/generic/bob_textures.02000.rgba16.png',      # grey stone
            'textures/water/jrb_textures.00800.rgba16.png',        # blue
            'textures/machine/ttc_textures.05800.rgba16.png',      # dark metal
            'textures/spooky/bbh_textures.01800.rgba16.png']       # purple


def _surfaces(size):
    out = []
    for p in SURFACES:
        t = rom.texture(p).convert('RGBA').resize((size, size), Image.BILINEAR)
        a = np.asarray(t).astype(float)[..., :3]
        out.append((a, a.reshape(-1, 3).mean(0)))
    return out


def _tile(tex, w, h):
    th, tw = tex.shape[:2]
    reps = (-(-h // th), -(-w // tw), 1)
    return np.tile(tex, reps)[:h, :w]


def reskin_frame(fr, surf, scale):
    """fr: the base frame (RGBA, already at the output scale). -> 64 version with the same alpha."""
    a = np.asarray(fr).astype(float)
    alpha = a[..., 3] / 255.0
    if alpha.max() == 0:
        return fr
    h, w = alpha.shape
    # smoothed colour, so single SMB pixels (eyes, sparkles, dither) do not survive
    soft = np.asarray(fr.convert('RGB').filter(ImageFilter.MedianFilter(3 if scale == 1 else 5))).astype(float)
    means = np.stack([m for _, m in surf])
    d = ((soft[..., None, :] - means[None, None]) ** 2).sum(-1)
    cls = d.argmin(-1)
    rgb = np.zeros((h, w, 3))
    for i, (tex, m) in enumerate(surf):
        sel = cls == i
        if not sel.any():
            continue
        t = _tile(tex, w, h)
        lum = t.mean(-1, keepdims=True) / max(m.mean(), 1.0)
        region = soft[sel].mean(0)
        rgb[sel] = (0.5 * t + 0.5 * lum * region)[sel]
    # soft bevel from the blurred shape: light from the upper left, darker underneath
    al = Image.fromarray((alpha * 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(1.2 * scale))
    b = np.asarray(al).astype(float) / 255.0
    if h >= 2 and w >= 2:
        gy, gx = np.gradient(b)
        rgb *= (1.0 + 1.6 * (gy + gx)).clip(0.6, 1.35)[..., None]
    inner = np.minimum.reduce([np.roll(alpha, 1, 0), np.roll(alpha, -1, 0), np.roll(alpha, 1, 1), np.roll(alpha, -1, 1)])
    edge = (alpha > 0.5) & (inner < 0.5)
    rgb[edge] *= 0.45
    return Image.fromarray(np.dstack([rgb.clip(0, 255), alpha * 255]).astype(np.uint8), 'RGBA')


def sheet(demo_sprite_dir, name, image, hd=2):
    meta = json.load(open(os.path.join(demo_sprite_dir, name + '.sprite'), encoding='utf-8-sig'))
    src = Image.open(os.path.join(demo_sprite_dir, image + '.png')).convert('RGBA')
    outs = []
    for k in (1, hd):
        big = src if k == 1 else src.resize((src.width * k, src.height * k), Image.NEAREST)
        surf = _surfaces(32 if k == 1 else 64)
        res = Image.new('RGBA', big.size, (0, 0, 0, 0))
        done = set()
        for f in meta['Frames']:
            r = tuple(int(float(v)) for v in str(f['Rect']).replace(',', ' ').split()) if isinstance(f.get('Rect'), str) \
                else (int(f['X']), int(f['Y']), int(f['X']) + int(f['W']), int(f['Y']) + int(f['H']))
            x0, y0, x1, y1 = (v * k for v in r)
            if (x0, y0, x1, y1) in done or x1 <= x0 or y1 <= y0:
                continue
            done.add((x0, y0, x1, y1))
            res.paste(reskin_frame(big.crop((x0, y0, x1, y1)), surf, k), (x0, y0))
        outs.append(res)
    os.makedirs(OUT, exist_ok=True)
    outs[0].save(os.path.join(OUT, image + '.png'))
    outs[1].save(os.path.join(OUT, image + '@2x.png'))
    with open(os.path.join(OUT, name + '.sprite'), 'w', encoding='utf-8', newline='\n') as fh:
        json.dump(meta, fh, indent='\t')
    return [name + '.sprite', image + '.png', image + '@2x.png']


def all_sheets(demo_sprite_dir):
    files = []
    for name, image in SHEETS.items():
        if os.path.exists(os.path.join(demo_sprite_dir, name + '.sprite')):
            files += sheet(demo_sprite_dir, name, image)
    return files


if __name__ == '__main__':
    print(all_sheets(sys.argv[1]))
