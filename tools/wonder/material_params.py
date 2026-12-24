#!/usr/bin/env python3
"""Material colours of Wonder's BFRES v10 files: the shader parameters (const_color0..7 etc.) each material sets.

Layout (worked out on ObjectBlockHatena, 2026-12-01):
  FMAT +0x08 name  +0x10 shader info -> +0x00 shading model  +0x58 the material's parameter data block
  shading model +0x10 -> parameter table, 0x18-byte entries: name pointer, u16 offset into the data block, u8 type
  (0x0C float, 0x0D float2, 0x0E float3, 0x0F float4)
Colours are linear light; srgb() converts for pictures. E.g. ? block const_color0 = (1.0, 0.448, 0.0) -> (255, 178, 0).
"""
from __future__ import annotations

import struct

import numpy as np


def _q(d, o):
    return struct.unpack_from("<Q", d, o)[0]


def _s(d, o):
    n = struct.unpack_from("<H", d, o)[0]
    return d[o + 2:o + 2 + n].decode("latin1", "replace")


def _owner(d: bytes):
    """FMAT offset -> the model (FMDL) it belongs to. A file with several models can hold one material name many times, each with its own
    colours (Overworld: green hills, blue hills, ten kinds of flowers)."""
    o, own = _q(d, 0x28), []
    while d[o:o + 4] == b"FMDL":
        if d[(m := _q(d, o + 0x38)):m + 4] == b"FMAT":
            own.append((m, _s(d, _q(d, o + 8))))
        o += 0x78
    own.sort()
    return lambda i: next((n for p, n in reversed(own) if p <= i), "")


def params(d: bytes) -> dict[str, dict[str, tuple]]:
    """{material: values} (the first of that name) and {"model/material": values} (each model's own)."""
    owner = _owner(d)
    out: dict[str, dict[str, tuple]] = {}
    i = -1
    while True:
        i = d.find(b"FMAT", i + 1)
        if i < 0:
            break
        try:
            name = _s(d, _q(d, i + 8))
            sm = _q(d, _q(d, i + 0x10))
            table = _q(d, sm + 0x10)
            data = _q(d, i + 0x58)
        except Exception:  # noqa: BLE001
            continue
        if not name.isidentifier():
            continue
        vals = {}
        for p in range(table, min(table + 0x2000, len(d) - 16), 8):
            v = _q(d, p)
            if not (0 < v < len(d) - 2):
                continue
            try:
                nm = _s(d, v)
            except Exception:  # noqa: BLE001
                continue
            if not nm.isidentifier():
                continue
            off, typ = struct.unpack_from("<HB", d, p + 8)
            if 0x0C <= typ <= 0x0F and off < 0x1000 and nm not in vals:
                vals[nm] = struct.unpack_from(f"<{typ - 0x0B}f", d, data + off)
        out.setdefault(name, vals)
        out[f"{owner(i)}/{name}"] = vals
    return out


def data_blocks(d: bytes, size: int = 0x300) -> dict[str, tuple[bytes, dict]]:
    """Per material: (the raw FMAT shader-parameter data block, `size` bytes from its start; {name: tex_srt tuple}).
    tex_srt params (type 0x1E TexSrt: u32 mode, f32 sx, sy, rot, tx, ty) are not in params() (floats only)."""
    out: dict[str, tuple[bytes, dict]] = {}
    i = -1
    while True:
        i = d.find(b"FMAT", i + 1)
        if i < 0:
            break
        try:
            name = _s(d, _q(d, i + 8))
            sm = _q(d, _q(d, i + 0x10))
            table = _q(d, sm + 0x10)
            data = _q(d, i + 0x58)
        except Exception:  # noqa: BLE001
            continue
        if not name.isidentifier() or name in out or not (0 < data < len(d)):
            continue
        srt = {}
        for p in range(table, min(table + 0x2000, len(d) - 16), 8):
            v = _q(d, p)
            if not (0 < v < len(d) - 2):
                continue
            try:
                nm = _s(d, v)
            except Exception:  # noqa: BLE001
                continue
            if not nm.isidentifier():
                continue
            off, typ = struct.unpack_from("<HB", d, p + 8)
            if typ == 0x1E and off < 0x1000 and nm not in srt and data + off + 24 <= len(d):
                srt[nm] = struct.unpack_from("<I5f", d, data + off)
        out[name] = (bytes(d[data:data + size]), srt)
    return out


def srgb(lin) -> np.ndarray:
    """Linear (0..1+) -> sRGB 0..1."""
    c = np.clip(np.asarray(lin[:3], float), 0, 1)
    return np.where(c <= 0.0031308, c * 12.92, 1.055 * c ** (1 / 2.4) - 0.055)


def texture_refs(d: bytes, known: set[str]) -> dict[str, list[str]]:
    """Each material's texture names (FMAT +0x20: array of name pointers), in sampler order. Several materials can
    share one atlas (e.g. a hedge's _leaf / _Flower variants), so this beats matching texture names to materials."""
    owner = _owner(d)
    out: dict[str, list[str]] = {}
    i = -1
    while True:
        i = d.find(b"FMAT", i + 1)
        if i < 0:
            break
        try:
            name = _s(d, _q(d, i + 8))
            arr = _q(d, i + 0x20)
        except Exception:  # noqa: BLE001
            continue
        if not name.isidentifier() or not (0 < arr < len(d)):
            continue
        refs = []
        for k in range(16):
            try:
                t = _s(d, _q(d, arr + 8 * k))
            except Exception:  # noqa: BLE001
                break
            if t not in known:
                break
            refs.append(t)
        out.setdefault(name, refs)
        out[f"{owner(i)}/{name}"] = refs
    return out


def shader_options(d: bytes) -> dict[str, dict]:
    """Each material's shader assignment: {"archive", "model", "options": {name: value}}. The options pick the
    variant of the shared uber shader (Wonder: archive "SecredUber", model "SecredUber") the material renders with.

    Layout (BFRES v10, worked out on DVHajimariSougen, 2026-12-06):
      FMAT +0x10 shader info: +0x00 shader assign, +0x08 attribute names, +0x18 sampler names, +0x28 bool option
        bit field, +0x30 string option value pointers, +0x46 u16 bool option count, +0x48 u16 option count
      shader assign: +0x00 archive name, +0x08 model name, +0x40 option dictionary (bool options first, then strings)
    Bool options come back as 0 / 1, string options as their text ("0", "1000", "-1", ...)."""
    out: dict[str, dict] = {}
    owner = _owner(d)
    i = -1
    while True:
        i = d.find(b"FMAT", i + 1)
        if i < 0:
            break
        try:
            name = _s(d, _q(d, i + 8))
            si = _q(d, i + 0x10)
            sa = _q(d, si)
            dic = _q(d, sa + 0x40)
            n = struct.unpack_from("<I", d, dic + 4)[0]
            names = [_s(d, _q(d, dic + 8 + 16 * (k + 1) + 8)) for k in range(n)]
            nb, nt = struct.unpack_from("<HH", d, si + 0x46)
            bits, strs = _q(d, si + 0x28), _q(d, si + 0x30)
            if nt != n or nb > n:
                continue
            opts = {}
            for k, nm in enumerate(names):
                if k < nb:
                    opts[nm] = (d[bits + k // 8] >> (k % 8)) & 1
                else:
                    opts[nm] = _s(d, _q(d, strs + 8 * (k - nb)))
            out[name] = out[f"{owner(i)}/{name}"] = {"archive": _s(d, _q(d, sa)), "model": _s(d, _q(d, sa + 8)), "options": opts}
        except Exception:  # noqa: BLE001
            continue
    return out


def render_state(d: bytes) -> dict[str, dict]:
    """Each material's render state from its render info: {"mode": "opaque" | "mask" | "translucent" | ..., "alpha_test": bool}.
    The game sets the uber shader's gsys_renderstate / gsys_alpha_test_enable options from these at run time (the stored
    option values are always 0): CONFIRMED, it turns every Hajimari course material's key into the program Ryujinx cached.

    Layout (BFRES v10, worked out on DVHajimariSougen, 2026-12-07): shader assign +0x18 render info dictionary (names);
      FMAT +0x40 the string render info values, in dictionary order (the leading gsys_render_state_mode ...
      gsys_alpha_test_enable entries are all strings)."""
    out: dict[str, dict] = {}
    i = -1
    while True:
        i = d.find(b"FMAT", i + 1)
        if i < 0:
            break
        try:
            name = _s(d, _q(d, i + 8))
            sa = _q(d, _q(d, i + 0x10))
            dic = _q(d, sa + 0x18)
            n = struct.unpack_from("<I", d, dic + 4)[0]
            names = [_s(d, _q(d, dic + 8 + 16 * (k + 1) + 8)) for k in range(min(n, 8))]
            if names[:1] != ["gsys_render_state_mode"] or "gsys_alpha_test_enable" not in names:
                continue
            strs = _q(d, i + 0x40)
            vals = [_s(d, _q(d, strs + 8 * k)) for k in range(names.index("gsys_alpha_test_enable") + 1)]
            out[name] = {"mode": vals[0], "alpha_test": vals[-1] == "true"}
        except Exception:  # noqa: BLE001
            continue
    return out


if __name__ == "__main__":                      # python -I material_params.py <model.bfres.zs> [material substring]
    import json
    import sys
    from pathlib import Path

    sys.path.insert(0, str(Path(__file__).resolve().parent))
    import bntx
    so = shader_options(bntx.load(Path(sys.argv[1])))
    want = sys.argv[2] if len(sys.argv) > 2 else ""
    print(json.dumps({k: v for k, v in so.items() if want in k}, indent=1))
