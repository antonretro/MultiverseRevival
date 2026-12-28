"""Ep 6's clown cars, sharp: Wonder's own model of Bowser Jr.'s car (EnemyKoopaJrClown), rendered from Anthony's own dump like
art/wonder_bill.py. The game's NSMBU sprites (74 px wide) went blurry in the kart race. Same view as those sprites: turned a little,
no propeller. The fire car (Vehicle frame 35) has no model of its own: the same car in its colours, with the flames traced from its sprite.

    python -I tools/wonder/switch_romfs.py extract <Wonder.xci> <raw dir> 'Model/EnemyKoopaJrClown*.bfres.zs'
    python -I art/wonder_clown.py <tools/wonder folder> <raw dir>                      # -> out/ep06_assets/clown/{white,fire}.png

The pictures are Nintendo's: they stay in out/ (git-ignored)."""
import os
import sys
from pathlib import Path

import numpy as np
from PIL import Image, ImageFilter

sys.dont_write_bytecode = True
HERE = os.path.dirname(os.path.abspath(__file__))
YAW, W = 33, 720
LOOK = dict(ambient=.84, diffuse=.42, rim=.2, spec=.4, shininess=22, bands=0, outline_px=0, key=(-.15, .8, .58), tone=(1, 1, 1))
FIRE = 35


def car(actors, fire):
    import render3d
    a = actors.Actor('EnemyKoopaJrClown', yaw=0, pitch=0)
    if fire:
        for n in list(a.tex):
            if 'BodyMat_Alb' in n or 'FacialMat_Alb' in n:
                t = a.tex[n]; r, g, b = t[..., 0].copy(), t[..., 1].copy(), t[..., 2].copy()
                gr = g > r + .06
                grey = ~gr & (np.abs(r - b) < .08)
                lum = (r + g + b) / 3
                for k, (y, d) in enumerate(((1.12, 1.1), (1.02, .12), (.13, .14))):
                    t[..., k] = np.where(grey, np.clip(lum * y, 0, 1), np.where(gr, np.clip(g * d, 0, 1), t[..., k]))
    parts, mats = a.parts(a.pose(None, 0))                     # facing the camera, every piece in its place
    th = np.radians(YAW)
    turn = np.array([[np.cos(th), 0, np.sin(th)], [0, 1, 0], [-np.sin(th), 0, np.cos(th)]])
    body = actors.Actor('EnemyKoopaJrClown').tex['KoopaJrClownBodyMat_Alb']
    done = []
    for (p, n, uv, col, tris, mid), m in zip(parts, a.shapes):
        p = p.copy()
        if 'Eye' in m['shape']:                                # they sit under the skin in the file: out by a little
            p = p * np.array([1.0, 1.25, 1.0]) + np.array([0, -.06, .14])
        elif 'BodyMat' in m['shape']:
            h, w = body.shape[:2]
            c = body[np.mod((uv[:, 1] * h).astype(int), h), np.mod((uv[:, 0] * w).astype(int), w)]
            prop = (c[:, 1] > c[:, 0] + .06) & (p[:, 1] < -.5)
            tris = tris[~prop[tris].any(1)]                    # no propeller, like the sprite
        done.append((p @ turn.T, n @ turn.T, uv, col, tris, mid))
    pts = np.concatenate([q[0][np.unique(q[4])] for q in done])
    lo, hi = pts.min(0), pts.max(0)
    g = render3d.rasterize(done, (lo[0], lo[1], hi[0], hi[1]), W / (hi[0] - lo[0]), ss=2)
    im = render3d.shade(g, mats, **LOOK).convert('RGBA')
    return im.crop(im.getbbox())


def flames(im):
    """The sprite's flames on the car: how far each pixel is from yellow to red (G / R), enlarged smoothly, then cut into line and fill."""
    sys.path.insert(1, os.path.join(HERE, '..'))
    from mvanim import assets as A
    s = np.asarray(A.hd_sheet('Vehicle', 'NSMBU').frame(FIRE)[0]).astype(float)
    q = s[..., 1] / np.maximum(s[..., 0], 1)
    h, w = q.shape
    q[s[..., 3] < 200] = 1
    q[:11] = 1                                                 # the rim
    yy, xx = np.mgrid[:h, :w]
    q[(xx > w * .515) & (yy > h * .5)] = 1                     # the mouth
    q[(xx > w * .385) & (yy < h * .5)] = 1                     # the eyes and cheeks
    q[(xx > w * .515)] = 1
    big = np.asarray(Image.fromarray((np.clip(q, 0, 1) * 255).astype(np.uint8)).resize(im.size, Image.BICUBIC)
                     .filter(ImageFilter.GaussianBlur(W / w * .32))).astype(float) / 255
    cut = lambda at, soft: np.clip((at - big) / soft + .5, 0, 1)[..., None]
    fill, line = cut(.86, .05), cut(.52, .05)
    a = np.asarray(im).astype(float)
    lum = a[..., :3].max(-1, keepdims=True) / 255
    rgb = a[..., :3] * (1 - fill) + np.array([255, 150, 20]) * lum * fill
    rgb = rgb * (1 - line) + np.array([226, 24, 30]) * lum * line
    return Image.fromarray(np.dstack([rgb, a[..., 3]]).clip(0, 255).astype(np.uint8), 'RGBA')


def main():
    sys.path.insert(0, sys.argv[1])
    import actors
    actors.RAW = Path(sys.argv[2])
    out = os.path.join(HERE, '..', 'out', 'ep06_assets', 'clown')
    os.makedirs(out, exist_ok=True)
    car(actors, False).save(os.path.join(out, 'white.png'))
    f = flames(car(actors, True)); f.save(os.path.join(out, 'fire.png'))
    print(f.size)


if __name__ == '__main__':
    main()
