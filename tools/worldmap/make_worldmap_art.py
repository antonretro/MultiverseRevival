"""World map art for Classic Adventure (1.0 Beta 4): a small sprite sheet cut from the user's own reference files.

The pictures are Nintendo art (Super Mario Bros. Deluxe, GBC), so neither the inputs nor the sheet go in git or in the
open-source repo: the output folder data/ours/WorldMap/Art is git-ignored and only reaches the play copies / release
pack, like the rest of the original game data.

Inputs (outside the repo):
  --ref    an SMB Deluxe world map screenshot at 5x (800 x 720 = 160 x 144 GBC pixels), e.g.
           E:\\mvr_refs\\worldmap\\smbdx_world1_closeup.png. Objects and textures are cut from it.
  --exgfx  ExGFX80.bin + --pal "SMBD Overworld.pal" (an SMBD overworld tileset for SMW hacking, from SMW Central):
           the red and blue level dots (8x8 tiles 0x00 / 0x01, palette row 4, colour 0 transparent).
Output: <out>/worldmap_art.png + worldmap_art.json {"Scale": 1, "Pieces": {"name": [x, y, w, h]}} at GBC size
(the game draws it at 2x). Objects are cut with their black outline: every pixel reachable from the crop's border
without crossing black becomes transparent.

  python -I tools/worldmap/make_worldmap_art.py --ref <png> --exgfx <bin> --pal <pal> --out data/ours/WorldMap/Art
"""
import argparse
import json
import os
from PIL import Image

# Background colours of the reference picture (GBC palette as captured).
G, S, B = (0, 211, 48), (255, 225, 112), (198, 57, 0)  # grass, path sand, path edge
W = [(105, 72, 245), (105, 151, 246), (248, 248, 247)]  # water and its sparkles
# (x, y, w, h) at 1x in the 160 x 144 picture, and how the background is removed:
#   'outline' = everything reachable from the border without crossing black (pieces with a closed black outline);
#   a colour list = only those colours, reachable from the border; None = opaque (a texture).
PIECES = {
    'dot_yellow': ((39, 110, 10, 10), 'outline'),
    'pipe': ((6, 28, 12, 12), [G, S, B]),
    'toad_house': ((81, 18, 11, 15), W + [G, S, B]),
    'fortress': ((29, 67, 14, 13), [G, S, B]),
    'castle': ((86, 99, 22, 23), [G, S, B] + W),
    'bonus_block': ((62, 32, 12, 12), 'outline'),
    'hill_big': ((58, 48, 19, 24), [G, S, B]),
    'hill_small': ((45, 17, 10, 16), [G, S]),
    'rock': ((64, 0, 12, 12), W),
    'mario': ((54, 81, 13, 18), [G, S, B]),
    'ladder': ((32, 96, 9, 8), None),
    'bridge': ((114, 110, 8, 10), None),
    'water': ((104, 32, 8, 8), None),
    'cliff': ((56, 126, 8, 12), None),
}
BLACK = (0, 0, 0)


def gbc(ref):
    im = Image.open(ref).convert('RGB')
    if im.size != (800, 720):
        raise SystemExit('expected an 800 x 720 (5x) SMB Deluxe map screenshot, got %s' % (im.size,))
    small = Image.new('RGB', (160, 144))
    for y in range(144):
        for x in range(160):
            small.putpixel((x, y), im.getpixel((x * 5 + 2, y * 5 + 2)))
    return small


def cut(src, box, key):
    x, y, w, h = box
    piece = src.crop((x, y, x + w, y + h)).convert('RGBA')
    if key is None:
        return piece
    px = piece.load()
    seen = set()
    stack = [(i, j) for i in range(w) for j in (0, h - 1)] + [(i, j) for i in (0, w - 1) for j in range(h)]
    while stack:
        i, j = stack.pop()
        if (i, j) in seen or not (0 <= i < w and 0 <= j < h):
            continue
        seen.add((i, j))
        c = px[i, j][:3]
        if (key == 'outline' and c == BLACK) or (key != 'outline' and c not in key):
            continue
        px[i, j] = (0, 0, 0, 0)
        stack += [(i + 1, j), (i - 1, j), (i, j + 1), (i, j - 1)]
    # Keep only the biggest opaque blob (8-connected): bits of neighbouring objects at the crop's edge go.
    blobs, done = [], set()
    for j in range(h):
        for i in range(w):
            if (i, j) in done or px[i, j][3] == 0:
                continue
            blob, st = [], [(i, j)]
            while st:
                a, b = st.pop()
                if (a, b) in done or not (0 <= a < w and 0 <= b < h) or px[a, b][3] == 0:
                    continue
                done.add((a, b))
                blob.append((a, b))
                st += [(a + da, b + db) for da in (-1, 0, 1) for db in (-1, 0, 1) if da or db]
            blobs.append(blob)
    if blobs:
        keep = set(max(blobs, key=len))
        for j in range(h):
            for i in range(w):
                if (i, j) not in keep:
                    px[i, j] = (0, 0, 0, 0)
    return piece


def exgfx_tile(gfx, pal, t, prow):
    cols = [tuple(pal[i * 3:i * 3 + 3]) for i in range(len(pal) // 3)]
    im = Image.new('RGBA', (8, 8), (0, 0, 0, 0))
    b = gfx[t * 32:t * 32 + 32]
    for y in range(8):
        p0, p1, p2, p3 = b[y * 2], b[y * 2 + 1], b[16 + y * 2], b[16 + y * 2 + 1]
        for x in range(8):
            s = 7 - x
            c = ((p0 >> s) & 1) | (((p1 >> s) & 1) << 1) | (((p2 >> s) & 1) << 2) | (((p3 >> s) & 1) << 3)
            if c:
                im.putpixel((x, y), cols[prow * 16 + c] + (255,))
    return im


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--ref', required=True)
    ap.add_argument('--exgfx', required=True)
    ap.add_argument('--pal', required=True)
    ap.add_argument('--out', required=True)
    a = ap.parse_args()
    src = gbc(a.ref)
    pieces = {name: cut(src, box, key) for name, (box, key) in PIECES.items()}
    gfx = open(a.exgfx, 'rb').read()
    pal = open(a.pal, 'rb').read()
    pieces['dot_blue'] = exgfx_tile(gfx, pal, 0x00, 4)
    pieces['dot_red'] = exgfx_tile(gfx, pal, 0x01, 4)
    # One row, 2 px apart.
    W = sum(p.width + 2 for p in pieces.values())
    H = max(p.height for p in pieces.values())
    sheet = Image.new('RGBA', (W, H), (0, 0, 0, 0))
    rects = {}
    x = 0
    for name, p in pieces.items():
        sheet.paste(p, (x, 0))
        rects[name] = [x, 0, p.width, p.height]
        x += p.width + 2
    os.makedirs(a.out, exist_ok=True)
    sheet.save(os.path.join(a.out, 'worldmap_art.png'))
    with open(os.path.join(a.out, 'worldmap_art.json'), 'w', encoding='utf-8', newline='\n') as f:
        json.dump({'Comment': 'Made by tools/worldmap/make_worldmap_art.py from the user\'s own files. Not in git.',
                   'Scale': 1, 'Pieces': rects}, f, indent=1)
    print('world map art: %d pieces -> %s' % (len(rects), a.out))


if __name__ == '__main__':
    main()
