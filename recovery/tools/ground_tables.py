"""Extract the ground auto-tile tables from Demo 2.1 (v8.3) so they can be checked and embedded.

Pass 1: 3x3 neighbourhood table @ 0x00c14e18 (10-byte entries: 9 cells + result id, 0xFF-terminated)
Pass 2: 3+5+3 cell table built on the stack in FUN_00596bd0 (12-byte entries: 11 cells + result id)
Variants: FUN_00597050 + random table @ 0x00c14d50 (100 shorts)
Cell codes: 0 = must be non-ground, 1 = must be ground, 2 = don't care.
Usage: python -I ground_tables.py   (prints a C++ snippet)
"""
import re, struct, sys, os
import pefile
sys.path.insert(0, os.path.dirname(__file__))
import api_users as A

ROOT = os.path.join(os.path.dirname(__file__), "..")
pe = pefile.PE(os.path.join(ROOT, "bin", "demo2.1", "Mario.exe"), fast_load=True)

d = pe.get_data(0xC14E18 - 0x400000, 2000)
pass1 = []
for i in range(0, len(d), 10):
    if d[i] == 0xFF: break
    pass1.append((list(d[i:i + 9]), d[i + 9]))

code = A.load(os.path.join(ROOT, "export", "MarioDemo21", "decomp"))["00596bd0"][1]
vals = {}
for m in re.finditer(r"local_e4\[(0x[0-9a-f]+|\d+)\] = ([^;]+);", code):
    i, v = int(m.group(1), 0), m.group(2).strip()
    if v.startswith("'"):
        body = v[1:-1]
        v = 0 if body == "\\0" else int(body[2:], 16) if body.startswith("\\x") else ord(body)
    else:
        v = int(v, 0)
    vals[i] = v & 0xFF
tbl = [vals[i] for i in range(max(vals) + 1)]
pass2 = []
for i in range(0, len(tbl), 12):
    if tbl[i] == 0xFF: break
    pass2.append((tbl[i:i + 11], tbl[i + 11]))

rnd = struct.unpack("<100h", pe.get_data(0xC14D50 - 0x400000, 200))

def cpp(name, rows, n):
    body = ",\n".join("    {{" + ",".join(map(str, p)) + "}, " + str(r) + "}" for p, r in rows)
    return f"static constexpr GroundRule<{n}> {name}[] = {{\n{body}\n}};"

print(cpp("kPass1", pass1, 9))
print(cpp("kPass2", pass2, 11))
print("static constexpr int8_t kVariation[100] = {" + ",".join(map(str, rnd)) + "};")
print(f"// pass1 {len(pass1)} rules, pass2 {len(pass2)} rules", file=sys.stderr)
