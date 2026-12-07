#!/usr/bin/env python3
"""Checks that a game style / theme folder loads in the ORIGINAL Mario Multiverse (neoarc's Demo 2.1).

Rules and their evidence labels are in docs/original_compat.md. In short:
  T1  <Style>/ThemeSettings.sfmb_theme exists (a ThemeSettings.json is IGNORED by the original)      [C+T]
  T2  it is bJson ("Neoarc's bJson v0.1|" + MessagePack) holding a map                                  [C]
  T3  it has a string key "Theme" equal to the folder name (CheckValidGameTheme says "Invalid" if it is
      missing, empty, a number or another name; every other key can be missing)                         [T]
  T4  ThemeVersion 2 with GameThemeDefinitions (5 lists; layer entries with ScrollRatioY)              [I]
  T5  theme list is consistent: unique names, BgColor / Layers / Background names exist                [I]
  T6  *.sprite: JSON "Frames":[{Offset,Rect}] (Demo files) or the 2019 text lines (community DEMO2 packs ship
      them) must parse; a Rect outside its picture is only a WARN (real packs have a few)                [C+I]
  T7  Tile<Name>.png: 256 px wide, height a multiple of 16 (16 tiles per row; Demo sheets 256x512, community
      DEMO2 packs 256x256)                                                                               [C+I]
      pictures above 4096 px are a WARN (Direct3D 9 texture limit of older GPUs)                         [I]
  T8  extras (.mvb3, pack.json, ThemeSettings.json, anything unknown) are ignored by the original: always PASS
Usage:
  python -I tools/check_original_compat.py [--json out.json] [--write-sfmb-theme] [folder ...]
A folder is a style folder (has ThemeSettings.*), a GameThemes folder, a data folder (Resources/GameThemes) or a folder of
style packs. No folder = every style we ship or generate: data/ours and the local Wonder / SM64 / SML1 / SML2Color data folders.
--write-sfmb-theme: for a style with only a plain/encrypted ThemeSettings.json, write the ThemeSettings.sfmb_theme beside it
(the small fix; touches no art).
Exit code 0 = every checked style passes.
"""
import argparse, json, os, re, struct, sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "recovery" / "tools"))
sys.path.insert(0, str(ROOT / "tools"))
import msgpack  # noqa: E402
import sfmb_json  # noqa: E402
import orig_theme_io  # noqa: E402

MAGIC = b"Neoarc's bJson v0.1|"
DEFAULT_ROOTS = [
    ROOT / "data" / "ours",
    Path.home() / "Downloads" / "Multiverse Revival" / "Data" / "Wonder",
    Path.home() / "Downloads" / "Multiverse Revival" / "Data" / "SM64",
    Path.home() / "Downloads" / "Multiverse Revival" / "Data" / "SML1",
    Path.home() / "Downloads" / "Multiverse Revival" / "Data" / "SML2Color",
]


def png_size(p):
    with open(p, "rb") as f:
        h = f.read(24)
    if h[:8] != b"\x89PNG\r\n\x1a\n":
        return None
    return struct.unpack(">II", h[16:24])


def find_styles(path):
    """Yield style folders under path."""
    path = Path(path)
    if (path / "ThemeSettings.sfmb_theme").exists() or (path / "ThemeSettings.json").exists():
        yield path
        return
    gt = path / "Resources" / "GameThemes"
    if gt.is_dir():
        path = gt
    if not path.is_dir():
        return
    for d in sorted(path.iterdir()):
        if d.is_dir() and ((d / "ThemeSettings.sfmb_theme").exists() or (d / "ThemeSettings.json").exists()):
            yield d
        elif d.is_dir() and path.name != "GameThemes":
            yield from find_styles(d) if (d / "GameThemes").exists() or (d / "Resources").exists() else ()


def load_settings(style):
    f = style / "ThemeSettings.sfmb_theme"
    if not f.exists():
        return None, None
    data = f.read_bytes()
    if not data.startswith(MAGIC):
        return None, "not bJson (missing 'Neoarc's bJson v0.1|' header)"
    try:
        obj = msgpack.unpackb(data[len(MAGIC):], raw=False, strict_map_key=False)
    except Exception as e:  # noqa: BLE001
        return None, f"MessagePack does not decode ({e})"
    if not isinstance(obj, dict):
        return None, "payload is not a map"
    return obj, None


def check_style(style, write_fix=False):
    res = []   # (rule, status PASS/FAIL/WARN, text)
    def add(rule, ok, msg, warn=False):
        res.append((rule, "PASS" if ok else ("WARN" if warn else "FAIL"), msg))
    plain = style / "ThemeSettings.json"
    ts, err = load_settings(style)
    if ts is None and not (style / "ThemeSettings.sfmb_theme").exists():
        add("T1", False, "no ThemeSettings.sfmb_theme (the original ignores ThemeSettings.json). Fix: --write-sfmb-theme "
                         "(tools/orig_theme_io.py)")
        if write_fix and plain.exists():
            data = plain.read_bytes()
            try:
                txt = sfmb_json.decrypt(data) if sfmb_json.is_encrypted(data) else data
                orig_theme_io.write_sfmb_theme(style, json.loads(txt.decode("utf-8-sig")))
                res.append(("T1", "FIXED", "wrote ThemeSettings.sfmb_theme from ThemeSettings.json"))
                ts, err = load_settings(style)
            except Exception as e:  # noqa: BLE001
                res.append(("T1", "FAIL", f"could not convert ThemeSettings.json: {e}"))
    elif ts is None:
        add("T2", False, err)
    else:
        add("T1", True, "ThemeSettings.sfmb_theme present")
        add("T2", True, "bJson map")
    if ts is not None:
        theme = ts.get("Theme")
        add("T3", isinstance(theme, str) and theme == style.name, f"Theme key = {theme!r}, folder = {style.name!r} (must be equal)")
        add("T4", ts.get("ThemeVersion") == 2 and isinstance(ts.get("GameThemeDefinitions"), dict),
            f"ThemeVersion={ts.get('ThemeVersion')}, GameThemeDefinitions={'yes' if isinstance(ts.get('GameThemeDefinitions'), dict) else 'no'}",
            warn=True)
        gd = ts.get("GameThemeDefinitions")
        if isinstance(gd, dict):
            missing = [k for k in ("BgColorDefinition", "BgLayerDefinition", "BgObjectDefinition", "BgObjectSetDefinition", "ThemeDefinition")
                       if k not in gd]
            add("T4", not missing, "all 5 definition lists present" if not missing else f"missing lists {missing}", warn=True)
            colors = {c.get("Name") for c in gd.get("BgColorDefinition", [])}
            layers = {c.get("Name") for c in gd.get("BgLayerDefinition", [])}
            sets = {c.get("Name") for c in gd.get("BgObjectSetDefinition", [])}
            bad_layer = [c.get("Name") for c in gd.get("BgLayerDefinition", []) if "ScrollRatioY" not in c]
            add("T4", not bad_layer, "layers carry ScrollRatioY" if not bad_layer else f"layers without ScrollRatioY {bad_layer}", warn=True)
            names, probs = set(), []
            for t in gd.get("ThemeDefinition", []):
                n = t.get("Name")
                if n in names:
                    probs.append(f"duplicate theme {n}")
                names.add(n)
                if t.get("BgColor") and t["BgColor"] not in colors:
                    probs.append(f"{n}: BgColor {t['BgColor']} undefined")
                for l in filter(None, str(t.get("Layers", "")).split(",")):
                    if l not in layers:
                        probs.append(f"{n}: layer {l} undefined")
                if t.get("Background") and t["Background"] not in sets:
                    probs.append(f"{n}: Background {t['Background']} undefined")
            add("T5", not probs, f"{len(names)} themes consistent" if not probs else "; ".join(probs[:4]), warn=True)
    spr = style / "Sprite"
    pngs = {}
    if spr.is_dir():
        bad_tile, bad_other, big, bad_sprite, bad_rect = [], [], [], [], []
        for f in sorted(spr.iterdir()):
            if f.suffix.lower() == ".png":
                sz = png_size(f)
                pngs[f.stem] = sz
                if sz is None:
                    bad_other.append(f"{f.name} (not a PNG)")
                    continue
                if re.match(r"Tile[^@]*$", f.stem) and (sz[0] not in (256, 512) or sz[1] % 16):
                    bad_tile.append(f"{f.name} {sz[0]}x{sz[1]}")
                if max(sz) > 4096:
                    big.append(f"{f.name} {sz[0]}x{sz[1]}")
        for f in sorted(spr.iterdir()):
            if f.suffix.lower() != ".sprite":
                continue
            try:
                j = json.loads(f.read_text(encoding="utf-8-sig"))
                frames = j["Frames"]
            except Exception:  # noqa: BLE001
                # 2019 text lines: "x1 y1 x2 y2 offX offY flag" (community DEMO2 packs ship them; the demo keeps the loader)
                lines = [l.split() for l in f.read_text(encoding="utf-8-sig", errors="replace").splitlines() if l.strip()]
                ok = sum(1 for l in lines if len(l) >= 4 and all(re.fullmatch(r"-?\d+(\.\d+)?", v) for v in l[:4]))
                if not lines or ok < len(lines) * 0.9:
                    bad_sprite.append(f"{f.name} (neither JSON frames nor 2019 text lines)")
                continue
            sz = pngs.get(f.stem)
            for i, fr in enumerate(frames):
                try:
                    rect = fr["Rect"] if isinstance(fr, dict) else fr     # frames may be plain "x1 y1 x2 y2 ox oy" strings
                    x1, y1, x2, y2 = (int(float(v)) for v in str(rect).split()[:4])
                except Exception:  # noqa: BLE001
                    bad_sprite.append(f"{f.name} frame {i}: no Rect")
                    break
                if sz and (x2 > sz[0] or y2 > sz[1] or x1 < 0 or y1 < 0 or x2 < x1 or y2 < y1):
                    bad_rect.append(f"{f.name} frame {i} {rect} outside {sz[0]}x{sz[1]}")
                    break
        add("T6", not bad_sprite, f"{sum(1 for f in spr.glob('*.sprite'))} sprite files parse"
            if not bad_sprite else "; ".join(bad_sprite[:3]))
        add("T6", not bad_rect, "every frame inside its picture" if not bad_rect else "; ".join(bad_rect[:3]), warn=True)
        add("T7", not bad_tile, "tile sheets 256 (512 for @2x-style HD) wide, multiple of 16 high" if not bad_tile else "bad tile sheets: " + ", ".join(bad_tile[:4]))
        add("T7", not bad_other, "pictures are PNGs" if not bad_other else "; ".join(bad_other[:4]))
        add("T7", not big, "no picture above 4096 px" if not big else "above 4096 px: " + ", ".join(big[:4]), warn=True)
    extras = sorted({p.suffix.lower() for p in style.rglob("*") if p.is_file() and p.suffix.lower() in (".mvb3", ".mvmodel")})
    plain_note = ["ThemeSettings.json"] if plain.exists() and (style / "ThemeSettings.sfmb_theme").exists() else []
    if extras or plain_note:
        add("T8", True, "add-on files ignored by the original: " + ", ".join(extras + plain_note))
    return res


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("folders", nargs="*")
    ap.add_argument("--json")
    ap.add_argument("--write-sfmb-theme", action="store_true")
    a = ap.parse_args()
    roots = [Path(p) for p in a.folders] or DEFAULT_ROOTS
    styles = []
    for r in roots:
        styles += list(find_styles(r))
    if not styles:
        print("no style folders found")
        return 2
    table, worst = [], 0
    for s in styles:
        res = check_style(s, a.write_sfmb_theme)
        status = "FAIL" if any(r[1] == "FAIL" for r in res) else ("WARN" if any(r[1] == "WARN" for r in res) else "PASS")
        if any(r[1] == "FIXED" for r in res) and status == "FAIL":
            status = "FIXED"
        worst = max(worst, 1 if status == "FAIL" else 0)
        table.append({"style": s.name, "path": str(s), "status": status,
                      "results": [{"rule": r[0], "status": r[1], "text": r[2]} for r in res]})
        print(f"{status:5} {s.name}")
        for rule, st, txt in res:
            if st != "PASS":
                print(f"        {rule} {st}: {txt}")
    print(f"\n{sum(t['status'] in ('PASS', 'WARN') for t in table)} of {len(table)} pass")
    if a.json:
        Path(a.json).write_text(json.dumps(table, indent=1), encoding="utf-8")
    return worst


if __name__ == "__main__":
    sys.exit(main())
