#!/usr/bin/env python3
"""Skeletons, skinning and skeletal animations of Wonder's BFRES v10 files (worked out on PlayerMarioSuper*):

  FSKL  +0x10 bones (0x58 each)  +0x18 matrix -> bone (u16 list: smooth matrices first, then rigid)
        +0x20 inverse bind matrices (3x4 floats, one per smooth matrix)  +0x38 u16 bones, u16 smooth, u16 rigid
  bone  +0x00 name  +0x20 u16 index, i16 parent  +0x2C u32 flags (bit 0 visible, bit 12 Euler XYZ rotation)
        +0x30 scale xyz, +0x3C rotation xyzw, +0x4C translation xyz
  FSKA  +0x08 name  +0x28 bone anims (0x38 each)  +0x44 u32 frame count  +0x4C u16 bone anim count
  bone anim  +0x00 name  +0x08 curves (0x30 each)  +0x10 base data (scale 3f / rotation 4f / translation 3f as flagged)
        +0x28 u32 flags (bits 3/4/5: base has scale / rotation / translation)  +0x2E u8 curve count
  curve +0x00 frames  +0x08 keys  +0x10 u16 flags (frame type bits 0-1: f32 / s16 /32 / u8; key type bits 2-3:
        f32 / s16 / s8; curve type bits 4-6: 0 cubic, 1 linear, 2 baked float)  +0x12 u16 key count
        +0x14 u32 target (0x04 scale x, 0x10 translation x, 0x20 rotation x)  +0x18 start, end, scale, offset (f32)
"""
from __future__ import annotations

import struct

import numpy as np


def _q(d, o):
    return struct.unpack_from("<Q", d, o)[0]


def _s(d, o):
    n = struct.unpack_from("<H", d, o)[0]
    return d[o + 2:o + 2 + n].decode("latin1")


def euler(x, y, z):
    cx, sx, cy, sy, cz, sz = np.cos(x), np.sin(x), np.cos(y), np.sin(y), np.cos(z), np.sin(z)
    rx = np.array([[1, 0, 0], [0, cx, -sx], [0, sx, cx]])
    ry = np.array([[cy, 0, sy], [0, 1, 0], [-sy, 0, cy]])
    rz = np.array([[cz, -sz, 0], [sz, cz, 0], [0, 0, 1]])
    return rz @ ry @ rx


def quat(x, y, z, w):
    return np.array([[1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w)],
                     [2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w)],
                     [2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)]])


class Skeleton:
    def __init__(self, d: bytes, fskl: int):
        self.d = d
        nb, ns, nr = struct.unpack_from("<HHH", d, fskl + 0x38)
        self.n_smooth = ns
        ba = _q(d, fskl + 0x10)
        self.names, self.parent, self.flags, self.srt, self.smooth = [], [], [], [], []
        for i in range(nb):
            p = ba + i * 0x58
            self.names.append(_s(d, _q(d, p)))
            self.parent.append(struct.unpack_from("<h", d, p + 0x22)[0])
            self.smooth.append(struct.unpack_from("<h", d, p + 0x24)[0])
            fl = struct.unpack_from("<I", d, p + 0x2C)[0]
            self.flags.append(fl)
            self.srt.append((np.array(struct.unpack_from("<3f", d, p + 0x30)),
                             np.array(struct.unpack_from("<4f", d, p + 0x3C)),
                             np.array(struct.unpack_from("<3f", d, p + 0x4C))))
        self.index = {n: i for i, n in enumerate(self.names)}
        self.mtx_bone = list(struct.unpack_from(f"<{ns + nr}H", d, _q(d, fskl + 0x18)))
        inv = np.frombuffer(d, "<f4", ns * 12, _q(d, fskl + 0x20)).reshape(ns, 3, 4).astype(float)
        self.inv = np.concatenate([inv, np.tile([[[0, 0, 0, 1.0]]], (ns, 1, 1))], 1)

    def visible(self, name: str) -> bool:
        i = self.index.get(name)
        return i is None or bool(self.flags[i] & 1)

    def local(self, i, srt=None):
        s, r, t = srt or self.srt[i]
        R = euler(*r[:3]) if self.flags[i] & 0x1000 else quat(*r)
        M = np.eye(4)
        M[:3, :3] = R * s[None, :]
        M[:3, 3] = t
        return M

    def world(self, pose=None):
        """pose: {bone index: (s, r, t)} overrides; returns 4x4 world matrices. A bone's scale does not carry to its
        children (segment scale compensate): children hang off the parent's unscaled frame."""
        n = len(self.names)
        W, U = [None] * n, [None] * n
        for i in range(n):
            s, r, t = (pose or {}).get(i) or self.srt[i]
            R = euler(*r[:3]) if self.flags[i] & 0x1000 else quat(*r)
            L = np.eye(4)
            L[:3, :3] = R
            L[:3, 3] = t
            p = self.parent[i]
            U[i] = L if p < 0 else U[p] @ L
            S = np.diag([s[0], s[1], s[2], 1.0])
            W[i] = U[i] @ S
        return W

    def skin(self, attrs, W, palette=(), skin=0):
        """Skinned positions / normals for one shape. _i0 holds global matrix indices (the skeleton's matrix list:
        smooth matrices first -> world x inverse bind; then rigid ones -> the vertex is in its bone's space). The
        shape's bone palette (FSHP +0x20) only lists the bones it uses."""
        pos = attrs["_p0"][:, :3]
        nrm = attrs["_n0"][:, :3]
        n = len(pos)
        ph = np.c_[pos, np.ones(n)]
        idx = attrs.get("_i0")
        if idx is None:
            if palette:                                   # no indices: the whole shape rides its one bone
                M = W[palette[0]]
                return (ph @ M.T)[:, :3], nrm @ M[:3, :3].T
            return pos, nrm
        idx = np.rint(idx).astype(int)
        if skin:                                          # columns past the shape's skin count are padding
            idx = idx[:, :skin]
        k = idx.shape[1]
        wts = attrs.get("_w0")[:, :k] if (k > 1 and attrs.get("_w0") is not None) else None
        if wts is None:
            wts = np.ones((n, 1)) if k == 1 else np.full((n, k), 1.0 / k)
        if wts.shape[1] < k:
            wts = np.c_[wts, np.zeros((n, k - wts.shape[1]))]
        wts = wts / np.maximum(wts.sum(1, keepdims=True), 1e-6)
        out_p, out_n = np.zeros((n, 3)), np.zeros((n, 3))
        mats = {}
        for j in range(k):
            for m in np.unique(idx[:, j]):
                if m >= len(self.mtx_bone):
                    continue
                if m not in mats:
                    b = self.mtx_bone[m]
                    mats[m] = W[b] @ self.inv[m] if m < self.n_smooth else W[b]
                sel = idx[:, j] == m
                M = mats[m]
                w = wts[sel, j][:, None]
                out_p[sel] += w * (ph[sel] @ M.T)[:, :3]
                out_n[sel] += w * (nrm[sel] @ M[:3, :3].T)
        return out_p, out_n


def _curve_eval(d, c, frame):
    frames_p, keys_p = _q(d, c), _q(d, c + 8)
    flags, nkeys = struct.unpack_from("<HH", d, c + 0x10)
    start, end, scale, offset = struct.unpack_from("<4f", d, c + 0x18)
    ftype, ktype, ctype = flags & 3, (flags >> 2) & 3, (flags >> 4) & 7
    if ftype == 0:
        fr = np.frombuffer(d, "<f4", nkeys, frames_p).astype(float)
    elif ftype == 1:
        fr = np.frombuffer(d, "<i2", nkeys, frames_p).astype(float) / 32.0
    else:
        fr = np.frombuffer(d, "u1", nkeys, frames_p).astype(float)
    per = {0: 4, 1: 2, 2: 1}.get(ctype, 1)
    kdt = {0: "<f4", 1: "<i2", 2: "i1"}[ktype]
    keys = np.frombuffer(d, kdt, nkeys * per, keys_p).astype(float).reshape(nkeys, per)
    f = min(max(frame, fr[0]), fr[-1])
    i = int(np.searchsorted(fr, f, side="right") - 1)
    i = min(max(i, 0), nkeys - 1)
    if ctype == 2:                                        # baked: one value per frame
        v = keys[min(int(round(f - start)), nkeys - 1), 0]
    else:
        nxt = fr[i + 1] if i + 1 < nkeys else fr[i] + 1
        t = (f - fr[i]) / max(nxt - fr[i], 1e-6)
        k = keys[i]
        v = k[0] + k[1] * t + (k[2] * t * t + k[3] * t ** 3 if per == 4 else 0.0)
    return v * scale + offset


class Animations:
    def __init__(self, d: bytes):
        self.d = d
        self.by_name = {}
        i = -1
        while True:
            i = d.find(b"FSKA", i + 1)
            if i < 0:
                break
            try:
                self.by_name.setdefault(_s(d, _q(d, i + 8)), i)
            except Exception:  # noqa: BLE001
                pass

    def frames(self, name):
        """The clip's real length: the latest curve end frame (the header's +0x44 is not the loop length)."""
        if isinstance(self.by_name[name], tuple):          # borrowed from another file (Luigi -> Mario)
            return self.by_name[name][1].frames(name)
        d = self.d
        f = self.by_name[name]
        nb = struct.unpack_from("<H", d, f + 0x4C)[0]
        ba = _q(d, f + 0x28)
        end = 1.0
        for j in range(nb):
            p = ba + j * 0x38
            cur = _q(d, p + 0x08)
            for c in range(d[p + 0x2E]):
                end = max(end, struct.unpack_from("<f", d, cur + c * 0x30 + 0x1C)[0])
        return int(round(end))

    def pose(self, name, frame, skel: Skeleton, curves=True):
        if isinstance(self.by_name[name], tuple):
            return self.by_name[name][1].pose(name, frame, skel, curves)
        d = self.d
        f = self.by_name[name]
        nb = struct.unpack_from("<H", d, f + 0x4C)[0]
        ba = _q(d, f + 0x28)
        out = {}
        for j in range(nb):
            p = ba + j * 0x38
            bi = skel.index.get(_s(d, _q(d, p)))
            if bi is None:
                continue
            s, r, t = (a.copy() for a in skel.srt[bi])
            fl = struct.unpack_from("<I", d, p + 0x28)[0]
            base = _q(d, p + 0x10)
            at = base
            if fl & 0x08:
                s = np.array(struct.unpack_from("<3f", d, at)); at += 12
            if fl & 0x10:
                r = np.array(struct.unpack_from("<4f", d, at)); at += 16
            if fl & 0x20:
                t = np.array(struct.unpack_from("<3f", d, at)); at += 12
            ncurve = d[p + 0x2E] if curves else 0
            cur = _q(d, p + 0x08)
            for c in range(ncurve):
                cp = cur + c * 0x30
                tgt = struct.unpack_from("<I", d, cp + 0x14)[0]
                v = _curve_eval(d, cp, frame)
                if 0x04 <= tgt <= 0x0C:
                    s[(tgt - 0x04) // 4] = v
                elif 0x10 <= tgt <= 0x18:
                    t[(tgt - 0x10) // 4] = v
                elif 0x20 <= tgt <= 0x2C:
                    r[(tgt - 0x20) // 4] = v
            out[bi] = (s, r, t)
        return out
