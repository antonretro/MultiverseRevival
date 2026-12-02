#!/usr/bin/env python3
"""The Super Mario World message font, decoded from YOUR OWN ROM into a style's Font.png (Demo layout, see build_nes_fonts.py).

SNES LoROM, headerless 512 KB (Super Mario World (USA).sfc). Graphics files are LC_LZ2-compressed; their pointers are three byte
tables of 0x32 entries at $00B992 (low), $00B9C4 (high), $00B9F6 (bank). GFX file $2A (decompressed 2 KB, 2bpp, 128 tiles) is the
8x8 message / text font; its tile map (read off a dump, checked by eye):
    tiles 0-25 = A-Z, 26 '!', 27 '.', 28 '-', 29 ',', 30 '?', 64-89 = a-z, 90 '#', 91 '(', 92 ')'; the digits 0-9 come from GFX file $28
(the status-bar font, tiles 0-9: the message font's own digits are bubble digits on a grey box)
Pixels are 2bpp colour indices: 3 (and 2 for letters) are the glyph, 1 is the font's own background box (dropped), 0 is transparent.
The output is DERIVED ART: data folders only, never git.

  python tools/build_smw_font.py --rom "<Super Mario World (USA).sfc>" --out "<...>/GameThemes/SMW/Sprite"
  python tools/build_smw_font.py --rom ... --preview preview.png
"""
import argparse, os, sys
from PIL import Image

GFX = 0x2A


def lo(addr):
    return ((addr >> 16) & 0x7F) * 0x8000 + (addr & 0x7FFF)


def lz2(data, pos):
    out = bytearray()
    while True:
        c = data[pos]
        pos += 1
        if c == 0xFF:
            break
        cmd, ln = c >> 5, (c & 0x1F) + 1
        if cmd == 7:
            cmd, ln = (c >> 2) & 7, (((c & 3) << 8) | data[pos]) + 1
            pos += 1
        if cmd == 0:
            out += data[pos:pos + ln]; pos += ln
        elif cmd == 1:
            out += bytes([data[pos]]) * ln; pos += 1
        elif cmd == 2:
            out += bytes([data[pos], data[pos + 1]] * (ln // 2 + 1))[:ln]; pos += 2
        elif cmd == 3:
            out += bytes([(data[pos] + i) & 0xFF for i in range(ln)]); pos += 1
        elif cmd == 4:
            off = (data[pos] << 8) | data[pos + 1]; pos += 2
            for i in range(ln):
                out.append(out[off + i])
        else:
            raise ValueError('LC_LZ2 command %d' % cmd)
    return bytes(out)


def gfx_file(rom, i):
    addr = rom[lo(0x00B992) + i] | (rom[lo(0x00B9C4) + i] << 8) | (rom[lo(0x00B9F6) + i] << 16)
    return lz2(rom, lo(addr))


def tile2(d, o):
    return [[((d[o + 2 * y] >> (7 - x)) & 1) | (((d[o + 2 * y + 1] >> (7 - x)) & 1) << 1) for x in range(8)] for y in range(8)]


def char_map():
    m = []
    for i, c in enumerate('ABCDEFGHIJKLMNOPQRSTUVWXYZ'):
        m.append((c, i))
    for i, c in enumerate('!.-,?'):
        m.append((c, 26 + i))
    for i, c in enumerate('0123456789'):
        m.append((c, 34 + i))
    for i, c in enumerate('abcdefghijklmnopqrstuvwxyz'):
        m.append((c, 64 + i))
    m += [('#', 90), ('(', 91), (')', 92)]
    return m


DIGITS_GFX = 0x28  # the status-bar font: tiles 0-9 are clean 0-9 (colour 0 = background)


def build(rom):
    d = gfx_file(rom, GFX)
    dd = gfx_file(rom, DIGITS_GFX)
    img = Image.new('RGBA', (128, 128), (0, 0, 0, 0))
    px = img.load()
    for ch, idx in char_map():
        digit = ch.isdigit()
        t = tile2(dd, (ord(ch) - 48) * 16) if digit else tile2(d, idx * 16)
        cx, cy = (ord(ch) % 16) * 8, (ord(ch) // 16) * 8
        for y in range(8):
            for x in range(8):
                if t[y][x] >= (3 if digit else 2):  # letters: the message font's box is colour 1 (dropped); digits: from the status-bar font, colour 3 only
                    px[cx + x, cy + y] = (255, 255, 255, 255)
    return img


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--rom', required=True)
    ap.add_argument('--out')
    ap.add_argument('--preview')
    a = ap.parse_args()
    rom = open(a.rom, 'rb').read()
    rom = rom[len(rom) % 1024:]  # drop a copier header
    img = build(rom)
    if a.preview:
        text = ['STAGE CLEAR  PAUSE', 'Game Over - Time Up!', 'WORLD 1-1  MARIO x 05', '0123456789 abcdefghijklm', 'nopqrstuvwxyz (#) ?,.']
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
