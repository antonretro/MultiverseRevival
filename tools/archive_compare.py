#!/usr/bin/env python3
r"""Compare our render of every archive level with the author's own picture.png.
usage: python tools/archive_compare.py <out dir> [--only N] [--scales 2,2.5,3,4,5,6,8]
Needs <out>\pano\<thread>__<name>.png (tools/check_archive.ps1 -Panorama) and <out>\json\*.json (for the picture path).
For each level: finds where the author's picture sits in our whole-stage panorama (multi-scale normalised cross-correlation on grayscale, half
resolution), then scores how different the two are at that spot (share of 8x8 blocks that differ a lot). Writes <out>\compare.json,
<out>\compare.md (ranked) and <out>\side\<slug>.png (author | ours | difference) for the ones that differ most."""
import glob, json, os, sys
import numpy as np
from PIL import Image
from scipy.signal import fftconvolve

out = sys.argv[1]
only = int(sys.argv[sys.argv.index('--only') + 1]) if '--only' in sys.argv else 0
scales = [float(s) for s in (sys.argv[sys.argv.index('--scales') + 1] if '--scales' in sys.argv else '1.5,2,2.5,3,3.5,4,5,6,7,8,10,12').split(',')]
HALF = 2  # both pictures are matched at 1/HALF resolution


def gray(im):
    return np.asarray(im.convert('L'), dtype=np.float32)


def ncc_map(P, T):
    """Normalised cross-correlation of template T over image P ('valid' positions)."""
    h, w = T.shape
    if P.shape[0] < h or P.shape[1] < w:
        return None
    P = P.astype(np.float64)
    T0 = T.astype(np.float64) - float(T.mean())
    tn = np.sqrt((T0 ** 2).sum())
    if tn < 1e-3:
        return None

    def boxsum(X):  # sum over every h x w window, by integral image (exact, no FFT noise)
        I = np.zeros((X.shape[0] + 1, X.shape[1] + 1))
        I[1:, 1:] = X.cumsum(0).cumsum(1)
        return I[h:, w:] - I[:-h, w:] - I[h:, :-w] + I[:-h, :-w]

    num = fftconvolve(P, T0[::-1, ::-1], mode='valid')
    s1 = boxsum(P)
    s2 = boxsum(P * P)
    var = s2 - s1 * s1 / (h * w)
    ok = var > 1e-3 * h * w  # flat windows (sky) have no correlation
    out = np.full(num.shape, -1.0)
    out[ok] = num[ok] / (np.sqrt(var[ok]) * tn)
    return np.clip(out, -1.0, 1.0)


def match(P, A):
    best = (-1.0, None, None)
    for k in scales:
        if A.width / k < 160 or A.height / k < 96:  # a template of a few game tiles correlates with anything: not a screenshot at this scale
            continue
        t = A.resize((max(8, int(A.width / k * 1.0 * 1.0)), max(8, int(A.height / k))), Image.BILINEAR)  # to game pixels
        t = t.resize((max(4, t.width // HALF), max(4, t.height // HALF)), Image.BILINEAR)
        m = ncc_map(P, gray(t))
        if m is None:
            continue
        i = np.unravel_index(np.argmax(m), m.shape)
        v = float(m[i])
        if v > best[0]:
            best = (v, k, (i[1] * HALF, i[0] * HALF))
    return best


rows = []
jsons = glob.glob(os.path.join(out, 'json', '*.json'))
for jp in jsons:
    slug = os.path.splitext(os.path.basename(jp))[0]
    pano = os.path.join(out, 'pano', slug + '.png')
    if not os.path.exists(pano):
        continue
    try:
        r = json.load(open(jp, encoding='utf-8-sig'))
        pic = os.path.join(os.path.dirname(r['source']), 'picture.png')
        if not os.path.exists(pic):
            continue
        Pim = Image.open(pano).convert('RGB')
        Aim = Image.open(pic).convert('RGB')
        if Aim.width < 64 or Aim.height < 64:
            continue
        P = gray(Pim.resize((Pim.width // HALF, Pim.height // HALF), Image.BILINEAR))
        v, k, loc = match(P, Aim)
        row = {'slug': slug, 'file': r.get('file'), 'title': r.get('title'), 'picture': pic, 'ncc': round(v, 3), 'scale': k, 'x': None, 'y': None, 'diff': None}
        if loc is not None and v > 0.45:
            gw, gh = int(Aim.width / k), int(Aim.height / k)
            row['x'], row['y'] = int(loc[0]), int(loc[1])
            crop = Pim.crop((loc[0], loc[1], loc[0] + gw, loc[1] + gh))
            A = Aim.resize((gw, gh), Image.BILINEAR)
            a = np.asarray(A, dtype=np.int16); c = np.asarray(crop, dtype=np.int16)
            d = np.abs(a - c).sum(axis=2)
            bh, bw = gh // 8, gw // 8
            blocks = d[:bh * 8, :bw * 8].reshape(bh, 8, bw, 8).mean(axis=(1, 3))
            row['diff'] = round(float((blocks > 90).mean()), 3)
            row['_imgs'] = (A, crop, d)
        rows.append(row)
    except Exception as e:
        rows.append({'slug': slug, 'error': str(e)})
    if only and len(rows) >= only:
        break

located = [r for r in rows if r.get('diff') is not None]
located.sort(key=lambda r: -r['diff'])
os.makedirs(os.path.join(out, 'side'), exist_ok=True)
for r in located[:60]:
    A, crop, d = r['_imgs']
    s = max(1, int(round(r['scale'])))
    w, h = A.width * s, A.height * s
    dimg = Image.fromarray(np.clip(d, 0, 255).astype(np.uint8)).convert('RGB')
    sheet = Image.new('RGB', (w * 3 + 8, h), (30, 30, 40))
    for i, im in enumerate((A, crop, dimg)):
        sheet.paste(im.resize((w, h), Image.NEAREST), (i * (w + 4), 0))
    sp = os.path.join(out, 'side', r['slug'] + '.png')
    sheet.save(sp)
    r['side'] = sp
for r in rows:
    r.pop('_imgs', None)
json.dump(rows, open(os.path.join(out, 'compare.json'), 'w'), indent=1)
lost = [r for r in rows if r.get('diff') is None and 'error' not in r]
L = ['# Ours vs the authors\' own pictures', '', f'{len(rows)} levels with a picture.png and a panorama: {len(located)} located in our render, {len(lost)} not located (picture is not a game screenshot, or another spot/edit), {len([r for r in rows if "error" in r])} errors.', '',
     '| rank | level | diff (share of 8x8 blocks that differ) | ncc | scale | side by side |', '|---|---|---|---|---|---|']
for i, r in enumerate(located[:100], 1):
    L.append(f"| {i} | {r['file']} ({r['title']}) | {r['diff']} | {r['ncc']} | {r['scale']} | {r.get('side', '')} |")
open(os.path.join(out, 'compare.md'), 'w', encoding='utf-8').write('\n'.join(L) + '\n')
print('located', len(located), 'lost', len(lost), '->', os.path.join(out, 'compare.md'))
