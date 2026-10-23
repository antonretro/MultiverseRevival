"""Generate the six slope tiles for every tile sheet (ours; no build has slope art).

The game's slope ids are 768 "/" 45, 769 "\\" 45, 770/771 gentle "/" (two halves), 772/773 gentle "\\" (two halves).
A slope is drawn from the theme's own ground-top tile: the tile's top edge follows the slope surface and the body
continues below it (a shear). The old renderer cropped the tile instead, which cut the top edge off and is why only
flat styles such as SMB1 looked right.

Usage (from the project root):
  python -I tools/gen_slopes.py --data recovery/data/v7.8 --out data/ours/slopes
  python -I tools/gen_slopes.py --data recovery/data/v7.8 --preview slopes_preview.png
  python -I tools/gen_slopes.py --data recovery/data/v7.8 --style SMB1 --out out/slopes

Output names: <style>__<theme>__<tile-image>.png, sanitized. If --style is given, only that style's folders are read.
The preview is a labelled contact sheet of the first tile of every sheet, six slopes in a row.

Evidence: tile ids and the ground-top default 184 are from game/physics/TileCollision.cpp and LevelViewer::drawTile
(confirmed); the shear is ours (inferred look).
"""
import argparse
import os
import re
import sys

try:
    from PIL import Image, ImageDraw
except ImportError:
    sys.exit("Pillow is required: python -m pip install pillow")

T = 16
# The flat ground-top-middle display shape. The auto-tiler gives it for a synthetic flat ground row (checked with
# mvr_slope_level: "flat top shape 194"); 184, the viewer's fallback, is a rounded corner on many sheets.
GROUND_TOP = 194


def sanitize(s: str) -> str:
    return re.sub(r"[^A-Za-z0-9._-]+", "_", s)


def tile_at(sheet: Image.Image, tid: int) -> Image.Image:
    per_row = max(1, sheet.width // T)
    count = per_row * (sheet.height // T)
    tid = max(0, min(count - 1, tid))
    return sheet.crop(((tid % per_row) * T, (tid // per_row) * T,
                       (tid % per_row) * T + T, (tid // per_row) * T + T)).convert("RGBA")


def pick_top(sheet: Image.Image) -> int:
    """The flattest full-width ground-top tile among the ground shapes 184..254.

    Shape 184 is a rounded dome on several sheets, which is why the old fallback looked like a mountain with a hole.
    Score: a flat, opaque top row and bottom row, a clear cap/body colour step, and no left/right border (a border
    would show as a seam where the gentle slope halves meet).
    """
    per_row = max(1, sheet.width // T)
    count = per_row * (sheet.height // T)
    best, best_score = GROUND_TOP, -1e9
    for tid in range(GROUND_TOP, min(255, count)):
        tile = tile_at(sheet, tid)
        px = tile.load()
        if any(px[x, y][3] < 250 for x in range(T) for y in range(T)):
            continue
        top_cov = sum(1 for x in range(T) if px[x, 0][3] > 0)
        bot_cov = sum(1 for x in range(T) if px[x, T - 1][3] > 0)
        if top_cov < T or bot_cov < T:
            continue
        cap = [px[x, 0][:3] for x in range(T)]
        body = [px[x, 12][:3] for x in range(T)]
        contrast = sum(abs(a[0] - b[0]) + abs(a[1] - b[1]) + abs(a[2] - b[2])
                       for a, b in zip(cap, body)) / (3 * T)
        edge = sum(abs(px[0, y][0] - px[T - 1, y][0]) + abs(px[0, y][1] - px[T - 1, y][1]) +
                   abs(px[0, y][2] - px[T - 1, y][2]) for y in range(T)) / (3 * T)
        # flat top row: low spread within the cap colour
        spread = sum(abs(cap[x][1] - cap[0][1]) for x in range(T)) / T
        score = contrast * 2.0 - edge * 1.5 - spread * 0.5 - (tid - GROUND_TOP) * 0.01
        if score > best_score:
            best_score, best = score, tid
    return best


def surface_rows(slope_id: int):
    """Surface y (0 = top, 16 = bottom) for each of the tile's 16 columns."""
    out = []
    for c in range(T):
        if slope_id == 768:
            h = 15 - c
        elif slope_id == 769:
            h = c
        elif slope_id == 770:            # gentle "/" left half: 16 at the left -> 8 at the right
            h = 16 - (c + 1) // 2
        elif slope_id == 771:            # gentle "/" right half: 8 -> 0
            h = 8 - (c + 1) // 2
        elif slope_id == 772:            # gentle "\" left half: 0 -> 8
            h = c // 2
        elif slope_id == 773:            # gentle "\" right half: 8 -> 16
            h = 8 + c // 2
        else:
            raise ValueError(slope_id)
        out.append(max(0, min(15, h)))
    return out


def slope_tile(sheet: Image.Image, top_id: int, slope_id: int) -> Image.Image:
    """One 16x16 slope tile: the ground tile's top edge follows the surface, the body below it."""
    per_row = max(1, sheet.width // T)
    if top_id >= per_row * (sheet.height // T):
        top_id = 0
    src = sheet.crop(((top_id % per_row) * T, (top_id // per_row) * T,
                      (top_id % per_row) * T + T, (top_id // per_row) * T + T)).convert("RGBA")
    out = Image.new("RGBA", (T, T), (0, 0, 0, 0))
    px_src = src.load()
    px_out = out.load()
    for c, h in enumerate(surface_rows(slope_id)):
        # Anchor the tile's top row to the surface: screen row h shows source row 0, h+1 shows 1, ...
        span = T - h
        for i in range(span):
            px_out[c, h + i] = px_src[c, i]
    return out


def sheet_files(roots, style_filter=None):
    for root in roots:
        sprite = os.path.join(root, "Resources", "GameThemes")
        if not os.path.isdir(sprite):
            sprite = root
        for style in sorted(os.listdir(sprite)):
            style_dir = os.path.join(sprite, style)
            if not os.path.isdir(style_dir):
                continue
            if style_filter and style.lower() != style_filter.lower():
                continue
            for dirpath, _dirnames, files in os.walk(style_dir):
                for f in files:
                    if f.lower().startswith("tile") and f.lower().endswith(".png") and "@2x" not in f.lower():
                        yield style, os.path.basename(dirpath), f, os.path.join(dirpath, f)


def render_sheet(sheet: Image.Image, top_id) -> Image.Image:
    if top_id is None:
        top_id = pick_top(sheet)
    out = Image.new("RGBA", (T * 6, T), (0, 0, 0, 0))
    for i, sid in enumerate((768, 769, 770, 771, 772, 773)):
        out.paste(slope_tile(sheet, top_id, sid), (i * T, 0))
    return out


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--data", action="append", required=True, help="game data root (the folder with Resources)")
    ap.add_argument("--out", help="write one 96x16 PNG per tile sheet here")
    ap.add_argument("--preview", help="write a labelled contact sheet here")
    ap.add_argument("--style", help="only this style folder (e.g. SMB1)")
    ap.add_argument("--top", type=int, default=GROUND_TOP,
                    help=f"ground-top tile id (default {GROUND_TOP}: the flat top-middle shape)")
    ap.add_argument("--auto", action="store_true", help="pick the flattest shape per sheet instead of --top")
    ap.add_argument("--limit", type=int, default=0, help="stop after N sheets (0 = all)")
    ap.add_argument("--verbose", action="store_true", help="print the tile id chosen for each sheet")
    args = ap.parse_args()

    if args.out:
        os.makedirs(args.out, exist_ok=True)

    rows = []
    seen = 0
    for style, theme, name, path in sheet_files(args.data, args.style):
        try:
            sheet = Image.open(path).convert("RGBA")
        except Exception as e:
            print(f"skip {path}: {e}")
            continue
        if sheet.width < T or sheet.height < T:
            continue
        top = pick_top(sheet) if args.auto else args.top
        if args.verbose:
            print(f"{style}/{theme}/{name}: tile {top}")
        img = render_sheet(sheet, top)
        # The game looks the sheet up as <Style>__<tile image>: the tile image name is unique within a style.
        stem = sanitize(f"{style}__{os.path.splitext(name)[0]}")
        if args.out:
            img.save(os.path.join(args.out, stem + ".png"))
        rows.append((f"{style} / {theme} / {name}", img))
        seen += 1
        if args.limit and seen >= args.limit:
            break

    print(f"{seen} tile sheets")
    if args.preview and rows:
        cols = 1
        row_h = T + 14
        width = 360 + T * 6
        out = Image.new("RGBA", (width, row_h * len(rows)), (32, 32, 32, 255))
        d = ImageDraw.Draw(out)
        for i, (label, img) in enumerate(rows):
            y = i * row_h
            d.text((6, y + 4), label, fill=(230, 230, 230, 255))
            out.alpha_composite(img, (350, y))
        out.save(args.preview)
        print(f"preview: {args.preview}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
