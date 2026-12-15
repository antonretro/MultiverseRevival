"""Demo 2.1: which function runs a class's state N, or any vtable slot, found from Mario.exe RTTI (no guessing).

  python -I tools/accuracy/vstate21.py Goombrat              every state -> function for that class
  python -I tools/accuracy/vstate21.py Goombrat 0x4a 0x48    only those states
  python -I tools/accuracy/vstate21.py Goombrat --slot 0x4b0 one vtable slot (byte offset)

How: the generic state dispatcher FUN_00563c20 (_global.c) maps state id -> vtable byte offset (`case 0x4a:
(**(code **)(*param_1 + 0x1d8))()`). The class's vtable comes from its RTTI (TypeDescriptor ".?AV<name>@@" ->
CompleteObjectLocator -> the vtable whose [-4] is that locator). Then function = vtable[offset].
Env: MVR_DEMO21_EXE (default %USERPROFILE%/Downloads/SFMB-DEMO2.1/Mario.exe), MVR_DEMO21_DECOMP (default
recovery/export/MarioDemo21/decomp/_global.c, else E:/mvr_decomp/export/MarioDemo21/decomp/_global.c).
"""
import os, re, struct, sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
EXE = os.environ.get("MVR_DEMO21_EXE", os.path.join(os.environ.get("USERPROFILE", ""), "Downloads", "SFMB-DEMO2.1", "Mario.exe"))
DECOMP = os.environ.get("MVR_DEMO21_DECOMP") or next(
    (p for p in (os.path.join(ROOT, "recovery", "export", "MarioDemo21", "decomp", "_global.c"),
                 "E:/mvr_decomp/export/MarioDemo21/decomp/_global.c") if os.path.exists(p)), "")


def load_pe():
    import pefile
    pe = pefile.PE(EXE, fast_load=True)
    return pe, pe.OPTIONAL_HEADER.ImageBase


def find_vtable(pe, base, name):
    """vtable VA of class `name` (first one whose locator points at its type descriptor; offset 0 = primary base)."""
    rd = next(s for s in pe.sections if s.Name.startswith(b".rdata"))
    dt = next((s for s in pe.sections if s.Name.startswith(b".data")), None)
    blobs = [(rd.get_data(), base + rd.VirtualAddress)] + ([(dt.get_data(), base + dt.VirtualAddress)] if dt else [])
    key = b".?AV" + name.encode() + b"@@\0"
    td = None
    for data, va0 in blobs:
        i = data.find(key)
        if i >= 0:
            td = va0 + i - 8
            break
    if td is None:
        return None
    rdata, rva0 = blobs[0]
    p = struct.pack("<I", td)
    i = rdata.find(p)
    while i >= 0:
        col = rva0 + i - 12
        off = struct.unpack("<I", rdata[i - 8:i - 4])[0]  # COL.offset
        if off == 0:
            q = struct.pack("<I", col)
            j = rdata.find(q)
            while j >= 0:
                return rva0 + j + 4
        i = rdata.find(p, i + 1)
    return None


def state_map():
    """state id -> vtable byte offset, from the dispatcher FUN_00563c20."""
    lines = open(DECOMP, encoding="utf-8", errors="replace").read().split("\n")
    start = next(i for i, l in enumerate(lines) if re.match(r"void __fastcall FUN_00563c20\(", l))
    end = next(i for i in range(start + 1, len(lines)) if lines[i].startswith("}"))
    m, pending = {}, []
    for l in lines[start:end]:
        c = re.match(r"\s*case (0x[0-9a-f]+|\d+):", l)
        if c:
            pending.append(int(c.group(1), 0))
            continue
        v = re.search(r"\*param_1 \+ (0x[0-9a-f]+|\d+)\)\)\(\)", l)
        if v and pending:
            for s in pending:
                m.setdefault(s, int(v.group(1), 0))
            pending = []
        elif l.strip().startswith(("break", "return", "default")):
            pending = []
    return m


def main():
    a = sys.argv[1:]
    if not a:
        print(__doc__)
        return
    pe, base = load_pe()
    vt = find_vtable(pe, base, a[0])
    if vt is None:
        print("no RTTI vtable for", a[0])
        return
    u = lambda va: struct.unpack("<I", pe.get_data(va - base, 4))[0]
    print(f"{a[0]} vtable 0x{vt:08x}")
    if "--slot" in a:
        for s in a[a.index("--slot") + 1:]:
            o = int(s, 0)
            print(f"  slot {o:#x} -> FUN_{u(vt + o):08x}")
        return
    sm = state_map()
    want = [int(x, 0) for x in a[1:]] or sorted(sm)
    for s in want:
        if s in sm:
            print(f"  state {s:#x} -> slot {sm[s]:#x} -> FUN_{u(vt + sm[s]):08x}")
        else:
            print(f"  state {s:#x} -> not in FUN_00563c20")


if __name__ == "__main__":
    main()
