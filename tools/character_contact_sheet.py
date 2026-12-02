#!/usr/bin/env python3
"""Contact sheet: every style x Mario / Luigi / Toad / Peach (the small standing frame), as the game would pick the sheet:
the style's own folder (data folders newest first, then the packs), else the shared Resources/Sprite, else Mario's.
A cell with a red corner mark used a FALLBACK (shared SMB1 hero, or Mario for a missing character). --ignore <list> pretends the
files in that list (one path per line, e.g. what make_*_sheets.py created) do not exist: the "before" sheet.
Output contains original art: keep it out of git.

  python tools/character_contact_sheet.py --root "<...>/Multiverse Revival/Data" --out sheet.png [--ignore a.txt --ignore b.txt]
"""
import argparse, json, os, sys
from PIL import Image, ImageDraw

ORDER = ['Demo 2.1', 'SML2Color', 'SM64', 'v7.25', 'SML1', 'v7.8', 'Classic 2019', 'Wonder']
CHARS = ['Mario', 'Luigi', 'Toad', 'Peach']


def frame0(sprite_path):
    raw = open(sprite_path, 'rb').read().decode('utf-8-sig', 'replace')
    try:
        j = json.loads(raw)
        x1, y1, x2, y2 = map(int, j['Frames'][0]['Rect'].split())
        return x1, y1, x2, y2
    except Exception:
        for line in raw.splitlines():
            p = line.split()
            if len(p) >= 4:
                try:
                    return tuple(int(v) for v in p[:4])
                except ValueError:
                    pass
    return None


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--root', required=True)
    ap.add_argument('--out', required=True)
    ap.add_argument('--ignore', action='append', default=[])
    a = ap.parse_args()
    ignored = set()
    for lst in a.ignore:
        for line in open(lst, encoding='utf-8'):
            line = line.strip()
            if line:
                ignored.add(os.path.normcase(os.path.abspath(line if os.path.isabs(line) or ':' in line else os.path.join(a.root, line))))

    def ok(p):
        return os.path.exists(p) and os.path.normcase(os.path.abspath(p)) not in ignored

    datas = [d for d in ORDER if os.path.isdir(os.path.join(a.root, d))]
    style_dirs = {}
    for d in datas:
        gt = os.path.join(a.root, d, 'Resources', 'GameThemes')
        if os.path.isdir(gt):
            for st in sorted(os.listdir(gt)):
                sd = os.path.join(gt, st, 'Sprite')
                if os.path.isdir(sd):
                    style_dirs.setdefault(st, []).append(sd)
    packs = os.path.join(a.root, 'Styles')
    if os.path.isdir(packs):
        for pk in sorted(os.listdir(packs)):
            sd = os.path.join(packs, pk, 'Sprite')
            if os.path.isdir(sd):
                style_dirs.setdefault(pk + ' (pack)', []).append(sd)
    shared = [os.path.join(a.root, d, 'Resources', 'Sprite') for d in datas]

    def find(c, dirs):
        for d in dirs:
            s, p = os.path.join(d, f'{c}Small.sprite'), os.path.join(d, f'{c}Small.png')
            if ok(s) and ok(p):
                return s, p
        return None

    cell_w, cell_h, scale, label_w = 36, 36, 2, 190
    styles = sorted(style_dirs, key=str.lower)
    img = Image.new('RGBA', (label_w + len(CHARS) * cell_w * scale, 14 + len(styles) * cell_h * scale // 1), (60, 70, 110, 255))
    dr = ImageDraw.Draw(img)
    for i, c in enumerate(CHARS):
        dr.text((label_w + i * cell_w * scale + 4, 1), c, fill=(255, 255, 255))
    own = {c: 0 for c in CHARS}
    for r, st in enumerate(styles):
        y0 = 14 + r * cell_h * scale
        dr.text((4, y0 + 4), st, fill=(255, 255, 255))
        for i, c in enumerate(CHARS):
            hit = find(c, style_dirs[st])
            fallback = hit is None
            if fallback:
                hit = find(c, shared) or find('Mario', style_dirs[st]) or find('Mario', shared)
            else:
                own[c] += 1
            x0 = label_w + i * cell_w * scale
            if hit:
                s, p = hit
                f = frame0(s)
                if f:
                    cell = Image.open(p).convert('RGBA').crop(f)
                    cell = cell.resize((cell.width * scale, cell.height * scale), Image.NEAREST)
                    img.alpha_composite(cell, (x0 + 2, y0 + 2))
            if fallback:
                dr.rectangle((x0, y0, x0 + 6, y0 + 6), fill=(230, 40, 40))
    dr.text((label_w, 3 + 0), '', fill=(255, 255, 255))
    img.save(a.out)
    print(a.out, img.size, 'own sheets:', own, 'of', len(styles), 'styles')


if __name__ == '__main__':
    sys.exit(main())
