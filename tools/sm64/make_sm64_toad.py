"""SM64 style Toad: the real Super Mario 64 Toad model (actors/toad) rendered in the 3/4 view into the NPC sheet's Toad cells.

    python -I tools/sm64/make_sm64_toad.py <NPC.png in> <out Sprite dir>

make_sm64_sheets.py re-skinned the SMB Toad's shape with 64 textures (a red-and-white blob). This replaces the Toad
frames of NPC.png / NPC@2x.png (the NPC.sprite frames 5-14, rects below) with the real model, same cells and feet, and leaves
the rest of the sheet untouched. Output is Nintendo-derived: play data only, never git.
"""
import os
import sys

from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import actor  # noqa: E402
import make_sm64_enemies as E  # noqa: E402

# (rect in the 1x sheet, feet, anim index, frame): NPC.sprite frames 5, 6, 8, 9 (16 x 24, feet 8,24) and 10 (20 x 25, feet 10,25).
CELLS = [((0, 35, 16, 59), (8, 24), 2, 0), ((17, 35, 33, 59), (8, 24), 2, 30), ((34, 36, 50, 59), (8, 23), 2, 20),
         ((51, 35, 69, 59), (9, 24), 2, 60), ((70, 34, 90, 59), (10, 25), 2, 45)]


def main(src: str, out_dir: str) -> None:
    a = actor.Actor('toad', 'toad_geo_000114')       # the eyes-open branch of toad_geo
    ref = a.anims[0]
    px1 = Image.open(src).convert('RGBA')
    px2 = Image.open(src.replace('.png', '@2x.png')).convert('RGBA')
    for (x0, y0, x1, y1), feet, ai, f in CELLS:
        w, h = x1 - x0, y1 - y0
        s = E.Shooter(a, (w, h), (feet[0], feet[1] - 1), h - 3, ref, width=w - 2)
        im, hd = s.shot(a.anims[ai], f)
        for sheet, k, pic in ((px1, 1, im), (px2, 2, hd.resize((w * 2, h * 2), Image.BOX))):
            clear = Image.new('RGBA', (w * k, h * k), (0, 0, 0, 0))
            sheet.paste(clear, (x0 * k, y0 * k))
            sheet.alpha_composite(pic, (x0 * k, y0 * k))
    os.makedirs(out_dir, exist_ok=True)
    px1.save(os.path.join(out_dir, 'NPC.png'))
    px2.save(os.path.join(out_dir, 'NPC@2x.png'))


if __name__ == '__main__':
    main(sys.argv[1], sys.argv[2])
