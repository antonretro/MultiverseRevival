#!/usr/bin/env python3
"""HD (@2x) partners for low-res character sheets in an HD style (Anthony, ship 62: "why is NSMBWii Toad like the DS Toad? So low
res"). NSMBWii and NSMBU ship MarioSmall@2x / MarioBig@2x, but their Toad is the NSMB (DS) sheet with no @2x, so he looked blurry and
low-res next to HD Mario. No HD Toad art exists in any data folder or pack, so this makes the @2x partner with Scale2x (EPX, the classic
pixel-art upscaler: diagonal edges get a clean step instead of a blocky 2x2), alpha-aware. The game draws @2x partners smoothly
(TextureCache hdPartners). Masks are upscaled with nearest (they are shape masks). Derived art: data folders only, never git.
The list of files written goes to --log.

  python tools/make_hd_partner.py --dir "<...>/GameThemes/NSMBWii/Sprite" --name ToadSmall --name YellowToadSmall [--log made.txt]
"""
import argparse, os, sys
from PIL import Image


def scale2x(img):
    img = img.convert('RGBA')
    w, h = img.size
    src = img.load()
    out = Image.new('RGBA', (w * 2, h * 2))
    dst = out.load()

    def px(x, y):
        return src[min(max(x, 0), w - 1), min(max(y, 0), h - 1)]

    def same(a, b):  # fully transparent pixels count as equal whatever their colour
        return a == b or (a[3] == 0 and b[3] == 0)

    for y in range(h):
        for x in range(w):
            p, a, b, c, d = px(x, y), px(x, y - 1), px(x + 1, y), px(x - 1, y), px(x, y + 1)
            e0 = e1 = e2 = e3 = p
            if not same(a, d) and not same(c, b):
                if same(c, a): e0 = c
                if same(a, b): e1 = b
                if same(c, d): e2 = c
                if same(d, b): e3 = b
            dst[2 * x, 2 * y], dst[2 * x + 1, 2 * y], dst[2 * x, 2 * y + 1], dst[2 * x + 1, 2 * y + 1] = e0, e1, e2, e3
    return out


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--dir', action='append', required=True)
    ap.add_argument('--name', action='append', required=True)
    ap.add_argument('--log')
    ap.add_argument('--force', action='store_true', help='also replace an existing @2x')
    a = ap.parse_args()
    log = open(a.log, 'a', encoding='utf-8') if a.log else None
    for d in a.dir:
        for n in a.name:
            src = os.path.join(d, n + '.png')
            if not os.path.exists(src):
                continue
            jobs = [(src, os.path.join(d, n + '@2x.png'), scale2x)]
            m = os.path.join(d, n + 'Mask.png')
            if os.path.exists(m):
                near = lambda im: im.resize((im.width * 2, im.height * 2), Image.NEAREST)
                jobs += [(m, os.path.join(d, n + 'Mask@2x.png'), near), (m, os.path.join(d, n + '@2xMask.png'), near)]
            for s, t, fn in jobs:
                if os.path.exists(t) and not a.force:
                    continue
                fn(Image.open(s)).save(t)
                print('wrote', t)
                if log:
                    log.write(t + '\n'); log.flush()


if __name__ == '__main__':
    sys.exit(main())
