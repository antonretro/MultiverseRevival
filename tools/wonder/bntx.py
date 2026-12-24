#!/usr/bin/env python3
"""Decode the textures inside a Switch BFRES (.bfres / .bfres.zs, embedded BNTX) to PNG.

    python -I bntx.py <file.bfres.zs> <out dir> [name glob]
"""
from __future__ import annotations

import fnmatch
import struct
import sys
from pathlib import Path

import numpy as np
import texture2ddecoder as t2d
import zstandard
from PIL import Image

ASTC = {0x2d: (4, 4), 0x2e: (5, 4), 0x2f: (5, 5), 0x30: (6, 5), 0x31: (6, 6), 0x32: (8, 5), 0x33: (8, 6), 0x34: (8, 8),
        0x35: (10, 5), 0x36: (10, 6), 0x37: (10, 8), 0x38: (10, 10), 0x39: (12, 10), 0x3a: (12, 12)}
BC = {0x1a: (8, t2d.decode_bc1), 0x1c: (16, t2d.decode_bc3), 0x1d: (8, t2d.decode_bc4),
      0x1e: (16, t2d.decode_bc5), 0x1f: (16, t2d.decode_bc6), 0x20: (16, t2d.decode_bc7)}


def load(path: Path) -> bytes:
    d = path.read_bytes()
    if d[:4] == b"\x28\xb5\x2f\xfd":
        d = zstandard.ZstdDecompressor().decompressobj().decompress(d)
    return d


def deswizzle(data: bytes, wblk: int, hblk: int, bpp: int, bh: int) -> bytes:
    """Tegra X1 block-linear -> linear, for wblk x hblk elements of bpp bytes, block height bh GOBs."""
    wbytes = wblk * bpp
    gobs_w = (wbytes + 63) // 64
    x = np.arange(wbytes, dtype=np.int64)[None, :]
    y = np.arange(hblk, dtype=np.int64)[:, None]
    gob = (y // (8 * bh)) * 512 * bh * gobs_w + (x // 64) * 512 * bh + ((y % (8 * bh)) // 8) * 512
    addr = gob + ((x % 64) // 32) * 256 + ((y % 8) // 2) * 64 + ((x % 32) // 16) * 32 + (y % 2) * 16 + (x % 16)
    src = np.frombuffer(data, np.uint8)
    need = int(addr.max()) + 1
    if src.size < need:
        src = np.concatenate([src, np.zeros(need - src.size, np.uint8)])
    return src[addr].tobytes()


def _bc4_snorm(blk: np.ndarray, w: int, h: int) -> np.ndarray:
    """Signed BC4 blocks (n x 8 bytes) -> h x w bytes, 128 = 0. The library decodes them as unsigned: every block whose two end values
    have different signs came out wrong (dotted lines wherever a relief map crosses zero)."""
    e = np.maximum(blk[:, :2].astype(np.int8).astype(np.float32), -127.0)
    a, b = e[:, :1], e[:, 1:2]
    k = np.arange(1, 7, dtype=np.float32)[None, :]
    seven = ((7 - k) * a + k * b) / 7
    five = np.concatenate([((5 - k[:, :4]) * a + k[:, :4] * b) / 5, np.full_like(a, -127), np.full_like(a, 127)], 1)
    pal = np.concatenate([a, b, np.where(a > b, seven, five)], 1)
    bits = np.zeros(len(blk), np.uint64)
    for i in range(6):
        bits |= blk[:, 2 + i].astype(np.uint64) << np.uint64(8 * i)
    idx = (bits[:, None] >> (np.arange(16, dtype=np.uint64) * np.uint64(3))[None, :]) & np.uint64(7)
    px = np.take_along_axis(pal, idx.astype(np.int64), 1)
    wb, hb = (w + 3) // 4, (h + 3) // 4
    return np.rint(px + 128).clip(0, 255).astype(np.uint8).reshape(hb, wb, 4, 4).transpose(0, 2, 1, 3).reshape(hb * 4, wb * 4)[:h, :w]


def pages(d: bytes, name: str):
    """Every page of an array texture (the ground's 105 edge shapes): a list of PIL images."""
    out = []
    for k in range(4096):
        got = [im for n, im, _ in textures(d, name, k)]
        if not got:
            return out
        out.append(got[0])
    return out


def textures(d: bytes, only: str | None = None, page: int = 0):
    """Yield (name, PIL image) for every texture in the first BNTX inside d (only: that one; page: of an array texture)."""
    b = d.find(b"BNTX")
    if b < 0:
        return
    nx = b + 0x20
    assert d[nx:nx + 4] == b"NX  ", d[nx:nx + 4]
    count = struct.unpack_from("<I", d, nx + 4)[0]
    arr = struct.unpack_from("<q", d, nx + 8)[0]
    for i in range(count):
        ti = b + struct.unpack_from("<q", d, b + arr + i * 8)[0]
        assert d[ti:ti + 4] == b"BRTI"
        flags, dim, tile, swz, mips = struct.unpack_from("<BBHHH", d, ti + 0x10)
        fmt = struct.unpack_from("<I", d, ti + 0x1C)[0]
        w, h = struct.unpack_from("<II", d, ti + 0x24)
        layout = struct.unpack_from("<I", d, ti + 0x34)[0]
        name_at = b + struct.unpack_from("<q", d, ti + 0x60)[0]
        ptrs = b + struct.unpack_from("<q", d, ti + 0x70)[0]
        n = struct.unpack_from("<H", d, name_at)[0]
        name = d[name_at + 2:name_at + 2 + n].decode()
        if only is not None and name != only:
            continue
        n_pages, size = struct.unpack_from("<I", d, ti + 0x30)[0], struct.unpack_from("<I", d, ti + 0x50)[0]
        if page >= max(n_pages, 1):
            return
        mip0 = b + struct.unpack_from("<q", d, ptrs)[0] + page * (size // max(n_pages, 1))
        bh = 1 << (layout & 7)
        kind = fmt >> 8
        try:
            if kind in ASTC:
                bw, bhh = ASTC[kind]
                wb, hb = (w + bw - 1) // bw, (h + bhh - 1) // bhh
                lin = deswizzle(d[mip0:mip0 + wb * hb * 16 * 4 + 0x20000], wb, hb, 16, bh)
                rgba = t2d.decode_astc(lin, w, h, bw, bhh)
            elif kind in BC:
                bpp, fn = BC[kind]
                wb, hb = (w + 3) // 4, (h + 3) // 4
                lin = deswizzle(d[mip0:mip0 + wb * hb * bpp * 4 + 0x20000], wb, hb, bpp, bh)
                if kind in (0x1d, 0x1e) and (fmt & 0xFF) == 2:      # BC4 / BC5 SNORM (normal maps)
                    blk = np.frombuffer(lin, np.uint8)[:wb * hb * bpp].reshape(-1, bpp)
                    a = np.full((h, w, 4), 255, np.uint8)
                    a[..., 0] = _bc4_snorm(blk[:, :8], w, h)
                    a[..., 1] = _bc4_snorm(blk[:, 8:], w, h) if kind == 0x1e else a[..., 0]
                    yield name, Image.fromarray(a, "RGBA"), fmt
                    continue
                rgba = fn(lin, w, h)
            elif kind in (0x0b, 0x0c):
                lin = deswizzle(d[mip0:mip0 + w * h * 4 * 2 + 0x20000], w, h, 4, bh)
                img = Image.frombytes("RGBA", (w, h), lin)
                if kind == 0x0c:
                    r, g, bb, a = img.split()
                    img = Image.merge("RGBA", (bb, g, r, a))
                yield name, img, fmt
                continue
            elif kind == 0x02:
                lin = deswizzle(d[mip0:mip0 + w * h * 2 + 0x20000], w, h, 1, bh)
                yield name, Image.frombytes("L", (w, h), lin).convert("RGBA"), fmt
                continue
            else:
                print(f"  ? {name}: format {fmt:#06x} skipped", file=sys.stderr)
                continue
        except Exception as e:  # noqa: BLE001
            print(f"  ! {name}: {e}", file=sys.stderr)
            continue
        # texture2ddecoder returns BGRA
        img = Image.frombytes("RGBA", (w, h), rgba, "raw", "BGRA")
        yield name, img, fmt


def main() -> int:
    src, out = Path(sys.argv[1]), Path(sys.argv[2])
    pat = sys.argv[3] if len(sys.argv) > 3 else "*"
    out.mkdir(parents=True, exist_ok=True)
    for name, img, fmt in textures(load(src)):
        if fnmatch.fnmatch(name, pat):
            img.save(out / f"{name}.png")
            print(f"{fmt:#06x} {img.size[0]}x{img.size[1]} {name}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
