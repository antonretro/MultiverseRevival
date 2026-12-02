#!/usr/bin/env python3
"""Yellow Toad in the Peach slot, for styles with no real Peach art (the NSMBWii / NSMBU 4th player). The style's own REAL Toad sheets
are copied as Peach<Form> with ONLY the blue turned yellow (Anthony: just the blue); red, white, skin and browns stay.
Styles that already have a Peach sheet (real art) are left alone. Derived art: data folders only, never git. --log lists created files.
  python tools/make_yellow_toad.py --data "<Data/Classic 2019>" [--data ...] --log made.txt [--dry-run]
"""
import argparse, colorsys, os, shutil, sys
from PIL import Image


def yellow(img):
    img = img.convert('RGBA'); px = img.load()
    for y in range(img.height):
        for x in range(img.width):
            r, g, b, a = px[x, y]
            if a == 0: continue
            h, s, v = colorsys.rgb_to_hsv(r / 255, g / 255, b / 255)
            if s > 0.3 and 0.5 < h < 0.72:  # only the blue (cap / vest): the red spots, white, skin and browns stay
                nr, ng, nb = colorsys.hsv_to_rgb(0.15, min(1.0, 0.85 + 0.0 * s), min(1.0, v * 1.05 + 0.1))
                px[x, y] = (round(nr * 255), round(ng * 255), round(nb * 255), a)
    return img


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--data', action='append', required=True); ap.add_argument('--log'); ap.add_argument('--dry-run', action='store_true')
    a = ap.parse_args()
    log = open(a.log, 'a', encoding='utf-8') if a.log and not a.dry_run else None
    n = 0
    for d in a.data:
        gt = os.path.join(d, 'Resources', 'GameThemes')
        if not os.path.isdir(gt): continue
        for st in sorted(os.listdir(gt)):
            sd = os.path.join(gt, st, 'Sprite')
            if not os.path.isdir(sd) or st in ('SM64', 'Wonder'): continue
            if any(f.startswith('Peach') and f.endswith('.sprite') for f in os.listdir(sd)): continue
            forms = [f[4:-7] for f in os.listdir(sd) if f.startswith('Toad') and f.endswith('.sprite')]
            for form in forms:
                if not os.path.exists(os.path.join(sd, 'Toad' + form + '.png')): continue
                print(('would make' if a.dry_run else 'making'), f'{st}: Peach{form} = Yellow Toad')
                if a.dry_run: continue
                files = []
                for suf, rec in ((('.sprite'), False), ('.png', True), ('@2x.png', True), ('Mask.png', False)):
                    s = os.path.join(sd, 'Toad' + form + suf)
                    if not os.path.exists(s): continue
                    t = os.path.join(sd, 'Peach' + form + suf)
                    if rec: yellow(Image.open(s)).save(t)
                    else: shutil.copyfile(s, t)
                    files.append(t)
                if log: log.write('\n'.join(files) + '\n'); log.flush()
                n += 1
    print(n, 'sheet(s)', 'would be made' if a.dry_run else 'made')


if __name__ == '__main__':
    sys.exit(main())
