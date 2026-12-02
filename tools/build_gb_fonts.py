#!/usr/bin/env python3
"""Letter fonts from YOUR OWN Game Boy ROMs into a style's Font.png (Demo layout, see build_nes_fonts.py).

Game Boy tiles: 16 bytes = 8 rows of (low plane, high plane), 2bpp.
  sml1   Super Mario Land (World), 64 KB: the BG font tile run at file $9032 (VRAM $9000): $00-$09 = 0-9, $0A-$12 = A-I,
         $14-$20 = K-W, $22 = Y, $23 = '.', $25 = ':', $26 = ',', $27 = Z, $28 = '!', $29 = '-', $2B = 'x'.
         $13 (J) and $21 (X) hold other graphics in this tile run (the two letters are stored elsewhere, not found): those two
         cells stay EMPTY and the game falls back to the Demo font for them.
Glyphs are the 2bpp colours 2 and 3 (white on transparent). Derived art: data folders only, never git.

  python tools/build_gb_fonts.py --game sml1 --rom "<Super Mario Land (World).gb>" --out "<...>/GameThemes/SML1/Sprite" [--out ...]
  python tools/build_gb_fonts.py --game sml1 --rom ... --preview preview.png
"""
import argparse, os, sys
from PIL import Image


def tile(rom, off):
    return [[((rom[off + 2 * y] >> (7 - x)) & 1) | (((rom[off + 2 * y + 1] >> (7 - x)) & 1) << 1) for x in range(8)] for y in range(8)]


def sml1_map():
    base = 0x9032
    m = []
    for i, c in enumerate('0123456789'):
        m.append((c, base + 16 * i))
    for i, c in enumerate('ABCDEFGHI'):
        m.append((c, base + 16 * (0x0A + i)))
    for i, c in enumerate('KLMNOPQRSTUVW'):
        m.append((c, base + 16 * (0x14 + i)))
    for c, t in (('Y', 0x22), ('.', 0x23), (':', 0x25), (',', 0x26), ('Z', 0x27), ('!', 0x28), ('-', 0x29), ('x', 0x2B)):
        m.append((c, base + 16 * t))
    return m


GAMES = {'sml1': sml1_map}


def build(rom, chars):
    img = Image.new('RGBA', (128, 128), (0, 0, 0, 0))
    px = img.load()

    def put(code, off):
        t = tile(rom, off)
        cx, cy = (code % 16) * 8, (code // 16) * 8
        for y in range(8):
            for x in range(8):
                if t[y][x] >= 2:
                    px[cx + x, cy + y] = (255, 255, 255, 255)

    for c, off in chars:
        put(ord(c), off)
        if c.isalpha() and c != 'x':
            put(ord(c.lower()), off)
    return img


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--game', required=True, choices=sorted(GAMES))
    ap.add_argument('--rom', required=True)
    ap.add_argument('--out', action='append', help='a style\'s Sprite folder (repeatable)')
    ap.add_argument('--preview')
    a = ap.parse_args()
    rom = open(a.rom, 'rb').read()
    img = build(rom, GAMES[a.game]())
    if a.preview:
        text = ['STAGE CLEAR  PAUSE', 'GAME OVER  TIME UP', 'WORLD 1-1  MARIO x 05', '0123456789 ABCDEFGHI', 'KLMNOPQRSTUVW YZ !:,.-']
        sheet = Image.new('RGBA', (26 * 8, len(text) * 10 + 4), (70, 100, 60, 255))
        for r, line in enumerate(text):
            for i, ch in enumerate(line):
                code = ord(ch)
                cell = img.crop(((code % 16) * 8, (code // 16) * 8, (code % 16) * 8 + 8, (code // 16) * 8 + 8))
                sheet.paste(cell, (2 + i * 8, 2 + r * 10), cell)
        sheet.resize((sheet.width * 4, sheet.height * 4), Image.NEAREST).save(a.preview)
        print('preview', a.preview)
        return
    if not a.out:
        sys.exit('--out or --preview needed')
    for o in a.out:
        os.makedirs(o, exist_ok=True)
        img.save(os.path.join(o, 'Font.png'))
        print('wrote', os.path.join(o, 'Font.png'))


if __name__ == '__main__':
    main()
