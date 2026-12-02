#!/usr/bin/env python3
"""Every frame of two sheets, side by side, for review before a redraw is installed (derived art: keep out of git).
  python tools/character_frames_sheet.py --a <Mario.sprite> --b <Peach.sprite> --out sheet.png [--scale 4]"""
import argparse, json
from PIL import Image, ImageDraw

def rects(sp):
    raw = open(sp, 'rb').read().decode('utf-8-sig', 'replace')
    try:
        return [tuple(map(int, f['Rect'].split())) for f in json.loads(raw)['Frames']]
    except Exception:
        out = []
        for line in raw.splitlines():
            q = line.split()
            if len(q) >= 4:
                try: out.append(tuple(int(v) for v in q[:4]))
                except ValueError: pass
        return out

def row(sp, bg, k, cols):
    png = sp[:-7] + '.png'
    im = Image.open(png).convert('RGBA')
    rs = rects(sp)
    cw = max((r[2]-r[0] for r in rs), default=8) + 2
    ch = max((r[3]-r[1] for r in rs), default=8) + 2
    rows = (len(rs) + cols - 1) // cols
    out = Image.new('RGBA', (cols*cw*k, rows*ch*k), bg)
    for i, r in enumerate(rs):
        c = im.crop(r).resize(((r[2]-r[0])*k, (r[3]-r[1])*k), Image.NEAREST)
        out.alpha_composite(c, ((i % cols)*cw*k + k, (i//cols)*ch*k + k))
    return out

ap = argparse.ArgumentParser()
ap.add_argument('--a', required=True); ap.add_argument('--b', required=True); ap.add_argument('--out', required=True)
ap.add_argument('--scale', type=int, default=3); ap.add_argument('--cols', type=int, default=10)
a = ap.parse_args()
A = row(a.a, (70, 90, 140, 255), a.scale, a.cols); B = row(a.b, (90, 70, 110, 255), a.scale, a.cols)
img = Image.new('RGBA', (max(A.width, B.width), A.height + B.height + 40), (30, 30, 30, 255))
d = ImageDraw.Draw(img)
d.text((4, 2), 'A: ' + a.a.split('Data')[-1], fill='white'); img.paste(A, (0, 16))
d.text((4, A.height + 22), 'B: ' + a.b.split('Data')[-1], fill='white'); img.paste(B, (0, A.height + 36))
img.save(a.out); print(a.out, img.size)
