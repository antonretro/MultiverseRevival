"""Real pixel art for the creatures: every custom enemy of a stage gets one small palette (15 colours, like a SNES sprite), hard edges.
The video blurs colours into each other; here each pixel goes back to one of the sprite's own colours.

    python crisp.py <stage.sfmb_map> [...]      changes only the pictures custom enemies use"""
import sys, base64, zlib
import numpy as np
from scipy import ndimage as nd
from scipy.cluster.vq import kmeans2


def lab(c):
    c = np.asarray(c, float) / 255; c = np.where(c > .04045, ((c + .055) / 1.055) ** 2.4, c / 12.92)
    x = c @ np.array([[.4124, .2126, .0193], [.3576, .7152, .1192], [.1805, .0722, .9505]]) / [.9505, 1, 1.089]
    f = np.where(x > .008856, np.cbrt(x), 7.787 * x + 16 / 116)
    return np.stack([116 * f[..., 1] - 16, 500 * (f[..., 0] - f[..., 1]), 200 * (f[..., 1] - f[..., 2])], -1)


def crisp(frames, n=15):
    """frames: RGBA arrays of one creature. One palette for all of them, taken from the pixels inside flat areas (not the blurred edges)"""
    out = [np.asarray(f).copy() for f in frames]; P, W = [], []
    for f in out:
        rgb = f[..., :3].astype(float); m = f[..., 3] > 127
        g = sum(np.abs(rgb - np.roll(rgb, s, a)).sum(2) for a in (0, 1) for s in (1, -1)) / 4
        P.append(rgb[m]); W.append(1 / (12 + g[m]))
    P, W = np.concatenate(P), np.concatenate(W)
    if len(np.unique(P.astype(np.uint8), axis=0)) <= n + 1: return out
    L = lab(P); rng = np.random.default_rng(5)
    C = [L[np.argmax(W)]]                                      # start: colours far apart that also cover many pixels
    for _ in range(n - 1): C.append(L[np.argmax(np.min([((L - c) ** 2).sum(1) for c in C], 0) * W)])
    C = np.array(C)
    for _ in range(25):
        k = np.argmin(((L[:, None] - C[None]) ** 2).sum(2), 1)
        C = np.array([np.average(L[k == i], 0, W[k == i]) if (k == i).any() else C[i] for i in range(len(C))])
    pal = np.array([P[k == i][np.argsort(((L[k == i] - C[i]) ** 2).sum(1))[:max(1, (k == i).sum() // 4)]].mean(0) if (k == i).any() else [0, 0, 0] for i in range(len(C))])
    for f in out:
        m = f[..., 3] > 127; f[m, :3] = np.round(pal[np.argmin(((lab(f[m][:, :3])[:, None] - C[None]) ** 2).sum(2), 1)]).astype(np.uint8); f[m, 3] = 255; f[~m] = 0
    return out


def unpack(t): return np.frombuffer(zlib.decompress(base64.b64decode(t['Data'])), np.uint8).reshape(t['Height'], t['Width'], 4)[::-1].copy()
def repack(t, a): t.update(Width=a.shape[1], Height=a.shape[0], Data=base64.b64encode(zlib.compress(a[::-1].tobytes(), 9)).decode()); t.pop('MVR_HD', None)


def pictures(kind, pics): return [p for k, v in kind.items() if k.startswith('PixelArtID') and isinstance(v, str) for p in v.split(',') if p in pics]


def level(d):
    """groups the pictures creatures share, then one palette per group"""
    pics = {t['ID']: t for t in d.get('Texture') or []}; groups = []
    for k in d.get('CustomEnemyTemplate') or []:
        s = set(pictures(k, pics)) | {p for p in pictures({'PixelArtID': ','.join(str(v) for v in k.values() if isinstance(v, str))}, pics)}
        s |= set().union(*[g for g in groups if g & s]) if groups else set(); groups = [g for g in groups if not g & s] + ([s] if s else [])
    for g in groups:
        ids = sorted(g)
        for i, a in zip(ids, crisp([unpack(pics[i]) for i in ids])): repack(pics[i], a)
    return len(groups)


if __name__ == '__main__':
    import msgpack
    for p in sys.argv[1:]:
        b = open(p, 'rb').read(); i = b.index(b'|') + 1; d = msgpack.unpackb(b[i:], strict_map_key=False); n = level(d)
        open(p, 'wb').write(b[:i] + msgpack.packb(d)); print(n, 'creatures', p.split('/')[-1])
