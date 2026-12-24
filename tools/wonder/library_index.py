#!/usr/bin/env python3
"""index.json + W_Icons.png for the finished enemy library (make_wonder_library.py): what the editor reads to show the panel.

    python library_index.py <GameThemes/Wonder>"""
import json
import sys
from pathlib import Path

from PIL import Image

SIZE, PER_ROW = 64, 8


def main(out: Path):
    names = sorted(f.stem for f in (out / "EnemyLibrary").glob("*.json") if f.stem != "index")
    icons = Image.new("RGBA", (PER_ROW * SIZE, -(-len(names) // PER_ROW) * SIZE))
    for k, n in enumerate(names):
        e = json.loads((out / "EnemyLibrary" / f"{n}.json").read_text(encoding="utf-8"))
        t = e["Templates"][0]
        first = (t.get("PixelArtID-Walk") or t["PixelArtID"]).split(",")[0]        # the picture a placed one shows first
        sheet, x, y, w, h = next(p["MVR_HD"] for p in e["Texture"] if p["ID"] == first).split()
        x, y, w, h = map(int, (x, y, w, h))
        im = Image.open(out / "Sprite" / f"{sheet}.png").convert("RGBA").crop((x, y, x + w, y + h))
        im = im.crop(im.getbbox())
        s = (SIZE - 4) / max(im.size)
        im = im.resize((max(1, round(im.width * s)), max(1, round(im.height * s))), Image.LANCZOS)
        icons.paste(im, (k % PER_ROW * SIZE + (SIZE - im.width) // 2, k // PER_ROW * SIZE + (SIZE - im.height) // 2))
    icons.save(out / "Sprite" / "W_Icons.png", optimize=True)
    (out / "EnemyLibrary" / "index.json").write_text(json.dumps({"Icons": "W_Icons", "Size": SIZE, "Enemies": names}), encoding="utf-8")
    print(len(names), "enemies, icons", icons.size)


if __name__ == "__main__":
    main(Path(sys.argv[1]))
