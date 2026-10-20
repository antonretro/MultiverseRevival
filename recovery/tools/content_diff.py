"""Compare Resources/ trees of Mario Multiverse builds.

Usage: python -I content_diff.py <out dir> <subject Resources parent> <other parent> [<other parent> ...]
Each parent holds a Resources/ folder. Lists files only in the subject (in none of the others),
files changed against the first other (size or content hash), files gone since the first other,
grouped by style / folder. Writes <out>/content_new.txt, content_changed.txt, content_gone.txt, content_summary.txt.
"""
import sys, os, hashlib, collections


def tree(root):
    res = {}
    base = os.path.join(root, "Resources")
    for dp, _, fs in os.walk(base):
        for f in fs:
            p = os.path.join(dp, f)
            res[os.path.relpath(p, root).replace("\\", "/").lower()] = p
    return res


def digest(p):
    return hashlib.md5(open(p, "rb").read()).hexdigest()


def area(p):
    parts = p.split("/")
    if len(parts) > 3 and parts[1] in ("gamethemes", "map", "sound", "music"):
        return "/".join(parts[1:3])
    return parts[1] + "/*" + os.path.splitext(p)[1] if len(parts) > 2 else p


def main():
    out, subject, others = sys.argv[1], sys.argv[2], sys.argv[3:]
    os.makedirs(out, exist_ok=True)
    s = tree(subject)
    o = [tree(x) for x in others]
    first = o[0]
    new = sorted(p for p in s if all(p not in t for t in o))
    changed = sorted(p for p in s if p in first and (os.path.getsize(s[p]) != os.path.getsize(first[p]) or digest(s[p]) != digest(first[p])))
    gone = sorted(p for p in first if p not in s)
    lines = [f"files: subject {len(s)} " + " ".join(f"{os.path.basename(x)} {len(t)}" for x, t in zip(others, o)),
             f"new (in none of the others): {len(new)}  changed vs first: {len(changed)}  gone since first: {len(gone)}"]
    for name, lst in (("NEW", new), ("CHANGED", changed), ("GONE", gone)):
        lines.append(f"{name} by area:")
        lines += [f"  {n:5} {k}" for k, n in collections.Counter(map(area, lst)).most_common()]
        lines.append(f"{name} by extension: " + ", ".join(f"{k} {n}" for k, n in collections.Counter(os.path.splitext(p)[1] for p in lst).most_common()))
        open(os.path.join(out, f"content_{name.lower()}.txt"), "w", encoding="utf-8").write("\n".join(lst) + "\n")
    open(os.path.join(out, "content_summary.txt"), "w", encoding="utf-8").write("\n".join(lines) + "\n")
    print("\n".join(lines))


if __name__ == "__main__":
    main()
