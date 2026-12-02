#!/usr/bin/env python3
"""Read the meshes of a Switch BFRES (v10, as Super Mario Bros. Wonder ships them): per model, per shape: positions,
normals, tangents, UVs, vertex colours and LOD-0 triangles, plus the shape's material name.

Layout worked out on Wonder's own files (offsets from the structure start):
  FRES +0x28 model array (FMDL, 0x78 each)      +0xB0 buffer info (+0x08 = buffer section offset)
  FMDL +0x08 name  +0x20 FVTX array (0x60 each)  +0x28 FSHP array (0x60 each)  +0x68 u16 counts (FVTX, FSHP, FMAT, ...)
  FSHP +0x08 name ("<shape>__<material>")  +0x10 FVTX  +0x18 mesh array (LOD 0 first)  +0x20 bone palette
       (u16 bone indices; _i0 indexes it)  +0x58 u16 palette size, u8 skin count (1 = rigid, in bone space)
  mesh +0x20 u32 index offset, u32 primitive (3 = triangles), u32 index format (0 u8, 1 u16, 2 u32), u32 count
  FVTX +0x08 attributes (0x10 each: name, u32 format, u16 offset, u16 buffer)  +0x30 buffer sizes  +0x38 strides
       +0x48 u32 data offset (in the buffer section), u8 attributes, u8 buffers  +0x50 u32 vertex count
"""
from __future__ import annotations

import struct

import numpy as np

# NX attribute formats (u32): bits 8-15 = layout, bits 0-7 = type (1 unorm, 2 snorm, 3 uint, 4 sint, 5 float)
_LAYOUT = {0x02: (1, 8), 0x09: (2, 8), 0x0A: (1, 16), 0x0B: (4, 8), 0x12: (2, 16), 0x14: (1, 32), 0x15: (4, 16),
           0x17: (2, 32), 0x18: (3, 32), 0x19: (4, 32)}


def _s(d: bytes, o: int) -> str:
    n = struct.unpack_from("<H", d, o)[0]
    return d[o + 2:o + 2 + n].decode("latin1")


def _q(d: bytes, o: int) -> int:
    return struct.unpack_from("<Q", d, o)[0]


def _attr(d: bytes, base: int, stride: int, off: int, count: int, fmt: int) -> np.ndarray:
    layout, typ = (fmt >> 8) & 0xFF, fmt & 0xFF
    if layout == 0x0E:                                     # 10_10_10_2 (normals / tangents)
        raw = np.ndarray((count,), "<u4", d, base + off, (stride,)).astype(np.int64)
        comps = [(raw >> s) & 0x3FF for s in (0, 10, 20)]
        out = np.stack(comps, 1).astype(float)
        if typ == 2:
            out = np.where(out >= 512, out - 1024, out) / 511.0
        else:
            out = out / 1023.0
        return out
    n, bits = _LAYOUT[layout]
    if typ == 5:
        dt = {16: "<f2", 32: "<f4"}[bits]
    else:
        dt = {(8, 1): "u1", (8, 2): "i1", (8, 3): "u1", (8, 4): "i1", (16, 1): "<u2", (16, 2): "<i2", (16, 3): "<u2",
              (16, 4): "<i2", (32, 3): "<u4", (32, 4): "<i4", (32, 1): "<u4", (32, 2): "<i4"}[(bits, typ)]
    item = np.dtype(dt).itemsize
    cols = [np.ndarray((count,), dt, d, base + off + i * item, (stride,)) for i in range(n)]
    out = np.stack(cols, 1).astype(float)
    if typ == 1:
        out /= float(2 ** bits - 1)
    elif typ == 2:
        out = np.maximum(out / float(2 ** (bits - 1) - 1), -1.0)
    return out


def meshes(d: bytes):
    """Yield dict(model, shape, material, attrs={_p0: Nx3, _n0, _t0, _u0, _u1, _c0...}, tris: Mx3) for every shape."""
    buf0 = _q(d, _q(d, 0xB0) + 8)
    o = _q(d, 0x28)
    while d[o:o + 4] == b"FMDL":
        model = _s(d, _q(d, o + 8))
        nshp = struct.unpack_from("<H", d, o + 0x6A)[0]
        shp0 = _q(d, o + 0x28)
        for j in range(nshp):
            p = shp0 + j * 0x60
            if d[p:p + 4] != b"FSHP":
                break
            name = _s(d, _q(d, p + 8))
            fv = _q(d, p + 0x10)
            mesh = _q(d, p + 0x18)
            ioff, prim, ifmt, icount = struct.unpack_from("<IIII", d, mesh + 0x20)
            nattr, nbuf = d[fv + 0x4C], d[fv + 0x4D]
            vcount = struct.unpack_from("<I", d, fv + 0x50)[0]
            dataoff = struct.unpack_from("<I", d, fv + 0x48)[0]
            sizes = [struct.unpack_from("<I", d, _q(d, fv + 0x30) + i * 0x10)[0] for i in range(nbuf)]
            strides = [struct.unpack_from("<I", d, _q(d, fv + 0x38) + i * 0x10)[0] for i in range(nbuf)]
            starts, at = [], buf0 + dataoff
            for sz in sizes:
                starts.append(at)
                at += (sz + 7) & ~7
            attrs = {}
            for a in range(nattr):
                ap = _q(d, fv + 8) + a * 0x10
                an = _s(d, _q(d, ap))
                fmt, aoff, abuf = struct.unpack_from("<IHH", d, ap + 8)
                try:
                    attrs[an] = _attr(d, starts[abuf], strides[abuf], aoff, vcount, fmt)
                except KeyError:
                    pass
            idt = {0: "u1", 1: "<u2", 2: "<u4"}[ifmt]
            idx = np.frombuffer(d, idt, icount, buf0 + ioff).astype(np.int64)
            tris = idx[: len(idx) // 3 * 3].reshape(-1, 3) if prim == 3 else idx.reshape(-1, 3)
            mat = name.split("__", 1)[1] if "__" in name else name
            npal, skin = struct.unpack_from("<HB", d, p + 0x58)
            pal = list(struct.unpack_from(f"<{npal}H", d, _q(d, p + 0x20))) if npal and _q(d, p + 0x20) else []
            bone = struct.unpack_from("<H", d, p + 0x54)[0]          # the shape's own bone (its visibility)
            yield dict(model=model, shape=name, material=mat, attrs=attrs, tris=tris, palette=pal, skin=skin, bone=bone,
                       fskl=_q(d, o + 0x18))                  # this model's own skeleton (FMDL +0x18)
        o += 0x78
