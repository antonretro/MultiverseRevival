"""Tiny, bounded MessagePack decoder (enough to read a level). No third-party code."""
import struct

class MsgpackError(ValueError):
    pass

MAX_DEPTH = 32
MAX_ITEMS = 2_000_000

def loads(data: bytes):
    r = _Reader(data)
    v = r.read(0)
    if r.pos != len(data):
        raise MsgpackError("trailing bytes")
    return v

class _Reader:
    def __init__(self, data):
        self.d, self.pos, self.items = data, 0, 0

    def take(self, n):
        if n < 0 or self.pos + n > len(self.d):
            raise MsgpackError("truncated")
        b = self.d[self.pos:self.pos + n]
        self.pos += n
        return b

    def uint(self, n):
        return int.from_bytes(self.take(n), "big")

    def seq(self, n, depth, pairs):
        self.items += n
        if self.items > MAX_ITEMS or n > len(self.d):
            raise MsgpackError("too many items")
        if pairs:
            out = {}
            for _ in range(n):
                k = self.read(depth + 1)
                if not isinstance(k, (str, int)):
                    raise MsgpackError("bad map key")
                out[k] = self.read(depth + 1)
            return out
        return [self.read(depth + 1) for _ in range(n)]

    def read(self, depth):
        if depth > MAX_DEPTH:
            raise MsgpackError("too deep")
        t = self.take(1)[0]
        if t <= 0x7f: return t
        if t >= 0xe0: return t - 256
        if 0xa0 <= t <= 0xbf: return self.take(t & 0x1f).decode("utf-8")
        if 0x90 <= t <= 0x9f: return self.seq(t & 0x0f, depth, False)
        if 0x80 <= t <= 0x8f: return self.seq(t & 0x0f, depth, True)
        if t == 0xc0: return None
        if t == 0xc2: return False
        if t == 0xc3: return True
        if t in (0xc4, 0xc5, 0xc6): return bytes(self.take(self.uint(1 << (t - 0xc4))))
        if t in (0xc7, 0xc8, 0xc9):
            n = self.uint(1 << (t - 0xc7)); self.take(1); return bytes(self.take(n))
        if t == 0xca: return struct.unpack(">f", self.take(4))[0]
        if t == 0xcb: return struct.unpack(">d", self.take(8))[0]
        if t in (0xcc, 0xcd, 0xce, 0xcf): return self.uint(1 << (t - 0xcc))
        if t in (0xd0, 0xd1, 0xd2, 0xd3):
            n = 1 << (t - 0xd0); return int.from_bytes(self.take(n), "big", signed=True)
        if t in (0xd4, 0xd5, 0xd6, 0xd7, 0xd8):
            self.take(1); return bytes(self.take(1 << (t - 0xd4)))
        if t in (0xd9, 0xda, 0xdb): return self.take(self.uint(1 << (t - 0xd9))).decode("utf-8")
        if t in (0xdc, 0xdd): return self.seq(self.uint(2 if t == 0xdc else 4), depth, False)
        if t in (0xde, 0xdf): return self.seq(self.uint(2 if t == 0xde else 4), depth, True)
        raise MsgpackError("bad type byte")
