"""Decode Demo 2.1's inline-XOR hidden strings from Ghidra pseudocode.

Pattern (v8.3): stack bytes are filled with constants, then
    buf[i] ^= (char)i + KEY   for i < LEN
Usage: python -I xor_strings.py <decomp dir>
"""
import re, sys, os
sys.path.insert(0, os.path.dirname(__file__))
import api_users as A

DECL = re.compile(r"^\s*(undefined8|undefined4|undefined2|undefined1|int|uint|byte|char|short|ushort|longlong|ulonglong|float|double)\s+(local_[0-9a-f]+|uStack_[0-9a-f]+|auStack_[0-9a-f]+)(\s*\[(\d+)\])?;", re.M)
ASSIGN = re.compile(r"(local_[0-9a-f]+|uStack_[0-9a-f]+)(?:\._(\d+)_(\d+)_)?\s*=\s*(-?0x[0-9a-fA-F]+|-?\d+);")
LOOP = re.compile(r"\(\(int\)&(local_[0-9a-f]+|uStack_[0-9a-f]+)\s*\+\s*(\w+)\)\s*\^\s*\(char\)\2\s*\+\s*(0x[0-9a-fA-F]+|\d+)U?;\s*\n\s*\2 = \2 \+ 1;\s*\n\s*\}\s*while\s*\(\2 < (0x[0-9a-fA-F]+|\d+)\);")
SIZES = {"undefined8": 8, "longlong": 8, "ulonglong": 8, "double": 8, "undefined4": 4, "int": 4, "uint": 4, "float": 4,
         "undefined2": 2, "short": 2, "ushort": 2, "undefined1": 1, "byte": 1, "char": 1}

def offset(name):  # local_3c lives at frame-0x3c; uStack_2c8 likewise
    return -int(name.split("_")[-1], 16)

def decode_function(code):
    sizes = {m.group(2): SIZES[m.group(1)] * (int(m.group(4)) if m.group(4) else 1) for m in DECL.finditer(code)}
    out = []
    for lm in LOOP.finditer(code):
        base, key, length = lm.group(1), int(lm.group(3), 0), int(lm.group(4), 0)
        mem = {}
        for am in ASSIGN.finditer(code[:lm.start()]):
            name, val = am.group(1), int(am.group(4), 0)
            if name not in sizes: continue
            size, start = sizes[name], offset(name)
            if am.group(2):  # partial write  local_x._1_3_
                start += int(am.group(2)); size = int(am.group(3))
            val &= (1 << (8 * size)) - 1
            for i in range(size): mem[start + i] = (val >> (8 * i)) & 0xff
        b0 = offset(base)
        raw = [mem.get(b0 + i) for i in range(length)]
        if None in raw:
            out.append((key, length, None)); continue
        dec = bytes((raw[i] ^ ((i + key) & 0xff)) for i in range(length))
        out.append((key, length, dec))
    return out

if __name__ == "__main__":
    funcs = A.load(sys.argv[1])
    n = 0
    for addr, (f, code) in sorted(funcs.items()):
        for key, length, dec in decode_function(code):
            n += 1
            shown = dec.decode("latin1") if dec else "<incomplete: constants not all found>"
            print(f"@{addr}  key=0x{key:02x} len={length:3}  {shown!r}")
    print(f"{n} hidden strings")
