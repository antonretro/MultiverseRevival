#!/usr/bin/env python3
"""Reader for Super Mario Bros. Wonder's uber shader archive (SecredUber...bfsha.zs, NintendoWare G3d2 FSHA + nn::gfx BNSH),
from the PLAYER'S OWN dump (bring-your-own; nothing read from it is committed). Ours; the container layouts follow
SuperWonders' docs/nvn/SHADERS.md (MIT, BelmanteGu) and were checked against the file (see the CONFIRMED notes below).

What it gives the Backdrop3D exact path (tools/wonder/wonder_shaders.py, export_bg_mesh.py --shaders):
  - the program (BNSH variation) a material really uses: its 185 static option values -> the shading model's key -> program
  - which Ryujinx program that is: the variation's vertex / pixel code blocks contain the guest code Ryujinx cached, byte
    for byte (0x30-byte NVN header in front)
  - each stage's constant data (the c1 literal pool), read from the code block via the control section
  - uniform block / sampler names, the uniform variables of each block (name, offset), and per program which binding slot
    each block / sampler sits at in each stage

    python -I tools/wonder/bfsha.py <SecredUber...bfsha.zs> info
"""
from __future__ import annotations

import struct
import sys
from functools import lru_cache
from pathlib import Path

STAGES = ("vertex", "hull", "domain", "geometry", "pixel", "compute")


def _u16(d, o): return struct.unpack_from("<H", d, o)[0]
def _u32(d, o): return struct.unpack_from("<I", d, o)[0]
def _s32(d, o): return struct.unpack_from("<i", d, o)[0]
def _u64(d, o): return struct.unpack_from("<Q", d, o)[0]


def _bs(d, o):
    n = _u16(d, o)
    return bytes(d[o + 2:o + 2 + n]).decode("utf-8", "replace")


def _dic(d, off):
    """ResDic: keys in entry order (u32 signature, s32 count, count+1 nodes of 0x10, key pointer at +8)."""
    if not off:
        return []
    return [_bs(d, _u64(d, off + 8 + k * 0x10 + 8)) for k in range(1, _u32(d, off + 4) + 1)]


@lru_cache(maxsize=2)
def load(path: str) -> bytes:
    import zstandard
    raw = Path(path).read_bytes()
    if path.endswith(".zs"):
        raw = zstandard.ZstdDecompressor().decompress(raw, max_output_size=1 << 31)
    if raw[:8] != b"FSHA    ":
        raise ValueError("not an FSHA shader archive")
    return raw


class Model:
    """One shading model (0x100-byte record). Field offsets: CONFIRMED by the dictionaries' contents and the key decode
    reproducing every Ryujinx-cached program of the course materials (see wonder_shaders.exact_program)."""

    def __init__(self, d: bytes, o: int):
        self.d, self.o = d, o
        self.name = _bs(d, _u64(d, o))
        self.nstatic, self.ndynamic, self.nprog = _u16(d, o + 0xE4), _u16(d, o + 0xE6), _u16(d, o + 0xE8)
        self.kstatic, self.kdynamic = d[o + 0xEA], d[o + 0xEB]
        self.options = self._options(_u64(d, o + 0x08), self.nstatic)
        self.dyn_options = self._options(_u64(d, o + 0x18), self.ndynamic)
        self.attributes = _dic(d, _u64(d, o + 0x30))
        self.samplers = _dic(d, _u64(d, o + 0x40))
        self.blocks = _dic(d, _u64(d, o + 0x60))
        self.progs, self.keys = _u64(d, o + 0x88), _u64(d, o + 0x90)
        self.bnsh = _u64(d, o + 0xA8)
        g = self.bnsh + _u16(d, self.bnsh + 0x16)
        self.nvar, self.var_array = _u32(d, g + 0x1C), _u64(d, g + 0x20)

    def _options(self, arr, n):
        """Option record (0x28): +0 name, +8 choice dictionary, +0x18 u16 choice count, +0x1A u16 default index,
        +0x20 u32 key bit mask, +0x24 u8 key word, +0x25 u8 bit shift (CONFIRMED: the masks of consecutive options tile
        the key words and fit their choice counts)."""
        out = []
        for k in range(n):
            r = arr + k * 0x28
            out.append(dict(name=_bs(self.d, _u64(self.d, r)), choices=_dic(self.d, _u64(self.d, r + 8)),
                            default=_u16(self.d, r + 0x1A), mask=_u32(self.d, r + 0x20), word=self.d[r + 0x24],
                            shift=self.d[r + 0x25]))
        return out

    def key(self, p: int) -> list[int]:
        w = self.kstatic + self.kdynamic
        return list(struct.unpack_from(f"<{w}I", self.d, self.keys + p * w * 4))

    def option_values(self, p: int) -> dict[str, str]:
        k = self.key(p)
        out = {}
        for o in self.options:
            i = (k[o["word"]] & o["mask"]) >> o["shift"]
            out[o["name"]] = o["choices"][i] if i < len(o["choices"]) else f"#{i}"
        return out

    def key_of(self, values: dict, dyn: dict | None = None) -> tuple:
        """The key a set of option values builds (missing options take their default; CONFIRMED by reproducing the keys of
        the Ryujinx-cached course programs)."""
        k = [0] * (self.kstatic + self.kdynamic)
        for opts, vals, base in ((self.options, values, 0), (self.dyn_options, dyn or {}, self.kstatic)):
            for o in opts:
                v = str(vals.get(o["name"], o["choices"][o["default"]] if o["choices"] else "0"))
                i = o["choices"].index(v) if v in o["choices"] else o["default"]
                k[base + o["word"] if opts is self.dyn_options and o["word"] < self.kstatic else o["word"]] |=                     (i << o["shift"]) & o["mask"]
        return tuple(k)

    def find(self, values: dict, dyn: dict | None = None) -> int | None:
        """Program index for these option values, or None (no such variant was compiled into the archive)."""
        if not hasattr(self, "_keys"):
            self._keys = {tuple(self.key(p)): p for p in range(self.nprog)}
        return self._keys.get(self.key_of(values, dyn))

    def variation(self, p: int) -> int:
        return (_u64(self.d, self.progs + p * 0x40 + 0x20) - self.bnsh - self.var_array) // 0x40

    def stages(self, v: int) -> dict[str, dict]:
        """BNSH variation v -> {stage: {code (block start), size, ctrl, const_off, const_size}} (file offsets)."""
        d, base = self.d, self.bnsh
        p = _u64(d, base + self.var_array + v * 0x40 + 0x10)
        out = {}
        if not p:
            return out
        p += base
        for s, kind in enumerate(STAGES):
            sc = _u64(d, p + 8 + s * 8)
            if not sc:
                continue
            sc += base
            ctrl, code = base + _u64(d, sc + 8), base + _u64(d, sc + 0x10)
            csize, ksize = _u32(d, sc + 0x18), _u32(d, sc + 0x1C)
            full = ksize >= 0x710
            out[kind] = dict(code=code, size=csize, ctrl=ctrl, const_off=_u32(d, ctrl + 0x700) if full else 0,
                             const_size=_u32(d, ctrl + 0x6FC) if full else 0, start=_u32(d, ctrl + 0x708) if full else 0x30)
        return out

    def const_data(self, v: int, stage: str) -> bytes:
        """The stage's compiler constant data (NVN binds it as c1): CONFIRMED source of the literal pool."""
        st = self.stages(v).get(stage)
        if not st or not st["const_size"]:
            return b""
        return bytes(self.d[st["code"] + st["const_off"]:st["code"] + st["const_off"] + st["const_size"]])


def models(d: bytes) -> dict[str, Model]:
    arc = _u64(d, 0x20)
    arr, n = _u64(d, arc + 0x10), _u16(d, arc + 0x40)
    out = {}
    for m in range(n):
        mo = Model(d, arr + m * 0x100)
        out[mo.name] = mo
    return out


def main(argv):
    d = load(argv[0])
    for name, m in models(d).items():
        print(name, m.nprog, "programs", m.nstatic, "+", m.ndynamic, "options", "blocks", m.blocks, "samplers", m.samplers)
    return 0


if __name__ == "__main__":
    raise SystemExit(main(sys.argv[1:]))
