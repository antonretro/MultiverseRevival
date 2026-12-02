#!/usr/bin/env python3
"""Toad and Peach sheets for styles that have a Mario but no Toad / Peach of their own (Beta 5, docs/character_coverage.md).

Same idea as make_luigi_sheets.py (the style's own Mario frames, same frame set, animations, masks and @2x), recoloured with
the character's palette:
  Toad  : the red cap / shirt becomes white (the mushroom cap), blue stays (the vest), skin and brown (shoes) stay.
  Peach : the red becomes pink (dress), the blue becomes light pink, the dark browns (cap hair, shoes) become blond.
This is a palette redraw, not new frames: it keeps each style's proportions and palette feel. Derived art: it goes only into the
data folders (or --out), never into git. Every created file is listed in --log.

  python tools/make_character_sheets.py --data "<...>/Data/Classic 2019" --character Toad --log made.txt [--out DIR] [--style SMB3]
  python tools/make_character_sheets.py --data "<...>/Data/Styles" --packs --character Peach
"""
import argparse, colorsys, os, shutil, sys
from PIL import Image


def toad(h, s, v):
    if s > 0.35 and (h < 0.04 or h > 0.94):          # red -> white cap
        return 0.58, 0.06, max(v, 0.92)
    if 0.5 < h < 0.72 and s > 0.3:                    # blue vest: a touch bluer
        return h, min(1.0, s * 1.1), v
    return None


def peach(h, s, v):
    if s > 0.35 and (h < 0.04 or h > 0.94):          # red -> pink dress
        return 0.93, s * 0.55, max(v, 0.9)
    if 0.5 < h < 0.72 and s > 0.3:                    # blue -> light pink
        return 0.94, s * 0.35, max(v, 0.92)
    if 0.03 < h < 0.13 and s > 0.4 and v < 0.7:       # dark brown (hair / shoes) -> blond
        return 0.14, 0.7, min(1.0, v + 0.35)
    return None


CHARACTERS = {'Toad': toad, 'Peach': peach}


def recolor(img, rule):
    img = img.convert('RGBA')
    px = img.load()
    for y in range(img.height):
        for x in range(img.width):
            r, g, b, a = px[x, y]
            if a == 0:
                continue
            res = rule(*colorsys.rgb_to_hsv(r / 255, g / 255, b / 255))
            if res:
                nr, ng, nb = colorsys.hsv_to_rgb(res[0] % 1.0, max(0, min(1, res[1])), max(0, min(1, res[2])))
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
    ap.add_argument('--data', required=True)
    ap.add_argument('--character', required=True, choices=sorted(CHARACTERS))
    ap.add_argument('--out')
    ap.add_argument('--style')
    ap.add_argument('--packs', action='store_true')
    ap.add_argument('--dry-run', action='store_true')
    ap.add_argument('--log', help='append every created file to this list')
    a = ap.parse_args()
    rule = CHARACTERS[a.character]
    made = 0
    log = open(a.log, 'a', encoding='utf-8') if a.log and not a.dry_run else None
    for st, d in sprite_dirs(a.data, a.packs):
        if a.style and st != a.style:
            continue
        forms = [f[5:-7] for f in os.listdir(d) if f.startswith('Mario') and f.endswith('.sprite')]
        for form in sorted(forms):
            src_png = os.path.join(d, f'Mario{form}.png')
            if not os.path.exists(src_png) or os.path.exists(os.path.join(d, f'{a.character}{form}.sprite')):
                continue
            outdir = os.path.join(a.out, st, 'Sprite') if a.out else d
            print(('would make' if a.dry_run else 'making'), f'{st}: {a.character}{form}')
            if a.dry_run:
                continue
            os.makedirs(outdir, exist_ok=True)
            files = []

            def put(name, writer):
                p = os.path.join(outdir, name)
                writer(p)
                files.append(p)

            put(f'{a.character}{form}.sprite', lambda p: shutil.copyfile(os.path.join(d, f'Mario{form}.sprite'), p))
            put(f'{a.character}{form}.png', lambda p: recolor(Image.open(src_png), rule).save(p))
            hd = os.path.join(d, f'Mario{form}@2x.png')
            if os.path.exists(hd):
                put(f'{a.character}{form}@2x.png', lambda p: recolor(Image.open(hd), rule).save(p))
            mask = os.path.join(d, f'Mario{form}Mask.png')
            if os.path.exists(mask):
                put(f'{a.character}{form}Mask.png', lambda p: shutil.copyfile(mask, p))
            if log:
                log.write('\n'.join(files) + '\n')
            made += 1
    print(f'{made} sheet(s) {"would be " if a.dry_run else ""}made')


if __name__ == '__main__':
    sys.exit(main())
