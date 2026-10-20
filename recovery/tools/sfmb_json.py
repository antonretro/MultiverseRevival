"""Decrypt / encrypt "Neoarc's Json Encrypted" files (ThemeSettings.json, profiles, caches).

Format (from v5.22 @ 0x004a51b0, key table @ 0x00797044):
    b"Neoarc's Json Encrypted v0.3" + b"|" + (json_utf8 XOR key[i % 8]) + md5_hex(json_utf8)  (32 ASCII chars)

Usage:
  python -I sfmb_json.py dec <in> [out]     -> plain JSON (verifies the MD5)
  python -I sfmb_json.py enc <in> <out> [version]
"""
import sys, hashlib

MAGIC = b"Neoarc's Json Encrypted"
KEY = bytes([19, 82, 3, 15, 18, 44, 66, 77])

def is_encrypted(data: bytes) -> bool:
    return data.startswith(MAGIC)

def decrypt(data: bytes) -> bytes:
    bar = data.index(b"|")
    body = data[bar + 1:]
    payload, digest = body[:-32], body[-32:]
    plain = bytes(b ^ KEY[i % 8] for i, b in enumerate(payload))
    if hashlib.md5(plain).hexdigest().encode() != digest.lower():
        raise ValueError("MD5 mismatch: wrong key or corrupt file")
    return plain

def encrypt(plain: bytes, version: str = "v0.3") -> bytes:
    payload = bytes(b ^ KEY[i % 8] for i, b in enumerate(plain))
    return MAGIC + b" " + version.encode() + b"|" + payload + hashlib.md5(plain).hexdigest().encode()

if __name__ == "__main__":
    cmd, src = sys.argv[1], sys.argv[2]
    data = open(src, "rb").read()
    if cmd == "dec":
        out = decrypt(data) if is_encrypted(data) else data
        if len(sys.argv) > 3: open(sys.argv[3], "wb").write(out)
        else: sys.stdout.write(out.decode("utf-8", "replace"))
    elif cmd == "enc":
        open(sys.argv[3], "wb").write(encrypt(data, sys.argv[4] if len(sys.argv) > 4 else "v0.3"))
