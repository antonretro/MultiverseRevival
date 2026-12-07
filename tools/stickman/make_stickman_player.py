#!/usr/bin/env python3
"""Stickman player art (ORIGINAL, ours, goes in data/ours). Pose-driven line art drawn at 8x and squeezed to a crisp
1-pixel line on the game's pixel grid: small = 16x16 cells, big = 16x32 cells. Frames: stand, walk1-3, jump, crouch, die.
    python -I tools/stickman/make_stickman_player.py <out.png>     # 6x preview sheet (small row above big row)
"""
import math
import sys
from pathlib import Path
from PIL import Image, ImageDraw

SS = 8
INK = (20, 20, 28, 255)
BAND = (230, 50, 50, 255)


def pose(big, name):
    """Skeleton in cell pixels: dict of head centre, neck, hip, hands, knees, feet."""
    H = 32 if big else 16
    r = 4.0 if big else 2.4                 # head radius
    leg = 10.0 if big else 4.4
    tor = 8.0 if big else 3.2
    arm = 6.5 if big else 3.6
    fy = H - 0.8                              # feet on the floor
    cx = 8.0
    hip = (cx, fy - leg)
    neck = (cx, hip[1] - tor)
    head = (cx, neck[1] - r)
    a = lambda o, ang, l: (o[0] + math.sin(math.radians(ang)) * l, o[1] + math.cos(math.radians(ang)) * l)
    p = dict(head=head, r=r, neck=neck, hip=hip, band=True)
    if name == "stand":
        p.update(hands=[a(neck, -48, arm), a(neck, 48, arm)], feet=[(cx - 2, fy), (cx + 2, fy)], knees=[a(hip, -6, leg / 2), a(hip, 6, leg / 2)])
    elif name.startswith("walk"):
        s = {"walk1": 1, "walk2": 0, "walk3": -1}[name]
        ang = 38 * s
        fa, fb = a(hip, ang, leg), a(hip, -ang, leg)
        if s == 0:
            fa, fb = (cx - 1, fy), (cx + 1, fy)
        p.update(hands=[a(neck, -ang * 1.1, arm), a(neck, ang * 1.1, arm)],
                 feet=[(fa[0], min(fy, fa[1])), (fb[0], min(fy, fb[1]))],
                 knees=[a(hip, ang * 0.5 + 10, leg / 2), a(hip, -ang * 0.5 + 10, leg / 2)])
    elif name == "jump":
        hip = (cx, fy - leg - 3)
        neck = (cx, hip[1] - tor); head = (cx, neck[1] - r)
        p.update(hip=hip, neck=neck, head=head, hands=[a(neck, -150, arm), a(neck, 150, arm)],
                 feet=[a(hip, -28, leg * 0.8), a(hip, 40, leg * 0.8)], knees=[a(hip, -50, leg / 2), a(hip, 30, leg / 2)])
    elif name == "crouch":
        drop = leg * 0.55
        hip = (cx, fy - leg + drop)
        neck = (cx + 1.5, hip[1] - tor * 0.7); head = (cx + 2.5, neck[1] - r)
        p.update(hip=hip, neck=neck, head=head, hands=[a(neck, 60, arm), a(neck, 100, arm)],
                 feet=[(cx - 3, fy), (cx + 3, fy)], knees=[(cx - 4, fy - leg * 0.45), (cx + 4, fy - leg * 0.45)])
    elif name == "die":
        hip = (cx, fy - leg - 2)
        neck = (cx, hip[1] - tor); head = (cx, neck[1] - r)
        p.update(hip=hip, neck=neck, head=head, hands=[a(neck, -130, arm), a(neck, 130, arm)],
                 feet=[a(hip, -25, leg), a(hip, 25, leg)], knees=[a(hip, -18, leg / 2), a(hip, 18, leg / 2)], x=True)
    return p


def draw(big, name):
    W, H = 16, (32 if big else 16)
    im = Image.new("RGBA", (W * SS, H * SS), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    p = pose(big, name)
    S = lambda pt: (pt[0] * SS, pt[1] * SS)
    w = int(SS * (1.1 if big else 0.95))
    def line(a, b): d.line([S(a), S(b)], fill=INK, width=w)
    line(p["neck"], p["hip"])
    for h in p["hands"]: line(p["neck"], h)
    for k, f in zip(p["knees"], p["feet"]): line(p["hip"], k); line(k, f)
    hx, hy = S(p["head"]); R = p["r"] * SS
    d.ellipse([hx - R, hy - R, hx + R, hy + R], outline=INK, width=w)
    if p.get("x"):                                        # dead: X eyes
        e = R * 0.35
        for s in (-1, 1):
            cx = hx + s * R * 0.4
            d.line([(cx - e * .5, hy - e * .5), (cx + e * .5, hy + e * .5)], fill=INK, width=int(SS * .6))
            d.line([(cx - e * .5, hy + e * .5), (cx + e * .5, hy - e * .5)], fill=INK, width=int(SS * .6))
    else:
        d.ellipse([hx + R * .15, hy - R * .25, hx + R * .15 + SS * .9, hy - R * .25 + SS * .9], fill=INK)   # eye
    if p["band"]:                                         # red headband: the one colour, so the player reads at a glance
        by = hy - R * 0.55
        d.line([(hx - R * .98, by), (hx + R * .98, by)], fill=BAND, width=int(SS * .9))
        d.line([(hx - R * .98, by), (hx - R * 1.9, by + SS * 1.4)], fill=BAND, width=int(SS * .8))
    small = im.resize((W, H), Image.BOX)
    px = small.load()
    for y in range(H):                                    # crisp: no half-transparent edge pixels
        for x in range(W):
            r_, g_, b_, a_ = px[x, y]
            px[x, y] = (r_, g_, b_, 255) if a_ >= 120 else (0, 0, 0, 0)
    return small


NAMES = ["stand", "walk1", "walk2", "walk3", "jump", "crouch", "die"]

def sheet(scale=1):
    out = Image.new("RGBA", (16 * len(NAMES), 48), (0, 0, 0, 0))
    for i, n in enumerate(NAMES):
        out.alpha_composite(draw(False, n), (16 * i, 0))
        out.alpha_composite(draw(True, n), (16 * i, 16))
    return out if scale == 1 else out.resize((out.width * scale, out.height * scale), Image.NEAREST)


if __name__ == "__main__":
    dst = Path(sys.argv[1])
    s = sheet()
    prev = Image.new("RGBA", (s.width * 6 + 20, s.height * 6 + 20), (246, 244, 236, 255))
    prev.alpha_composite(s.resize((s.width * 6, s.height * 6), Image.NEAREST), (10, 10))
    dst.parent.mkdir(parents=True, exist_ok=True)
    prev.convert("RGB").save(dst)
    print(dst, prev.size)
