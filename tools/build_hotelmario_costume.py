# Builds the Hotel Mario costume (ours, id 1001; was 167) from Mario's real frames out of the CD-i game Hotel Mario:
#   data/ours/Resources/Sprite/Costumes/Costume1001.png + .sprite   (these ship in the repo; Anthony approved it)
#
# The frames come from HotelMario-Decomp/tools/dump_mario_sprites.py. On the CD-i Mario is not a picture: every frame is a
# *compiled sprite*, 68000 code in the streamed module mario_set_sub.o that paints pixels with move.l/move.w/move.b stores.
# That script runs each routine on an empty plane, so the frames have the game's exact colour indices and true transparency
# (no screenshots, no background subtraction). Regenerate them with:
#   python -I tools/dump_mario_sprites.py <disc files folder> <stage palette .clut> <out folder>
# (the palette is dumped by the port: hotel.exe --headless --dump-every 5000, then frames/120000.clut, Mario's stage), then
#   python tools/build_hotelmario_costume.py <out folder>
#
# Every frame is drawn by the game at the same anchor (feet on row 30, centred on column 16 of a 32-pixel block), so the
# frames share one cell and need no re-alignment; the game flips Mario for left, so only right-facing frames are used.
#
# PICKS are Hotel Mario's own table offsets (the player record offset ms_init stores each routine at). What the game uses
# them for (from the state handlers movi_*): 0x04-0x10 walk right, 0x14-0x20 walk left, 0x24-0x40 run right, 0x44-0x60 run
# left, 0x64 stand (front), 0x68-0x78 arms out / tumbling, 0x7c-0xa0 front-facing idle poses and waves, 0xa8 seen from
# behind (doors), 0xb0-0xc4 sparkles, 0xc8-0xd4 running with dust, 0xd8/0xdc low run, 0xe0/0xe4 duck. A suffix m = mirror.
import json
import os
import sys

from PIL import Image

ID = 1001
OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "data", "ours", "Resources", "Sprite", "Costumes")
CELL_W, CELL_H, ANCHOR_X = 32, 30, 16     # the game's draw block: feet on row 30, centre at column 16

PICKS = {
    "stand": [0x04],
    "walk": [0x04, 0x08, 0x04, 0x10],
    "run": [0x24, 0x2C, 0x30, 0x34, 0x38],
    "skid": [0xC8],                    # running with dust at the feet (side view)
    "air": [0x34],                     # leaping stride, side view (the game has no jump art; its walk/run frames are the side poses)
    "fall": [0x38],                    # legs reaching down, side view
    "front": [0x64],                   # facing the camera: pipes (PipeIn/PipeOut) and crouching
    "die": [0x70],                     # arms out, facing the camera
    "climb": [0xA8, "0xA8m"],
    "climbidle": [0xA8],
    "swim": [0xD8, 0x08],
    "swimidle": [0xD8],
    "victory": [0x94, 0x98],
    "head": [0x64],
}


def key(p):
    return (int(str(p).rstrip("m"), 16) if isinstance(p, str) else p, isinstance(p, str) and p.endswith("m"))


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__ if __doc__ else "usage: build_hotelmario_costume.py <frames folder from dump_mario_sprites.py>")
    src = sys.argv[1]
    info = {r["offset"]: r for r in json.load(open(os.path.join(src, "frames.json")))}
    used = []
    for v in PICKS.values():
        for p in v:
            if key(p) not in [key(u) for u in used]:
                used.append(p)
    cols = 4
    rows = -(-len(used) // cols)
    sheet = Image.new("RGBA", (cols * (CELL_W + 1) - 1, rows * (CELL_H + 1) - 1), (0, 0, 0, 0))
    frames_out = []
    for i, p in enumerate(used):
        off, mirror = key(p)
        r = info[off]
        im = Image.open(os.path.join(src, r["file"])).convert("RGBA")
        # the routine's own position relative to the draw address: dx 0..32 across the block, dy 0..30 down to the feet
        cell = Image.new("RGBA", (CELL_W, CELL_H), (0, 0, 0, 0))
        cell.alpha_composite(im, (r["dx"], r["dy"]))
        if mirror:
            cell = cell.transpose(Image.FLIP_LEFT_RIGHT)
        x, y = (i % cols) * (CELL_W + 1), (i // cols) * (CELL_H + 1)
        sheet.alpha_composite(cell, (x, y))
        frames_out.append({"Offset": f"{ANCHOR_X}.0 {CELL_H}.0", "Rect": f"{x} {y} {x + CELL_W} {y + CELL_H}"})
    slot = {key(p): i for i, p in enumerate(used)}

    def seq(k):
        return ",".join(str(slot[key(p)]) for p in PICKS[k])

    na = []
    for name, k in [("Idle", "stand"), ("Crouch", "front"), ("Walk", "walk"), ("Run", "run"), ("Skid", "skid"), ("PipeIn", "front"), ("PipeOut", "front"), ("DieFreeze", "die"), ("Die", "die"),
                    ("Jump", "air"), ("JumpDown", "fall"), ("Climb", "climb"), ("ClimbIdle", "climbidle"), ("Swim", "swim"),
                    ("SwimIdle", "swimidle"), ("Victory", "victory"), ("Head", "head")]:
        na.append({"Frames": seq(k), "Name": name})
    os.makedirs(OUT, exist_ok=True)
    sheet.save(os.path.join(OUT, f"Costume{ID:03d}.png"))
    json.dump({"Frames": frames_out, "NamedAnimations": na, "SubPositions": "", "Version": "Neoarc's Sprite v2.0"},
              open(os.path.join(OUT, f"Costume{ID:03d}.sprite"), "w", newline="\n"), indent="\t")
    print(f"wrote Costume{ID:03d}.png/.sprite: {len(used)} frames {CELL_W}x{CELL_H}, feet at ({ANCHOR_X},{CELL_H})")


if __name__ == "__main__":
    main()
