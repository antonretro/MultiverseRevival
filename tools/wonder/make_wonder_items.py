#!/usr/bin/env python3
"""Wonder's items, projectiles, small effects and plants, from YOUR OWN dump, for every frame that still borrowed another game's picture.
Frame numbers, rects and anchors stay the game's. An item Wonder does not have is left empty, and the style's UnsupportedTypes hides it.

    python -I make_wonder_items.py <sheets in> <NSMBU sheets (layout only)> <new MapObject folder> <out folder>
"""
import json
import sys
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import actors  # noqa: E402
import make_wonder_blocks as B  # noqa: E402
from make_wonder_gizmos import K, actor, cut, shot  # noqa: E402

actors.RAW = HERE / "cache" / "raw"


def tint(model, part, colour, yaw=0):
    """A model whose colour sits in its material (the flower coins): its grey picture times that colour."""
    a = actor(model, part, yaw=yaw)
    return a, np.array(colour, np.float32)


class Sheet:
    def __init__(self, folder: Path, sprite, image):
        self.meta = json.loads((folder / f"{sprite}.sprite").read_text(encoding="utf-8-sig"))
        self.R = [tuple(int(float(v)) for v in f["Rect"].split()) for f in self.meta["Frames"]]
        self.px = Image.open(folder / f"{image}.png").convert("RGBA")
        two = folder / f"{image}@2x.png"
        big = Image.open(two).convert("RGBA") if two.exists() else self.px
        self.hd = big.resize((self.px.width * K, self.px.height * K), Image.LANCZOS)
        self.sprite, self.image = sprite, image

    def size(self, i):
        x0, y0, x1, y1 = self.R[i]
        return x1 - x0, y1 - y0

    def put(self, i, pic=None):
        w, h = self.size(i)
        if w <= 0 or h <= 0:
            return
        pic = Image.new("RGBA", (w * K, h * K)) if pic is None else pic if pic.size == (w * K, h * K) else pic.resize((w * K, h * K), Image.LANCZOS)
        self.hd.paste(pic, (self.R[i][0] * K, self.R[i][1] * K))
        self.px.paste(pic.resize((w, h), Image.BOX), self.R[i][:2])

    def save(self, out: Path):
        self.px.save(out / f"{self.image}.png", optimize=True)
        self.hd.save(out / f"{self.image}@2x.png", optimize=True)
        (out / f"{self.sprite}.sprite").write_text(json.dumps(self.meta, indent="\t"), encoding="utf-8")


def coloured(pic, c):
    a = np.asarray(pic).astype(np.float32)
    a[..., :3] = B.srgb(B.lin(a[..., :3] / 255) * c) * 255
    return Image.fromarray(a.clip(0, 255).astype(np.uint8), "RGBA")


def glow(w, h, turn=0.0, tail=0.0):
    """Fire: the lava's own three colours (SystemFluidLava), hot in the middle; a tail when it flies or burns."""
    cols = [np.array(B.tex_of("SystemFluidLava")[2]["SystemFluidLavaMat"][f"const_color{i}"][:3], np.float32) for i in range(3)]
    y, x = np.mgrid[0:h * K, 0:w * K].astype(np.float32)
    x, y = (x + 0.5) / (w * K) * 2 - 1, (y + 0.5) / (h * K) * 2 - 1
    t = np.arctan2(y, x)
    if tail:                                                   # a drop: round at one end, drawn out to a point at the other
        u = (y + 1) / 2
        r = np.abs(x) / np.maximum(0.10 + 0.86 * np.sin(np.clip(u, 0, 1) ** 1.35 * np.pi) ** 0.8, 0.02)
        r = np.maximum(r, np.where(u > 0.97, 2, 0))
        r = r + 0.10 * np.sin(u * 9 + turn * 6.28)
    else:
        r = np.hypot(x, y) * (1 + 0.07 * np.sin(5 * t + turn * 6.28))
        r = r + 0.10 * np.sin(2 * t + r * 5 - turn * 6.28) * (r > 0.25)
    v = np.clip(1.05 - r * 0.85, 0, 1)
    rgb = 1 - np.exp(-B.three(v[..., None], cols) * 0.55)
    return Image.fromarray((np.dstack([B.srgb(rgb), np.clip((1 - r) * 7, 0, 1)]) * 255).round().astype(np.uint8), "RGBA")


def puff(w, h, balls):
    """A cloud of smoke: soft white balls (ours: smoke is an effect in the game, not a picture)."""
    y, x = np.mgrid[0:h * K, 0:w * K].astype(np.float32)
    x, y = (x + 0.5) / (w * K), (y + 0.5) / (h * K)
    a, lum = np.zeros_like(x), np.ones_like(x)
    for cx, cy, r in balls:
        d = np.hypot((x - cx) * w / h if w > h else x - cx, y - cy if w > h else (y - cy) * h / w) / r
        inside = np.clip((1 - d) * 6, 0, 1)
        lum = np.where(inside > a * 0.99, 1 - 0.17 * np.clip((y - cy) / r * 0.7 + 0.5, 0, 1), lum)
        a = np.maximum(a, inside)
    return Image.fromarray((np.dstack([lum, lum, np.clip(lum * 1.02, 0, 1), a * 0.95]) * 255).round().astype(np.uint8), "RGBA")


def items(src, new_objects, out):
    S = Sheet(src, "Item", "ItemOverworld")
    objects = json.loads((new_objects / "MapObject.sprite").read_text(encoding="utf-8-sig"))
    big = Image.open(new_objects / "MapObject@2x.png").convert("RGBA")
    piece = lambda i: big.crop(tuple(int(v) * K for v in objects["Frames"][i]["Rect"].split()))
    for i, j in ((11, 46), (12, 48)):
        w, h = S.size(i)
        im = Image.new("RGBA", (w * K, h * K))
        p = piece(j)
        im.alpha_composite(p, ((im.width - p.width) // 2, max(0, im.height - p.height)))
        S.put(i, im)
    r8 = S.hd.crop(tuple(v * K for v in S.R[8]))
    S.put(15, r8)
    for i, yaw in ((18, 0), (19, 50), (20, 84), (21, -50)):              # the big flower coin, what a course hides three of
        w, h = S.size(i)
        a = actor("ObjectCoinWonderTip", yaw=yaw)
        S.put(i, shot(a, w, h, sit="mid", stretch=True))
    for i, yaw in ((22, 0), (23, 35), (24, 0), (25, -35)):
        S.put(i, shot(actor("ObjectKeyColor", "KeyRed", yaw=yaw), *S.size(i), sit="mid"))
    violet = (0.30, 0.06, 0.86)
    from make_wonder_hud import text
    for base, amount in ((55, 10), (59, 30), (63, 50)):                    # the violet flower coins (the game has a 10; 30 and 50 say their own number)
        for j, yaw in enumerate((0, 50, 84, -50)):
            i = base + j
            w, h = S.size(i)
            a = actor("ObjectCoinRandom10" if amount == 10 else "ObjectCoinRandom", yaw=yaw)
            pic = coloured(shot(a, w, h, sit="mid", stretch=True), np.array(violet) * 2.3)
            if amount != 10 and j == 0:
                t = text(str(amount), 64, (255, 255, 255), (226, 214, 255), stroke=7)
                t.thumbnail((int(w * K * 0.72), int(h * K * 0.6)), Image.LANCZOS)
                pic.alpha_composite(t, ((pic.width - t.width) // 2, (pic.height - t.height) // 2))
            S.put(i, pic)
    flower = actor("ItemBubbleFlower")
    S.put(49, shot(flower, *S.size(49)))                                   # (also the picture of the Bubble Flower, I_Bubble below)
    gone = [16, 17, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 36, 37, 38, 39, 40, 41, 42, 43, 44, 45, 46, 47, 48, 50, 51, 52, 53, 54, 74, 75]
    for i in gone:
        S.put(i)
    S.save(out)
    print("Item: empty (not in Wonder):", gone)


def bullets(layout, out):
    S = Sheet(layout, "Bullet", "Bullet")
    keep = {}
    for i in range(4):
        keep[i] = glow(*S.size(i), turn=i / 4)
    for i in (4, 5):
        w, h = S.size(i)
        keep[i] = glow(h, w, turn=(i - 4) / 2, tail=1).rotate(90, expand=True)
    ham = actor("EnemyBrosHammer", yaw=90)
    up = shot(ham, 20, 20, sit="mid")
    up = up.crop(up.getbbox())
    for i, deg in ((6, 0), (7, 90), (8, 180), (9, 270), (25, 0)):
        w, h = S.size(i)
        p = up.rotate(deg, expand=True)
        p.thumbnail((w * K, h * K), Image.LANCZOS)
        im = Image.new("RGBA", (w * K, h * K))
        im.alpha_composite(p, ((im.width - p.width) // 2, (im.height - p.height) // 2))
        keep[i] = im
    for i, deg in ((14, 0),):
        keep[i] = B.spikes()
    ball = shot(actor("ObjectSpikeBall"), *S.size(15), sit="mid", stretch=True)
    keep[15] = keep[16] = ball
    for i, c in ((26, (255, 255, 255)), (27, (255, 120, 235)), (28, (255, 90, 80))):   # Kamek's circle, square and triangle
        w, h = S.size(i)
        im = Image.new("RGBA", (w * K, h * K))
        d, u = ImageDraw.Draw(im), min(w, h) * K
        d.ellipse((u * .45, u * .05, u * .92, u * .5), outline=c + (255,), width=K * 3 // 2)
        d.rectangle((u * .06, u * .22, u * .4, u * .56), outline=c + (255,), width=K * 3 // 2)
        d.polygon(((u * .62, u * .58), (u * .92, u * .95), (u * .34, u * .95)), outline=c + (255,), width=K * 3 // 2)
        keep[i] = im
    for i in range(29, 35):
        w, h = S.size(i)
        keep[i] = glow(w, h, turn=(i - 29) / 6, tail=1)
    w, h = S.size(36)
    y, x = np.mgrid[0:h * K, 0:w * K].astype(np.float32)
    x, y = (x + .5) / (w * K) * 2 - 1, (y + .5) / (h * K) * 2 - 1
    r = np.hypot(x, y)
    rim = np.clip(1 - np.abs(r - 0.86) / 0.12, 0, 1)
    shine = np.clip(1 - np.hypot(x + 0.35, y + 0.4) / 0.24, 0, 1)
    a = np.clip((0.98 - r) * 9, 0, 1) * np.clip(0.28 + rim * 0.7 + shine, 0, 1)
    keep[36] = Image.fromarray((np.dstack([0.75 + 0.25 * shine, 0.86 + 0.14 * shine, np.ones_like(r), a]) * 255).clip(0, 255).astype(np.uint8), "RGBA")
    for i in range(len(S.R)):
        S.put(i, keep.get(i))
    S.save(out)


def effects(layout, out):
    S = Sheet(layout, "Effect", "EffectOverworld")
    for i, yaw in ((0, 0), (1, 50), (2, 84), (3, -50)):
        S.put(i, shot(actor("ObjectCoin", yaw=yaw), *S.size(i), sit="mid", stretch=True))
    brick = B.BLOCKS["brick"]()
    for i, (x, y) in zip(range(4, 8), ((0, 0), (32, 0), (0, 32), (32, 32))):   # a brick's four quarters, broken edges
        w, h = S.size(i)
        q = brick.crop((x, y, x + 32, y + 32)).resize((w * K, h * K), Image.LANCZOS)
        m = Image.new("L", q.size)
        W, H = q.size
        ImageDraw.Draw(m).polygon([(W * a, H * b) for a, b in ((.08, .2), (.45, .02), (.95, .12), (.88, .55), (.98, .86), (.5, .97), (.1, .82), (.2, .5))], fill=255)
        q.putalpha(m)
        S.put(i, q)
    from make_wonder_hud import text
    for i, s in zip(range(8, 15), ("1", "2", "4", "5", "8", "0", "1UP")):
        w, h = S.size(i)
        t = text(s, 80, (255, 255, 255), (255, 236, 150) if s != "1UP" else (150, 255, 130), stroke=10)
        t = t.crop(t.getbbox())
        S.put(i, t.resize((w * K, h * K), Image.LANCZOS))
    four = lambda r: [(.25, .28, r), (.72, .25, r), (.28, .74, r), (.74, .72, r)]
    for i, b in ((32, four(.10)), (33, four(.17)), (34, four(.22) + [(.5, .5, .2)]), (35, four(.27) + [(.5, .5, .32)]),
                 (36, four(.12)), (37, four(.18)), (38, four(.24) + [(.5, .5, .22)]), (39, [(.5, .5, .46)])):
        S.put(i, puff(*S.size(i), b))
    ice = B.push_ice()
    for i in range(129, 136):
        S.put(i, ice)
    for i in (43, 44, 45, 61, 62, 63):                                    # what a heap of bones flies apart into: Wonder's bone
        S.put(i, shot(actor("ObjectBulletBone"), *S.size(i), sit="mid"))
    S.put(74, shot(actor("ObjectFlowerChibi"), *S.size(74)))
    for i in range(15, 18):
        S.put(i, glow(*S.size(i), turn=i / 3))
    S.save(out)


def plants(src, out):
    """Ground decorations: the plants that are Wonder's stay; the others (NSMBU's sea, desert, snow and ghost house pieces) go."""
    S = Sheet(src, "Background", "Background")
    n = 0
    for i in list(range(140, 225)):
        S.put(i)
        n += 1
    S.save(out)
    print("Background: emptied", n)


if __name__ == "__main__":
    src, layout, objects, out = map(Path, sys.argv[1:5])
    items(src, objects, out)
    bullets(layout, out)
    effects(layout, out)
    plants(src, out)
