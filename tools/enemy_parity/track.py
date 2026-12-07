"""Track the moving thing in a frame folder (original grabs f_<n>_<ms>.png or Revival shot_<tick>.bmp).
  python -I track.py <dir> [--tickms 16.667] -> prints  time_ms  x0 x1 y0 y1  (in 416x240 px) per frame
Background = per-pixel median of all frames; the closet (x<72) and HUD (y<40) are ignored."""
import sys, glob, os, re
import numpy as np
from PIL import Image
d = sys.argv[1]
fs = glob.glob(os.path.join(d, 'f_*.png')) or glob.glob(os.path.join(d, 'shot_*.bmp'))
def key(f):
    b = os.path.basename(f)
    m = re.match(r'f_(\d+)_(\d+)', b)
    return (int(m.group(1)), int(m.group(2))) if m else (int(re.findall(r'\d+', b)[0]), int(re.findall(r'\d+', b)[0]) * 1000 / 60)
fs.sort(key=key)
def load(f):
    im = Image.open(f).convert('RGB')
    if im.size[0] != 416: im = im.resize((416, 240), Image.NEAREST)
    return np.asarray(im).astype(np.int16)
ims = [load(f) for f in fs]
good = [i for i in ims if i.mean() > 8]
bg = np.median(np.stack(good[::max(1, len(good) // 40)]), axis=0)
for f, im in zip(fs, ims):
    if im.mean() < 8: continue   # black frame (window busy)
    diff = np.abs(im - bg).sum(axis=2) > 60
    diff[:40, :] = False; diff[:, :72] = False
    ys, xs = np.nonzero(diff)
    t = key(f)[1]
    if len(xs) < 6: print('%7.0f  none' % t); continue
    print('%7.0f  x %3d-%3d  y %3d-%3d  n=%d' % (t, xs.min(), xs.max(), ys.min(), ys.max(), len(xs)))
