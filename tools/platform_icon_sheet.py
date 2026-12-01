"""Contact sheets for platform art = palette icon (Anthony's rule).

Reads the PNGs that `build/mvr_platforms_icon_tests --out <dir>` writes (icon_<style>_<type>.png, edit_..., game_...)
and makes one sheet per style: a row per platform type, columns icon | placed in the editor | in play, all at 3x.
Usage: python -I tools/platform_icon_sheet.py <dir> [<out dir>]
The sheets show the original art: keep them local.
"""
import os
import sys
from PIL import Image, ImageDraw

NAMES = {1027: 'Solid', 1021: 'Semi Solid', 1013: 'Island', 1019: 'Mushroom Island', 6003: 'Lift', 6010: 'Sky Lift',
         1016: 'River Bridge', 6005: 'Boss Bridge', 6059: 'Magnet', 6061: 'Music Block Tuner', 6062: 'On/Off Button'}
S = 3


def main():
    src = sys.argv[1]
    out = sys.argv[2] if len(sys.argv) > 2 else src
    files = os.listdir(src)
    styles = sorted({f.split('_')[1] for f in files if f.startswith('game_')})
    for style in styles:
        rows = []
        for t in NAMES:
            cells = []
            for kind in ('icon', 'edit', 'game'):
                p = os.path.join(src, '%s_%s_%d.png' % (kind, style, t))
                cells.append(Image.open(p).convert('RGBA') if os.path.exists(p) else None)
            if any(cells):
                rows.append((t, cells))
        if not rows:
            continue
        colw = [max((c[i].width if c[i] else 32) for _, c in rows) * S + 16 for i in range(3)]
        rowh = [max((c.height if c else 32) for c in cells) * S + 12 for _, cells in rows]
        W = 130 + sum(colw)
        H = 24 + sum(rowh)
        sheet = Image.new('RGBA', (W, H), (40, 44, 60, 255))
        d = ImageDraw.Draw(sheet)
        x = 130
        for i, title in enumerate(('palette icon', 'placed (editor)', 'in play')):
            d.text((x + 4, 6), title, fill=(255, 230, 120, 255))
            x += colw[i]
        y = 24
        for (t, cells), h in zip(rows, rowh):
            d.text((6, y + h // 2 - 6), '%s\n%d' % (NAMES[t], t), fill=(230, 230, 230, 255))
            x = 130
            for i, c in enumerate(cells):
                d.rectangle([x, y, x + colw[i] - 8, y + h - 6], fill=(92, 148, 252, 255))  # sky blue backing
                if c is not None:
                    sheet.alpha_composite(c.resize((c.width * S, c.height * S), Image.NEAREST), (x + 4, y + 3))
                else:
                    d.text((x + 6, y + 6), '(none)', fill=(0, 0, 0, 255))
                x += colw[i]
            y += h
        path = os.path.join(out, 'platform_icons_%s.png' % style)
        sheet.save(path)
        print(path)


if __name__ == '__main__':
    main()
