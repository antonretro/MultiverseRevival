"""Generate our own neutral One-Way Wall art: data/ours/Resources/Sprite/O_OneWayWall.png + .sprite (ours, no Nintendo art).

Same layout as Data/Styles/NSMBUNext/Sprite/O_OneWayWall: 11 frames of 32x32, 34 px apart in one row, offset (16, 30),
one "Idle" animation (Delay 2, frames 0..10). The arrows point right (direction 0); the game rotates the picture for the other
directions. The arrows scroll one chevron step over the 11 frames.

Usage (from the project root):  python -I tools/gen_oneway_wall.py
"""
import json
import os

from PIL import Image, ImageDraw

FRAMES, SIZE, STRIDE = 11, 32, 34
OUT = os.path.join("data", "ours", "Resources", "Sprite")


def frame(i):
    im = Image.new("RGBA", (SIZE, SIZE), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    d.rounded_rectangle((1, 1, SIZE - 2, SIZE - 2), radius=4, fill=(40, 52, 72, 150), outline=(190, 215, 255, 220))
    shift = i * 16 / FRAMES  # one chevron period (16 px) over the loop
    for k in range(-1, 3):
        x = 4 + k * 16 + shift
        pts = [(x, 7), (x + 8, 16), (x, 25)]
        if x < 2 or x + 8 > SIZE - 2:
            continue
        d.line(pts, fill=(235, 245, 255, 255), width=3, joint="curve")
    return im


def main():
    os.makedirs(OUT, exist_ok=True)
    sheet = Image.new("RGBA", (FRAMES * STRIDE - 2, SIZE), (0, 0, 0, 0))
    frames = []
    for i in range(FRAMES):
        sheet.paste(frame(i), (i * STRIDE, 0))
        frames.append({"Offset": "16.0 30.0", "Rect": "%d 0 %d 32" % (i * STRIDE, i * STRIDE + SIZE)})
    sheet.save(os.path.join(OUT, "O_OneWayWall.png"))
    spr = {
        "Frames": frames,
        "NamedAnimations": [{"Delay": 2, "Frames": ",".join(str(i) for i in range(FRAMES)), "LoopType": 1, "Name": "Idle"}],
        "SubPositions": "",
        "Version": "Neoarc's Sprite v2.0",
    }
    with open(os.path.join(OUT, "O_OneWayWall.sprite"), "w", encoding="utf-8") as f:
        json.dump(spr, f, indent="\t")


if __name__ == "__main__":
    main()
