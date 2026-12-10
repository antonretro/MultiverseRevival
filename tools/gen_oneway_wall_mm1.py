"""One-Way Wall (6025) art from the real Super Mario Maker sprites Anthony gave (#98).

The pixels are Nintendo's, so they never go into git: this script reads Anthony's files at run time and writes
O_OneWayWall.png + .sprite into the INSTALLED game's Data side only (each style's own Sprite folder, which the style
chain in LevelViewer::objectSheet already reads first). It only ADDS files: a style that already has an
O_OneWayWall.sprite in any of its folders (NSMBUNext) is left alone, and an existing file is never overwritten.

Source art (Anthony, E:\\mvr_tmp\\oneway_from_anthony by default):
  54.png / 55.png / 56.png  Super Mario Maker 1 walls: SMB1, SMB3, SMW (56 matches the decoded SMW tiles exactly,
                            54/55 follow the same SMB1, SMB3, SMW resource order). Static, one frame each.
  smw_zip\\                 Lunar Magic pack: ExGFX91.bin holds the SMW wall's 5 animation frames (16 4bpp tiles each,
                            the tiles 0xF0..0xFF that map16.map16 uses), palette.pal the colours. Decoded here.
  nsmbu_sheet.png           Super Mario Maker 2 NSMBU wall: 12 animation frames in 161 px grid cells (top 3 rows; the
                            normal map under them is ignored). Scaled to 32 px (and 64 px for @2x).
  smol16_zip\\16x16_OneWayBlocks  a 16x16 one-tile SMW wall (#98b): decoded to --out16 only, not into the game.

Priority per family: real animation frames, then the static Mario Maker 1 picture. Families: NES styles -> SMB1,
SMB3 / SMA4 -> SMB3, SNES / GBA -> SMW, HD styles -> NSMBU. Styles not listed fall back to SMB's file (the chain's SMB
tier), then our own art (tools/gen_oneway_wall.py, data/ours) stays the last fallback.

Frame layout = NSMBUNext's O_OneWayWall.sprite: 32x32 cells, 2 px apart, arrows and bar pointing right (the game
rotates the frame per direction), Offset 16,30, one looping "Idle" animation.

  python -I tools/gen_oneway_wall_mm1.py [--src DIR] [--data DIR] [--out16 DIR] [--dry-run]
"""
import argparse
import os
import sys

from PIL import Image

CELL, GAP = 32, 2
HD_SCALE = 4  # the @2x partner's real scale (see main)

# Style (official GameThemes name or Data/Styles pack folder name) -> art family.
FAMILY = {
    # NES / Game Boy / 8-bit
    'SMB': 'SMB1', 'SMB1E': 'SMB1', 'SMBLL': 'SMB1', 'SMBS': 'SMB1', 'SMB2': 'SMB1', 'SMB2E': 'SMB1', 'SMB2v3': 'SMB1',
    'ASMB': 'SMB1', 'CandyArcade': 'SMB1', 'City': 'SMB1', 'MarioArcade': 'SMB1', 'MarioInKA': 'SMB1', 'SMO': 'SMB1',
    'SML1': 'SMB1', 'SML1GB': 'SMB1', 'SML2': 'SMB1', 'SML2v3': 'SMB1', 'WarioLand': 'SMB1', 'WL2': 'SMB1',
    # SMB3
    'SMB3': 'SMB3', 'SMB3E': 'SMB3', 'SMB3v3': 'SMB3', 'SMA4': 'SMB3',
    # SNES / GBA
    'SMW': 'SMW', 'SMWE': 'SMW', 'SMWv3': 'SMW', 'SMAS': 'SMW', 'SMASE': 'SMW', 'SMASv3': 'SMW', 'YoshiIsland': 'SMW',
    'SMEW': 'SMW', 'MegaSMM': 'SMW', 'MegaSMMv3': 'SMW',
    # HD
    'NSMB': 'NSMBU', 'NSMBR': 'NSMBU', 'NSMBU': 'NSMBU', 'NSMBWii': 'NSMBU', 'Wonder': 'NSMBU', 'SM64': 'NSMBU',
    # Data/Styles packs
    'Candy': 'SMB1', 'CandyArcade DEMO2': 'SMB1', 'Canvas': 'SMB1', 'City DEMO2': 'SMB1', 'Construct SMW': 'SMW',
    'Creepers_NSMBU': 'NSMBU', 'DELTARUNE': 'SMW', 'MarioArcade DEMO2': 'SMB1', 'MarioInKA DEMO2': 'SMB1',
    'NSMB DEMO2': 'NSMBU', 'NSMB DS': 'NSMBU', 'NSMBR DEMO2': 'NSMBU', 'NSMBU DEMO2': 'NSMBU', 'NSMBW': 'NSMBU',
    'NSMBWii DEMO2': 'NSMBU', 'SMA4 DEMO2': 'SMB3', 'SMAS DEMO2': 'SMW', 'SMASSMB3': 'SMB3',
    'SMB Expanded Themes': 'SMB1', 'SMB1 Reimagined': 'SMB1', 'SMB2 DEMO2': 'SMB1', 'SMB2AS': 'SMW',
    'SMB3 DEMO2': 'SMB3', 'SMBLL DEMO2': 'SMB1', 'SMBPlus': 'SMB1', 'SMBS DEMO2': 'SMB1', 'SMEW DEMO2': 'SMW',
    'SML2 DEMO2': 'SMB1', 'SML2 Up-To-Date': 'SMB1', 'SML2DX': 'SMB1', 'SMM': 'SMB1', 'SMO DEMO2': 'SMB1',
    'SMW DEMO2': 'SMW', 'SMWE DEMO2': 'SMW', 'Super Mario Land v1.2': 'SMB1', 'WarioLand DEMO2': 'SMB1',
    'WL2 DEMO2': 'SMB1', 'YoshiIsland DEMO2': 'SMW',
}
STATIC = {'SMB1': '54.png', 'SMB3': '55.png', 'SMW': '56.png'}
DELAY = {'SMB1': 2, 'SMB3': 2, 'SMW': 8, 'NSMBU': 4}  # ticks per frame; SMW = SMW's 8-frame tile animation step


# ---- Lunar Magic decoding -------------------------------------------------------------------------------------------
def snes_tiles_4bpp(data):
    tiles = []
    for t in range(len(data) // 32):
        b = data[t * 32:(t + 1) * 32]
        rows = []
        for y in range(8):
            p0, p1, p2, p3 = b[y * 2], b[y * 2 + 1], b[16 + y * 2], b[16 + y * 2 + 1]
            rows.append([((p0 >> (7 - x)) & 1) | (((p1 >> (7 - x)) & 1) << 1) | (((p2 >> (7 - x)) & 1) << 2) |
                         (((p3 >> (7 - x)) & 1) << 3) for x in range(8)])
        tiles.append(rows)
    return tiles


def lm_palette(path):
    d = open(path, 'rb').read()
    return [tuple(d[i * 3:i * 3 + 3]) for i in range(256)]


def lm_map16(path):
    """Lunar Magic .map16 export: header 'LM16', width/height in map16 tiles at 0x18/0x1C, the tile data's offset and
    size at 0x70/0x74; each map16 tile is 4 SNES tilemap words in the order top-left, bottom-left, top-right,
    bottom-right."""
    d = open(path, 'rb').read()
    assert d[:4] == b'LM16', path
    w, h = int.from_bytes(d[0x18:0x1C], 'little'), int.from_bytes(d[0x1C:0x20], 'little')
    off, size = int.from_bytes(d[0x70:0x74], 'little'), int.from_bytes(d[0x74:0x78], 'little')
    words = [int.from_bytes(d[off + i * 2:off + i * 2 + 2], 'little') for i in range(size // 2)]
    return w, h, words


def render_map16(w, h, words, tiles, pal, first_tile):
    """Draw the w x h map16 block; tile number (low byte) - first_tile indexes `tiles`."""
    im = Image.new('RGBA', (w * 16, h * 16), (0, 0, 0, 0))
    px = im.load()
    for mt in range(w * h):
        mx, my = (mt % w) * 16, (mt // w) * 16
        for k, (dx, dy) in enumerate(((0, 0), (0, 8), (8, 0), (8, 8))):
            e = words[mt * 4 + k]
            tile = tiles[(e & 0xFF) - first_tile]
            pr, hf, vf = (e >> 10) & 7, (e >> 14) & 1, (e >> 15) & 1
            for y in range(8):
                for x in range(8):
                    c = tile[7 - y if vf else y][7 - x if hf else x]
                    if c:
                        px[mx + dx + x, my + dy + y] = pal[pr * 16 + c] + (255,)
    return im


def smw_frames(src):
    """The SMW wall's animation: ExGFX91 rows 0..4 (16 tiles each) are the frames of tiles 0xF0..0xFF. The map16
    block is 4x4 = four 32x32 walls; the top-left one points right."""
    z = os.path.join(src, 'smw_zip')
    if not os.path.exists(os.path.join(z, 'ExGFX91.bin')):
        return []
    tiles = snes_tiles_4bpp(open(os.path.join(z, 'ExGFX91.bin'), 'rb').read())
    pal = lm_palette(os.path.join(z, 'palette.pal'))
    w, h, words = lm_map16(os.path.join(z, 'map16.map16'))
    frames = []
    for r in range(len(tiles) // 16):
        row = tiles[r * 16:(r + 1) * 16]
        if all(c == 0 for t in row for line in t for c in line):
            continue
        frames.append(render_map16(w, h, words, row, pal, 0xF0).crop((0, 0, CELL, CELL)))
    return frames


def smol16(src, out):
    """#98b: the 16x16 one-tile SMW wall (ExGFX373 tiles 0x64..0x67, map16 2x2 = the four directions)."""
    z = os.path.join(src, 'smol16_zip', '16x16_OneWayBlocks')
    if not os.path.isdir(z) or not out:
        return []
    tiles = snes_tiles_4bpp(open(os.path.join(z, 'ExGFX373.bin'), 'rb').read())
    pal = lm_palette(os.path.join(z, '16x16_OneWayBlocks.pal'))
    w, h, words = lm_map16(os.path.join(z, '16x16_OneWayBlocks.map16'))
    first = min(e & 0xFF for e in words[:w * h * 4])
    padded = tiles[first:] + [[[0] * 8] * 8] * 4
    os.makedirs(out, exist_ok=True)
    p = os.path.join(out, 'O_OneWayWall16_SMW_4dirs.png')
    render_map16(w, h, words, padded, pal, first).save(p)
    return [p]


# ---- Other sources ----------------------------------------------------------------------------------------------------
def static_frame(src, fam):
    p = os.path.join(src, STATIC[fam])
    if not os.path.exists(p):
        return []
    im = Image.open(p).convert('RGBA')
    cell = Image.new('RGBA', (CELL, CELL), (0, 0, 0, 0))
    cell.paste(im, (CELL - im.width, CELL - im.height))  # bar flush right, like the decoded SMW tiles (x 2..31)
    return [cell]


def nsmbu_frames(src, size):
    p = os.path.join(src, 'nsmbu_sheet.png')
    if not os.path.exists(p):
        return []
    sheet = Image.open(p).convert('RGBA')
    pitch = (sheet.width - 1) / 4.0  # 4 columns of 160 px cells between 1 px grid lines
    frames = []
    for r in range(3):
        for c in range(4):
            x0, y0 = round(1 + c * pitch), round(1 + r * pitch)
            cell = sheet.crop((x0, y0, x0 + 160, y0 + 160))
            frames.append(cell.resize((size, size), Image.LANCZOS))
    return frames


# ---- Output -----------------------------------------------------------------------------------------------------------
def sheet_of(frames, scale=1):
    c, g = CELL * scale, GAP * scale
    im = Image.new('RGBA', (len(frames) * (c + g) - g, c), (0, 0, 0, 0))
    for i, f in enumerate(frames):
        im.paste(f, (i * (c + g), 0))
    return im


def sprite_text(n, delay):
    fr = ',\n'.join('\t\t{\n\t\t\t"Offset" : "16.0 30.0",\n\t\t\t"Rect" : "%d 0 %d %d"\n\t\t}' %
                    (i * (CELL + GAP), i * (CELL + GAP) + CELL, CELL) for i in range(n))
    return ('{\n\t"Frames" : \n\t[\n' + fr + '\n\t],\n\t"NamedAnimations" : \n\t[\n\t\t{\n\t\t\t"Delay" : %d,\n'
            '\t\t\t"Frames" : "%s",\n\t\t\t"LoopType" : 1,\n\t\t\t"Name" : "Idle"\n\t\t}\n\t],\n'
            '\t"SubPositions" : "",\n\t"Version" : "Neoarc\'s Sprite v2.0"\n}\n') % (delay, ','.join(map(str, range(n))))


def roots_of(data):
    lst = os.path.join(os.path.dirname(data), 'data_folders.txt')
    roots = []
    for line in open(lst, encoding='utf-8-sig'):
        line = line.strip()
        if line and not line.startswith('#') and os.path.basename(line) != 'Styles':
            roots.append(os.path.join(os.path.dirname(data), line))
    return roots


def style_folders(data, roots):
    """style -> list of folders (data_folders.txt order), plus Data/Styles packs."""
    out = {}
    for r in roots:
        g = os.path.join(r, 'Resources', 'GameThemes')
        if os.path.isdir(g):
            for s in sorted(os.listdir(g)):
                if os.path.isdir(os.path.join(g, s)):
                    out.setdefault(s, []).append(os.path.join(g, s))
    packs = os.path.join(data, 'Styles')
    if os.path.isdir(packs):
        for s in sorted(os.listdir(packs)):
            if os.path.isdir(os.path.join(packs, s)):
                out.setdefault(s, []).append(os.path.join(packs, s))
    return out


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--src', default=r'E:\mvr_tmp\oneway_from_anthony')
    ap.add_argument('--data', default=os.path.expandvars(r'%USERPROFILE%\Downloads\Multiverse Revival\Data'))
    ap.add_argument('--out16', default=r'E:\mvr_tmp\b6_oneway\smol16')
    ap.add_argument('--preview', default='', help='also save every family sheet here (outside the game)')
    ap.add_argument('--manifest', default=r'E:\mvr_tmp\b6_oneway\written.txt',
                    help='the files this script wrote; only these may be rewritten on a later run')
    ap.add_argument('--dry-run', action='store_true')
    a = ap.parse_args()

    art = {}
    for fam in ('SMB1', 'SMB3'):
        art[fam] = (static_frame(a.src, fam), None)
    art['SMW'] = (smw_frames(a.src) or static_frame(a.src, 'SMW'), None)
    # HD: the loader has one partner per picture, "<name>@2x.png", and scales its rects by the partner's real size, so
    # the partner may be bigger than 2x (TextureCache pick). The HD world draws at most 4 real pixels per game pixel
    # (Window::beginWorld, 4 at 1080p), so the partner is 4x (128 px cells), Lanczos from Anthony's 160 px frames.
    art['NSMBU'] = (nsmbu_frames(a.src, CELL), nsmbu_frames(a.src, CELL * HD_SCALE))
    for fam, (frames, _) in art.items():
        print(f'{fam}: {len(frames)} frame(s)')
        if a.preview and frames:
            os.makedirs(a.preview, exist_ok=True)
            sheet_of(frames).save(os.path.join(a.preview, f'O_OneWayWall_{fam}.png'))

    ours = set()
    if os.path.exists(a.manifest):
        ours = {line.strip() for line in open(a.manifest, encoding='utf-8') if line.strip()}
    written = []
    folders = style_folders(a.data, roots_of(a.data))
    for style, dirs in sorted(folders.items()):
        theirs = [p for d in dirs for p in [os.path.join(d, 'Sprite', 'O_OneWayWall.sprite')] if os.path.exists(p) and p not in ours]
        if theirs:
            print(f'  keep {style}: has its own O_OneWayWall ({theirs[0]})')
            continue
        fam = FAMILY.get(style)
        if not fam:
            print(f'  skip {style}: no family (falls back to SMB, then our art)')
            continue
        frames, frames2x = art[fam]
        if not frames:
            continue
        sprite_dirs = [os.path.join(d, 'Sprite') for d in dirs if os.path.isdir(os.path.join(d, 'Sprite'))]
        if not sprite_dirs:
            print(f'  skip {style}: no Sprite folder')
            continue
        sp = sprite_dirs[0]  # the first folder the style chain reads
        hd = os.path.exists(os.path.join(sp, 'Hud@2x.png'))
        files = {'O_OneWayWall.png': sheet_of(frames), 'O_OneWayWall.sprite': sprite_text(len(frames), DELAY[fam])}
        if hd and frames2x:
            files['O_OneWayWall@2x.png'] = sheet_of(frames2x, HD_SCALE)
        for name, content in files.items():
            p = os.path.join(sp, name)
            if os.path.exists(p) and p not in ours:
                continue  # never overwrite a file this script did not make
            if not a.dry_run:
                if isinstance(content, str):
                    open(p, 'w', encoding='utf-8', newline='\n').write(content)
                else:
                    content.save(p)
            written.append(p)
    if not a.dry_run:
        os.makedirs(os.path.dirname(a.manifest), exist_ok=True)
        with open(a.manifest, 'w', encoding='utf-8') as f:
            f.write('\n'.join(sorted(ours | set(written))) + '\n')
    written += smol16(a.src, a.out16) if not a.dry_run else []
    print(('would write' if a.dry_run else 'wrote') + f' {len(written)} file(s):')
    for p in written:
        print('  ' + p)


if __name__ == '__main__':
    sys.exit(main())
