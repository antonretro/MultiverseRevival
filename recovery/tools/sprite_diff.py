"""Explain changed sprites / theme settings between two data folders.

Usage: python -I sprite_diff.py <new parent> <old parent> <list file>
<list file> = lower-case relative paths (content_changed.txt from content_diff.py).
For .sprite: frame count old -> new and named animations added / removed.
For .png: image size old -> new. For ThemeSettings.json: keys whose value changed, and list lengths.
"""
import sys, os, json, struct
sys.path.insert(0, os.path.dirname(__file__))
import sfmb_json


def find(parent, rel):
    """Case-insensitive path lookup."""
    cur = parent
    for part in rel.split("/"):
        hit = [n for n in os.listdir(cur) if n.lower() == part]
        if not hit:
            return None
        cur = os.path.join(cur, hit[0])
    return cur


def load_json(path):
    data = open(path, "rb").read()
    if sfmb_json.is_encrypted(data):
        data = sfmb_json.decrypt(data)
    text = data.decode("utf-8-sig", errors="replace")
    if not text.lstrip().startswith("{"):  # old (2019) text table: one "x y w h ox oy" row per frame
        rows = [r.split() for r in text.splitlines() if r.strip()]
        return {"Frames": rows, "Format": "text v1"}
    return json.loads(text)


def png_size(path):
    with open(path, "rb") as f:
        head = f.read(24)
    return struct.unpack(">II", head[16:24]) if head[:8] == b"\x89PNG\r\n\x1a\n" else None


def anims(d):
    na = d.get("NamedAnimations") or {}
    return set(na.keys()) if isinstance(na, dict) else {a.get("Name") for a in na if isinstance(a, dict)}


def short(v):
    s = json.dumps(v, ensure_ascii=False)
    return s if len(s) < 120 else s[:117] + "..."


def main():
    new_root, old_root, lst = sys.argv[1:4]
    for rel in open(lst, encoding="utf-8").read().split():
        n, o = find(new_root, rel), find(old_root, rel)
        if not n or not o:
            continue
        if rel.endswith(".sprite"):
            try:
                a, b = load_json(o), load_json(n)
            except Exception as e:
                print(f"{rel}: unreadable ({e})")
                continue
            fa, fb = len(a.get("Frames") or []), len(b.get("Frames") or [])
            add, rem = sorted(anims(b) - anims(a)), sorted(anims(a) - anims(b))
            moved = sum(1 for x, y in zip(a.get("Frames") or [], b.get("Frames") or []) if x != y)
            fmt = f" ({a.get('Format', 'json')} -> {b.get('Format', 'json')})" if a.get("Format") != b.get("Format") else ""
            print(f"{rel}: frames {fa} -> {fb}, {moved} edited{fmt}" + (f", +anims {add}" if add else "") + (f", -anims {rem}" if rem else ""))
        elif rel.endswith(".png"):
            print(f"{rel}: {png_size(o)} -> {png_size(n)}")
        elif rel.endswith(".json"):
            a, b = load_json(o), load_json(n)
            for k in sorted(set(a) | set(b)):
                if a.get(k) != b.get(k):
                    va, vb = a.get(k), b.get(k)
                    if isinstance(va, list) or isinstance(vb, list):
                        print(f"{rel}: {k} list {len(va or [])} -> {len(vb or [])}")
                    else:
                        print(f"{rel}: {k} {short(va)} -> {short(vb)}")


if __name__ == "__main__":
    main()
