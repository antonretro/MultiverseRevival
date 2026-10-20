"""Compare Mario Multiverse builds: RTTI classes, imports, PE header facts and strings (UTF-16 + ASCII).

Usage: python -I build_compare.py <out dir> <name>=<exe> [<name>=<exe> ...]
The first exe is the subject; output files list what it has that the others lack (and the reverse).
Writes <out>/compare_summary.txt, classes_<a>_vs_<b>.txt, strings_only_<name>.txt.
"""
import sys, os, re
sys.path.insert(0, os.path.dirname(__file__))
import pe_triage

WIDE = re.compile(rb"(?:[\x20-\x7e]\x00){4,}")
ASCII = re.compile(rb"[\x20-\x7e]{5,}")


def strings(path):
    data = open(path, "rb").read()
    out = {m.group().decode("utf-16-le") for m in WIDE.finditer(data)}
    out |= {m.group().decode("ascii") for m in ASCII.finditer(data)}
    return out


def main():
    out_dir = sys.argv[1]
    builds = [a.split("=", 1) for a in sys.argv[2:]]
    os.makedirs(out_dir, exist_ok=True)
    info, strs = {}, {}
    for name, exe in builds:
        t = pe_triage.triage(exe)
        info[name] = t
        strs[name] = strings(exe)
    subject = builds[0][0]
    lines = []
    for name, _ in builds:
        t = info[name]
        dbg = t.get("debug") or []
        lines.append(f"{name}: size {t['size']} linked {t['timestamp']} linker {t['linker']} "
                     f"classes {len(t['rtti_classes'])} strings {len(strs[name])} debug {dbg}")
    cls = {n: set(info[n]["rtti_classes"]) for n, _ in builds}
    for name, _ in builds[1:]:
        only_s = sorted(cls[subject] - cls[name])
        only_o = sorted(cls[name] - cls[subject])
        lines.append(f"classes {subject} not {name}: {len(only_s)}   {name} not {subject}: {len(only_o)}")
        with open(os.path.join(out_dir, f"classes_{subject}_vs_{name}.txt"), "w", encoding="utf-8") as f:
            f.write(f"# in {subject}, not {name}\n" + "\n".join(only_s) + f"\n\n# in {name}, not {subject}\n" + "\n".join(only_o) + "\n")
    others = set().union(*(cls[n] for n, _ in builds[1:]))
    lines.append(f"classes only in {subject}: {len(cls[subject] - others)}")
    for name, _ in builds:
        rest = set().union(*(strs[n] for n, _ in builds if n != name))
        only = sorted(strs[name] - rest)
        lines.append(f"strings only in {name}: {len(only)}")
        with open(os.path.join(out_dir, f"strings_only_{name}.txt"), "w", encoding="utf-8") as f:
            f.write("\n".join(only) + "\n")
    imp = {n: {f"{d}!{fn}" for d, fns in (info[n]["imports"] or {}).items() for fn in fns} if isinstance(info[n]["imports"], dict) else set() for n, _ in builds}
    for name, _ in builds[1:]:
        lines.append(f"imports {subject} not {name}: {sorted(imp[subject] - imp[name])[:80]}")
    open(os.path.join(out_dir, "compare_summary.txt"), "w", encoding="utf-8").write("\n".join(lines) + "\n")
    print("\n".join(lines))


if __name__ == "__main__":
    main()
