"""Real pixel art for a stage's scenery. A video map holds the same tile many times, each time with different video noise. Cells that show
the same tile are put on top of each other (median: noise, trails and things that passed by vanish), then every pixel becomes one of a
small set of the stage's own colours, with hard edges.

    python pixel.py <map picture in> <out> [colours]      try it on a picture"""
import sys
import numpy as np
from crisp import lab


def same(cells, near, blur=1):
    """groups of cells that show the same tile: index of the group's leader for every cell"""
    n = len(cells); L = lab(cells.reshape(-1, 3)).reshape(n, 16, 16, 3).astype(np.float32)
    L *= 20 / max(4., float(np.median(L[..., 0].reshape(n, -1).std(1)[L[..., 0].reshape(n, -1).std(1) > 1.5])) * 2.2)  # a dark, flat stage counts small differences
    if blur: L = (L + np.roll(L, 1, 1) + np.roll(L, 1, 2) + np.roll(np.roll(L, 1, 1), 1, 2)) / 4
    V = L[:, 1:, 1:].reshape(n, -1); sq = (V * V).sum(1); D = np.empty((n, n), np.float32)
    for i in range(0, n, 512): D[i:i + 512] = sq[i:i + 512, None] + sq[None] - 2 * V[i:i + 512] @ V.T
    D = np.sqrt(np.maximum(D, 0) / (15 * 15)); lead = np.full(n, -1); free = np.ones(n, bool)
    while free.any():
        c = ((D < near) & free[None]).sum(1) * free; i = int(np.argmax(c)); m = (D[i] < near) & free; m[i] = True; lead[m] = i; free[m] = False
    return lead, D


def palette(rgb, n, seed=5):
    """n colours that cover the picture; pixels on blurred edges hardly count"""
    f = rgb.astype(float); g = sum(np.abs(f - np.roll(f, s, a)).sum(2) for a in (0, 1) for s in (1, -1)) / 4
    P = f.reshape(-1, 3); W = (1 / (10 + g)).ravel(); key = (P // 4).astype(int) @ [4096, 64, 1]
    u, inv = np.unique(key, return_inverse=True); w = np.bincount(inv, W); c = np.stack([np.bincount(inv, W * P[:, k]) / w for k in range(3)], 1)
    L = lab(c); C = [L[np.argmax(w)]]; ws = w ** .35
    for _ in range(n - 1): C.append(L[np.argmax(np.min([((L - q) ** 2).sum(1) for q in C], 0) * ws)])
    C = np.array(C)
    for _ in range(30):
        k = np.argmin(((L[:, None] - C[None]) ** 2).sum(2), 1)
        C = np.array([np.average(L[k == i], 0, w[k == i]) if (k == i).any() else C[i] for i in range(n)])
    return C, np.array([np.average(c[k == i], 0, w[k == i]) if (k == i).any() else [0, 0, 0] for i in range(n)])


def sharpen(rgb, amount):
    """the video softens every edge a little: this puts the step back"""
    b = sum(np.pad(rgb, ((1, 1), (1, 1), (0, 0)), 'edge')[1 + y:rgb.shape[0] + 1 + y, 1 + x:rgb.shape[1] + 1 + x] for y, x in ((0, 1), (0, -1), (1, 0), (-1, 0), (0, 0))) / 5
    return np.clip(rgb + amount * (rgb - b), 0, 255)


def snap(rgb, C, pal, noise=14):
    q = np.round(np.clip(rgb, 0, 255) / 2).astype(int).reshape(-1, 3) @ [65536, 256, 1]; u, inv = np.unique(q, return_inverse=True)  # each colour once
    L = lab(np.stack([u >> 16, u >> 8 & 255, u & 255], 1) * 2.); k = np.concatenate([np.argmin(((L[i:i + 16384, None] - C[None]) ** 2).sum(2), 1) for i in range(0, len(L), 16384)])[inv]
    k = k.reshape(rgb.shape[:2]); h, w = k.shape
    for _ in range(2):  # a lone pixel barely different from what surrounds it is noise; a lone bright one is a highlight and stays
        N = np.stack([np.roll(k, s, a) for a in (0, 1) for s in (1, -1)]); alone = (N != k).all(0); best = N[0]; votes = (N == N[0]).sum(0)
        for q in N[1:]:
            v = (N == q).sum(0); best = np.where(v > votes, q, best); votes = np.maximum(votes, v)
        k = np.where(alone & (votes >= 2) & (((C[k] - C[best]) ** 2).sum(-1) < noise ** 2), best, k)
    return np.round(pal[k])


def clean(A, colours=40, near=5.5, keep=(), sharp=.5, noise=6, gain=1., back=None):
    """A: (h*16, w*16, 3) floats. keep: cells left alone by the tile step (still snapped to the colours)"""
    h, w = A.shape[0] // 16, A.shape[1] // 16; c = np.clip(A, 0, 255).reshape(h, 16, w, 16, 3).transpose(0, 2, 1, 3, 4).reshape(h * w, 16, 16, 3)
    lead, _ = same(c, near); o = c.copy()
    for i in np.unique(lead):
        m = np.flatnonzero(lead == i)
        if len(m) > 2: o[m] = np.median(c[m[:400]], 0)
    for x, y in keep: o[y * w + x] = c[y * w + x]
    if back is not None:  # open cells whose picture is there only once or twice: a trail over the background. The nearest real one takes its place
        n = np.bincount(lead, minlength=len(c))[lead].reshape(h, w); O = o.reshape(h, w, 16, 16, 3); src = {q for q in back if n[q[1], q[0]] >= 12}
        for x, y in back:
            if n[y, x] >= 3 or not src: continue
            u, v = min(src, key=lambda q: (abs(q[0] - x) * 1.5 + abs(q[1] - y), q)); O[y, x] = O[v, u]
        o = O.reshape(h * w, 16, 16, 3)
    B = sharpen(gain * o.reshape(h, w, 16, 16, 3).transpose(0, 2, 1, 3, 4).reshape(h * 16, w * 16, 3), sharp); C, pal = palette(B, colours)
    return snap(B, C, pal, noise).astype(np.float32), len(np.unique(lead))


if __name__ == '__main__':
    from PIL import Image
    A = np.asarray(Image.open(sys.argv[1]).convert('RGB')).astype(np.float32); A = A[:A.shape[0] // 16 * 16, :A.shape[1] // 16 * 16]
    B, n = clean(A, int(sys.argv[3]) if len(sys.argv) > 3 else 40); Image.fromarray(B.astype(np.uint8)).save(sys.argv[2]); print(n, 'different tiles')
