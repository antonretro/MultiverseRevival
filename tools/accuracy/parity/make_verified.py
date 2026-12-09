"""Writes the shippable parity verdict file: one entry per level, keyed by the SHA-1 of the level file's bytes (the same
level under any name or folder matches; any edit makes it a different level, so a badge can never outlive a change).

  python -I make_verified.py [--levels E:\\mvr_tmp\\parity\\levels] [--work E:\\mvr_tmp\\parity]
                             [--out <repo>\\data\\ours\\parity\\verified_levels.json]

Format (version 1):
{
  "version": 1,
  "generated": "2026-12-08",
  "reference": "Mario Multiverse Demo 2.1 (SFMB DEMO2 r101)",
  "checks": {"load": "...", "play": "...", "draw": "..."},
  "levels": {
    "<sha1 hex>": {"name": "Classic/1-1.sfmb_map", "load": "PASS", "play": "UNTESTED", "draw": "UNTESTED",
                   "reason": ""}
  }
}
Verdicts: PASS, FAIL, NOT-COMPARABLE, UNTESTED. The game shows "Verified" only when load, play and draw are all PASS.
Play / draw stay UNTESTED until phases 2 and 3 fill them (they keep entries from an existing --out file).
"""
import argparse
import csv
import datetime
import hashlib
import json
import os


def main():
    here = os.path.dirname(os.path.abspath(__file__))
    repo = os.path.abspath(os.path.join(here, "..", "..", ".."))
    ap = argparse.ArgumentParser()
    ap.add_argument("--levels", default=r"E:\mvr_tmp\parity\levels")
    ap.add_argument("--work", default=r"E:\mvr_tmp\parity")
    ap.add_argument("--out", default=os.path.join(repo, "data", "ours", "parity", "verified_levels.json"))
    ap.add_argument("--draw", default=os.path.join(repo, "docs", "accuracy", "work", "parity", "draw_results.csv"),
                    help="draw_compare.py results (level,result,categories); made on claude/b6-tiles")
    a = ap.parse_args()

    old = {}
    if os.path.exists(a.out):
        with open(a.out, encoding="utf-8") as f:
            old = json.load(f).get("levels", {})

    with open(os.path.join(a.work, "load_results.csv"), encoding="utf-8") as f:
        rows = {r["level"]: r for r in csv.DictReader(f)}
    draw = {}  # phase 3: docs/accuracy/work/parity/draw_results.csv (draw_compare.py), ids without ".sfmb_map"
    dpath = a.draw
    if os.path.exists(dpath):
        with open(dpath, encoding="utf-8") as f:
            draw = {r["level"] + ".sfmb_map": r["result"] for r in csv.DictReader(f)}

    levels = {}
    for d, _, fs in os.walk(a.levels):
        for name in sorted(fs):
            if not (name.endswith(".sfmb_map") or name.endswith(".sfmb_stagepack")):
                continue
            path = os.path.join(d, name)
            rel = os.path.relpath(path, a.levels).replace("\\", "/")
            lid = rel.replace("/", "__")
            r = rows.get(lid)
            if not r:
                continue
            with open(path, "rb") as f:
                sha = hashlib.sha1(f.read()).hexdigest()
            prev = old.get(sha, {})
            levels[sha] = {
                "name": rel.split("/", 1)[1] if "/" in rel else rel,
                "load": r["status"],
                "play": prev.get("play", "UNTESTED"),
                "draw": draw.get(lid, "NOT-COMPARABLE" if r["status"] != "PASS" else prev.get("draw", "UNTESTED")),
                "reason": r["reason"],
            }
    out = {
        "version": 1,
        "generated": datetime.date.today().isoformat(),
        "reference": "Mario Multiverse Demo 2.1 (SFMB DEMO2 r101)",
        "checks": {
            "load": "every tile, object (group, type, x, y), item, property and stage field as Demo 2.1 parsed it "
                    "(tools/accuracy/parity/orig_dump.py) equals Revival's loader (mvr_parity_dump)",
            "play": "phase 2 (not run yet)",
            "draw": "first play frame: every queued sprite of Demo 2.1 (orig_draw.py, draw-queue flush) vs every SDL draw "
                    "of Revival (mvr_draw_dump): same picture pixels (hash), same world rect (1 px), flip and overlap "
                    "order (draw_compare.py)",
        },
        "levels": dict(sorted(levels.items(), key=lambda kv: kv[1]["name"].lower())),
    }
    os.makedirs(os.path.dirname(a.out), exist_ok=True)
    with open(a.out, "w", encoding="utf-8", newline="\n") as f:
        json.dump(out, f, indent=1, ensure_ascii=False)
        f.write("\n")
    n = sum(1 for v in levels.values() if v["load"] == "PASS")
    nd = sum(1 for v in levels.values() if v["draw"] == "PASS")
    print(f"{a.out}: {len(levels)} levels, load PASS {n}, draw PASS {nd}")


if __name__ == "__main__":
    main()
