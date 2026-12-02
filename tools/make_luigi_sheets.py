#!/usr/bin/env python3
"""Luigi sheets for styles that have a Mario but no Luigi (Beta 5, character coverage, docs/character_coverage.md).

For every style folder (Resources/GameThemes/<Style>/Sprite and Styles/<Pack>/Sprite) that has Mario<Form>.sprite + .png but no
Luigi<Form>.sprite, this writes Luigi<Form>.sprite / .png (/@2x.png / Mask.png): the same frames, the red of Mario's picture turned
green (hue shift of the red hues, brightness and shading kept; skin, brown and blue stay): the usual Mario -> Luigi palette swap.
The output is DERIVED ART from the data folders: it goes only into the data folder (or --out), never into git.

  python tools/make_luigi_sheets.py --data "<...>/Data/Classic 2019" [--out DIR] [--style SMB3v3] [--dry-run]
  python tools/make_luigi_sheets.py --data "<...>/Data/Styles" --packs
"""
import argparse, colorsys, os, shutil, sys
from PIL import Image


def recolor(img):
    img = img.convert('RGBA')
    px = img.load()
    w, h = img.size
    for y in range(h):
        for x in range(w):
            r, g, b, a = px[x, y]
            if a == 0:
                continue
            hh, ss, vv = colorsys.rgb_to_hsv(r / 255, g / 255, b / 255)
            # red hues (wrapping 0): the cap and shirt. Orange / brown / skin (hue > ~0.06) stay.
            if ss > 0.35 and (hh < 0.04 or hh > 0.94):
                hh = (hh + 0.33) % 1.0  # red -> green
                nr, ng, nb = colorsys.hsv_to_rgb(hh, ss, vv)
                px[x, y] = (round(nr * 255), round(ng * 255), round(nb * 255), a)
    return img


def sprite_dirs(data, packs):
    if packs:
        for pack in sorted(os.listdir(data)):
            d = os.path.join(data, pack, 'Sprite')
            if os.path.isdir(d):
                yield pack, d
        return
    gt = os.path.join(data, 'Resources', 'GameThemes')
    if os.path.isdir(gt):
        for st in sorted(os.listdir(gt)):
            d = os.path.join(gt, st, 'Sprite')
            if os.path.isdir(d):
                yield st, d


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--data', required=True, help='a data folder (Data/<name>) or, with --packs, the Styles folder')
    ap.add_argument('--out', help='write here (mirrors <Style>/Sprite) instead of next to Mario\'s files')
    ap.add_argument('--style', help='only this style / pack')
    ap.add_argument('--packs', action='store_true')
    ap.add_argument('--dry-run', action='store_true')
    a = ap.parse_args()
    made = 0
    for st, d in sprite_dirs(a.data, a.packs):
        if a.style and st != a.style:
            continue
        forms = [f[5:-7] for f in os.listdir(d) if f.startswith('Mario') and f.endswith('.sprite')]
        for form in sorted(forms):
            src_png = os.path.join(d, f'Mario{form}.png')
            if not os.path.exists(src_png) or os.path.exists(os.path.join(d, f'Luigi{form}.sprite')):
                continue
            outdir = os.path.join(a.out, st, 'Sprite') if a.out else d
            print(('would make' if a.dry_run else 'making'), f'{st}: Luigi{form}')
            if a.dry_run:
                continue
            os.makedirs(outdir, exist_ok=True)
            shutil.copyfile(os.path.join(d, f'Mario{form}.sprite'), os.path.join(outdir, f'Luigi{form}.sprite'))
            recolor(Image.open(src_png)).save(os.path.join(outdir, f'Luigi{form}.png'))
            for suffix in ('@2x.png',):
                p = os.path.join(d, f'Mario{form}{suffix}')
                if os.path.exists(p):
                    recolor(Image.open(p)).save(os.path.join(outdir, f'Luigi{form}{suffix}'))
            mask = os.path.join(d, f'Mario{form}Mask.png')
            if os.path.exists(mask):
                shutil.copyfile(mask, os.path.join(outdir, f'Luigi{form}Mask.png'))
            made += 1
    print(f'{made} sheet(s) {"would be " if a.dry_run else ""}made')


if __name__ == '__main__':
    sys.exit(main())
