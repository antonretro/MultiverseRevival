"""Validate Multiverse Revival level codes (MVR1-/MVR2-). Mirrors game/levels/LevelCode.cpp, then checks the level itself:
sizes, tile grid, object counts, text fields. Levels are only ever parsed as data, never executed."""
import base64
import hashlib
import json
import re
import zlib
from dataclasses import dataclass

from . import msgpack_lite

MAX_CODE_CHARS = 1 << 20     # an average level is ~8 KB; 1M characters is already generous
MAX_FILE_BYTES = 4 << 20     # inflated level (the game itself tolerates 16 MB; we do not)
MAX_TILE_BYTES = 8 << 20
MAX_PAGES_W = 128
MAX_PAGES_H = 64
MAX_OBJECTS = 20000
MAX_SUBSTAGES = 16
LATEST_VERSION = 2
OBJECT_LISTS = ("Enemy", "EventObject", "Helmet", "Item", "MapObject", "Vehicle")
_B64URL = re.compile(r"^[A-Za-z0-9_-]*$")
_HEADER = re.compile(r"^MVR(\d{1,5})-", re.I)
_MAGIC = b"Neoarc's bJson"


class LevelCodeError(ValueError):
    pass


@dataclass
class LevelInfo:
    version: int
    title: str
    creator: str
    game_theme: str
    theme: str
    code: str          # normalised: whitespace removed
    level_crc: str     # the code's own CRC32 as 8 hex digits: what a clear proof refers to
    content_hash: str  # sha256 of the canonical level (same level in MVR1 and MVR2 gives the same value): duplicate check
    objects: int = 0
    tiles_w: int = 0
    tiles_h: int = 0


def _inflate_capped(data: bytes, cap: int, what="code") -> bytes:
    d = zlib.decompressobj()
    try:
        out = d.decompress(data, cap + 1)
        if len(out) > cap:
            raise LevelCodeError("The level inside this code is too big.")
        if not d.eof or d.unused_data or d.unconsumed_tail:
            raise LevelCodeError(f"The {what} is damaged or cut short.")
    except zlib.error:
        raise LevelCodeError(f"The {what} is damaged or cut short.")
    return out


def _strip_bjson_header(raw: bytes) -> bytes:
    if not raw.startswith(_MAGIC):
        raise LevelCodeError("The code does not hold a level.")
    i = raw.find(b"|")
    if i < 0 or i > 64:
        raise LevelCodeError("The code does not hold a level.")
    return raw[i + 1:]


def _text(v, name):
    if v is None:
        return ""
    if not isinstance(v, str):
        raise LevelCodeError(f"Level field {name} is not text.")
    return v


def _tile_bytes(td, where):
    if isinstance(td, bytes):
        raw = td
    elif isinstance(td, str):
        try:
            raw = _inflate_capped(base64.b64decode(td, validate=True), MAX_TILE_BYTES, "tile data")
        except (ValueError, TypeError):
            raise LevelCodeError(f"The tile data in {where} is not valid.")
    else:
        raise LevelCodeError(f"The level has no tiles in {where}.")
    if len(raw) == 0 or len(raw) % 2:
        raise LevelCodeError(f"The tile data in {where} is not valid.")
    return raw


def _check_stage(j, where, depth, counts):
    """Validates one stage (the level or a sub-stage); returns (tile bytes, width tiles, height tiles)."""
    if not isinstance(j, dict):
        raise LevelCodeError(f"{where} is not a level.")
    raw = _tile_bytes(j.get("TileData"), where)
    mp, mv = j.get("MaxPage"), j.get("MaxVerticalPage")
    w = h = 0
    if mp is not None or mv is not None:
        for name, v, hi in (("MaxPage", mp, MAX_PAGES_W), ("MaxVerticalPage", mv, MAX_PAGES_H)):
            if not isinstance(v, int) or isinstance(v, bool) or not 1 <= v <= hi:
                raise LevelCodeError(f"{where}: {name} is out of range.")
        w, h = mp * 16, mv * 16
        if len(raw) != 2 * w * h:
            raise LevelCodeError(f"{where}: the tile grid does not match the level size.")
    for k in OBJECT_LISTS:
        v = j.get(k)
        if v is None:
            continue
        if not isinstance(v, list):
            raise LevelCodeError(f"{where}: {k} is not a list.")
        counts[0] += len(v)
        if counts[0] > MAX_OBJECTS:
            raise LevelCodeError("The level has too many objects.")
    sub = j.get("SubStage")
    if sub is not None:
        if not isinstance(sub, list) or len(sub) > MAX_SUBSTAGES or depth >= 1:
            raise LevelCodeError(f"{where}: bad sub-stages.")
        for i, s in enumerate(sub):
            _check_stage(s, f"sub-stage {i + 1}", depth + 1, counts)
    return raw, w, h


def _canonical(j):
    """JSON-able copy with tile bytes decoded and nulls dropped, so MVR1 and MVR2 forms of one level hash alike."""
    if isinstance(j, dict):
        out = {}
        for k, v in j.items():
            if v is None:
                continue
            if k == "TileData":
                out[k] = base64.b64encode(_tile_bytes(v, "tiles")).decode()
            else:
                out[str(k)] = _canonical(v)
        return out
    if isinstance(j, list):
        return [_canonical(x) for x in j]
    if isinstance(j, bytes):
        return base64.b64encode(j).decode()
    return j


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
        raw = _strip_bjson_header(raw)
    try:
        j = msgpack_lite.loads(raw)
    except (msgpack_lite.MsgpackError, UnicodeDecodeError, RecursionError) as e:
        raise LevelCodeError(f"The level inside this code is damaged ({e}).")
    if not isinstance(j, dict):
        raise LevelCodeError("The code does not hold a level.")
    counts = [0]
    _, w, h = _check_stage(j, "the level", 0, counts)
    canon = json.dumps(_canonical(j), sort_keys=True, separators=(",", ":"), ensure_ascii=True).encode()
    return LevelInfo(
        version=version,
        title=_text(j.get("Title"), "Title").strip() or "Untitled",
        creator=_text(j.get("Creator"), "Creator").strip(),
        game_theme=_text(j.get("GameTheme"), "GameTheme"),
        theme=_text(j.get("Theme"), "Theme"),
        code=code,
        level_crc=f"{want:08x}",
        content_hash=hashlib.sha256(canon).hexdigest(),
        objects=counts[0], tiles_w=w, tiles_h=h,
    )
