"""Wonder's fonts (Font/Font.Nin_NX_NVN.bfarc.zs, scft/*.bfotf) -> plain OpenType. A .bfotf is an 8-byte header
(magic, size) then the font, every big-endian 32-bit word XORed with one key; the key comes out of the known 'OTTO'
tag at offset 8 and is checked against the stored size (same key for every font in the archive)."""
import struct
from pathlib import Path

import sarc

OTTO = 0x4F54544F


def unwrap(d: bytes) -> bytes:
    key = struct.unpack_from(">I", d, 8)[0] ^ OTTO
    size = struct.unpack_from(">I", d, 4)[0] ^ key
    body = d[8:]
    n = (len(body) + 3) // 4
    words = struct.unpack(f">{n}I", body.ljust(n * 4, b"\0"))
    out = struct.pack(f">{n}I", *(w ^ key for w in words))[:size]
    assert out[:4] == b"OTTO", out[:4]
    return out


def extract(archive: Path, out_dir: Path) -> list:
    out_dir.mkdir(parents=True, exist_ok=True)
    done = []
    for name, data in sarc.read(archive).items():
        if name.endswith(".bfotf"):
            p = out_dir / (Path(name).stem + ".otf")
            p.write_bytes(unwrap(data))
            done.append(p)
    return done
