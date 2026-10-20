"""List decompiled functions that call given Windows APIs, with the strings each one uses.

Usage: python -I api_users.py <decomp dir> API [API ...]
"""
import re, glob, os, sys

STR_RE = re.compile(r'L?"((?:[^"\\]|\\.){3,80})"')

def load(decomp_dir):
    funcs = {}
    for path in glob.glob(os.path.join(decomp_dir, "*.c")):
        for chunk in re.split(r"\n(?=// @)", open(path, encoding="utf-8", errors="replace").read()):
            if chunk.startswith("// @"):
                funcs[chunk[4:12]] = (os.path.basename(path), chunk)
    return funcs

if __name__ == "__main__":
    funcs = load(sys.argv[1])
    for api in sys.argv[2:]:
        users = [(a, f, c) for a, (f, c) in funcs.items() if re.search(r"\b" + re.escape(api), c)]
        print(f"== {api}: {len(users)} function(s)")
        for a, f, c in users[:6]:
            ss = sorted({s for s in STR_RE.findall(c) if s.isascii()})[:12]
            print(f"   @{a} in {f} ({len(c.splitlines())} lines) strings: {ss}")
