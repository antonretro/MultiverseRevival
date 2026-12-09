#!/usr/bin/env python3
"""Numeric parity check: our live Wonder 3D background (game/render/Backdrop3D*) against reference frames of the real game.

    python -I tools/wonder/parity3d.py <theme> --ref <ref dir> --ours <ours dir> [--sheet out.png]

<ref dir>/ref.json (written by hand once per theme, numbers only; the frames themselves never go in git):
  {
    "size": [1280, 720],                      # frame size both sets are scaled to before measuring
    "frames": [{"file": "ref_00.png", "camX": 10.0}, ...],   # camX: camera centre, course units (1 unit = 1 tile)
    "bg": [[x0, y0, x1, y1], ...],            # background-only boxes (fractions of the frame): no tiles, HUD, player
    "landmarks": [{"name": "castle", "frame": 0, "box": [x0, y0, x1, y1], "key": [r, g, b], "tol": 40}, ...],
    "bands": [[y0, y1], ...]                  # row bands (fractions) whose sideways scroll is compared between frames
  }
<ours dir> holds our frames with the same file names, rendered at the same camX (tools/wonder/b3_shots.sh).

Checks (each PASS / FAIL with its numbers; tolerances below are the gate, stated up front):
  horizon     row where the sky ends, per frame          |ours - ref| <= 0.02 frame heights
  bbox        each landmark's box (colour-keyed)          IoU >= 0.70 and centre offset <= 0.02 frame widths
  colour      mean CIELAB per bg box per frame            median dE76 <= 6, max dE76 <= 12
  depth       order of the bands by scroll speed          same order (Kendall tau >= 0.8)
  scroll      sideways shift per band per camera step     |ours - ref| <= max(3 px, 10 %)
The side-by-side sheet (--sheet) is for people only; it is never part of the verdict.
"""
from __future__ import annotations

import argparse
import json
import sys
from pathlib import Path

import numpy as np
from PIL import Image

TOL = dict(horizon=0.02, iou=0.70, centre=0.02, de_med=6.0, de_max=12.0, tau=0.8, scroll_px=3.0, scroll_rel=0.10)


def load(path: Path, size) -> np.ndarray:
    im = Image.open(path).convert("RGB")
    if im.size != tuple(size):
        im = im.resize(tuple(size), Image.LANCZOS)
    return np.asarray(im, np.float32) / 255.0


def to_lab(rgb: np.ndarray) -> np.ndarray:
    c = np.where(rgb > 0.04045, ((rgb + 0.055) / 1.055) ** 2.4, rgb / 12.92)
    m = np.array([[0.4124, 0.3576, 0.1805], [0.2126, 0.7152, 0.0722], [0.0193, 0.1192, 0.9505]], np.float32)
    xyz = c @ m.T / np.array([0.95047, 1.0, 1.08883], np.float32)
    f = np.where(xyz > 0.008856, np.cbrt(xyz), 7.787 * xyz + 16 / 116)
    return np.stack([116 * f[..., 1] - 16, 500 * (f[..., 0] - f[..., 1]), 200 * (f[..., 1] - f[..., 2])], -1)


def box_px(b, W, H):
    return int(b[0] * W), int(b[1] * H), max(int(b[0] * W) + 1, int(b[2] * W)), max(int(b[1] * H) + 1, int(b[3] * H))


def horizon_row(img: np.ndarray, cols) -> float:
    """Sky end: first row from the top (inside the bg columns) whose mean colour is more than 12 dE from the sky colour
    extrapolated from the top quarter's vertical gradient. Returned as a fraction of the height."""
    H = img.shape[0]
    x0, x1 = cols
    lab = to_lab(img[:, x0:x1]).mean(1)                        # per-row mean Lab
    top = max(4, H // 4)
    ys = np.arange(top)
    fit = [np.polyfit(ys, lab[:top, k], 1) for k in range(3)]
    for y in range(top, H):
        pred = np.array([np.polyval(f, y) for f in fit])
        if np.linalg.norm(lab[y] - pred) > 12.0:
            return y / H
    return 1.0


def key_box(img, box, key, tol):
    W, H = img.shape[1], img.shape[0]
    x0, y0, x1, y1 = box_px(box, W, H)
    sub = img[y0:y1, x0:x1] * 255.0
    m = np.linalg.norm(sub - np.array(key, np.float32), axis=-1) < tol
    if m.sum() < 16:
        return None
    ys, xs = np.nonzero(m)
    return ((x0 + xs.min()) / W, (y0 + ys.min()) / H, (x0 + xs.max() + 1) / W, (y0 + ys.max() + 1) / H)


def iou(a, b):
    ix = max(0.0, min(a[2], b[2]) - max(a[0], b[0]))
    iy = max(0.0, min(a[3], b[3]) - max(a[1], b[1]))
    u = (a[2] - a[0]) * (a[3] - a[1]) + (b[2] - b[0]) * (b[3] - b[1]) - ix * iy
    return ix * iy / u if u > 0 else 0.0


def band_shift(a: np.ndarray, b: np.ndarray, maxs: int) -> float:
    """Sideways shift (px, + = content moved left) of band b relative to band a: best match of the column-mean
    luminance profiles (gradient, so flat colour does not vote), sub-pixel by a parabola through the best three."""
    pa = np.diff(a.mean((0, 2)))
    pb = np.diff(b.mean((0, 2)))
    n = len(pa)
    errs = []
    for s in range(-maxs, maxs + 1):
        lo, hi = max(0, s), min(n, n + s)
        if hi - lo < n // 3:
            errs.append(1e9)
            continue
        d = pa[lo:hi] - pb[lo - s:hi - s]
        errs.append(float((d * d).mean()))
    errs = np.array(errs)
    i = int(errs.argmin())
    off = 0.0
    if 0 < i < len(errs) - 1:
        e0, e1, e2 = errs[i - 1], errs[i], errs[i + 1]
        den = e0 - 2 * e1 + e2
        off = 0.5 * (e0 - e2) / den if den > 1e-12 else 0.0
    return i - maxs + off


def kendall(a, b) -> float:
    n, s, c = len(a), 0, 0
    for i in range(n):
        for j in range(i + 1, n):
            p = np.sign(a[i] - a[j]) * np.sign(b[i] - b[j])
            s += p
            c += 1
    return s / c if c else 1.0


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("theme")
    ap.add_argument("--ref", required=True, type=Path)
    ap.add_argument("--ours", required=True, type=Path)
    ap.add_argument("--sheet", type=Path)
    ap.add_argument("--json", type=Path, help="write the numbers here too")
    a = ap.parse_args()
    spec = json.loads((a.ref / "ref.json").read_text())
    size = spec.get("size", [1280, 720])
    W, H = size
    frames = spec["frames"]
    R = [load(a.ref / f["file"], size) for f in frames]
    O = [load(a.ours / f["file"], size) for f in frames]
    results = []

    def report(name, ok, detail):
        results.append(dict(check=name, ok=bool(ok), detail=detail))
        print(f"{'PASS' if ok else 'FAIL'}  {name:<28} {detail}")

    # horizon (bg columns: the union of the bg boxes' x range)
    bx = [box_px(b, W, H) for b in spec["bg"]]
    cols = (min(b[0] for b in bx), max(b[2] for b in bx))
    for i, f in enumerate(frames):
        hr, ho = horizon_row(R[i], cols), horizon_row(O[i], cols)
        report(f"horizon {f['file']}", abs(ho - hr) <= TOL["horizon"], f"ref {hr:.3f} ours {ho:.3f} (|d| {abs(ho - hr):.3f} <= {TOL['horizon']})")

    # landmark boxes
    for lm in spec.get("landmarks", []):
        i = lm["frame"]
        br = key_box(R[i], lm["box"], lm["key"], lm.get("tol", 40))
        bo = key_box(O[i], lm["box"], lm["key"], lm.get("tol", 40))
        if br is None or bo is None:
            report(f"bbox {lm['name']}", False, f"not found ({'ref' if br is None else 'ours'})")
            continue
        u = iou(br, bo)
        dc = abs((br[0] + br[2]) / 2 - (bo[0] + bo[2]) / 2)
        report(f"bbox {lm['name']}", u >= TOL["iou"] and dc <= TOL["centre"], f"IoU {u:.2f} (>= {TOL['iou']}), centre dx {dc:.3f} (<= {TOL['centre']})")

    # colour per bg box
    des = []
    for i in range(len(frames)):
        lr, lo = to_lab(R[i]), to_lab(O[i])
        for (x0, y0, x1, y1) in bx:
            des.append(float(np.linalg.norm(lr[y0:y1, x0:x1].reshape(-1, 3).mean(0) - lo[y0:y1, x0:x1].reshape(-1, 3).mean(0))))
    des = np.array(des)
    report("colour dE76", np.median(des) <= TOL["de_med"] and des.max() <= TOL["de_max"],
           f"median {np.median(des):.1f} (<= {TOL['de_med']}), max {des.max():.1f} (<= {TOL['de_max']}), {len(des)} regions")

    # scroll + depth order: consecutive frame pairs, per band
    bands = spec.get("bands", [])
    if bands and len(frames) > 1:
        x0c, x1c = cols
        sr_all, so_all = [], []
        for i in range(len(frames) - 1):
            sr, so = [], []
            for (y0, y1) in bands:
                ya, yb = int(y0 * H), int(y1 * H)
                sr.append(band_shift(R[i][ya:yb, x0c:x1c], R[i + 1][ya:yb, x0c:x1c], (x1c - x0c) // 3))
                so.append(band_shift(O[i][ya:yb, x0c:x1c], O[i + 1][ya:yb, x0c:x1c], (x1c - x0c) // 3))
            for k, (r, o) in enumerate(zip(sr, so)):
                tol = max(TOL["scroll_px"], TOL["scroll_rel"] * abs(r))
                report(f"scroll step{i} band{k}", abs(o - r) <= tol, f"ref {r:+.1f}px ours {o:+.1f}px (|d| <= {tol:.1f})")
            sr_all.append(sr)
            so_all.append(so)
        mr, mo = np.mean(sr_all, 0), np.mean(so_all, 0)
        t = kendall(mr, mo)
        report("depth order (bands)", t >= TOL["tau"], f"Kendall tau {t:.2f} (>= {TOL['tau']}); ref {np.round(mr, 1).tolist()} ours {np.round(mo, 1).tolist()}")

    n_ok = sum(r["ok"] for r in results)
    print(f"{a.theme}: {n_ok}/{len(results)} PASS")
    if a.json:
        a.json.write_text(json.dumps(dict(theme=a.theme, passed=n_ok, total=len(results), checks=results, tol=TOL), indent=1))
    if a.sheet:  # people only
        rows = [np.concatenate([R[i], O[i]], 1) for i in range(len(frames))]
        Image.fromarray((np.concatenate(rows, 0) * 255).astype(np.uint8)).resize((W, H * len(frames) // 2)).save(a.sheet)
    return 0 if n_ok == len(results) else 1


if __name__ == "__main__":
    sys.exit(main())
