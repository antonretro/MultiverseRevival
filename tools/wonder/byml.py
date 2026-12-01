#!/usr/bin/env python3
"""Minimal BYML (v2-v7, little endian "YB") reader -> Python dicts / lists / scalars. Enough for Wonder's course maps
(BancMapUnit/*.bcett.byml.zs).

    python -I byml.py <file.byml[.zs]>     # prints the document as JSON
"""
from __future__ import annotations

import json
import struct
import sys
from pathlib import Path

import zstandard


def _u24(d, o):
    return d[o] | d[o + 1] << 8 | d[o + 2] << 16


class Byml:
    def __init__(self, d: bytes):
        if d[:4] == b"\x28\xb5\x2f\xfd":
            d = zstandard.ZstdDecompressor().decompressobj().decompress(d)
        assert d[:2] == b"YB", d[:2]
        self.d = d
        _, ver, keys, strs, root = struct.unpack_from("<2sHIII", d, 0)
        self.keys = self._strtab(keys) if keys else []
        self.strs = self._strtab(strs) if strs else []
        self.root = self._node(d[root], root) if root else None

    def _strtab(self, o):
        d = self.d
        assert d[o] == 0xC2
        n = _u24(d, o + 1)
        offs = struct.unpack_from(f"<{n + 1}I", d, o + 4)
        return [d[o + offs[i]:d.index(b"\0", o + offs[i])].decode("utf-8", "replace") for i in range(n)]

    def _value(self, t, raw: int, at: int):
        d = self.d
        if t == 0xA0:
            return self.strs[raw]
        if t in (0xC0, 0xC1, 0xC8, 0xC9):                 # containers: raw is an offset
            return self._node(d[raw], raw)
        if t == 0xD0:
            return bool(raw)
        if t == 0xD1:
            return struct.unpack("<i", struct.pack("<I", raw))[0]
        if t == 0xD2:
            return struct.unpack("<f", struct.pack("<I", raw))[0]
        if t == 0xD3:
            return raw
        if t in (0xD4, 0xD5, 0xD6):                       # 64-bit: raw is an offset
            fmt = {0xD4: "<q", 0xD5: "<Q", 0xD6: "<d"}[t]
            return struct.unpack_from(fmt, d, raw)[0]
        if t == 0xFF:
            return None
        return raw

    def _node(self, t, o):
        d = self.d
        if t == 0xC0:                                     # array
            n = _u24(d, o + 1)
            types = d[o + 4:o + 4 + n]
            vals = o + 4 + ((n + 3) & ~3)
            return [self._value(types[i], struct.unpack_from("<I", d, vals + 4 * i)[0], vals + 4 * i) for i in range(n)]
        if t == 0xC1:                                     # dictionary
            n = _u24(d, o + 1)
            out = {}
            for i in range(n):
                e = o + 4 + 8 * i
                k = _u24(d, e)
                vt = d[e + 3]
                raw = struct.unpack_from("<I", d, e + 4)[0]
                out[self.keys[k]] = self._value(vt, raw, e + 4)
            return out
        return None


def load(path) -> object:
    return Byml(Path(path).read_bytes()).root


if __name__ == "__main__":
    print(json.dumps(load(sys.argv[1]), indent=1, default=str)[:20000])
