"""Recover "type id -> class" tables from the object factory switches in the v5.22 decompile.

Each case does `p = operator new(size); Class::Class(p);`. Ghidra names constructors from RTTI, so the class
name is read from the first `X::X(` after the case labels. Constructors Ghidra left unnamed are resolved
through the vftable they install (the `X::vftable` assignment inside FUN_xxxx).

Usage: python -I factory_map.py <decomp dir> [--blocks] <function address> [...]   (--blocks for inlined ctors, v7.8)
Prints JSON {type: class}.
"""
import json, re, sys, os
sys.path.insert(0, os.path.dirname(__file__))
import api_users as A

def ctor_class(funcs, name):
    m = re.match(r"(\w+)::\1$", name)
    if m: return m.group(1)
    addr = name.replace("FUN_", "")
    if addr in funcs:
        v = re.search(r"(\w+)::vftable", funcs[addr][1])
        if v: return v.group(1)
    return None

def factory_map(funcs, addr):
    code = funcs[addr][1]
    result, pending = {}, []
    for line in code.splitlines():
        cs = re.findall(r"case (0x[0-9a-f]+|\d+):", line)
        if cs:
            pending += [int(x, 0) for x in cs]
            continue
        if not pending: continue
        for call in re.findall(r"(\w+::\w+|FUN_[0-9a-f]{8})\(", line):
            if call == "FUN_0071a6b5": continue  # operator new
            cls = ctor_class(funcs, call)
            if cls:
                for t in pending: result[t] = cls
                pending = []
                break
        if "break;" in line or "return" in line: pending = [] if not pending else pending
    return result

def factory_map_blocks(funcs, addr):
    """For builds with inlined constructors (v7.8): each case block runs a base ctor, then installs the
    derived vftable. Take the last `&X::vftable` in the block, else the last constructor call."""
    code = funcs[addr][1]
    result, cases, block = {}, [], []
    def flush():
        if not cases: return
        text = "\n".join(block)
        vt = re.findall(r"&(\w+)::vftable", text)
        cls = vt[-1] if vt else None
        if not cls:  # last ctor: gated items build the fallback (FireFlower) first, the real class second
            for call in re.findall(r"(\w+::\w+|FUN_[0-9a-f]{8})\(", text):
                cls = ctor_class(funcs, call) or cls
        if cls:
            for t in cases: result[t] = cls
    for line in code.splitlines():
        cs = re.findall(r"case (0x[0-9a-f]+|\d+):", line)
        if cs:
            if block: flush(); cases, block = [], []
            cases += [int(x, 0) for x in cs]
            continue
        if re.match(r"\s*default:", line):
            flush(); cases, block = [], []
            continue
        block.append(line)
    flush()
    return result

if __name__ == "__main__":
    args = sys.argv[1:]
    blocks = "--blocks" in args
    args = [a for a in args if a != "--blocks"]
    funcs = A.load(args[0])
    out = {}
    for a in args[1:]: out.update((factory_map_blocks if blocks else factory_map)(funcs, a))
    print(json.dumps({str(k): v for k, v in sorted(out.items())}, indent=1))
