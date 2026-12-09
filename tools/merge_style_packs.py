#!/usr/bin/env python3
"""Rows 89, 108, 109: fold the "<X> DEMO2" fan packs into the official styles they copy, file by file, the better copy winning.

The official copies (Data/v7.8, v7.25, Classic 2019) are NEVER changed. For each pack this writes only its pack.json:
    "mergedInto":  "<X>"          the official style it folds into (StyleCatalog: hidden from the picker, stages saved with the
                                  pack's name load as the official style)
    "preferFiles": ["Sound/Coin.wav", ...]   pack files the game reads INSTEAD of the official style's same-named file (or as the
                                  missing file): vfs redirects <official folder>/<path> to <pack>/<path> (engine/platform/Vfs.cpp)

Per file (a picture and its .sprite are one unit, a music track and its loop .json too, so frames always match their sheet):
  1. identical on both sides: nothing to decide.
  2. only one side has it: the pack's file is kept (a preferFiles entry) unless the game already falls back to an identical copy.
  3. both have it and they differ: the MORE COMPLETE one wins:
       pictures  fewer blank / out-of-sheet frames, then more frames, then more animations, then the bigger sheet
                 (.sprite files are compared by CONTENT: old text tables and JSON both become rect lists cropped from the sheet)
       audio     not clipped, then the higher bitrate, then the longer sound
     a tie goes to the newer official copy.
A pack whose art is fundamentally different (more than 20% of the shared pictures differ, or no shared picture at all while it has
its own) is NOT merged: it is listed for Anthony.

    python -I tools/merge_style_packs.py [--dry] [--report E:/mvr_tmp/style_merge_report.md] [--sheets E:/mvr_tmp/style_merge] X [Y ...]
    (X = the style id: SMB2, CandyArcade, ...; "all" = every <X> DEMO2 pack)
"""
import argparse
import hashlib
import json
import struct
import wave
from pathlib import Path

DATA = Path(r"C:\Users\Anthony\Downloads\Multiverse Revival\Data")
BASES = ["v7.8", "v7.25", "Classic 2019"]          # newest first: the newest official copy is the base
ROOTS = ["Demo 2.1", "v7.8", "v7.25", "Classic 2019"]  # shared Resources/<sub> fallbacks the game already reads
SUBS = ["Sprite", "Sound", "BGM", "Soundfont"]
SKIP_EXT = {".workinfo_", ".sfmb_map", ".txt", ".md", ".db", ".ini", ".bak", ".psd", ".ase", ".aseprite", ".zip"}
AUDIO = {".wav", ".ogg", ".mp3", ".flac"}
ALL = ("CandyArcade City MarioArcade MarioInKA NSMB NSMBR NSMBU NSMBWii SMA4 SMAS SMB2 SMB3 SMBLL SMBS SMEW SML2 SMO SMW SMWE "
       "WL2 WarioLand YoshiIsland").split()


def md5(p):
    return hashlib.md5(p.read_bytes()).hexdigest()


def listing(root):
    out = {}
    for sub in SUBS:
        d = root / sub
        if d.is_dir():
            for p in d.rglob("*"):
                # (O_* pictures are Revival's own generated object art, placed in every style by their own generator: not pack art)
                if p.is_file() and p.suffix.lower() not in SKIP_EXT and not p.name.lower().startswith(("themesettings", "o_")):
                    out[(sub + "/" + str(p.relative_to(d)).replace("\\", "/")).lower()] = p
    return out


def unit_key(rel):
    """A picture + its .sprite, a track + its loop .json: one decision."""
    stem, _, ext = rel.rpartition(".")
    return stem if ext in ("png", "sprite", "json") or "." + ext in AUDIO else rel


# ---- pictures -------------------------------------------------------------------------------------------------------------
def parse_sprite(path):
    """Frame rects (x0 y0 x1 y1) and animation count, from the JSON or the old text-table .sprite format."""
    try:
        t = path.read_text(encoding="utf-8-sig", errors="replace")
    except OSError:
        return [], 0
    if t.lstrip().startswith("{"):
        try:
            j = json.loads(t)
        except ValueError:
            return [], 0
        rects = []
        for f in j.get("Frames", []):
            try:
                rects.append([int(float(v)) for v in str(f.get("Rect", "")).split()][:4])
            except ValueError:
                rects.append([0, 0, 0, 0])
        anims = j.get("Animations") or []
        return rects, len(anims)
    rects = []
    for line in t.splitlines():
        v = line.split()
        if len(v) >= 6 and all(x.lstrip("-").isdigit() for x in v[:4]):
            rects.append([int(x) for x in v[:4]])
    return rects, 0


def picture_score(png, spr):
    from PIL import Image
    try:
        im = Image.open(png).convert("RGBA")
    except Exception:
        return (-10**9, 0, 0, 0), "unreadable picture"
    rects, anims = parse_sprite(spr) if spr else ([], 0)
    blank = 0
    for r in rects:
        if len(r) < 4 or r[2] <= r[0] or r[3] <= r[1] or r[2] > im.width + 1 or r[3] > im.height + 1:
            blank += 1
            continue
        if im.crop(tuple(r)).getbbox() is None:
            blank += 1
    if not rects and im.getbbox() is None:
        blank = 1
    return (-blank, len(rects), anims, im.width * im.height), f"{blank} blank of {len(rects)} frames, {anims} anims, {im.width}x{im.height}"


# ---- audio ----------------------------------------------------------------------------------------------------------------
def audio_score(p):
    ext = p.suffix.lower()
    try:
        if ext == ".wav":
            try:
                wave.open(str(p)).close()
            except Exception:  # a WAV the wave module cannot read (ADPCM, float ...): soundfile below
                ext = ".sf"
        if ext == ".wav":
            with wave.open(str(p)) as w:
                ch, sw, sr, n = w.getnchannels(), w.getsampwidth(), w.getframerate(), w.getnframes()
                raw = w.readframes(n)
            dur = n / sr if sr else 0
            rate = sr * sw * 8 * ch
            clipped = 0
            vals = []
            if sw == 2 and raw:
                vals = struct.unpack("<%dh" % (len(raw) // 2), raw[: len(raw) // 2 * 2])
                clipped = sum(1 for v in vals if v >= 32766 or v <= -32767) / max(1, len(vals))
                loud = 328  # 1% of full scale
            elif sw == 1 and raw:
                clipped = sum(1 for v in raw if v >= 254 or v <= 1) / len(raw)
                vals, loud = [v - 128 for v in raw], 2
            if vals:  # the audible span: padding silence at either end is not "longer"
                hit = [i for i, v in enumerate(vals) if abs(v) > loud]
                dur = (hit[-1] - hit[0] + 1) / ch / sr if hit else 0
            clip = clipped > 0.001
            # (lengths count in 0.05 s steps: a few samples more is not a better sound)
            return (0 if clip else 1, rate, round(dur * 20) / 20), f"{'CLIPPED ' if clip else ''}{rate // 1000} kbps, {dur:.2f} s audible"
        import soundfile
        info = soundfile.info(str(p))
        dur = info.duration
        rate = int(p.stat().st_size * 8 / dur) if dur else 0
        return (1, rate, round(dur, 2)), f"{rate // 1000} kbps, {dur:.2f} s"
    except Exception as e:  # unreadable: loses
        return (-1, 0, 0), f"unreadable ({type(e).__name__})"


# ---- one pack -------------------------------------------------------------------------------------------------------------
def fallback_has(rel, f):
    sub, _, name = rel.partition("/")
    for r in ROOTS:
        c = DATA / r / "Resources" / sub / name
        if c.is_file() and md5(c) == md5(f):
            return True
    return False


def decide(style, sheets_dir):
    pack = DATA / "Styles" / f"{style} DEMO2"
    base = next(((b, DATA / b / "Resources" / "GameThemes" / style) for b in BASES
                 if (DATA / b / "Resources" / "GameThemes" / style).is_dir()), None)
    res = {"style": style, "pack": str(pack), "base": base[0] if base else None, "prefer": [], "case3": [], "case2": 0,
           "identical": 0, "pictures_shared": 0, "pictures_differ": 0, "merge": False, "why": ""}
    if not base or not pack.is_dir():
        res["why"] = "no official base or no pack"
        return res
    P, O = listing(pack), listing(base[1])
    units = {}
    for rel in set(P) | set(O):
        units.setdefault(unit_key(rel), []).append(rel)
    diffs = []  # (unit, pack png, official png) for the contact sheet
    for u, rels in sorted(units.items()):
        rels = sorted(rels)
        same = [r for r in rels if r in P and r in O and md5(P[r]) == md5(O[r])]
        for r in rels:
            if r.endswith(".png") and r in P and r in O:
                res["pictures_shared"] += 1
                if r not in same:
                    res["pictures_differ"] += 1
        if all(r in same for r in rels if r in P):
            res["identical"] += len(same)
            continue
        if not any(r in O for r in rels):  # case 2: only the pack has this unit
            keep = [r for r in rels if r in P and not fallback_has(r, P[r])]
            res["case2"] += len(keep)
            res["prefer"] += [P[r].relative_to(pack).as_posix() for r in keep]
            continue
        # case 3: both have the unit and something differs
        png = next((r for r in rels if r.endswith(".png")), None)
        spr = next((r for r in rels if r.endswith(".sprite")), None)
        aud = next((r for r in rels if "." + r.rpartition(".")[2] in AUDIO), None)
        if png and png in P and png in O:
            ps, pw = picture_score(P[png], P.get(spr) or O.get(spr) if spr else None)
            os_, ow = picture_score(O[png], O.get(spr) or P.get(spr) if spr else None)
            if md5(P[png]) != md5(O[png]):
                diffs.append((u, P[png], O[png]))
        elif aud and aud in P and aud in O:
            ps, pw = audio_score(P[aud])
            os_, ow = audio_score(O[aud])
            if ps[0] < 0 or os_[0] < 0:  # one side cannot be measured here: no claim that the pack is better
                ps, os_ = (0, 0, 0), (0, 0, 0)
            if max(ps[2], os_[2]) and abs(ps[2] - os_[2]) < 0.1 * max(ps[2], os_[2]):  # within 10%: the same length
                ps, os_ = ps[:2] + (0,), os_[:2] + (0,)
            # A copy under 60% of the other's length is cut short: the longer one wins before bitrate counts.
            if ps[0] == os_[0] and min(ps[2], os_[2]) < 0.6 * max(ps[2], os_[2]):
                ps, os_ = (ps[0], 1 if ps[2] > os_[2] else 0) + ps[1:], (os_[0], 1 if os_[2] > ps[2] else 0) + os_[1:]
                (pw, ow) = (pw + " (other copy cut short)" if ps[1] else pw + " (cut short)",
                            ow + " (other copy cut short)" if os_[1] else ow + " (cut short)")
        elif spr and spr in P and spr in O and png and png in O:  # only the .sprite differs: both cropped from the official sheet
            ps, pw = picture_score(O[png], P[spr])
            os_, ow = picture_score(O[png], O[spr])
        else:  # anything else that differs (soundfont, loop .json alone ...): nothing to measure, the official copy wins
            ps, pw, os_, ow = (0,), "not measurable", (0,), "not measurable"
        pack_wins = ps > os_
        changed = [r for r in rels if r in P and r not in same]
        res["case3"].append({"unit": u, "files": changed, "winner": "pack (Demo 2.1)" if pack_wins else base[0],
                             "pack": pw, "official": ow,
                             "reason": ("pack is more complete" if pack_wins else
                                        "tie: newer official copy" if ps == os_ else "official is more complete")})
        if pack_wins:
            res["prefer"] += [P[r].relative_to(pack).as_posix() for r in rels if r in P]
    shared, differ = res["pictures_shared"], res["pictures_differ"]
    if shared == 0 and any(k.endswith(".png") for k in P):
        res["why"] = "no picture in common with the official copy"
    elif shared and differ * 100 > 20 * shared:
        res["why"] = f"{differ} of {shared} shared pictures differ (> 20%): fundamentally different art"
    else:
        res["merge"] = True
    if sheets_dir and diffs:
        contact_sheet(diffs, Path(sheets_dir) / f"{style}_diff.png", base[0])
        res["sheet"] = str(Path(sheets_dir) / f"{style}_diff.png")
    return res


def contact_sheet(diffs, out, base_name):
    from PIL import Image, ImageDraw
    rows, W = [], 0
    for u, a, b in diffs[:60]:
        ia, ib = Image.open(a).convert("RGBA"), Image.open(b).convert("RGBA")
        s = min(1.0, 300 / max(ia.width, ib.width, 1))
        ia = ia.resize((max(1, int(ia.width * s)), max(1, int(ia.height * s))), Image.NEAREST)
        ib = ib.resize((max(1, int(ib.width * s)), max(1, int(ib.height * s))), Image.NEAREST)
        rows.append((u, ia, ib))
        W = max(W, 12 + ia.width + 12 + ib.width + 12)
    H = sum(16 + max(r[1].height, r[2].height) + 8 for r in rows) + 20
    sheet = Image.new("RGBA", (max(W, 640), H), (40, 40, 52, 255))
    d = ImageDraw.Draw(sheet)
    d.text((12, 4), f"left: Demo 2.1 pack    right: {base_name}", fill=(255, 255, 255, 255))
    y = 20
    for u, ia, ib in rows:
        d.text((12, y), u, fill=(255, 230, 120, 255))
        y += 16
        sheet.alpha_composite(ia, (12, y))
        sheet.alpha_composite(ib, (24 + ia.width, y))
        y += max(ia.height, ib.height) + 8
    out.parent.mkdir(parents=True, exist_ok=True)
    sheet.save(out)


def write_pack_json(style, res):
    pack = Path(res["pack"])
    f = pack / "pack.json"
    j = json.loads(f.read_text(encoding="utf-8-sig")) if f.exists() else {
        "id": f"{style} DEMO2", "style": f"{style} DEMO2", "name": f"{style} DEMO2", "version": "Demo 2.1",
        "description": f"Merged into the official {style}: per file, the more complete copy wins (tools/merge_style_packs.py)."}
    j["mergedInto"] = style
    j["preferFiles"] = sorted(set(res["prefer"]))
    f.write_text(json.dumps(j, indent=2) + "\n", encoding="utf-8")


def report(results, path):
    merged = [r for r in results if r["merge"]]
    kept = [r for r in results if not r["merge"]]
    L = ["# Style merge report: the \"<X> DEMO2\" packs vs the official styles", "",
         "Made by `tools/merge_style_packs.py`. Official folders are never changed; the pack's `pack.json` gets `mergedInto` and a",
         "`preferFiles` list (pack files that win or fill a gap). Pictures and their .sprite are one decision; .sprite files are",
         "compared by frame content (blank / out-of-sheet frames, frame and animation counts), not by format.", "",
         f"Merged: {len(merged)}. Not merged (listed for Anthony): {len(kept)}.", "",
         "| Style | Base | Identical | Pictures differ | Only in pack (kept) | Both differ | Demo side won | Merged |",
         "|---|---|---|---|---|---|---|---|"]
    for r in results:
        won = sum(1 for c in r["case3"] if c["winner"].startswith("pack"))
        L.append(f"| {r['style']} | {r['base']} | {r['identical']} | {r['pictures_differ']} / {r['pictures_shared']} | {r['case2']} | "
                 f"{len(r['case3'])} | {won} | {'yes' if r['merge'] else 'NO: ' + r['why']} |")
    for r in results:
        if not r["case3"]:
            continue
        L += ["", f"## {r['style']} (base {r['base']})", ""]
        if r.get("sheet"):
            L.append(f"Contact sheet of differing pictures: `{r['sheet']}`")
            L.append("")
        L += ["| Unit | Winner | Reason | Pack | Official |", "|---|---|---|---|---|"]
        for c in r["case3"]:
            L.append(f"| {c['unit']} | {c['winner']} | {c['reason']} | {c['pack']} | {c['official']} |")
    if kept:
        L += ["", "## Not merged (for Anthony)", ""]
        L += [f"- **{r['style']} DEMO2**: {r['why']}" for r in kept]
    Path(path).write_text("\n".join(L) + "\n", encoding="utf-8")


def main():
    global DATA
    ap = argparse.ArgumentParser()
    ap.add_argument("styles", nargs="+")
    ap.add_argument("--dry", action="store_true", help="decide and report, write no pack.json")
    ap.add_argument("--report", default="E:/mvr_tmp/style_merge_report.md")
    ap.add_argument("--sheets", default="E:/mvr_tmp/style_merge")
    ap.add_argument("--data", default=str(DATA))
    a = ap.parse_args()
    DATA = Path(a.data)
    styles = ALL if a.styles == ["all"] else a.styles
    results = []
    for st in styles:
        r = decide(st, a.sheets)
        results.append(r)
        won = sum(1 for c in r["case3"] if c["winner"].startswith("pack"))
        print(f"{st}: merge={r['merge']} identical={r['identical']} case2={r['case2']} case3={len(r['case3'])} demo_won={won} {r['why']}")
        if r["merge"] and not a.dry:
            write_pack_json(st, r)
    report(results, a.report)
    print("report:", a.report)


if __name__ == "__main__":
    main()
