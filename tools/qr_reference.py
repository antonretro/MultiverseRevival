"""QR reference for engine/ui/QrCode.cpp (N-21): prints, per case, version mask then the modules as 0/1 rows, made by the
Python "qrcode" package (byte mode, level M, the given version and mask). tests/qr_test.cpp checks our encoder against
the FNV-1a hashes this prints with --hashes.

  python -I tools/qr_reference.py [--hashes]
"""
import sys

import qrcode
import qrcode.util

CASES = [
    ('https://discord.gg/abc123', 2),
    ('https://antonretro.com/library/mario-multiverse-revival', 4),
    ('https://levels.antonretro.com/stage/1234567890123456', 4),
    ('https://discord.com/channels/123456789012345678/123456789012345678/123456789012345678', 6),
    ('https://themes.antonretro.com/packs/' + 'x' * 130, 9),
    ('https://example.com/' + 'y' * 200, 12),
]


def matrix(text, version, mask):
    qr = qrcode.QRCode(version=version, error_correction=qrcode.constants.ERROR_CORRECT_M, border=0)
    qr.add_data(qrcode.util.QRData(text.encode('utf-8'), mode=qrcode.util.MODE_8BIT_BYTE))
    qr.makeImpl(False, mask)
    return ''.join(''.join('1' if m else '0' for m in row) for row in qr.modules)


def fnv(s):
    h = 0xcbf29ce484222325
    for c in s.encode():
        h ^= c
        h = (h * 0x100000001b3) & 0xFFFFFFFFFFFFFFFF
    return h


if __name__ == '__main__':
    hashes = '--hashes' in sys.argv
    for text, ver in CASES:
        for mask in range(8):
            m = matrix(text, ver, mask)
            if hashes:
                print('{%d, %d, 0x%016xULL},' % (ver, mask, fnv(m)))
            else:
                print(ver, mask, m)
