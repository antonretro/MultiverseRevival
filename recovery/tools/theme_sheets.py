"""Contact sheets from a theme sweep: one PNG per style, every theme in a grid with its name.

Usage: python recovery/tools/theme_sheets.py [build/theme_sweep] [--old]
Reads <sweep>/themes.json (written by build/mvr_theme_sweep) and writes <sweep>/sheets/<Style>.png
(--old: <Style>_old.png with the old-level names too). The pictures are the original game's art: they stay in
build/ (git-ignored).
"""
import json
import os
import sys

from PIL import Image, ImageDraw

STATUS = {"ok": (47, 158, 68), "warn": (240, 140, 0), "bad": (224, 49, 49)}


def sheet(rows, root, out, cols=6, w=208, h=120, label=14):
    rows_n = (len(rows) + cols - 1) // cols
    img = Image.new("RGB", (cols * w, rows_n * (h + label)), (24, 24, 32))
    dr = ImageDraw.Draw(img)
    for i, e in enumerate(rows):
        x, y = (i % cols) * w, (i // cols) * (h + label)
        try:
            img.paste(Image.open(os.path.join(root, e["png"])).convert("RGB").resize((w, h)), (x, y + label))
        except OSError:
            dr.rectangle([x, y + label, x + w - 1, y + label + h - 1], fill=(60, 0, 0))
        dr.rectangle([x + 2, y + 3, x + 9, y + 10], fill=STATUS.get(e["status"], (128, 128, 128)))
        dr.text((x + 13, y + 1), e["theme"][:30], fill=(240, 240, 240))
    img.save(out)


def main():
    args = [a for a in sys.argv[1:] if not a.startswith("--")]
    root = args[0] if args else os.path.join("build", "theme_sweep")
    with_old = "--old" in sys.argv
    data = json.load(open(os.path.join(root, "themes.json"), encoding="utf-8"))
    os.makedirs(os.path.join(root, "sheets"), exist_ok=True)
    styles = []
    for e in data:
        if e["style"] not in styles:
            styles.append(e["style"])
    for style in styles:
        rows = [e for e in data if e["style"] == style and e.get("kind", "theme") == "theme"]
        sheet(rows, root, os.path.join(root, "sheets", style + ".png"))
        if with_old:
            sheet([e for e in data if e["style"] == style], root, os.path.join(root, "sheets", style + "_old.png"))
        print(f"{style}: {len(rows)} themes -> sheets/{style}.png")


if __name__ == "__main__":
    main()
