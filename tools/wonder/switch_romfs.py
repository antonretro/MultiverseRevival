#!/usr/bin/env python3
"""Read the RomFS of a game card dump (.xci) you own, with your own prod.keys. No third-party crypto: AES comes from
Windows bcrypt (ctypes). Keys are read at run time and never written anywhere.

    python -I switch_romfs.py list    <game.xci> [--keys prod.keys]            # every RomFS file + size
    python -I switch_romfs.py extract <game.xci> <out dir> <glob>... [--keys]  # copy matching files out
"""
from __future__ import annotations

import argparse
import ctypes
import fnmatch
import os
import struct
import sys
from ctypes import wintypes
from pathlib import Path

import numpy as np

# ---------------------------------------------------------------- AES-ECB via Windows CNG
_bc = ctypes.windll.bcrypt
_alg = ctypes.c_void_p()
assert _bc.BCryptOpenAlgorithmProvider(ctypes.byref(_alg), "AES", None, 0) == 0
_mode = ctypes.create_unicode_buffer("ChainingModeECB")
assert _bc.BCryptSetProperty(_alg, "ChainingMode", _mode, ctypes.sizeof(_mode), 0) == 0


class Aes:
    def __init__(self, key: bytes):
        self.h = ctypes.c_void_p()
        self._k = ctypes.create_string_buffer(key, len(key))
        assert _bc.BCryptGenerateSymmetricKey(_alg, ctypes.byref(self.h), None, 0, self._k, len(key), 0) == 0

    def _run(self, fn, data: bytes) -> bytes:
        n = len(data)
        inb = ctypes.create_string_buffer(bytes(data), n)
        out = ctypes.create_string_buffer(n)
        got = wintypes.ULONG()
        r = fn(self.h, inb, n, None, None, 0, out, n, ctypes.byref(got), 0)
        assert r == 0, hex(r & 0xFFFFFFFF)
        return out.raw

    def enc(self, data: bytes) -> bytes:
        return self._run(_bc.BCryptEncrypt, data)

    def dec(self, data: bytes) -> bytes:
        return self._run(_bc.BCryptDecrypt, data)


def xts_decrypt(key: bytes, data: bytes, sector0: int, sector_size: int = 0x200) -> bytes:
    """Nintendo AES-XTS: the tweak is the sector number, big-endian."""
    k1, k2 = Aes(key[:16]), Aes(key[16:32])
    out = bytearray()
    for s in range(len(data) // sector_size):
        t = bytearray(k2.enc((sector0 + s).to_bytes(16, "big")))
        sec = data[s * sector_size:(s + 1) * sector_size]
        tw = []
        for _ in range(sector_size // 16):
            tw.append(bytes(t))
            carry = t[15] >> 7
            for i in range(15, 0, -1):
                t[i] = ((t[i] << 1) | (t[i - 1] >> 7)) & 0xFF
            t[0] = (t[0] << 1) & 0xFF
            if carry:
                t[0] ^= 0x87
        tws = b"".join(tw)
        x = bytes(a ^ b for a, b in zip(sec, tws))
        p = k1.dec(x)
        out += bytes(a ^ b for a, b in zip(p, tws))
    return bytes(out)


def ctr_crypt(aes: Aes, upper: bytes, offset: int, data: bytes) -> bytes:
    """AES-CTR where the counter is upper (8 bytes) || (offset >> 4) big-endian; offset is 16-aligned."""
    assert offset % 16 == 0
    n = (len(data) + 15) // 16
    blocks = np.zeros((n, 16), np.uint8)
    blocks[:, :8] = np.frombuffer(upper, np.uint8)
    ctr = np.arange(offset >> 4, (offset >> 4) + n, dtype=np.uint64)
    blocks[:, 8:] = ctr.astype(">u8").view(np.uint8).reshape(n, 8)
    ks = np.frombuffer(aes.enc(blocks.tobytes()), np.uint8)[:len(data)]
    return (np.frombuffer(data, np.uint8) ^ ks).tobytes()


# ---------------------------------------------------------------- keys
def load_keys(path: Path) -> dict[str, bytes]:
    keys = {}
    for line in path.read_text(encoding="utf-8", errors="ignore").splitlines():
        if "=" in line:
            k, v = (s.strip() for s in line.split("=", 1))
            try:
                keys[k.lower()] = bytes.fromhex(v)
            except ValueError:
                pass
    return keys


# ---------------------------------------------------------------- containers
def hfs0(f, base: int) -> dict[str, tuple[int, int]]:
    f.seek(base)
    magic, n, strsz, _ = struct.unpack("<4sIII", f.read(16))
    assert magic in (b"HFS0", b"PFS0"), magic
    esz = 0x40 if magic == b"HFS0" else 0x18
    ents = [f.read(esz) for _ in range(n)]
    strs = f.read(strsz)
    data0 = base + 16 + n * esz + strsz
    out = {}
    for e in ents:
        off, size, noff = struct.unpack("<QQI", e[:20])
        name = strs[noff:strs.index(b"\0", noff)].decode()
        out[name] = (data0 + off, size)
    return out


class Nca:
    def __init__(self, f, base: int, keys: dict[str, bytes]):
        self.f, self.base = f, base
        f.seek(base)
        self.hdr = xts_decrypt(keys["header_key"], f.read(0xC00), 0)
        h = self.hdr
        assert h[0x200:0x204] == b"NCA3", h[0x200:0x204]
        self.content_type = h[0x205]
        self.title_id = struct.unpack("<Q", h[0x210:0x218])[0]
        gen = max(h[0x206], h[0x220])
        idx = gen - 1 if gen else 0
        kak = keys[f"key_area_key_application_{idx:02x}"]
        self.ctr_key = Aes(Aes(kak).dec(h[0x300 + 0x20:0x300 + 0x30]))
        self.rights = h[0x230:0x240]
        self.sections = []
        for i in range(4):
            start, end = struct.unpack("<II", h[0x240 + i * 16:0x248 + i * 16])
            if end <= start:
                continue
            fsh = h[0x400 + i * 0x200:0x600 + i * 0x200]
            self.sections.append(dict(i=i, start=start * 0x200, end=end * 0x200, fs_type=fsh[3 - 1 + 0],
                                      fsh=fsh, enc=fsh[4], upper=fsh[0x140:0x148][::-1]))

    def read(self, sec: dict, off: int, size: int) -> bytes:
        """Read `size` bytes at `off` inside section `sec` (decrypted)."""
        a = off & ~0xF
        pad = off - a
        n = (pad + size + 15) & ~0xF
        self.f.seek(self.base + sec["start"] + a)
        raw = self.f.read(n)
        if sec["enc"] == 1:
            plain = raw
        else:
            plain = ctr_crypt(self.ctr_key, sec["upper"], sec["start"] + a, raw)
        return plain[pad:pad + size]


class RomFs:
    def __init__(self, nca: Nca, sec: dict):
        self.nca, self.sec = nca, sec
        ivfc = sec["fsh"][0x8:]
        assert ivfc[:4] == b"IVFC", ivfc[:4]
        lvl = ivfc[0x10 + 5 * 0x18:0x10 + 6 * 0x18]
        self.off, self.size = struct.unpack("<QQ", lvl[:16])
        h = struct.unpack("<10Q", self.rd(0, 0x50))
        _, _, _, dmo, dms, _, _, fmo, fms, self.data = h
        self.dmeta, self.fmeta = self.rd(dmo, dms), self.rd(fmo, fms)

    def rd(self, off: int, size: int) -> bytes:
        return self.nca.read(self.sec, self.off + off, size)

    def files(self):
        out = []

        def walk(doff: int, path: str):
            parent, sib, child, fil, _, nlen = struct.unpack("<6I", self.dmeta[doff:doff + 24])
            name = self.dmeta[doff + 24:doff + 24 + nlen].decode()
            here = f"{path}/{name}" if name else path
            fo = fil
            while fo != 0xFFFFFFFF:
                p, s, doff2, size, _, nl = struct.unpack("<IIQQII", self.fmeta[fo:fo + 32])
                out.append((f"{here}/{self.fmeta[fo + 32:fo + 32 + nl].decode()}".lstrip("/"), doff2, size))
                fo = s
            c = child
            while c != 0xFFFFFFFF:
                walk(c, here)
                c = struct.unpack("<I", self.dmeta[c + 4:c + 8])[0]
        walk(0, "")
        return out

    def read_file(self, off: int, size: int) -> bytes:
        return self.rd(self.data + off, size)


def open_romfs(xci: Path, keys: dict[str, bytes]):
    f = open(xci, "rb")
    f.seek(0x130)
    root_off = struct.unpack("<Q", f.read(8))[0]
    root = hfs0(f, root_off)
    secure = hfs0(f, root["secure"][0])
    best = None
    for name, (off, size) in secure.items():
        if not name.endswith(".nca") or name.endswith(".cnmt.nca"):
            continue
        nca = Nca(f, off, keys)
        for sec in nca.sections:
            if nca.content_type == 0 and sec["fsh"][2] == 0 and sec["fsh"][0x8:0xC] == b"IVFC":
                if best is None or size > best[1]:
                    best = (nca, size, sec)
    if not best:
        sys.exit("no program RomFS found")
    return RomFs(best[0], best[2])


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("cmd", choices=["list", "extract"])
    ap.add_argument("xci", type=Path)
    ap.add_argument("rest", nargs="*")
    ap.add_argument("--keys", type=Path, default=Path(os.environ["APPDATA"]) / "Ryujinx" / "system" / "prod.keys")
    a = ap.parse_args()
    rf = open_romfs(a.xci, load_keys(a.keys))
    files = rf.files()
    if a.cmd == "list":
        for p, _, s in files:
            print(f"{s}\t{p}")
        return 0
    out, globs = Path(a.rest[0]), a.rest[1:]
    n = 0
    for p, off, size in files:
        if any(fnmatch.fnmatch(p, g) for g in globs):
            dst = out / p
            dst.parent.mkdir(parents=True, exist_ok=True)
            dst.write_bytes(rf.read_file(off, size))
            n += 1
    print(f"{n} files -> {out}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
