"""Decode v7.8's hidden strings (server address, RPC paths, keys) from Ghidra pseudocode. Offline: reads the decomp only.

v7.8 pattern [C]: a small "blob builder" fills a stack struct {uint32 len; bytes...} with constants and copies N dwords
to its out-parameter (e.g. FUN_0058eb30). A decoder then XORs it in place:
    FUN_005906e0 (char):    buf[i] ^= (char)i + 0x77
    FUN_00590740 (wchar_t): buf[i] ^= (short)i + 0x77
Same family as Demo 2.1's inline `buf[i] ^= i + KEY` (xor_strings.py), but split into two functions.

Usage: python -I blob_strings.py <decomp dir> [<exe>] [key=0x77]
With <exe>, builders Ghidra folded (a dword shown as a string pointer) are re-read from the machine code
(`mov dword [ebp+d8], imm32` / `mov byte [ebp+d8], imm8`).
Prints: builder address, callers, char/wide decode (whichever is printable).
"""
import re, sys, os
sys.path.insert(0, os.path.dirname(__file__))
import api_users as A
from xor_strings import DECL, ASSIGN, SIZES, offset

COPY = re.compile(r"(\w+) = &(local_[0-9a-f]+|auStack_[0-9a-f]+);\s*\n\s*\w+ = param_\d;\s*\n\s*for \((\w+) = (0x[0-9a-f]+|\d+); \3 != 0; \3 = \3 \+ -1\)")


def image(code, upto):
    sizes = {m.group(2): SIZES[m.group(1)] * (int(m.group(4)) if m.group(4) else 1) for m in DECL.finditer(code)}
    mem = {}
    for am in ASSIGN.finditer(code[:upto]):
        name, val = am.group(1), int(am.group(4), 0)
        if name not in sizes:
            continue
        size, start = sizes[name], offset(name)
        if am.group(2):
            start += int(am.group(2)); size = int(am.group(3))
        val &= (1 << (8 * size)) - 1
        for i in range(size):
            mem[start + i] = (val >> (8 * i)) & 0xff
    return mem


PARAM = re.compile(r"^\s*(?:\*(?:\((undefined\d?|uint|int|ushort|short|byte|char) \*\))?\(?(?:\(int\))?param_1(?: \+ (0x[0-9a-f]+|\d+))?\)?|param_1\[(\d+)\]) = (-?0x[0-9a-f]+|-?\d+);", re.M)
PSIZE = {"undefined": 1, "undefined1": 1, "byte": 1, "char": 1, "undefined2": 2, "ushort": 2, "short": 2,
         "undefined4": 4, "uint": 4, "int": 4}


def param_image(code):
    """Second builder shape: `*param_1 = len; param_1[1] = 0x...; *(undefined2 *)(param_1 + 3) = ...` (param_1 is uint32*)."""
    mem = {}
    for m in PARAM.finditer(code):
        cast, plus, idx, val = m.group(1), m.group(2), m.group(3), int(m.group(4), 0)
        size = PSIZE.get(cast, 4)
        if idx is not None:
            start = int(idx) * 4
        elif plus is not None:
            start = int(plus, 0) * (1 if "(int)param_1" in m.group(0) else 4)
        else:
            start = 0
        val &= (1 << (8 * size)) - 1
        for i in range(size):
            mem[start + i] = (val >> (8 * i)) & 0xff
    return mem


def exe_image(pe, va, size):
    """Frame image from the builder's own stores: c7 45 d8 imm32 and c6 45 d8 imm8 (ebp-relative)."""
    b = pe.get_data(va - pe.OPTIONAL_HEADER.ImageBase, size)
    mem, base = {}, None
    for m in re.finditer(rb"\xc7\x45(.)(.{4})|\xc6\x45(.)(.)", b, re.S):
        if m.group(1) is not None:
            d = m.group(1)[0] - 256 if m.group(1)[0] > 127 else m.group(1)[0]
            v = int.from_bytes(m.group(2), "little")
            if base is None and 0 < v < 0x200:
                base = d
            for i in range(4): mem[d + i] = (v >> (8 * i)) & 0xff
        else:
            d = m.group(3)[0] - 256 if m.group(3)[0] > 127 else m.group(3)[0]
            mem[d] = m.group(4)[0]
    return mem, base


def printable(s):
    return s and all(32 <= ord(c) < 127 for c in s)


def decode(mem, base, total, key):
    raw = [mem.get(base + i, 0) for i in range(total)]
    n = int.from_bytes(bytes(raw[:4]), "little")
    body = raw[4:]
    res = {}
    if 0 < n <= len(body):
        res["char"] = "".join(chr(body[i] ^ ((i + key) & 0xff)) for i in range(n))
    if 0 < n * 2 <= len(body):
        res["wide"] = "".join(chr((body[2 * i] | body[2 * i + 1] << 8) ^ ((i + key) & 0xffff)) for i in range(n))
    return n, res


def main():
    funcs = A.load(sys.argv[1])
    rest = sys.argv[2:]
    pe = None
    if rest and os.path.isfile(rest[0]):
        import pefile
        pe = pefile.PE(rest.pop(0), fast_load=True)
    key = int(rest[0], 0) if rest else 0x77
    callers = {}
    for addr, (_, code) in funcs.items():
        for m in re.findall(r"FUN_([0-9a-f]{8})\(", code):
            callers.setdefault(m, set()).add(addr)
    found = 0
    for addr, (_, code) in sorted(funcs.items()):
        jobs = [(image(code, cm.start()), offset(cm.group(2)), int(cm.group(4), 0) * 4) for cm in COPY.finditer(code)]
        if not jobs and len(code) < 6000 and re.search(r"^\s*\*param_1 = (0x[0-9a-f]+|\d+);", code, re.M):
            pm = param_image(code)
            jobs = [(pm, 0, max(pm) + 1)] if pm else []
            if pe and re.search(r"param_1\[\d+\] = \"", code):  # folded: re-read the stores from the exe
                size = int(re.search(r"size=(\d+)", code).group(1))
                em, eb = exe_image(pe, int(addr, 16), size)
                if eb is not None:
                    jobs = [(em, eb, max(em) - eb + 1)]
        for mem, base, total in jobs:
            n, res = decode(mem, base, total, key)
            pick = [f"{k}: {v!r}" for k, v in res.items() if printable(v)]
            if not pick or n < 4:
                continue
            found += 1
            who = ",".join(sorted(callers.get(addr, ())))
            print(f"@{addr} len={n:3} callers={who}  " + "  ".join(pick))
    print(f"{found} blobs decoded")


if __name__ == "__main__":
    main()
