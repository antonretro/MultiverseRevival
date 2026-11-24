"""Validate a level preview picture before it is stored and served to every visitor of the web page.

Only a plain PNG is accepted: 8..416 x 8..240 pixels, at most 60 KB, a known set of chunks, every chunk CRC correct, the pixel data
inflating to exactly the size the header promises (so no decompression bombs), nothing after IEND. Text and metadata chunks (tEXt,
iTXt, eXIf, ICC profiles, ...) are refused: they can hold anything. The server never decodes or resizes the picture.
"""
import base64
import binascii
import struct
import zlib

MAX_BYTES = 60 * 1024
MAX_W, MAX_H = 416, 240
MIN_SIDE = 8
MAX_B64_CHARS = (MAX_BYTES * 4) // 3 + 8
_SIG = b"\x89PNG\r\n\x1a\n"
_ALLOWED = {b"IHDR", b"PLTE", b"IDAT", b"IEND", b"tRNS", b"gAMA", b"sRGB", b"pHYs", b"cHRM", b"sBIT", b"bKGD"}
_CHANNELS = {0: 1, 2: 3, 3: 1, 4: 2, 6: 4}
_DEPTHS = {0: (1, 2, 4, 8, 16), 2: (8, 16), 3: (1, 2, 4, 8), 4: (8, 16), 6: (8, 16)}


class ThumbError(ValueError):
    pass


def check_b64(text):
    """Decodes and validates a base64 PNG; returns the PNG bytes."""
    if not isinstance(text, str) or len(text) > MAX_B64_CHARS:
        raise ThumbError("The preview picture is too big (at most 60 KB).")
    try:
        data = base64.b64decode(text, validate=True)
    except (binascii.Error, ValueError):
        raise ThumbError("The preview picture is not valid base64.")
    return check(data)


def check(data):
    if len(data) > MAX_BYTES:
        raise ThumbError("The preview picture is too big (at most 60 KB).")
    if not data.startswith(_SIG):
        raise ThumbError("The preview picture is not a PNG.")
    pos, chunks, idat, w, h, typ, depth, interlace = len(_SIG), 0, [], 0, 0, 0, 0, 0
    seen_end = False
    while pos < len(data):
        if seen_end:
            raise ThumbError("The preview picture has data after the end.")
        if pos + 12 > len(data):
            raise ThumbError("The preview picture is cut short.")
        n = struct.unpack(">I", data[pos:pos + 4])[0]
        kind = data[pos + 4:pos + 8]
        end = pos + 8 + n
        if end + 4 > len(data):
            raise ThumbError("The preview picture is cut short.")
        body = data[pos + 8:end]
        if struct.unpack(">I", data[end:end + 4])[0] != zlib.crc32(kind + body) & 0xFFFFFFFF:
            raise ThumbError("The preview picture is damaged.")
        chunks += 1
        if chunks > 64 or kind not in _ALLOWED:
            raise ThumbError("The preview picture has parts that are not allowed.")
        if chunks == 1:
            if kind != b"IHDR" or n != 13:
                raise ThumbError("The preview picture has no header.")
            w, h, depth, typ, comp, filt, interlace = struct.unpack(">IIBBBBB", body)
            if comp or filt or interlace not in (0, 1) or typ not in _DEPTHS or depth not in _DEPTHS[typ]:
                raise ThumbError("The preview picture has an unsupported format.")
            if not (MIN_SIDE <= w <= MAX_W and MIN_SIDE <= h <= MAX_H):
                raise ThumbError(f"The preview picture must be {MIN_SIDE} to {MAX_W} x {MAX_H} pixels.")
        elif kind == b"IHDR":
            raise ThumbError("The preview picture has two headers.")
        if kind == b"IDAT":
            idat.append(body)
        if kind == b"IEND":
            if n:
                raise ThumbError("The preview picture is damaged.")
            seen_end = True
        pos = end + 4
    if not seen_end or not idat:
        raise ThumbError("The preview picture is cut short.")
    row_bits = w * _CHANNELS[typ] * depth
    expected = h * (1 + (row_bits + 7) // 8)
    cap = expected * 2 + 1024 if interlace else expected  # Adam7 adds a few filter bytes per pass
    try:
        d = zlib.decompressobj()
        raw = d.decompress(b"".join(idat), cap + 1)
        if len(raw) > cap or not d.eof or d.unused_data:
            raise ThumbError("The preview picture is damaged.")
    except zlib.error:
        raise ThumbError("The preview picture is damaged.")
    if not interlace and len(raw) != expected:
        raise ThumbError("The preview picture is damaged.")
    return data
