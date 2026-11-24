"""Validate Multiverse Revival level codes (MVR1-/MVR2-). Mirrors game/levels/LevelCode.cpp."""
import base64
import re
import zlib
from dataclasses import dataclass, field

from . import msgpack_lite

MAX_CODE_CHARS = 4 << 20
MAX_FILE_BYTES = 16 << 20
LATEST_VERSION = 2
_B64URL = re.compile(r"^[A-Za-z0-9_-]*$")
_HEADER = re.compile(r"^MVR(\d{1,5})-", re.I)


class LevelCodeError(ValueError):
    pass


@dataclass
class LevelInfo:
    version: int
    title: str
    creator: str
    game_theme: str
    theme: str
    code: str  # normalised: whitespace removed
    extra: dict = field(default_factory=dict)


def _inflate_capped(data: bytes, cap: int) -> bytes:
    d = zlib.decompressobj()
    try:
        out = d.decompress(data, cap + 1)
        if len(out) > cap:
            raise LevelCodeError("The level inside this code is too big.")
        if not d.eof or d.unused_data or d.unconsumed_tail:
            raise LevelCodeError("The code is damaged or cut short.")
    except zlib.error:
        raise LevelCodeError("The code is damaged or cut short.")
    return out


def _text(v, name, maxlen=200):
    if v is None:
        return ""
    if not isinstance(v, str):
        raise LevelCodeError(f"Level field {name} is not text.")
    return v[:maxlen]


def parse(text: str) -> LevelInfo:
    if not isinstance(text, str):
        raise LevelCodeError("No code.")
    if len(text) > MAX_CODE_CHARS * 2:
        raise LevelCodeError("That text is far too long to be a level code.")
    code = "".join(c for c in text if c > " ")
    if not code:
        raise LevelCodeError("There is no code.")
    if len(code) > MAX_CODE_CHARS:
        raise LevelCodeError("That code is too long to be a level.")
    m = _HEADER.match(code)
    if not m:
        raise LevelCodeError("Not a level code. It should start with MVR1- or MVR2-.")
    version = int(m.group(1))
    if version < 1:
        raise LevelCodeError("Not a level code. It should start with MVR1- or MVR2-.")
    if version > LATEST_VERSION:
        raise LevelCodeError(f"Code is from a newer version (MVR{version}).")
    body = code[m.end():]
    if not _B64URL.match(body) or len(body) % 4 == 1:
        raise LevelCodeError("The code has a character that does not belong or is cut short.")
    payload = base64.urlsafe_b64decode(body + "=" * (-len(body) % 4))
    if len(payload) < 6:
        raise LevelCodeError("The code is cut short.")
    want = int.from_bytes(payload[:4], "little")
    raw = _inflate_capped(payload[4:], MAX_FILE_BYTES)
    if zlib.crc32(raw) & 0xFFFFFFFF != want:
        raise LevelCodeError("The code is damaged (checksum mismatch).")
    if version == 1:
        # MVR1 holds a whole .sfmb_map file: a text header, then the msgpack payload.
        raw = _strip_bjson_header(raw)
    try:
        j = msgpack_lite.loads(raw)
    except (msgpack_lite.MsgpackError, UnicodeDecodeError, RecursionError) as e:
        raise LevelCodeError(f"The level inside this code is damaged ({e}).")
    if not isinstance(j, dict):
        raise LevelCodeError("The code does not hold a level.")
    td = j.get("TileData")
    if not isinstance(td, (str, bytes)) or len(td) == 0:
        raise LevelCodeError("The level has no tiles.")
    return LevelInfo(
        version=version,
        title=_text(j.get("Title"), "Title") or "Untitled",
        creator=_text(j.get("Creator"), "Creator", 64),
        game_theme=_text(j.get("GameTheme"), "GameTheme", 64),
        theme=_text(j.get("Theme"), "Theme", 64),
        code=code,
    )


_MAGIC = b"Neoarc's bJson"


def _strip_bjson_header(raw: bytes) -> bytes:
    if not raw.startswith(_MAGIC):
        raise LevelCodeError("The code does not hold a level.")
    i = raw.find(b"|")
    if i < 0 or i > 64:
        raise LevelCodeError("The code does not hold a level.")
    return raw[i + 1:]
