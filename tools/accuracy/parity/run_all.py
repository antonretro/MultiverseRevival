"""Phase 1 load check runner: dumps every level with the original Demo 2.1 (orig_dump.py, one instance at a time) and
with Revival (mvr_parity_dump.exe --list), then runs compare.py.

  python -I run_all.py [--levels E:\\mvr_tmp\\parity\\levels] [--work E:\\mvr_tmp\\parity] [--only orig|ours|compare]
                       [--revival-dump E:\\mvr_tmp\\parity\\bin\\mvr_parity_dump.exe] [--force]

Level ids: the path under --levels with separators replaced by "__". Existing original dumps are reused unless
--force (each takes ~5 s: Mario.exe boots, loads the stage, is stopped before its first tick).
"""
import argparse
import json
import os
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))


def level_id(root, path):
    return os.path.relpath(path, root).replace("\\", "/").replace("/", "__")


def list_levels(root):
    out = []
    for d, _, fs in os.walk(root):
        for f in sorted(fs):
            if f.endswith(".sfmb_map") or f.endswith(".sfmb_stagepack"):
                out.append(os.path.join(d, f))
    return sorted(out)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--levels", default=r"E:\mvr_tmp\parity\levels")
    ap.add_argument("--work", default=r"E:\mvr_tmp\parity")
    ap.add_argument("--revival-dump", default=r"E:\mvr_tmp\parity\bin\mvr_parity_dump.exe")
    ap.add_argument("--only", default="")
    ap.add_argument("--force", action="store_true")
    a = ap.parse_args()
    levels = list_levels(a.levels)
    od, rd = os.path.join(a.work, "orig"), os.path.join(a.work, "ours")
    os.makedirs(od, exist_ok=True)
    os.makedirs(rd, exist_ok=True)
    maps = [p for p in levels if p.endswith(".sfmb_map")]

    if a.only in ("", "orig"):
        t0 = time.time()
        for i, p in enumerate(maps):
            out = os.path.join(od, level_id(a.levels, p) + ".json")
            if os.path.exists(out) and not a.force:
                continue
            r = subprocess.run([sys.executable, "-I", os.path.join(HERE, "orig_dump.py"), "--map", p, "--out", out],
                               capture_output=True, text=True)
            print(f"[orig {i + 1}/{len(maps)} {time.time() - t0:.0f}s] {level_id(a.levels, p)} rc={r.returncode} "
                  f"{r.stdout.strip()[-160:]}", flush=True)

    if a.only in ("", "ours"):
        pairs = os.path.join(a.work, "ours_pairs.txt")
        with open(pairs, "w", encoding="utf-8") as f:
            for p in maps:
                f.write(f"{p}\t{os.path.join(rd, level_id(a.levels, p) + '.json')}\n")
        r = subprocess.run([a.revival_dump, "--list", pairs], capture_output=True, text=True)
        print(r.stdout.strip(), r.stderr.strip()[-400:], flush=True)

    if a.only in ("", "compare"):
        subprocess.run([sys.executable, "-I", os.path.join(HERE, "compare.py"), "--levels", a.levels, "--work", a.work],
                       check=False)


if __name__ == "__main__":
    main()
