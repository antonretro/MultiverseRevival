"""Extract neoarc's MapEditor ribbon icons for the editor's Classic colour theme (Anthony, 2026-12-16: "classic should
just be the editor ... with the old icons").

MarioMapEditor.exe (Demo 2.1) holds them as two 32-bit BGRA bitmap strips: RT_BITMAP 383 (31 icons, 32 px) and 384
(the same 31, 16 px). This writes MapEditorIcons32.png and MapEditorIcons16.png (real alpha) into --out. Some icons
show Mario, a Goomba and a mushroom, so the output belongs in Mario Core (Data/Demo 2.1/Resources/Sprite in the play
folder that make_theme_packs.py packs), never in git or the base game. The editor maps commands to icon numbers in
game/editor/EditorRibbon.cpp (drawRibbonIcon).

  python -I tools/extract_mapeditor_icons.py --exe <MarioMapEditor.exe> --out <folder>
"""
import argparse
import os
import struct
import sys

import pefile
from PIL import Image

STRIPS = {383: ("MapEditorIcons32.png", 32), 384: ("MapEditorIcons16.png", 16)}


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--exe", required=True)
    ap.add_argument("--out", required=True)
    a = ap.parse_args()
    pe = pefile.PE(a.exe)
    found = {}
    for t in pe.DIRECTORY_ENTRY_RESOURCE.entries:
        if t.id != pefile.RESOURCE_TYPE["RT_BITMAP"]:
            continue
        for e in t.directory.entries:
            if e.id in STRIPS:
                d = e.directory.entries[0].data.struct
                found[e.id] = pe.get_data(d.OffsetToData, d.Size)
    if set(found) != set(STRIPS):
        sys.exit(f"icon strips missing: {sorted(set(STRIPS) - set(found))} (not Demo 2.1's MarioMapEditor.exe?)")
    os.makedirs(a.out, exist_ok=True)
    for rid, data in found.items():
        name, px = STRIPS[rid]
        hdr, w, h, _planes, bpp = struct.unpack("<IiiHH", data[:16])
        if bpp != 32 or w != px * 31:
            sys.exit(f"bitmap {rid}: {w}x{h} {bpp} bpp, expected {px * 31}x{px} 32 bpp")
        pixels = data[hdr:hdr + w * abs(h) * 4]
        im = Image.frombytes("RGBA", (w, abs(h)), pixels, "raw", "BGRA", 0, -1 if h > 0 else 1)
        im.save(os.path.join(a.out, name))
        print(f"{name}: {w}x{abs(h)}")


if __name__ == "__main__":
    main()
