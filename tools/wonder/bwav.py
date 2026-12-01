#!/usr/bin/env python3
"""Decode Switch BWAV (PCM16 / DSP-ADPCM) streams and BARS sound banks to WAV.

    python -I bwav.py wav  <file.bwav> <out.wav>         # -> prints loop start / end in ms
    python -I bwav.py bars <file.bars(.zs)> <out dir> [name glob]
"""
from __future__ import annotations

import fnmatch
import struct
import sys
import wave
from pathlib import Path

import numpy as np
import zstandard


def _dsp(data: bytes, n: int, coefs, h1: int, h2: int) -> np.ndarray:
    out = np.empty(n, np.int16)
    c = [(coefs[2 * i], coefs[2 * i + 1]) for i in range(8)]
    o = 0
    frames = min((n + 13) // 14, len(data) // 8)        # prefetch-only clips hold less data than they announce
    n = min(n, frames * 14)
    out = out[:n]
    mv = memoryview(data)
    for f in range(frames):
        hdr = mv[f * 8]
        scale = 1 << (hdr & 0xF)
        c1, c2 = c[hdr >> 4]
        for i in range(14):
            if o >= n:
                break
            b = mv[f * 8 + 1 + i // 2]
            nib = (b >> 4) if i % 2 == 0 else (b & 0xF)
            if nib >= 8:
                nib -= 16
            s = ((nib * scale) << 11) + 1024 + c1 * h1 + c2 * h2
            s >>= 11
            if s > 32767:
                s = 32767
            elif s < -32768:
                s = -32768
            out[o] = s
            o += 1
            h2, h1 = h1, s
    return out


def decode_bwav(d: bytes, base: int = 0):
    assert d[base:base + 4] == b"BWAV", d[base:base + 4]
    nch = struct.unpack_from("<H", d, base + 0xE)[0]
    chans, rate, loop = [], 48000, None
    for ch in range(nch):
        p = base + 0x10 + ch * 0x4C
        codec, _pan, rate, n_np, n = struct.unpack_from("<HHIII", d, p)
        coefs = struct.unpack_from("<16h", d, p + 0x10)
        off_np, off = struct.unpack_from("<II", d, p + 0x30)
        looping, lend, lstart = struct.unpack_from("<III", d, p + 0x38)
        _ps, h1, h2 = struct.unpack_from("<Hhh", d, p + 0x44)
        start = base + off_np
        if codec == 0:
            pcm = np.frombuffer(d, np.int16, n, start).copy()
        else:
            pcm = _dsp(d[start:start + ((n + 13) // 14) * 8], n, coefs, h1, h2)
        chans.append(pcm)
        if looping and loop is None:
            loop = (lstart, lend)
    m = min(len(c) for c in chans)
    return np.stack([c[:m] for c in chans], 1), rate, loop


def write_wav(path: Path, pcm: np.ndarray, rate: int) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    with wave.open(str(path), "wb") as w:
        w.setnchannels(pcm.shape[1])
        w.setsampwidth(2)
        w.setframerate(rate)
        w.writeframes(pcm.astype("<i2").tobytes())


def load(p: Path) -> bytes:
    d = p.read_bytes()
    if d[:4] == b"\x28\xb5\x2f\xfd":
        d = zstandard.ZstdDecompressor().decompressobj().decompress(d)
    return d


def bars_entries(d: bytes):
    """(name, bwav offset) for every sound in a BARS bank."""
    assert d[:4] == b"BARS"
    n = struct.unpack_from("<I", d, 0xC)[0]
    tab = 0x10 + n * 4
    for i in range(n):
        amta, bw = struct.unpack_from("<II", d, tab + i * 8)
        # AMTA v5: the name's offset is at +0x24, counted from that field (e.g. 0x64 -> name at +0x88)
        at = amta + 0x24 + struct.unpack_from("<I", d, amta + 0x24)[0]
        name = d[at:d.index(bytes(1), at)].decode("ascii", "replace")
        yield name, bw


def main() -> int:
    cmd = sys.argv[1]
    if cmd == "wav":
        pcm, rate, loop = decode_bwav(load(Path(sys.argv[2])))
        write_wav(Path(sys.argv[3]), pcm, rate)
        if loop:
            print(f"loop {loop[0] * 1000 // rate} {loop[1] * 1000 // rate} rate {rate}")
        return 0
    d = load(Path(sys.argv[2]))
    out = Path(sys.argv[3])
    pat = sys.argv[4] if len(sys.argv) > 4 else "*"
    for name, bw in bars_entries(d):
        if not fnmatch.fnmatch(name, pat) or d[bw:bw + 4] != b"BWAV":
            continue
        try:
            pcm, rate, _ = decode_bwav(d, bw)
        except Exception as e:  # noqa: BLE001
            print(f"  ! {name}: {e}")
            continue
        write_wav(out / f"{name}.wav", pcm, rate)
        print(f"{name} {len(pcm) / rate:.2f}s")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
