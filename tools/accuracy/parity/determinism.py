"""Determinism check for orig_dump.py: two full runs of the original must give identical dumps.

  python -I determinism.py <run A dir> <run B dir>
Prints every level/field that differs (ignoring stage_ptr, load_seconds, run_copy and the stage's _offsets).
"""
import json
import os
import sys

SKIP = {"stage_ptr", "load_seconds", "run_copy", "_offsets", "visible_windows_on_user_desktop", "GameThemeAt0x230", "file_sha1"}


def walk(a, b, path, out):
    if isinstance(a, dict) and isinstance(b, dict):
        for k in sorted(set(a) | set(b)):
            if k in SKIP:
                continue
            walk(a.get(k), b.get(k), f"{path}.{k}", out)
    elif isinstance(a, list) and isinstance(b, list) and len(a) == len(b):
        for i, (x, y) in enumerate(zip(a, b)):
            walk(x, y, f"{path}[{i}]", out)
    elif a != b:
        out.append((path, str(a)[:60], str(b)[:60]))


def main():
    da, db = sys.argv[1], sys.argv[2]
    bad = 0
    files = sorted(set(os.listdir(da)) & set(os.listdir(db)))
    for f in files:
        with open(os.path.join(da, f), encoding="utf-8") as fa, open(os.path.join(db, f), encoding="utf-8") as fb:
            out = []
            walk(json.load(fa), json.load(fb), "", out)
        if out:
            bad += 1
            print(f, len(out), out[:4])
    print(f"{len(files) - bad} / {len(files)} levels identical across runs")


if __name__ == "__main__":
    main()
