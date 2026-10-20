"""Read constants from an original exe by virtual address.

Usage: python recovery/tools/read_consts.py <exe|demo|2019> <type> <VA> [<VA> ...]
  type: f (float32), d (float64), i (int32), u (uint32), h (int16), b (bytes, 16)
  VA:   hex virtual address as Ghidra shows it, e.g. 0xc326b8 or DAT_00c326b8
  demo = recovery/bin/demo2.1/Mario.exe, 2019 = recovery/bin/v5.22/Mario.exe

Ghidra writes float constants as DAT_xxxxxxxx (or _DAT_xxxxxxxx) in the decomp; pass those names directly.
"""
import os
import struct
import sys

import pefile

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
ALIASES = {"demo": "recovery/bin/demo2.1/Mario.exe", "2019": "recovery/bin/v5.22/Mario.exe"}
FORMATS = {"f": ("<f", 4), "d": ("<d", 8), "i": ("<i", 4), "u": ("<I", 4), "h": ("<h", 2)}


def main():
    if len(sys.argv) < 4:
        sys.exit(__doc__)
    exe = ALIASES.get(sys.argv[1], sys.argv[1])
    if not os.path.isabs(exe):
        exe = os.path.join(ROOT, exe)
    pe = pefile.PE(exe, fast_load=True)
    base = pe.OPTIONAL_HEADER.ImageBase
    kind = sys.argv[2]
    for arg in sys.argv[3:]:
        va = int(arg.split("_")[-1], 16)
        if kind == "b":
            data = pe.get_data(va - base, 16)
            print(f"{va:08x}  {data.hex(' ')}")
            continue
        fmt, size = FORMATS[kind]
        (value,) = struct.unpack(fmt, pe.get_data(va - base, size))
        print(f"{va:08x}  {value!r}")


if __name__ == "__main__":
    main()
