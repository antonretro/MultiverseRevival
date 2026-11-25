"""The creator's icon: the player's 16x16 profile picture and its background colour, shown on a level's card.

The game sends the icon the way it stores it (game/profile/Profile.h): `creator_icon` = base64(zlib(RGBA, 16 x 16 x 4 = 1024 bytes)) and
`creator_bg` = the background colour as 0xAARRGGBB (0 = none). The server checks that it really is exactly that, keeps the original
string (the game decodes it itself) and can draw it as a small PNG for the web page. It never stores anything but those two values.
"""
import base64
import binascii
import struct
import zlib

SIDE = 16
RAW_BYTES = SIDE * SIDE * 4
MAX_DATA_CHARS = 2400   # a worst-case incompressible icon is about 1.4 KB of base64


class AvatarError(ValueError):
    pass


def _raw(data):
    try:
        raw = base64.b64decode(data, validate=True)
        d = zlib.decompressobj()
        out = d.decompress(raw, RAW_BYTES + 1)
        if not d.eof or d.unused_data or len(out) != RAW_BYTES:
            raise AvatarError("The creator icon is not a 16x16 picture.")
        return out
    except (binascii.Error, ValueError, zlib.error):
        raise AvatarError("The creator icon is not a 16x16 picture.")


def check(data, bg):
    """Returns (data, bg) cleaned, or (None, 0) when no icon was sent. Raises AvatarError with a message for the player."""
    if data in (None, ""):
        return None, 0
    if not isinstance(data, str) or len(data) > MAX_DATA_CHARS:
        raise AvatarError("The creator icon is too big.")
    if bg is None:
        bg = 0
    if not isinstance(bg, int) or isinstance(bg, bool) or not 0 <= bg <= 0xFFFFFFFF:
        raise AvatarError("The creator icon colour is not valid.")
    _raw(data)
    return data, bg


def png(data, bg):
    """The icon as a 16x16 RGBA PNG, composited over its background colour (none = transparent)."""
    raw = _raw(data)
    ba, br, bgreen, bb = (bg >> 24) & 255, (bg >> 16) & 255, (bg >> 8) & 255, bg & 255
    rows = []
    for y in range(SIDE):
        row = bytearray([0])
        for x in range(SIDE):
            r, g, b, a = raw[(y * SIDE + x) * 4:(y * SIDE + x) * 4 + 4]
            if ba:  # blend the pixel over the background
                o = a + ba * (255 - a) // 255
                if o:
                    r = (r * a + br * ba * (255 - a) // 255) // o
                    g = (g * a + bgreen * ba * (255 - a) // 255) // o
                    b = (b * a + bb * ba * (255 - a) // 255) // o
                a = o
            row += bytes((r, g, b, a))
        rows.append(bytes(row))

    def chunk(kind, body):
        return struct.pack(">I", len(body)) + kind + body + struct.pack(">I", zlib.crc32(kind + body) & 0xFFFFFFFF)
    return (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", SIDE, SIDE, 8, 6, 0, 0, 0))
            + chunk(b"IDAT", zlib.compress(b"".join(rows), 9)) + chunk(b"IEND", b""))
