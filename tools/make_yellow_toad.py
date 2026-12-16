#!/usr/bin/env python3
"""Yellow Toad sheets (YellowToad<Form>: the NSMBWii / NSMBU 4th player, a roster slot of its own). The style's own REAL Toad sheets
are copied as YellowToad<Form> with ONLY the blue turned yellow (Anthony: just the blue); red, white, skin and browns stay.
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


MIN_BLUE = 0.03  # share of the Toad's visible pixels that must be the blue (cap spots / vest)


def blue_share(img):
    """How much of the sheet is Toad blue. A style whose 'Toad' is red (SMO, Mario Arcade), grey (SML2) or another character
    (DELTARUNE, Wario Land) has almost none: recolouring it would ship the same sprite under the Yellow Toad name, the Toad
    standing in for him, which the roster rule forbids. Those styles get no Yellow Toad (the game hides him there)."""
    img = img.convert('RGBA')
    # A red-capped Toad (SMO, Mario Arcade) has some blue (vest, eyes) but more red: his cap is red, so he is not a Blue Toad
    # and no Yellow Toad comes from him. Near-black "blue" (SML2's #000001 outline) does not count.
    seen = blue = red = 0
    for r, g, b, a in img.getdata():
        if a == 0: continue
        seen += 1
        h, s, v = colorsys.rgb_to_hsv(r / 255, g / 255, b / 255)
        if s <= 0.3 or v <= 0.2: continue
        if 0.5 < h < 0.72: blue += 1
        elif h < 0.04 or h > 0.93: red += 1
    if not seen or red > blue: return 0.0
    return blue / seen


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--data', action='append', default=[]); ap.add_argument('--packs', help='the Styles folder: each pack Sprite folder too'); ap.add_argument('--log'); ap.add_argument('--dry-run', action='store_true')
    ap.add_argument('--out', help='staging root: pack sheets go to <out>/<pack>/Sprite instead of the pack itself; the --data folders are then left alone')
    a = ap.parse_args()
    log = open(a.log, 'a', encoding='utf-8') if a.log and not a.dry_run else None
    n = 0
    dirs = []
    for d in a.data:
        gt = os.path.join(d, 'Resources', 'GameThemes')
        if os.path.isdir(gt):
            dirs += [(st, os.path.join(gt, st, 'Sprite'), None) for st in sorted(os.listdir(gt)) if st not in ('SM64', 'Wonder')]
        dirs.append(('(shared)', os.path.join(d, 'Resources', 'Sprite'), None))
    if a.out: dirs = []  # staging run: only the packs, written under --out
    if a.packs and os.path.isdir(a.packs):
        dirs += [(pk + ' (pack)', os.path.join(a.packs, pk, 'Sprite'), os.path.join(a.out, pk, 'Sprite') if a.out else None)
                 for pk in sorted(os.listdir(a.packs))]
    for st, sd, od in dirs:
        if True:
            if not os.path.isdir(sd): continue
            if any(f.startswith('YellowToad') and f.endswith('.sprite') for f in os.listdir(sd)): continue
            forms = [f[4:-7] for f in os.listdir(sd) if f.startswith('Toad') and f.endswith('.sprite')]
            small = os.path.join(sd, 'ToadSmall.png')
            if os.path.exists(small) and blue_share(Image.open(small)) < MIN_BLUE:
                print(f'skip {st}: its Toad is not blue ({blue_share(Image.open(small)):.1%} blue), no Yellow Toad')
                continue  # (shared Resources/Sprite and the packs: see --shared / --packs)
            for form in forms:
                if not os.path.exists(os.path.join(sd, 'Toad' + form + '.png')): continue
                print(('would make' if a.dry_run else 'making'), f'{st}: YellowToad{form}')
                if a.dry_run:
                    n += 1
                    continue
                files = []
                td = od or sd
                os.makedirs(td, exist_ok=True)
                for suf, rec in ((('.sprite'), False), ('.png', True), ('@2x.png', True), ('Mask.png', False)):
                    s = os.path.join(sd, 'Toad' + form + suf)
                    if not os.path.exists(s): continue
                    t = os.path.join(td, 'YellowToad' + form + suf)
                    if rec: yellow(Image.open(s)).save(t)
                    else: shutil.copyfile(s, t)
                    files.append(t)
                if log: log.write('\n'.join(files) + '\n'); log.flush()
                n += 1
    print(n, 'sheet(s)', 'would be made' if a.dry_run else 'made')


if __name__ == '__main__':
    sys.exit(main())
