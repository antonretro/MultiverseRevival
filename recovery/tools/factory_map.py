"""Recover "type id -> class" tables from the object factory switches in the v5.22 decompile.

Each case does `p = operator new(size); Class::Class(p);`. Ghidra names constructors from RTTI, so the class
name is read from the first `X::X(` after the case labels. Constructors Ghidra left unnamed are resolved
through the vftable they install (the `X::vftable` assignment inside FUN_xxxx).

Usage: python -I factory_map.py <decomp dir> <function address> [...]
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

if __name__ == "__main__":
    funcs = A.load(sys.argv[1])
    out = {}
    for a in sys.argv[2:]: out.update(factory_map(funcs, a))
    print(json.dumps({str(k): v for k, v in sorted(out.items())}, indent=1))
