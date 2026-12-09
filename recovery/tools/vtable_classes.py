"""Give every RTTI class its methods, from the vtable walk (ExportMissingVtables.java -> vtable_slots.tsv).

The demo exports name only MFC/std namespaces; game classes (Goomba, PixelArtWall, ...) have their methods as
FUN_xxxxxxxx in decomp/_global.c. This joins vtable slots to those bodies (plus decomp/_missing_vtables.c, the
functions Ghidra never defined) and writes, next to the existing files (which are left untouched):
  vtable_methods.tsv      class, vtable, slot, target, name, classes_sharing (how many classes use that function)
  classes_vtables.tsv     class, vtables (addr:slots), slots, own_functions, file
  functions_all.tsv       functions.tsv + the created functions (namespace _missing)
  decomp/_vtables/<Class>.c   slot table + bodies of the class's own functions (shared by <= --own classes)
Usage: python vtable_classes.py [export dir, default recovery/export/MarioDemo21] [--own 6]
"""
import collections, csv, os, re, sys

args = [a for a in sys.argv[1:] if not a.startswith("--")]
own_max = 6
if "--own" in sys.argv:
    own_max = int(sys.argv[sys.argv.index("--own") + 1])
    args = [a for a in args if a != str(own_max)]
root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
X = args[0] if args else os.path.join(root, "export", "MarioDemo21")
D = os.path.join(X, "decomp")

def read_tsv(p):
    with open(p, encoding="utf-8", errors="replace", newline="") as f:
        return list(csv.DictReader(f, delimiter="\t", quoting=csv.QUOTE_NONE))

slots = read_tsv(os.path.join(X, "vtable_slots.tsv"))
funcs = {r["address"]: r for r in read_tsv(os.path.join(X, "functions.tsv"))}
missing = read_tsv(os.path.join(X, "functions_missing.tsv"))
for r in missing:
    funcs.setdefault(r["address"], dict(r, namespace="_missing"))

# bodies: address -> (file, start, end) line spans
bodies = {}
def index_c(path):
    lines = open(path, encoding="utf-8", errors="replace").read().split("\n")
    starts = [(i, m.group(1)) for i, l in enumerate(lines) if (m := re.match(r"^// @([0-9a-f]{8})", l))]
    for k, (i, a) in enumerate(starts):
        j = starts[k + 1][0] if k + 1 < len(starts) else len(lines)
        bodies.setdefault(a, "\n".join(lines[i:j]).rstrip() + "\n")
for name in os.listdir(D):
    if name.endswith(".c"):
        index_c(os.path.join(D, name))

def is_lib(c):
    return c.startswith(("std::", "ATL::", "_", "<", "Concurrency::", "Microsoft::", "Gdiplus::", "D2D1")) or \
        re.match(r"^C[A-Z]", c) is not None and not c.startswith(("CostumeCharacter", "CustomEnemy", "ClownCar"))

share = collections.defaultdict(set)
for r in slots:
    share[r["target"]].add(r["class"])

with open(os.path.join(X, "vtable_methods.tsv"), "w", encoding="utf-8", newline="") as f:
    f.write("class\tvtable\tslot\ttarget\tname\tclasses_sharing\tstatus\n")
    for r in slots:
        fn = funcs.get(r["target"], {}).get("name", "")
        f.write(f'{r["class"]}\t{r["vtable"]}\t{r["slot"]}\t{r["target"]}\t{fn}\t{len(share[r["target"]])}\t{r["status"]}\n')

with open(os.path.join(X, "functions_all.tsv"), "w", encoding="utf-8", newline="") as f:
    src = open(os.path.join(X, "functions.tsv"), encoding="utf-8", errors="replace").read().rstrip("\n")
    f.write(src + "\n")
    for r in missing:
        f.write("\t".join([r["address"], r["name"], "_missing", r["size"], r["thunk"], r["library"], r["callers"],
                           r["callees"], r["signature"]]) + "\n")

by_class = collections.OrderedDict()
for r in slots:
    by_class.setdefault(r["class"], collections.OrderedDict()).setdefault(r["vtable"], []).append(r)

out_dir = os.path.join(D, "_vtables")
os.makedirs(out_dir, exist_ok=True)
summary = []
for cls, vts in by_class.items():
    if is_lib(cls):
        continue
    fname = re.sub(r"[^A-Za-z0-9_.-]", "_", cls) + ".c"
    own = []
    hdr = [f"// Class: {cls}  (RTTI vtables; methods joined from vtable_slots.tsv by tools/vtable_classes.py)",
           "// Ghidra pseudocode, auto-generated. NOT original source. Addresses are Mario.exe VAs.",
           f"// own = function used by <= {own_max} classes' vtables; its body is below. shared=N: used by N classes."]
    for vt, rs in vts.items():
        hdr.append(f"// vftable @{vt}  ({len(rs)} slots)")
        for r in rs:
            n = len(share[r["target"]])
            tag = "own" if n <= own_max else f"shared={n}"
            hdr.append(f"//   vf{int(r['slot']):<3d} 0x{int(r['slot'])*4:03x}  @{r['target']}  {tag}"
                       + ("  [created: not in original export]" if r["status"] == "created" else ""))
            if n <= own_max and r["target"] not in own:
                own.append(r["target"])
    with open(os.path.join(out_dir, fname), "w", encoding="utf-8") as f:
        f.write("\n".join(hdr) + "\n")
        for a in own:
            slots_here = [f"{vt}:vf{r['slot']}" for vt, rs in vts.items() for r in rs if r["target"] == a]
            f.write(f"\n// ---- {', '.join(slots_here)}\n")
            f.write(bodies.get(a, f"// @{a}  (no body found in decomp/*.c)\n"))
    summary.append((cls, ",".join(f"{vt}:{len(rs)}" for vt, rs in vts.items()), sum(len(rs) for rs in vts.values()),
                    len(own), "decomp/_vtables/" + fname))

with open(os.path.join(X, "classes_vtables.tsv"), "w", encoding="utf-8", newline="") as f:
    f.write("class\tvtables\tslots\town_functions\tfile\n")
    for s in summary:
        f.write("\t".join(map(str, s)) + "\n")
print(f"{len(by_class)} classes with vtables, {len(summary)} game classes written to {out_dir}; "
      f"{sum(1 for r in slots if r['status'] == 'created')} slots were undefined functions ({len(missing)} created)")
