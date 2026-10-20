"""Dump the original UI sprites (Hud, UIElement, FontPP, Etc, ...) as frame tables and labelled sheets.

Usage: python ui_sheets.py <Resources/Sprite dir> <out dir> [name ...]
Writes, per sprite: <name>.txt (index, rect, size, offset) and <name>.png (every frame on a grid,
its index printed ABOVE it, 3x zoom, blue backdrop). For FontPP it also writes font_glyphs.txt
(char code, printable char, width) — the font is one frame per character code on Font.png.
Handles plain JSON and "Neoarc's Json Encrypted" sprites (via sfmb_json.decode if present).
Never copy the outputs into git: they contain the original art.
"""
import json
import os
import sys

from PIL import Image, ImageDraw

DEFAULT = ["Hud", "UIElement", "FontPP", "Etc", "StageWorld", "ThemeIcon", "Transition"]
IMAGE_OF = {"FontPP": "Font"}  # sprite file -> PNG name when they differ


def load_sprite(path):
    raw = open(path, "rb").read()
    try:
        return json.loads(raw.decode("utf-8-sig"))
    except (UnicodeDecodeError, json.JSONDecodeError):
        sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
        import sfmb_json  # encrypted variant
        return json.loads(sfmb_json.decrypt(raw).decode("utf-8-sig"))


def frames_of(doc):
    out = []
    for f in doc["Frames"]:
        x1, y1, x2, y2 = (int(float(v)) for v in f["Rect"].split())
        ox, oy = (float(v) for v in f.get("Offset", "0 0").split())
        out.append((x1, y1, x2 - x1, y2 - y1, ox, oy))
    return out


def sheet(img, frames, zoom=3, cols=12):
    cw = max(16, max((f[2] for f in frames), default=8)) * zoom + 8
    cw = min(cw, 160)
    ch = min(max(16, max((f[3] for f in frames), default=8)) * zoom + 8, 160) + 12
    rows = (len(frames) + cols - 1) // cols
    out = Image.new("RGBA", (cols * cw, max(1, rows) * ch), (70, 110, 200, 255))
    d = ImageDraw.Draw(out)
    for i, (x, y, w, h, _, _) in enumerate(frames):
        cx, cy = (i % cols) * cw, (i // cols) * ch
        d.text((cx + 2, cy), str(i), fill=(255, 255, 0, 255))
        if w <= 0 or h <= 0:
            continue
        g = img.crop((x, y, x + w, y + h))
        z = max(1, min(zoom, (cw - 4) // w, (ch - 16) // h))
        g = g.resize((w * z, h * z), Image.NEAREST)
        out.alpha_composite(g, (cx + 2, cy + 12))
    return out


def main():
    if len(sys.argv) < 3:
        print(__doc__)
        return 1
    src, dst = sys.argv[1], sys.argv[2]
    os.makedirs(dst, exist_ok=True)
    for name in sys.argv[3:] or DEFAULT:
        doc = load_sprite(os.path.join(src, name + ".sprite"))
        frames = frames_of(doc)
        with open(os.path.join(dst, name + ".txt"), "w") as t:
            t.write(f"# {name}: {len(frames)} frames, {doc.get('Version', '?')}\n")
            for i, (x, y, w, h, ox, oy) in enumerate(frames):
                t.write(f"{i:4d}  rect {x:4d} {y:4d}  size {w:3d}x{h:<3d}  offset {ox:g} {oy:g}\n")
            for a in doc.get("NamedAnimations") or []:
                t.write(f"anim {a.get('Name')}: {a.get('Frames')}\n")
        img = Image.open(os.path.join(src, IMAGE_OF.get(name, name) + ".png")).convert("RGBA")
        sheet(img, frames).save(os.path.join(dst, name + ".png"))
        if name == "FontPP":
            with open(os.path.join(dst, "font_glyphs.txt"), "w", encoding="utf-8") as t:
                for i, (x, y, w, h, ox, oy) in enumerate(frames):
                    ch = chr(i) if 32 < i < 127 else "."
                    t.write(f"{i:3d} 0x{i:02X} {ch}  w={w} h={h} offset {ox:g} {oy:g}\n")
        print(f"{name}: {len(frames)} frames")
    return 0


if __name__ == "__main__":
    sys.exit(main())
