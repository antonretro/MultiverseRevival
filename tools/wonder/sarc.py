"""SARC archives (Wonder's .blarc / .pack): name -> bytes. Little-endian (Switch). Format: 'SARC' header (0x14),
'SFAT' node table (hash, name offset/flags, data start, data end), 'SFNT' name table, then the data block."""
import struct
from pathlib import Path


def load(data: bytes) -> dict:
    if data[:4] == b"\x28\xb5\x2f\xfd":                   # zstd (.zs)
        import zstandard
        data = zstandard.ZstdDecompressor().decompress(data, max_output_size=1 << 30)
    assert data[:4] == b"SARC", data[:4]
    hdr_len, bom = struct.unpack_from("<HH", data, 4)
    data_off = struct.unpack_from("<I", data, 0x0C)[0]
    o = hdr_len
    assert data[o:o + 4] == b"SFAT"
    n = struct.unpack_from("<H", data, o + 6)[0]
    nodes = [struct.unpack_from("<IIII", data, o + 12 + 16 * i) for i in range(n)]
    sfnt = o + 12 + 16 * n
    assert data[sfnt:sfnt + 4] == b"SFNT"
    names = sfnt + 8
    out = {}
    for _h, attr, s, e in nodes:
        if attr & 0x01000000:
            p = names + (attr & 0xFFFF) * 4
            name = data[p:data.index(b"\0", p)].decode("utf-8")
        else:
            name = f"_{_h:08x}"
        out[name] = data[data_off + s:data_off + e]
    return out


def read(path: Path) -> dict:
    return load(Path(path).read_bytes())
