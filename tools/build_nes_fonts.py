#!/usr/bin/env python3
"""Letter fonts for the styles, decoded from YOUR OWN NES ROMs (per-style fonts, docs/character_coverage.md).

Output: Font.png in the style's Sprite folder, the Demo 2.1 layout: 128x128 RGBA, a 16x16 grid of 8x8 cells indexed by character
code (cell = code % 16, code // 16), glyphs white on transparent; characters the game has no tile for stay EMPTY (the game falls
back to the Demo font per empty cell). Lower case maps to the game's capitals. The files are DERIVED ART: they go only into the
data folders, never git.

NES reader: iNES header (16 bytes), PRG 16 KB units, then CHR in 8 KB units; a tile is 16 bytes = two bit planes of 8 rows.
Games (char maps checked by eye on a CHR dump; 'bank' = which 4 KB pattern table):
  smb1   Super Mario Bros. (JU) PRG 1: second pattern table ($1000): tiles $00-$09 = 0-9, $0A-$23 = A-Z, $28 = '-', $29 = 'x'

  python tools/build_nes_fonts.py --game smb1 --rom "<Super Mario Bros (JU) (PRG 1).nes>" --out "<...>/GameThemes/SMB/Sprite"
  python tools/build_nes_fonts.py --game smb1 --rom ... --preview preview.png     (no write; a test picture)
"""
import argparse, os, sys
from PIL import Image


def load_ines(path):
    rom = open(path, 'rb').read()
    if rom[:4] != b'NES\x1a':
        sys.exit('not an iNES file: ' + path)
    prg = rom[4] * 16384
    chr_size = rom[5] * 8192
    return rom, 16 + (512 if rom[6] & 4 else 0) + prg, chr_size


def tile(rom, off):
    px = []
    for y in range(8):
        lo, hi = rom[off + y], rom[off + 8 + y]
        px.append([((lo >> (7 - x)) & 1) | (((hi >> (7 - x)) & 1) << 1) for x in range(8)])
    return px


# game -> list of (character, chr offset of the tile, in bytes from the start of CHR)
def smb1_map():
    out = []
    base = 0x1000
    for i, c in enumerate('0123456789'):
        out.append((c, base + 16 * i))
    for i, c in enumerate('ABCDEFGHIJKLMNOPQRSTUVWXYZ'):
        out.append((c, base + 16 * (0x0A + i)))
    out.append(('-', base + 16 * 0x28))
    out.append(('x', base + 16 * 0x29))
    return out


GAMES = {'smb1': smb1_map}


def build(rom, chr0, chars):
    img = Image.new('RGBA', (128, 128), (0, 0, 0, 0))
    px = img.load()

    def put(code, off):
        t = tile(rom, chr0 + off)
        cx, cy = (code % 16) * 8, (code // 16) * 8
        for y in range(8):
            for x in range(8):
                if t[y][x]:
                    px[cx + x, cy + y] = (255, 255, 255, 255)

    for c, off in chars:
        put(ord(c), off)
        if c.isalpha():
            put(ord(c.lower()), off)  # lower case wears the capital
    return img


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--game', required=True, choices=sorted(GAMES))
    ap.add_argument('--rom', required=True)
    ap.add_argument('--out', help='the style\'s Sprite folder: writes Font.png there')
    ap.add_argument('--preview', help='write a test picture (text drawn with the font) and stop')
    a = ap.parse_args()
    rom, chr0, chr_size = load_ines(a.rom)
    img = build(rom, chr0, GAMES[a.game]())
    if a.preview:
        text = ['STAGE CLEAR  PAUSE', 'GAME OVER  TIME UP', 'WORLD 1-1  MARIO x 05', '0123456789 ABCDEFGHIJKLM', 'NOPQRSTUVWXYZ']
        sheet = Image.new('RGBA', (26 * 8, len(text) * 10 + 4), (40, 60, 120, 255))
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
    os.makedirs(a.out, exist_ok=True)
    img.save(os.path.join(a.out, 'Font.png'))
    print('wrote', os.path.join(a.out, 'Font.png'))


if __name__ == '__main__':
    main()
