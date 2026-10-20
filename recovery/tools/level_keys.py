"""Collect every JSON key path (and object Type ids) used by the levels of each data folder, and diff them.

Usage: python -I level_keys.py <subject parent> <other parent> [...]
Key paths: "Stage.Width", "Objects[].Type"... (list indices collapsed to []).
Prints keys only the subject uses (with a count of files), keys the subject lost, and Type ids only it uses.
"""
import sys, os, json, collections
sys.path.insert(0, os.path.dirname(__file__))
import sfmb_map, sfmb_json

EXT = (".map", ".sfmb_map")


def walk(obj, prefix, keys, types):
    if isinstance(obj, dict):
        for k, v in obj.items():
            p = f"{prefix}.{k}" if prefix else str(k)
            keys.add(p)
            if k == "Type" and isinstance(v, int):
                types.add((prefix, v))
            walk(v, p, keys, types)
    elif isinstance(obj, list):
        for v in obj:
            walk(v, prefix + "[]", keys, types)


def scan(parent):
    keys, types, bad = collections.Counter(), collections.Counter(), []
    n = 0
    for dp, _, fs in os.walk(os.path.join(parent, "Resources", "Map")):
        for f in fs:
            if not f.lower().endswith(EXT):
                continue
            p = os.path.join(dp, f)
            try:
                raw = open(p, "rb").read()
                lv = json.loads(sfmb_json.decrypt(raw).decode("utf-8-sig")) if sfmb_json.is_encrypted(raw) else sfmb_map.load(p)
            except Exception as e:
                bad.append(f"{p}: {e}")
                continue
            n += 1
            k, t = set(), set()
            walk(lv, "", k, t)
            keys.update(k)
            types.update(t)
    return n, keys, types, bad


def main():
    subj, others = sys.argv[1], sys.argv[2:]
    n, k, t, bad = scan(subj)
    print(f"{subj}: {n} levels parsed, {len(bad)} failed")
    for b in bad:
        print("  FAIL", b)
    ok = collections.Counter(); ot = collections.Counter()
    for o in others:
        m, ko, to, _ = scan(o)
        print(f"{o}: {m} levels")
        ok.update(ko); ot.update(to)
    print("keys only in subject:")
    for key in sorted(set(k) - set(ok)):
        print(f"  {k[key]:4}  {key}")
    print("keys the subject never uses (others do):")
    for key in sorted(set(ok) - set(k)):
        print(f"  {ok[key]:4}  {key}")
    print("Type ids only in subject:")
    for (where, ty) in sorted(set(t) - set(ot)):
        print(f"  {t[(where, ty)]:4}  {where}.Type = {ty}")


if __name__ == "__main__":
    main()
