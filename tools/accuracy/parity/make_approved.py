r"""Writes data/ours/parity/approved_levels.json: the stage chart's Approved rows, each keyed by the SHA-1 of its level file
(same key as verified_levels.json, so renames and copies match; an edited level is a different level).

  python -I make_approved.py [--chart E:\mvr_tmp\parity\stage_chart.csv] [--levels E:\mvr_tmp\parity\levels] [--out ...]

The chart `id` is the level's path under --levels with "/" written "__" (e.g. discord__Title [123].sfmb_map).
Format: {"version":1,"levels":{"<sha1>":{"id":"...","name":"..."}}}. Run on every build to refresh it.
"""
import argparse, csv, datetime, hashlib, json, os


def main():
    repo = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".."))
    ap = argparse.ArgumentParser()
    ap.add_argument("--chart", default=r"E:\mvr_tmp\parity\stage_chart.csv")
    ap.add_argument("--levels", default=r"E:\mvr_tmp\parity\levels")
    ap.add_argument("--out", default=os.path.join(repo, "data", "ours", "parity", "approved_levels.json"))
    a = ap.parse_args()
    with open(a.chart, encoding="utf-8-sig") as f:
        approved = {r["id"]: r["name"] for r in csv.DictReader(f) if r["status"] == "Approved"}
    byid = {}
    for d, _, fs in os.walk(a.levels):
        for n in fs:
            p = os.path.join(d, n)
            lid = os.path.relpath(p, a.levels).replace("\\", "/").replace("/", "__")
            byid[lid] = p
    levels, missing = {}, []
    for lid, name in approved.items():
        p = byid.get(lid) or byid.get(lid + ".sfmb_map")
        if not p:
            missing.append(lid)
            continue
        with open(p, "rb") as f:
            levels[hashlib.sha1(f.read()).hexdigest()] = {"id": lid, "name": name}
    out = {"version": 1, "generated": datetime.date.today().isoformat(),
           "note": "Stage chart status Approved (draw PASS vs Demo 2.1 = Close = finish line)",
           "levels": dict(sorted(levels.items(), key=lambda kv: kv[1]["name"].lower()))}
    os.makedirs(os.path.dirname(a.out), exist_ok=True)
    with open(a.out, "w", encoding="utf-8", newline="\n") as f:
        json.dump(out, f, indent=1, ensure_ascii=False)
        f.write("\n")
    print(f"{a.out}: {len(levels)} of {len(approved)} Approved ids, no level file for {len(missing)}")
    for m in missing[:10]:
        print("  missing:", m)


if __name__ == "__main__":
    main()
