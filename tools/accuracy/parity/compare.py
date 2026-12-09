r"""Phase 1 load check: field-by-field diff of the original Demo 2.1's parsed stage (orig_dump.py) against Revival's
loader (mvr_parity_dump.exe). Pass/fail comes only from these numbers.

  python -I compare.py [--levels E:\\mvr_tmp\\parity\\levels] [--work E:\\mvr_tmp\\parity]

Writes (in --work): load_results.csv (one row per level), load_details.csv (every mismatch), load_defaults.csv (every
property the original filled from its class default because the file has no key: Revival's code default for it is NOT
checked here), load_summary.json, load_summary.md, count.txt ("N / total pass (load)").

A level FAILS when any of these differ (each a category in load_details.csv):
  geometry         stage W / H in tiles
  tile_id          any tile cell (uint16 id after the original's version migration)
  missing_object   an object the original created that Revival's loader does not have (same group, type, x, y)
  extra_object     an object Revival has that the original did not create (type known to Demo 2.1)
  coordinate       paired object (same group + type, unmatched on both sides) at a different x / y
  duplicate_item   two Item entries for one block index (the original keeps the first, std::map insert)
  property_value   a property the file sets, as the original read it (after its int / float / bool coercion) vs the
                   value Revival keeps
  stage_property   the same for stage keys the file sets, plus Revival's modelled stage fields (Title, Creator,
                   GameTheme, Theme, BackgroundColor, AbilityFlag) vs the original's value
  stage_default    a modelled stage field the file does NOT set: the original's class default vs Revival's value
                   (BackgroundColor: the original's 0x01010101 and Revival's -1 both mean "theme colour" [I], equal;
                   GameTheme: the original's "" and the file's "SMB" both mean the default style [I], equal;
                   a key-less sub-stage's AbilityFlag is skipped: play reads only the root stage's, FUN_00545c50 [C])
The original's custom GameTheme result depends on its theme cache (it unpacks a level's theme into
Resources\GameThemes on first load, asynchronously): the reference is the WARM cache (every level opened once).
  substage_count   number of sub-stages
NOT-COMPARABLE:
  "needs 7.8"      Demo 2.1 refused the file (exit / timeout during Stage::LoadJsonMap, or Version > 2.4 [C]
                   _DAT_00c32708 = 2.4), or the file uses object types Demo 2.1 never creates (its factory returns
                   null: the type is created in no level of this run) [I]. The diff of the rest is still computed and
                   reported in the notes column.
  "stage pack"     .sfmb_stagepack containers (not a stage)
  other            dump errors (reason given)
Not failures, counted: ignored_keys (file keys outside the original's class property table: the original drops them),
defaults_unverified (properties the original filled from its default).
"""
import argparse
import base64
import collections
import csv
import json
import os
import struct

TOTALS = collections.Counter()  # how much was actually compared (proof the checks are not empty)
GROUPS = ("MapObject", "Item", "Enemy", "EventObject", "Vehicle", "Helmet")
STAGE_MODELLED = ("Title", "Creator", "GameTheme", "Theme", "BackgroundColor", "AbilityFlag")


def f32(v):
    return struct.unpack("<f", struct.pack("<f", float(v)))[0]


def norm_ours_coord(group, v):
    if v is None:
        return None
    return int(v) if group == "MapObject" and float(v).is_integer() else (f32(v) if group != "MapObject" else float(v))


def same_value(orig, ours):
    """orig: value the original holds (int/float/bool/str); ours: raw JSON value Revival keeps."""
    if isinstance(orig, bool):
        if isinstance(ours, bool):
            return orig == ours
        if isinstance(ours, (int, float)):
            return orig == (ours != 0)
        return False
    if isinstance(orig, int):
        if isinstance(ours, bool):
            return orig == int(ours)
        if isinstance(ours, (int, float)):
            return float(ours) == float(orig)
        return False
    if isinstance(orig, float):
        if isinstance(ours, (int, float)) and not isinstance(ours, bool):
            return f32(ours) == orig
        return False
    if isinstance(orig, str):
        return isinstance(ours, str) and ours == orig
    return False


def fmt(v):
    s = json.dumps(v, ensure_ascii=False)
    return s if len(s) <= 80 else s[:77] + "..."


class Diff:
    def __init__(self):
        self.rows = []      # (scope, category, group, type, field, orig, ours, count)
        self.defaults = []  # (scope, group, type, field, orig_default)
        self.ignored = collections.Counter()

    def add(self, scope, cat, group, typ, field, o, r, count=1):
        self.rows.append((scope, cat, group, typ, field, o, r, count))


def tiles_of(d):
    b = d.get("tiles_b64")
    if not b:
        return None
    raw = base64.b64decode(b)
    return struct.unpack(f"<{len(raw) // 2}H", raw)


def compare_props(diff, scope, group, typ, oprops, rprops):
    oprops = dict(oprops or {})
    defaults_only = set(oprops.pop("_defaults_only", []))
    for k, ov in oprops.items():
        if k.startswith("_"):
            continue
        if k in rprops:
            TOTALS["object_properties_compared"] += 1
            if not same_value(ov, rprops[k]):
                diff.add(scope, "property_value", group, typ, k, fmt(ov), fmt(rprops[k]))
        else:
            diff.defaults.append((scope, group, typ, k, fmt(ov), "instance" if k not in defaults_only else "descriptor"))
    for k in rprops:
        if k not in oprops and k != "Layer":
            diff.ignored[(group, typ, k)] += 1


def compare_stage(diff, scope, o, r, known_types):
    so, sr = o["stage"], r["stage"]
    for f in ("W", "H"):
        if so.get(f) != sr.get(f):
            diff.add(scope, "geometry", "Stage", "", f, so.get(f), sr.get(f))
    oprops = {k: v for k, v in (so.get("props") or {}).items() if not k.startswith("_")}
    rprops = sr.get("props") or {}
    modelled = sr.get("modelled") or {}
    for k, ov in oprops.items():
        if k in STAGE_MODELLED and k in modelled:
            # "no colour, use the theme's": the original's default 0x01010101 = Revival's -1 when the file has no key [I]
            if k == "BackgroundColor" and k not in rprops and ov == 0x01010101 and modelled[k] == -1:
                continue
            # a sub-stage's own AbilityFlag is never read in play: Game::HasAbility (FUN_00545c50) walks Stage+0x480 to the
            # root stage and tests ITS +0x300 [C]; Revival likewise plays a key-less sub-stage with the main stage's. Not
            # compared for sub-stages (the original holds 0 there, Revival -1 = "none, use the main stage's").
            if k == "AbilityFlag" and scope != "main" and k not in rprops:
                continue
            # the default style: the original holds "" where the file says "SMB" (its only shipped GameThemes folder) [I]
            if k == "GameTheme" and ov == "" and modelled[k] == "SMB":
                continue
            if not same_value(ov, modelled[k]):
                cat = "stage_property" if k in rprops else "stage_default"
                diff.add(scope, cat, "Stage", "", k + " (modelled)", fmt(ov), fmt(modelled[k]))
        elif k in rprops:
            if not same_value(ov, rprops[k]):
                diff.add(scope, "stage_property", "Stage", "", k, fmt(ov), fmt(rprops[k]))
        elif k not in ("MaxPage", "MaxVerticalPage"):
            diff.defaults.append((scope, "Stage", "", k, fmt(ov), "instance"))
    for k in rprops:
        if k not in oprops and k not in ("Version",):
            diff.ignored[("Stage", "", k)] += 1

    # tiles
    to, tr = tiles_of(o), tiles_of(r)
    if to is None or tr is None:
        diff.add(scope, "tile_id", "Tiles", "", "tiles", "missing" if to is None else len(to),
                 "missing" if tr is None else len(tr))
    elif len(to) != len(tr):
        diff.add(scope, "geometry", "Tiles", "", "tile count", len(to), len(tr))
    else:
        W = so.get("W") or 1
        pairs = collections.Counter()
        first = {}
        TOTALS["tiles_compared"] += len(to)
        TOTALS["tiles_nonempty_compared"] += sum(1 for a in to if a)
        for i, (a, b) in enumerate(zip(to, tr)):
            if a != b:
                pairs[(a, b)] += 1
                first.setdefault((a, b), (i % W, i // W))
        for (a, b), n in pairs.most_common():
            x, y = first[(a, b)]
            diff.add(scope, "tile_id", "Tiles", "", f"tile id (first at {x},{y})", a, b, n)

    # objects
    unknown_used = collections.Counter()
    for g in GROUPS:
        ol, rl = o.get(g) or [], r.get(g) or []
        if g == "Item":
            omap = {e["index"]: e for e in ol}
            seen = {}
            for e in rl:
                idx = e.get("index")
                if idx is None or (isinstance(idx, (int, float)) and idx < 0):
                    continue
                idx = int(idx)
                if idx in seen:
                    diff.add(scope, "duplicate_item", g, e["type"], f"index {idx}", fmt(seen[idx]["type"]), fmt(e["type"]))
                    continue
                seen[idx] = e
            TOTALS["items_compared"] += len(omap)
            for idx, e in omap.items():
                if idx not in seen:
                    diff.add(scope, "missing_object", g, e["type"], f"index {idx}", "present", "absent")
                elif seen[idx]["type"] != e["type"]:
                    diff.add(scope, "property_value", g, e["type"], f"index {idx} type", e["type"], seen[idx]["type"])
            for idx, e in seen.items():
                if idx not in omap:
                    t = e["type"]
                    if t not in known_types.get(g, set()):
                        unknown_used[(g, t)] += 1
                    else:
                        diff.add(scope, "extra_object", g, t, f"index {idx}", "absent", "present")
            continue
        okey = collections.defaultdict(list)
        for e in ol:
            okey[(e["type"], e["x"] if g == "MapObject" else f32(e["x"]), e["y"] if g == "MapObject" else f32(e["y"]))].append(e)
        unmatched_r = []
        for e in rl:
            k = (e["type"], norm_ours_coord(g, e["x"]), norm_ours_coord(g, e["y"]))
            if okey.get(k):
                oe = okey[k].pop(0)
                TOTALS["objects_matched"] += 1
                compare_props(diff, scope, g, e["type"], oe.get("props"), e.get("props") or {})
            else:
                unmatched_r.append(e)
        unmatched_o = [e for lst in okey.values() for e in lst]
        # pair leftovers of the same type in order -> coordinate differences
        by_type_o = collections.defaultdict(list)
        for e in unmatched_o:
            by_type_o[e["type"]].append(e)
        for e in unmatched_r:
            t = e["type"]
            if by_type_o.get(t):
                oe = by_type_o[t].pop(0)
                diff.add(scope, "coordinate", g, t, "x,y", f"{oe['x']},{oe['y']}", f"{e['x']},{e['y']}")
                compare_props(diff, scope, g, t, oe.get("props"), e.get("props") or {})
            elif t not in known_types.get(g, set()):
                unknown_used[(g, t)] += 1
            else:
                diff.add(scope, "extra_object", g, t, "x,y", "absent", f"{e['x']},{e['y']}")
        for t, lst in by_type_o.items():
            for oe in lst:
                diff.add(scope, "missing_object", g, t, "x,y", f"{oe['x']},{oe['y']}", "absent")
    return unknown_used


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--levels", default=r"E:\mvr_tmp\parity\levels")
    ap.add_argument("--work", default=r"E:\mvr_tmp\parity")
    a = ap.parse_args()
    od, rd = os.path.join(a.work, "orig"), os.path.join(a.work, "ours")

    ids = []
    for d, _, fs in os.walk(a.levels):
        for f in sorted(fs):
            if f.endswith(".sfmb_map") or f.endswith(".sfmb_stagepack"):
                ids.append(os.path.relpath(os.path.join(d, f), a.levels).replace("\\", "/").replace("/", "__"))
    ids.sort()

    def load(p):
        try:
            with open(p, encoding="utf-8") as f:
                return json.load(f)
        except Exception:  # noqa: BLE001
            return None

    dumps = {i: (load(os.path.join(od, i + ".json")), load(os.path.join(rd, i + ".json"))) for i in ids}

    # types the original creates somewhere in this run (per group) = known to Demo 2.1's factories [I]
    known = collections.defaultdict(set)

    def collect(d):
        for g in GROUPS:
            for e in d.get(g) or []:
                known[g].add(e["type"])
        for s in d.get("substages") or []:
            collect(s)

    for o, _ in dumps.values():
        if o and not o.get("error"):
            collect(o)

    results, details, defaults = [], [], []
    cat_counts, cat_levels, cat_examples = collections.Counter(), collections.Counter(), {}
    ignored_total = collections.Counter()
    for lid in ids:
        o, r = dumps[lid]
        source = "builtin" if lid.startswith("builtin") else "discord"
        row = {"level": lid, "source": source, "status": "", "reason": "", "tile_diffs": 0, "missing_objects": 0,
               "extra_objects": 0, "coordinate_diffs": 0, "property_diffs": 0, "stage_diffs": 0,
               "other_diffs": 0, "defaults_unverified": 0, "ignored_keys": 0, "notes": ""}
        if lid.endswith(".sfmb_stagepack"):
            row.update(status="NOT-COMPARABLE", reason="stage pack (container, not a stage)")
            results.append(row)
            continue
        if o is None or r is None:
            row.update(status="NOT-COMPARABLE", reason="no original dump" if o is None else "no Revival dump")
            results.append(row)
            continue
        if o.get("error"):
            err = o["error"]
            reason = "needs 7.8 (Demo 2.1 refused: " + err + ")" if ("refused" in err or "exited" in err
                                                                     or "timeout inside" in err) else "original dump error: " + err
            row.update(status="NOT-COMPARABLE", reason=reason)
            results.append(row)
            continue
        if r.get("error"):
            row.update(status="FAIL", reason="Revival failed to load: " + r["error"], other_diffs=1)
            details.append((lid, "main", "load_error", "", "", "", "loads", r["error"], 1))
            cat_counts["load_error"] += 1
            cat_levels["load_error"] += 1
            results.append(row)
            continue
        diff = Diff()
        unknown = compare_stage(diff, "main", o, r, known)
        osubs, rsubs = o.get("substages") or [], r.get("substages") or []
        if len(osubs) != len(rsubs):
            diff.add("main", "substage_count", "Stage", "", "SubStage", len(osubs), len(rsubs))
        for i, (os_, rs_) in enumerate(zip(osubs, rsubs)):
            if rs_.get("error"):
                diff.add(f"sub{i + 1}", "load_error", "Stage", "", "SubStage", "loads", rs_["error"])
                continue
            unknown.update(compare_stage(diff, f"sub{i + 1}", os_, rs_, known))
        for (scope, cat, g, t, field, ov, rv, n) in diff.rows:
            details.append((lid, scope, cat, g, t, field, ov, rv, n))
        for dft in diff.defaults:
            defaults.append((lid,) + dft)
        ignored_total.update(diff.ignored)
        cats = collections.Counter()
        for (_, cat, *_rest) in diff.rows:
            cats[cat] += 1
        for cat, n in cats.items():
            cat_counts[cat] += n
            cat_levels[cat] += 1
            cat_examples.setdefault(cat, [])
            if len(cat_examples[cat]) < 6:
                ex = next(rw for rw in diff.rows if rw[1] == cat)
                cat_examples[cat].append({"level": lid, "scope": ex[0], "group": ex[2], "type": ex[3], "field": ex[4],
                                          "original": ex[5], "ours": ex[6], "count": ex[7]})
        row["tile_diffs"] = sum(rw[7] for rw in diff.rows if rw[1] == "tile_id")
        row["missing_objects"] = cats["missing_object"]
        row["extra_objects"] = cats["extra_object"]
        row["coordinate_diffs"] = cats["coordinate"]
        row["property_diffs"] = cats["property_value"]
        row["stage_diffs"] = cats["stage_property"] + cats["stage_default"] + cats["geometry"]
        row["other_diffs"] = cats["duplicate_item"] + cats["substage_count"] + cats["load_error"]
        row["defaults_unverified"] = len(diff.defaults)
        row["ignored_keys"] = sum(diff.ignored.values())
        failed = bool(diff.rows)
        if unknown:
            row["status"] = "NOT-COMPARABLE"
            row["reason"] = "needs 7.8 (object types Demo 2.1 never creates: " + ", ".join(
                f"{g} {t} x{n}" for (g, t), n in sorted(unknown.items())) + ")"
            row["notes"] = ("rest of the level: FAIL " + ", ".join(f"{c}={n}" for c, n in cats.items())) if failed \
                else "rest of the level: identical"
        else:
            row["status"] = "FAIL" if failed else "PASS"
            row["reason"] = ", ".join(f"{c}={n}" for c, n in sorted(cats.items())) if failed else ""
        results.append(row)

    os.makedirs(a.work, exist_ok=True)
    with open(os.path.join(a.work, "load_results.csv"), "w", newline="", encoding="utf-8") as f:
        w = csv.DictWriter(f, fieldnames=list(results[0].keys()))
        w.writeheader()
        w.writerows(results)
    with open(os.path.join(a.work, "load_details.csv"), "w", newline="", encoding="utf-8") as f:
        w = csv.writer(f)
        w.writerow(["level", "scope", "category", "group", "type", "field", "original", "ours", "count"])
        w.writerows(details)
    with open(os.path.join(a.work, "load_defaults.csv"), "w", newline="", encoding="utf-8") as f:
        w = csv.writer(f)
        w.writerow(["level", "scope", "group", "type", "property", "original_default", "source"])
        w.writerows(defaults)

    st = collections.Counter(rw["status"] for rw in results)
    comparable = st["PASS"] + st["FAIL"]
    nc_reasons = collections.Counter()
    for rw in results:
        if rw["status"] == "NOT-COMPARABLE":
            rs = rw["reason"]
            nc_reasons["needs 7.8" if rs.startswith("needs 7.8") else rs.split(" (")[0]] += 1
    # default census: distinct (group, type, property, default)
    dcensus = collections.Counter((g, t, p, v) for (_, _, g, t, p, v, _) in defaults)
    # detail aggregation by (category, group, type, field-ish)
    agg = collections.Counter()
    for (lid, scope, cat, g, t, field, ov, rv, n) in details:
        key_field = field.split(" (first")[0] if cat == "tile_id" else (field if cat in ("property_value", "stage_property", "geometry") else "")
        if cat == "tile_id":
            key_field = f"{ov}->{rv}"
        agg[(cat, g, t, key_field)] += n if cat == "tile_id" else 1
    summary = {
        "total_levels": len(results),
        "pass": st["PASS"], "fail": st["FAIL"], "not_comparable": st["NOT-COMPARABLE"],
        "comparable": comparable,
        "not_comparable_reasons": dict(nc_reasons),
        "categories": {c: {"mismatches": cat_counts[c], "levels": cat_levels[c], "examples": cat_examples.get(c, [])}
                       for c in sorted(cat_counts, key=lambda c: -cat_levels[c])},
        "top_mismatch_keys": [{"category": c, "group": g, "type": t, "field": f, "count": n}
                              for (c, g, t, f), n in agg.most_common(60)],
        "ignored_keys_top": [{"group": g, "type": t, "key": k, "objects": n} for (g, t, k), n in ignored_total.most_common(40)],
        "defaults_census_distinct": len(dcensus),
        "compared_totals": dict(TOTALS),
    }
    with open(os.path.join(a.work, "load_summary.json"), "w", encoding="utf-8") as f:
        json.dump(summary, f, indent=1, ensure_ascii=False)
    count_line = f"{st['PASS']} / {len(results)} pass (load)  [{comparable} comparable: {st['PASS']} pass, {st['FAIL']} fail; " \
                 f"{st['NOT-COMPARABLE']} not comparable]"
    with open(os.path.join(a.work, "count.txt"), "w", encoding="utf-8") as f:
        f.write(count_line + "\n")
    lines = ["# Phase 1 load check", "", count_line, "", "| category | levels | mismatches |", "|---|---|---|"]
    for c, v in summary["categories"].items():
        lines.append(f"| {c} | {v['levels']} | {v['mismatches']} |")
    lines += ["", "Not comparable: " + ", ".join(f"{k} = {v}" for k, v in nc_reasons.items()), "",
              "| level | status | reason |", "|---|---|---|"]
    for rw in results:
        lines.append(f"| {rw['level']} | {rw['status']} | {rw['reason'][:160]} |")
    with open(os.path.join(a.work, "load_summary.md"), "w", encoding="utf-8") as f:
        f.write("\n".join(lines) + "\n")
    print(count_line)


if __name__ == "__main__":
    main()
