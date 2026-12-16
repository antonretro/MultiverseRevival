"""Phase 3 draw check runner: every level that passes the load check, first play frame, original vs Revival.

  python -I run_draw.py [--jobs 4] [--only orig|ours|compare] [--force] [--limit N]
    --revival-dump E:\\mvr_tmp\\parity\\bin\\mvr_draw_dump.exe  (tests/draw_dump.cpp, linked with --wrap, see its header)
Original: orig_draw.py, --jobs instances side by side on the hidden desktop, BELOW_NORMAL priority.
Revival:  one mvr_draw_dump process per chunk of 100 levels (a crash loses one chunk only; reruns skip finished levels).
"""
import argparse
import concurrent.futures
import csv
import json
import os
import subprocess
import sys
import threading
import time

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.abspath(os.path.join(HERE, "..", "..", ".."))
BELOW_NORMAL = 0x4000
DATA = r"C:\Users\Anthony\Downloads\Multiverse Revival\Data"
DATA_DIRS = ["Demo 2.1", "Wonder", "SM64", "v7.25", "SML1", "v7.8", "Classic 2019"]  # data_folders.txt order


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--levels", default=r"E:\mvr_tmp\parity\levels")
    ap.add_argument("--work", default=r"E:\mvr_tmp\parity\draw")
    # The original's dumps: draw2\orig was captured with the character pick patched to index 0 (b5b5b197); draw\orig is
    # older (rand-picked characters) and must not be compared against (Dec 16: it made 23 levels look regressed).
    ap.add_argument("--orig-dir", default=r"E:\mvr_tmp\parity\draw2\orig")
    ap.add_argument("--load-results", default=os.path.join(REPO, "docs", "accuracy", "work", "parity", "load_results.csv"))
    ap.add_argument("--revival-dump", default=r"E:\mvr_tmp\parity\bin\mvr_draw_dump.exe")
    ap.add_argument("--jobs", type=int, default=4)
    ap.add_argument("--only", default="")
    ap.add_argument("--ours-name", default="ours", help="Revival dump folder under --work (to keep a before / after pair)")
    ap.add_argument("--force", action="store_true")
    ap.add_argument("--limit", type=int, default=0)
    a = ap.parse_args()
    with open(a.load_results, encoding="utf-8") as f:
        ids = [r["level"] for r in csv.DictReader(f) if r["status"] == "PASS" and r["level"].endswith(".sfmb_map")]
    if a.limit:
        ids = ids[:a.limit]
    every = {}  # level id (path under --levels, separators -> "__", as run_all.py) -> path; file names may hold "__"
    for d, _, fs in os.walk(a.levels):
        for fn in fs:
            p = os.path.join(d, fn)
            every[os.path.relpath(p, a.levels).replace("\\", "/").replace("/", "__")] = p
    ids = [i for i in ids if i in every]
    path_of = {i: every[i] for i in ids}
    od, rd = a.orig_dir, os.path.join(a.work, a.ours_name)
    os.makedirs(od, exist_ok=True)
    os.makedirs(rd, exist_ok=True)
    stem = {i: i[:-len(".sfmb_map")] for i in ids}

    if a.only in ("", "orig"):
        t0 = time.time()
        todo = [i for i in ids if a.force or not os.path.exists(os.path.join(od, stem[i] + ".json"))]
        lock, done = threading.Lock(), [0]

        def one(i):
            t1 = time.time()
            r = subprocess.run([sys.executable, "-I", os.path.join(HERE, "orig_draw.py"), "--map", path_of[i],
                                "--out", os.path.join(od, stem[i] + ".json")], capture_output=True, text=True,
                               creationflags=BELOW_NORMAL, timeout=120)
            with lock:
                done[0] += 1
                print(f"[{done[0]}/{len(todo)}] {time.time() - t1:5.1f}s {i}: {(r.stdout or r.stderr).strip()[-120:]}",
                      flush=True)

        with concurrent.futures.ThreadPoolExecutor(max_workers=max(1, a.jobs)) as ex:
            list(ex.map(one, todo))
        dt = time.time() - t0
        print(f"orig: {len(todo)} levels in {dt:.0f}s with {a.jobs} jobs = {dt / max(1, len(todo)):.2f} s per level", flush=True)

    if a.only in ("", "ours"):
        t0 = time.time()
        todo = [i for i in ids if a.force or not os.path.exists(os.path.join(rd, stem[i] + ".json"))]
        dirs = [os.path.join(DATA, d) for d in DATA_DIRS]

        def line(i):  # the original's frame tick, so both sides draw after the same number of ticks
            tick = 1
            try:
                with open(os.path.join(od, stem[i] + ".json"), encoding="utf-8") as f:
                    tick = json.load(f).get("tick") or 1
            except (OSError, ValueError):
                pass
            return "\t".join((stem[i], path_of[i], str(tick))) + "\n"

        for k in range(0, len(todo), 100):
            chunk = todo[k:k + 100]
            lst = os.path.join(a.work, f"_list_{a.ours_name}_{k}.txt")
            with open(lst, "w", encoding="utf-8") as f:
                for i in chunk:
                    f.write(line(i))
            r = subprocess.run([a.revival_dump, "--out", rd, "--list", lst] + dirs, capture_output=True, text=True,
                               creationflags=BELOW_NORMAL, timeout=1800)
            print(f"ours chunk {k}: rc {r.returncode} {(r.stdout or '').strip()[-80:]}", flush=True)
            os.remove(lst)
            # a crash stops the chunk: the rest of it one level per process, a crashing level gets an error file
            for i in chunk:
                out = os.path.join(rd, stem[i] + ".json")
                if os.path.exists(out):
                    continue
                with open(lst, "w", encoding="utf-8") as f:
                    f.write(line(i))
                r = subprocess.run([a.revival_dump, "--out", rd, "--list", lst] + dirs, capture_output=True, text=True,
                                   creationflags=BELOW_NORMAL, timeout=300)
                os.remove(lst)
                if not os.path.exists(out):
                    with open(out, "w", encoding="utf-8") as f:
                        f.write('{"error": "mvr_draw_dump crashed (rc %d)", "draws": []}' % r.returncode)
        print(f"ours: {len(todo)} levels in {time.time() - t0:.0f}s", flush=True)

    if a.only in ("", "compare"):
        subprocess.run([sys.executable, "-I", os.path.join(HERE, "draw_compare.py"), "--orig", od, "--ours", rd,
                        "--details", os.path.join(a.work, "diff_" + a.ours_name)])


if __name__ == "__main__":
    main()
