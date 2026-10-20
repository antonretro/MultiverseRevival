"""e2x codec for the v7.8 /rpc?type=e2x transport (docs/server_protocol.md section 1.3).

Request (client -> server):  body = "data=" + b64url(zlib(xor(b64std(zlib(json)))))
Reply   (server -> client):  text = b64std(zlib(xor(b64std(zlib(json)))))
xor: byte[i] ^= (0x1b + i) & 0xff   (low byte of ServerRpc+0x18 = 0x012e6f1b)
"""
import base64
import json
import zlib
from urllib.parse import parse_qs

KEY = 0x012E6F1B


def _xor(data: bytes) -> bytes:
    k = KEY & 0xFF
    return bytes(b ^ ((k + i) & 0xFF) for i, b in enumerate(data))


def _zip_b64(data: bytes, urlsafe: bool) -> str:
    z = zlib.compress(data)
    return (base64.urlsafe_b64encode(z) if urlsafe else base64.b64encode(z)).decode("ascii")


def _unzip_b64(text: str) -> bytes:
    text = text.strip().replace("-", "+").replace("_", "/")
    text += "=" * (-len(text) % 4)
    return zlib.decompress(base64.b64decode(text))


def _pack(obj, outer_urlsafe: bool) -> str:
    inner = _zip_b64(json.dumps(obj, indent=3).encode("utf-8"), urlsafe=False)
    return _zip_b64(_xor(inner.encode("ascii")), urlsafe=outer_urlsafe)


def _unpack(text: str):
    inner = _xor(_unzip_b64(text)).decode("ascii")
    return json.loads(_unzip_b64(inner).decode("utf-8"))


def encode_request(obj) -> str:
    """What the client POSTs."""
    return "data=" + _pack(obj, outer_urlsafe=True)


def decode_request(body: str):
    data = parse_qs(body, keep_blank_values=True).get("data", [""])[0]
    if not data and body.startswith("data="):
        data = body[5:]
    return _unpack(data)


def encode_reply(obj) -> str:
    """What the server answers. Standard base64 on both layers: the client decoder rejects '-' and '_'."""
    return _pack(obj, outer_urlsafe=False)


def decode_reply(text: str):
    if "-" in text or "_" in text:
        raise ValueError("reply must use standard base64")
    return _unpack(text)
