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


# A level with no GameTheme plays as SMB in the game (LevelLibrary.cpp / LevelViewer.cpp: gameTheme.empty() ? "SMB").
DEFAULT_STYLE = "SMB"


def resolved_style(game_theme):
    """The style the game plays a level in: its GameTheme, or SMB when it has none."""
    return (game_theme or "").strip() or DEFAULT_STYLE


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


_THEMES = ("Overworld", "Underground", "Castle", "Underwater", "CastleUnderwater", "ClassicSnow", "Mushroom", "Gray",
           "GhostHouse", "AirShip", "Snow", "Athletic")  # engine/assets/Level.cpp resolveLegacyTheme


def _theme(j):
    """The stage's theme name the way the game resolves it: text, or a 2019 theme number (with ThemeSet)."""
    v = j.get("Theme")
    if v is None or isinstance(v, str):
        return v or ""
    if isinstance(v, bool) or not isinstance(v, (int, float)):
        raise LevelCodeError("Level field Theme is not text.")
    if isinstance(j.get("CustomThemeName"), str) and j["CustomThemeName"]:
        return j["CustomThemeName"]
    t = int(v)
    s = j.get("ThemeSet")
    if isinstance(s, int) and not isinstance(s, bool) and 1 <= s <= 8:
        t = (-1, 0, 1, 2, 3, 8, 9, 10, 11)[s]
    return _THEMES[t] if 0 <= t < len(_THEMES) else ""


def _tile_ids(td, expected, where):
    """Tile ids as 2-byte little-endian bytes, decoded exactly like engine/assets/Level.cpp loadLevel: 2019 run-length
    ("2696x0,21x121"), Map v1.2 hex, base64(zlib) with 1 (v1.x) or 2 (v2.x) bytes per tile, v0.9 one character per
    tile; MVR2 codes carry the bytes. The count must equal the level size (the game refuses anything else)."""
    bad = LevelCodeError(f"The tile data in {where} is not valid.")
    if expected > MAX_TILE_BYTES // 2:
        raise bad
    if isinstance(td, bytes):
        raw = td  # MVR2 packs only the 2-bytes-per-tile form (game/levels/LevelCode.cpp)
    elif isinstance(td, str):
        if "x" in td and "," in td:  # run-length
            ids = []
            for part in td.split(","):
                if "x" not in part:
                    continue
                c, _, t = part.partition("x")
                try:
                    c, t = int(c), int(t)
                except ValueError:
                    raise bad
                if c < 0 or len(ids) + c > expected:
                    raise LevelCodeError(f"{where}: the tile grid does not match the level size.")
                ids.extend([t & 0xFFFF] * c)
            raw = b"".join(i.to_bytes(2, "little") for i in ids)
        elif len(td) == expected * 2 and all(ch in "0123456789abcdefABCDEF" for ch in td):  # hex
            raw = bytes(b for k in range(expected) for b in (int(td[2 * k:2 * k + 2], 16), 0))
        elif not td.startswith("eJ") and len(td) == expected:  # one character per tile
            raw = bytes(b for ch in td for b in ((max(0, ord(ch) - 65) & 0xFFFF).to_bytes(2, "little")))
        else:
            try:
                raw = _inflate_capped(base64.b64decode(td, validate=True), MAX_TILE_BYTES, "tile data")
            except (ValueError, TypeError):
                raise bad
            if len(raw) == expected:  # Map v1.x: one byte per tile
                raw = bytes(b for x in raw for b in (x, 0))
    else:
        raise LevelCodeError(f"The level has no tiles in {where}.")
    if len(raw) != 2 * expected:
        raise LevelCodeError(f"{where}: the tile grid does not match the level size.")
    return raw


def _pages(j, name, default, hi, where):
    v = j.get(name)
    if not isinstance(v, (int, float)) or isinstance(v, bool):
        return default  # the game's integer(j, key, fallback): missing or not a number -> the default
    v = int(v)
    if not 1 <= v <= hi:
        raise LevelCodeError(f"{where}: {name} is out of range.")
    return v


def _check_stage(j, where, depth, counts):
    """Validates one stage (the level or a sub-stage) the way the game's loader reads it; returns (tile bytes, width
    tiles, height tiles)."""
    if not isinstance(j, dict):
        raise LevelCodeError(f"{where} is not a level.")
    w = _pages(j, "MaxPage", 16, MAX_PAGES_W, where) * 16
    h = _pages(j, "MaxVerticalPage", 1, MAX_PAGES_H, where) * 16
    raw = _tile_ids(j.get("TileData"), w * h, where)
    _theme(j)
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
                try:  # the same bytes in MVR1 (zlib text) and MVR2 (bytes) hash alike, as before
                    out[k] = base64.b64encode(_tile_bytes(v, "tiles")).decode()
                except LevelCodeError:  # an older tile encoding (run-length, hex, 1 byte per tile): kept as it is
                    out[k] = v if isinstance(v, str) else base64.b64encode(v).decode() if isinstance(v, bytes) else v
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
        theme=_theme(j),
        code=code,
        level_crc=f"{want:08x}",
        content_hash=hashlib.sha256(canon).hexdigest(),
        objects=counts[0], tiles_w=w, tiles_h=h,
    )
