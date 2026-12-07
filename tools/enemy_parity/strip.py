"""Animation strip around the tracked thing: python -I strip.py <dir> <out.png> [first_ms] [count] [pad] -> crops (scaled x4) of consecutive frames."""
import sys, glob, os, re
import numpy as np
from PIL import Image, ImageDraw
d, out = sys.argv[1], sys.argv[2]; first = float(sys.argv[3]) if len(sys.argv) > 3 else 0
count = int(sys.argv[4]) if len(sys.argv) > 4 else 16; pad = int(sys.argv[5]) if len(sys.argv) > 5 else 4
fs = glob.glob(os.path.join(d, 'f_*.png')) or glob.glob(os.path.join(d, 'shot_*.bmp'))
def key(f):
    b = os.path.basename(f); m = re.match(r'f_(\d+)_(\d+)', b)
    return (int(m.group(1)), int(m.group(2))) if m else (int(re.findall(r'\d+', b)[0]), int(re.findall(r'\d+', b)[0]) * 1000 / 60)
fs.sort(key=key)
def load(f):
    im = Image.open(f).convert('RGB')
    return im.resize((416, 240), Image.NEAREST) if im.size[0] != 416 else im
sel = [f for f in fs if key(f)[1] >= first][:count]
allims = [np.asarray(load(f)).astype(np.int16) for f in fs[::max(1, len(fs) // 40)]]
bg = np.median(np.stack(allims), axis=0)
tiles = []
for f in sel:
    im = load(f); a = np.asarray(im).astype(np.int16)
    diff = np.abs(a - bg).sum(axis=2) > 60; diff[:40, :] = False; diff[:, :72] = False
    ys, xs = np.nonzero(diff)
    if len(xs) < 6: continue
    cx, cy = (xs.min() + xs.max()) // 2, ys.max()
    box = (cx - 20, cy - 36, cx + 20, cy + 6)
    t = im.crop(box).resize((160, 168), Image.NEAREST)
    ImageDraw.Draw(t).text((2, 2), '%d' % key(f)[1], fill=(255, 255, 0)); tiles.append(t)
W = min(8, len(tiles)); H = (len(tiles) + W - 1) // W
s = Image.new('RGB', (160 * W, 168 * H), (40, 40, 40))
for i, t in enumerate(tiles): s.paste(t, ((i % W) * 160, (i // W) * 168))
s.save(out); print(len(tiles))
