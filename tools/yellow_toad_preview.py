#!/usr/bin/env python3
"""Before / after sheet for tools/make_yellow_toad.py: for each style, its REAL Toad sheet (left) and the Yellow Toad the generator
would make from it (right), same recolour (yellow(): only the blue turns yellow). Writes nothing into the data folders: the preview
PNG only, for Anthony's OK before make_yellow_toad.py --packs runs. Derived from game art: never commit the PNG.
  python tools/yellow_toad_preview.py --out preview.png --sheet "NSMB DS=<.../Styles/NSMB DS/Sprite/ToadSmall.png>" [--sheet ...]
"""
import argparse, os, sys
from PIL import Image, ImageDraw

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from make_yellow_toad import yellow  # noqa: E402  the generator's own recolour, so the preview is exactly what it makes


def crop_frames(img, w=None):
    """The top-left part of a sheet (its first frames), enough to judge the colours."""
    img = img.convert('RGBA')
    bbox = img.getbbox() or (0, 0, img.width, img.height)
    x0, y0 = bbox[0], bbox[1]
    w = w or min(img.width - x0, 6 * max(16, img.height // 8))
    return img.crop((x0, y0, min(img.width, x0 + w), min(img.height, y0 + min(img.height - y0, 3 * max(16, img.height // 8)))))


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--out', required=True)
    ap.add_argument('--sheet', action='append', required=True, help='"<label>=<path to Toad*.png>"')
    ap.add_argument('--scale', type=int, default=3)
    a = ap.parse_args()
    rows = []
    for spec in a.sheet:
        label, path = spec.split('=', 1)
        before = crop_frames(Image.open(path))
        after = yellow(before.copy())
        rows.append((label, before, after))
    s = a.scale
    pad, lab = 12, 22
    width = max(b.width + c.width for _, b, c in rows) * s + 3 * pad
    height = sum(max(b.height, c.height) * s + lab + pad for _, b, c in rows) + pad
    out = Image.new('RGBA', (width, height), (40, 44, 52, 255))
    d = ImageDraw.Draw(out)
    y = pad
    for label, b, c in rows:
        d.text((pad, y), f'{label}: real Toad (left) -> generated Yellow Toad (right)', fill=(255, 255, 255, 255))
        y += lab
        bb = b.resize((b.width * s, b.height * s), Image.NEAREST)
        cc = c.resize((c.width * s, c.height * s), Image.NEAREST)
        out.alpha_composite(bb, (pad, y))
        out.alpha_composite(cc, (2 * pad + bb.width, y))
        y += max(bb.height, cc.height) + pad
    out.save(a.out)
    print('wrote', a.out)


if __name__ == '__main__':
    sys.exit(main())
