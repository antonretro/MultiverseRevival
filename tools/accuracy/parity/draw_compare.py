"""Phase 3 draw check: compares the first play frame's draw lists of the original (orig_draw.py) and Revival
(mvr_draw_dump.exe), level by level.

Both sides are reduced to: picture hash (FNV-1a 64 over the source rect, RGBA, transparent or magenta pixels zeroed),
world dest rect, flip, draw order. The original subtracts the scaled anchor from the position, mirroring only
the horizontal anchor. Revival's is the screen rect plus the whole-pixel camera. Only what touches the original's camera
view counts (the original culls tiles to the view, Revival may draw more off screen); backdrop layers and objects (priority <= 14: drawn in a parallax space, [C] docs/layer_order.md)
and the HUD (priority >= 100, not drawn by mvr_draw_dump) are left out of the position check.

Categories (per draw):
  art       a draw at the same place (rects overlap >= 50%) with a different picture
  anim      the same, but another frame of the same sheet at the same size (an animation phase; tiles count as art)
  position  the same picture within 24 px but off by more than 1 px
  missing   the original draws it, Revival draws nothing like it there
  extra     Revival draws it, the original does not
  order     two overlapping matched draws in the opposite order
  flip      matched, mirrored differently
  camera    the camera's top-left differs by more than 0.5 px
Usage: python -I draw_compare.py --orig E:\\mvr_tmp\\parity\\draw2\\orig --ours E:\\mvr_tmp\\parity\\draw\\ours
                                 --out-dir E:\\mvr_c\\b6-parity\\docs\\accuracy\\work\\parity [--details <dir>]
"""
import argparse
import base64
import collections
import json
import os
import re
import zlib

from PIL import Image

_PNG = {}
_HASH = {}
POS_TOL = 1.0
NEAR = 24.0
BACKDROP = 14  # priority 2 BgLayer, 14 BgObject / BgUnderWater: compared by picture only (present or not)


_LEVEL_TEX = {}


def level_textures(level):
    """The level's own pictures ("Texture": ID, Width, Height, Data = base64(zlib(RGBA))), by ID. The original names
    them CT_LO_<n>_<ID> in memory (no file) [I: runtime]."""
    if level in _LEVEL_TEX:
        return _LEVEL_TEX[level]
    out = {}
    try:
        with open(level, "rb") as f:
            blob = f.read()
        magic = b"Neoarc's bJson v0.1|"
        if blob.startswith(magic):
            import msgpack
            doc = msgpack.unpackb(blob[len(magic):], raw=False, strict_map_key=False)
        else:
            doc = json.loads(blob[blob.index(b"{"):].decode("utf-8", "replace"))
        stack = [doc]
        while stack:
            x = stack.pop()
            if isinstance(x, dict):
                for t in x.get("Texture") or []:
                    if isinstance(t, dict) and t.get("ID") and t.get("Data"):
                        try:
                            raw = zlib.decompress(base64.b64decode(t["Data"]))
                            w, h = int(t["Width"]), int(t["Height"])
                            if w > 0 and h > 0 and len(raw) >= w * h * 4:
                                # SFMB stores embedded RGBA rows bottom first. Hash the displayed
                                # rows just like a PNG, before applying the placed object's flips.
                                stride = w * 4
                                pixels = b"".join(raw[y:y + stride] for y in range((h - 1) * stride, -1, -stride))
                                out.setdefault(t["ID"], ((w, h), pixels))
                        except Exception:  # noqa: BLE001
                            pass
                stack.extend(v for v in x.values() if isinstance(v, (dict, list)))
            elif isinstance(x, list):
                stack.extend(v for v in x if isinstance(v, (dict, list)))
    except Exception:  # noqa: BLE001
        pass
    _LEVEL_TEX[level] = out
    return out


def fnv_rect(png, rect, level=None):
    m = re.match(r"CT_LO_\d+_(.+)$", os.path.basename(png or ""))
    key = (png, tuple(rect), level if m else None)
    if key in _HASH:
        return _HASH[key]
    if m and level:
        png = f"{level}#{m.group(1)}"
        if png not in _PNG:
            _PNG[png] = level_textures(level).get(m.group(1))
    if png not in _PNG:
        try:
            im = Image.open(png).convert("RGBA")
            _PNG[png] = (im.size, im.tobytes())
        except Exception:  # noqa: BLE001
            _PNG[png] = None
    v = None
    if _PNG[png]:
        (w, h), data = _PNG[png]
        x, y, rw, rh = rect
        hv = 1469598103934665603
        mask = (1 << 64) - 1
        for j in range(rh):
            sy = y + j
            for i in range(rw):
                sx = x + i
                px = (0, 0, 0, 0)
                if 0 <= sx < w and 0 <= sy < h:
                    o = (sy * w + sx) * 4
                    q = data[o:o + 4]
                    if not (q[3] == 0 or (q[0] == 255 and q[1] == 0 and q[2] == 255)):
                        px = q
                for b in px:
                    hv = ((hv ^ b) * 1099511628211) & mask
        v = f"{hv:016x}"
    _HASH[key] = v
    return v


def orig_items(d):
    out = []
    draws = sorted(enumerate(d.get("draws") or []), key=lambda t: (t[1]["pri"], t[0]))  # the flush's stable sort [C]
    cx, cy = (d.get("cam") or [0, 0])[:2]
    for order, (_, r) in enumerate(draws):
        if r["pri"] >= 100 or (r["color"] >> 24) == 0 or not r.get("src"):
            continue
        sp = d["sprites"].get(r["sprite"], {})
        l, t, w, h = r["src"]
        ax, ay = r["anchor"]
        sx, sy = r["scale"]
        fx = r["flip"] & 1
        # queued positions are screen pixels (world - camera top-left): seen in every stage whose camera starts
        # below / right of 0, e.g. a camera y of 256 queues Mario at y 208 [I: runtime]. World = screen + camera.
        x0 = r["x"] - ((w - ax) if fx else ax) * sx + cx
        # Demo 2.1 FUN_00643c60 translates by (halfHeight - anchorY) * scaleY
        # before the vertical flip. The falling lava ball stays above its feet.
        y0 = r["y"] - ay * sy + cy
        png = sp.get("png")
        out.append({"order": order, "pri": r["pri"], "hash": fnv_rect(png, (l, t, w, h), d.get("map")) if png else None,
                    "rect": (x0, y0, w * sx, h * sy), "flip": r["flip"], "what": f"{sp.get('name')}#{r['frame']}",
                    "png": os.path.basename(png or ""), "name": sp.get("name") or "",
                    "size": (w, h)})
    return out


def ours_items(d):
    out = []
    for r in d.get("draws") or []:
        f = r.get("file") or ""
        out.append({"order": r["i"], "hash": r.get("hash"), "rect": tuple(r["dst"]), "flip": r.get("flip", 0),
                    "what": f"{os.path.basename(f)}@{r['src'][0]},{r['src'][1]}", "png": os.path.basename(f), "size": (r["src"][2], r["src"][3])})
    return out


def overlap(a, b):
    ax0, ay0, aw, ah = a
    bx0, by0, bw, bh = b
    iw = min(ax0 + aw, bx0 + bw) - max(ax0, bx0)
    ih = min(ay0 + ah, by0 + bh) - max(ay0, by0)
    if iw <= 0 or ih <= 0:
        return 0.0
    return iw * ih / max(1e-6, min(aw * ah, bw * bh))


def in_view(rect, cam):
    x0, y0, x1, y1 = cam
    return rect[0] < x1 and rect[0] + rect[2] > x0 and rect[1] < y1 and rect[1] + rect[3] > y0


def compare(o, r):
    diffs = []
    cam = o.get("cam") or [0, 0, 416, 240]
    rc = r.get("cam") or [0, 0]
    # The dump records only the Revival origin. Both runs use the same view size.
    revival_view = (rc[0], rc[1], rc[0] + (cam[2] - cam[0]), rc[1] + (cam[3] - cam[1]))
    if abs(cam[0] - rc[0]) > 0.5 or abs(cam[1] - rc[1]) > 0.5:
        diffs.append({"cat": "camera", "what": f"orig {cam[0]:.1f},{cam[1]:.1f} ours {rc[0]:.1f},{rc[1]:.1f}"})
    original = orig_items(o)
    O = [x for x in original if x["pri"] > BACKDROP and in_view(x["rect"], cam)]
    layers_o = collections.Counter(x["hash"] for x in original if x["pri"] <= BACKDROP)
    R_all = ours_items(r)
    # Revival's backdrop layers: pictures whose hash is one of the original's layer pictures
    R = [x for x in R_all if x["hash"] not in layers_o and in_view(x["rect"], cam)]
    layers_r = collections.Counter(x["hash"] for x in R_all if x["hash"] in layers_o)
    # presence: the full-width layers (priority 2) only; the original queues every BgObject of the stage, Revival
    # only the visible ones, so a backdrop object off screen is not "missing"
    for hsh in {x["hash"] for x in original if x["pri"] <= 2}:
        if layers_r.get(hsh, 0) == 0:
            diffs.append({"cat": "missing", "what": "backdrop layer", "hash": hsh})
    used = [False] * len(R)
    pairs = []

    def take(pred):
        for oi, a in enumerate(O):
            if a.get("_m"):
                continue
            best, bd = None, None
            for ri, b in enumerate(R):
                if used[ri]:
                    continue
                ok, dist = pred(a, b)
                if ok and (bd is None or dist < bd):
                    best, bd = ri, dist
            if best is not None:
                used[best] = True
                a["_m"] = True
                pairs.append((a, R[best], pred.__name__))

    def exact(a, b):
        d = max(abs(a["rect"][0] - b["rect"][0]), abs(a["rect"][1] - b["rect"][1]))
        return a["hash"] is not None and a["hash"] == b["hash"] and d <= POS_TOL, d

    def near(a, b):
        d = max(abs(a["rect"][0] - b["rect"][0]), abs(a["rect"][1] - b["rect"][1]))
        return a["hash"] is not None and a["hash"] == b["hash"] and d <= NEAR, d

    def same_place(a, b):
        ov = overlap(a["rect"], b["rect"])
        return ov >= 0.5 and abs(a["rect"][2] * a["rect"][3] - b["rect"][2] * b["rect"][3]) <= 0.5 * a["rect"][2] * a["rect"][3] + 1, -ov

    take(exact)
    take(near)
    take(same_place)
    for a, b, how in pairs:
        if how == "near":
            diffs.append({"cat": "position", "what": a["what"], "png": a["png"],
                          "d": [round(b["rect"][0] - a["rect"][0], 2), round(b["rect"][1] - a["rect"][1], 2)],
                          "at": [round(a["rect"][0]), round(a["rect"][1])]})
        elif how == "same_place" and (a["hash"] is not None or b["hash"] is not None):
            anim = (a["png"].lower() == b["png"].lower() and tuple(a["size"]) == tuple(b["size"])
                    and not a["name"].startswith("Tile"))
            diffs.append({"cat": "anim" if anim else "art", "what": a["what"], "png": a["png"], "ours": b["what"],
                          "at": [round(a["rect"][0]), round(a["rect"][1])]})
        if (a["flip"] & 3) != (b["flip"] & 3) and how != "same_place":
            diffs.append({"cat": "flip", "what": a["what"], "at": [round(a["rect"][0]), round(a["rect"][1])]})
    for a in O:
        if not a.get("_m"):
            missing = {"cat": "missing", "what": a["what"], "png": a["png"], "pri": a["pri"],
                       "at": [round(a["rect"][0]), round(a["rect"][1])]}
            # Keep the failure. A wholly offscreen reference needs another capture
            # with aligned cameras before we can diagnose an absent sprite.
            if not in_view(a["rect"], revival_view):
                missing["outside_revival_view"] = True
            diffs.append(missing)
    for ri, b in enumerate(R):
        if not used[ri]:
            diffs.append({"cat": "extra", "what": b["what"], "png": b["png"],
                          "at": [round(b["rect"][0]), round(b["rect"][1])]})
    # order: overlapping matched pairs drawn the other way round
    inv = 0
    pl = sorted(pairs, key=lambda p: p[0]["order"])
    for i in range(len(pl)):
        for j in range(i + 1, len(pl)):
            a1, b1, _ = pl[i]
            a2, b2, _ = pl[j]
            if a1["pri"] == a2["pri"] or overlap(a1["rect"], a2["rect"]) <= 0:
                continue
            if b1["order"] > b2["order"]:
                inv += 1
                if inv <= 20:
                    diffs.append({"cat": "order", "what": f"{a1['what']} (pri {a1['pri']}) under {a2['what']} (pri {a2['pri']})",
                                  "at": [round(a2["rect"][0]), round(a2["rect"][1])]})
    return diffs


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--orig", default=r"E:\mvr_tmp\parity\draw2\orig")  # patched character pick (see run_draw.py)
    ap.add_argument("--ours", default=r"E:\mvr_tmp\parity\draw\ours")
    ap.add_argument("--out-dir", default=os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "..",
                                                       "docs", "accuracy", "work", "parity"))
    ap.add_argument("--details", default=r"E:\mvr_tmp\parity\draw\diff")
    a = ap.parse_args()
    os.makedirs(a.details, exist_ok=True)
    rows = []
    cat_levels = collections.Counter()
    cat_draws = collections.Counter()
    what_levels = collections.defaultdict(set)
    for fn in sorted(os.listdir(a.orig)):
        if not fn.endswith(".json"):
            continue
        lid = fn[:-5]
        o = json.load(open(os.path.join(a.orig, fn), encoding="utf-8"))
        rp = os.path.join(a.ours, fn)
        if o.get("error"):
            rows.append({"level": lid, "result": "NOT-COMPARABLE", "reason": "original: " + o["error"]})
            continue
        if not os.path.exists(rp):
            rows.append({"level": lid, "result": "NOT-COMPARABLE", "reason": "no Revival draw dump"})
            continue
        r = json.load(open(rp, encoding="utf-8"))
        if r.get("error"):
            rows.append({"level": lid, "result": "FAIL", "reason": "Revival: " + r["error"], "cats": {"load": 1}})
            cat_levels["load"] += 1
            continue
        diffs = compare(o, r)
        cats = collections.Counter(d["cat"] for d in diffs)
        for c, n in cats.items():
            cat_levels[c] += 1
            cat_draws[c] += n
        for d in diffs:
            what_levels[f"{d['cat']}: {d.get('png') or d.get('what')}"].add(lid)
        rows.append({"level": lid, "result": "PASS" if not diffs else "FAIL", "cats": dict(cats)})
        with open(os.path.join(a.details, fn), "w", encoding="utf-8") as f:
            json.dump(diffs, f, indent=0)
    comparable = [x for x in rows if x["result"] != "NOT-COMPARABLE"]
    npass = sum(1 for x in comparable if x["result"] == "PASS")
    summary = {
        "draw_pass": npass, "comparable": len(comparable), "levels": len(rows),
        "not_comparable": len(rows) - len(comparable),
        "categories_by_levels": [{"cat": c, "levels": n, "draws": cat_draws[c]} for c, n in cat_levels.most_common()],
        "top_causes": [{"cause": k, "levels": len(v)} for k, v in
                       sorted(what_levels.items(), key=lambda kv: -len(kv[1]))[:60]],
    }
    os.makedirs(a.out_dir, exist_ok=True)
    with open(os.path.join(a.out_dir, "draw_summary.json"), "w", encoding="utf-8") as f:
        json.dump(summary, f, indent=1)
    with open(os.path.join(a.out_dir, "draw_results.csv"), "w", encoding="utf-8") as f:
        f.write("level,result,categories\n")
        for x in rows:
            f.write(f"{x['level']},{x['result']},\"{json.dumps(x.get('cats') or x.get('reason'))}\"\n")
    print(f"draw: {npass} / {len(comparable)} comparable pass ({len(rows) - len(comparable)} not comparable)")
    for c in summary["categories_by_levels"]:
        print(f"  {c['cat']:9s} {c['levels']:5d} levels {c['draws']:7d} draws")
    for c in summary["top_causes"][:25]:
        print(f"  {c['levels']:5d}  {c['cause']}")


if __name__ == "__main__":
    main()
