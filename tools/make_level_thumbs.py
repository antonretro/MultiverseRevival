"""Level previews for the levels server, from the game's own --snapshot pictures (Anthony, Dec 16: "Many of them also
don't have previews so fix").

  python -I tools/make_level_thumbs.py BMP_DIR OUT_DIR [--levels LEVELS.jsonl]

BMP_DIR/<sha1>.bmp: the world at the level's start, no HUD, rendered by MultiverseRevival.exe (MVR_SHOT_LEVEL +
MVR_SHOT_NOPLAY + --snapshot) at any whole multiple of 416x240. Each becomes OUT_DIR/<sha1>.png in the form the game
uploads (game/levels/LevelThumbnails.cpp): 416x240, box-averaged like LevelThumbnails::downscale, opaque. The PNG is
compressed losslessly (zlib 9, an exact palette when the picture has 256 colours or fewer, no metadata) and must pass
server/mvr_server/thumb.py (at most 60 KB); a picture that cannot fit at 416x240 is box-averaged to 208x120 instead
(the server takes 8..416 x 8..240). LEVELS.jsonl (default E:/mvr_levels_upload/levels.jsonl) is copied beside the
PNGs, so `admin.py set-thumbs OUT_DIR` finds each level's code.
"""
import io
import os
import shutil
import sys

from PIL import Image

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'server'))
from mvr_server import thumb  # noqa: E402

W, H = 416, 240


def box(im, w, h):
    """LevelThumbnails::downscale: the plain average of each source block (whole multiples here)."""
    return im.reduce((im.width // w, im.height // h)) if im.width % w == 0 and im.height % h == 0 else \
        im.resize((w, h), Image.BOX)


def encode(im):
    """Smallest lossless PNG of an RGB picture: exact palette when it fits, else RGB; zlib 9, no metadata chunks."""
    best = None
    tries = [im]
    if len(im.getcolors(256) or []) > 0:  # 256 colours or fewer: a palette keeps every pixel exactly
        tries.append(im.quantize(colors=256, method=Image.Quantize.FASTOCTREE, dither=Image.Dither.NONE))
    for t in tries:
        if t.mode == 'P' and t.convert('RGB').tobytes() != im.tobytes():
            continue  # not exact: never used
        b = io.BytesIO()
        t.save(b, 'PNG', optimize=True, compress_level=9)
        if best is None or b.tell() < len(best):
            best = b.getvalue()
    return best


def make(src):
    im = Image.open(src).convert('RGB')  # opaque, as the game sets alpha to 255
    for w, h in ((W, H), (W // 2, H // 2), (W // 4, H // 4)):
        data = encode(box(im, w, h))
        if len(data) <= thumb.MAX_BYTES:
            thumb.check(data)
            return data, (w, h)
    raise ValueError('does not fit in 60 KB even at 104x60')


def main():
    args = [a for a in sys.argv[1:] if not a.startswith('--')]
    levels = 'E:/mvr_levels_upload/levels.jsonl'
    if '--levels' in sys.argv:
        levels = sys.argv[sys.argv.index('--levels') + 1]
        args.remove(levels)
    src_dir, out_dir = args
    os.makedirs(out_dir, exist_ok=True)
    sizes, total, n = {}, 0, 0
    for name in sorted(os.listdir(src_dir)):
        if not name.lower().endswith('.bmp'):
            continue
        data, wh = make(os.path.join(src_dir, name))
        with open(os.path.join(out_dir, os.path.splitext(name)[0] + '.png'), 'wb') as fh:
            fh.write(data)
        sizes[wh] = sizes.get(wh, 0) + 1
        total += len(data)
        n += 1
    shutil.copyfile(levels, os.path.join(out_dir, 'levels.jsonl'))
    print(f'{n} previews, {total / 1e6:.1f} MB; sizes: ' + ', '.join(f'{w}x{h}: {c}' for (w, h), c in sizes.items()))


if __name__ == '__main__':
    main()
