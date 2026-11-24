"""Read Super Mario 64 data straight from Anthony's own ROM dump, using the n64decomp/sm64 checkout as the map.

Nothing here is Nintendo data: the decomp's assets.json says where each texture lives (MIO0 block + offset), and we
decode it ourselves (MIO0, RGBA16 / IA, skybox tiles). Output goes to tools/sm64/cache/ (
git-ignored).

Paths (override with env vars):
    SM64_DECOMP  the n64decomp/sm64 checkout     default C:/Users/Anthony/Projects/sm64
    SM64_ROM     the US .z64 (SHA-1 9bef1128...)  default <decomp>/baserom.us.z64, then ~/Downloads/Super Mario 64 (USA).z64
"""
import hashlib, json, os, struct
from functools import lru_cache
import numpy as np
from PIL import Image

US_SHA1 = '9bef1128717f958171a4afac3ed78ee2bb4e86ce'
DECOMP = os.environ.get('SM64_DECOMP', r'C:\Users\Anthony\Projects\sm64')


def rom_path():
    for p in (os.environ.get('SM64_ROM'), os.path.join(DECOMP, 'baserom.us.z64'),
              os.path.join(os.path.expanduser('~'), 'Downloads', 'Super Mario 64 (USA).z64')):
        if p and os.path.exists(p):
            return p
    raise FileNotFoundError('SM64 ROM not found: set SM64_ROM to your own US .z64 dump')


@lru_cache(maxsize=None)
def rom():
    data = open(rom_path(), 'rb').read()
    if hashlib.sha1(data).hexdigest() != US_SHA1:
        raise ValueError('not the US SM64 ROM (wrong SHA-1)')
    return data


@lru_cache(maxsize=None)
def asset_map():
    d = json.load(open(os.path.join(DECOMP, 'assets.json'), encoding='utf-8'))
    return {k: v for k, v in d.items() if not k.startswith('@')}


@lru_cache(maxsize=None)
def mio0(off):
    """Decompress the MIO0 block at ROM offset off."""
    r = rom()
    assert r[off:off + 4] == b'MIO0', hex(off)
    size, comp, raw = struct.unpack('>III', r[off + 4:off + 16])
    comp += off; raw += off
    out = bytearray()
    lay = off + 16
    bits = 0; nbits = 0
    while len(out) < size:
        if nbits == 0:
            bits = struct.unpack('>I', r[lay:lay + 4])[0]; lay += 4; nbits = 32
        if bits & 0x80000000:
            out.append(r[raw]); raw += 1
        else:
            v = struct.unpack('>H', r[comp:comp + 2])[0]; comp += 2
            dist = (v & 0xFFF) + 1
            n = (v >> 12) + 3
            for _ in range(n):
                out.append(out[-dist])
        bits = (bits << 1) & 0xFFFFFFFF; nbits -= 1
    return bytes(out)


def raw(name):
    """The raw bytes of an asset from assets.json."""
    meta = asset_map()[name]
    size, pos = meta[-2], meta[-1]['us']
    if len(pos) == 1:
        return rom()[pos[0]:pos[0] + size]
    return mio0(pos[0])[pos[1]:pos[1] + size]


def decode(buf, w, h, fmt):
    a = np.frombuffer(buf, dtype='>u2' if fmt in ('rgba16', 'ia16') else 'u1')
    if fmt == 'rgba16':
        v = a[:w * h].astype(np.uint32)
        r, g, b = (v >> 11) & 31, (v >> 6) & 31, (v >> 1) & 31
        rgba = np.stack([r * 255 // 31, g * 255 // 31, b * 255 // 31, (v & 1) * 255], -1)
    elif fmt == 'ia16':
        v = a[:w * h].astype(np.uint32)
        i, al = v >> 8, v & 255
        rgba = np.stack([i, i, i, al], -1)
    elif fmt == 'ia8':
        v = a[:w * h].astype(np.uint32)
        i, al = (v >> 4) * 17, (v & 15) * 17
        rgba = np.stack([i, i, i, al], -1)
    else:
        raise ValueError(fmt)
    return Image.fromarray(rgba.reshape(h, w, 4).astype(np.uint8), 'RGBA')


@lru_cache(maxsize=None)
def texture(name):
    """e.g. texture('actors/mario/mario_eyes_center.rgba16.png') -> PIL RGBA."""
    meta = asset_map()[name]
    w, h = meta[0], meta[1]
    fmt = name.split('.')[-2]
    return decode(raw(name), w, h, fmt)


@lru_cache(maxsize=None)
def skybox(name='water'):
    """The 248x248 panorama strip of a skybox (8x8 tiles of 31 px), like the decomp's skyconv --combine."""
    b = raw(f'textures/skyboxes/{name}.png')
    tab_at = len(b) - 8 * 10 * 4
    tiles = [decode(b[p:p + 2048], 32, 32, 'rgba16') for p in range(0, tab_at, 2048)]
    table = struct.unpack('>80I', b[tab_at:])
    base = table[0]
    out = Image.new('RGBA', (31 * 8, 31 * 8))
    for i in range(8):
        for j in range(8):
            t = tiles[(table[i * 10 + j] - base) // 0x800]
            out.paste(t.crop((0, 0, 31, 31)), (j * 31, i * 31))
    return out
