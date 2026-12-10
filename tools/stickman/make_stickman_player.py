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
SKIN = INK                                       # solid black head, like a traditional stickman


def pose(big, name):
    """Skeleton in cell pixels: dict of head centre, neck, hip, hands, knees, feet."""
    H = 32 if big else 16
    r = 4.0 if big else 3.0                 # head radius
    leg = 10.0 if big else 4.6
    tor = 8.0 if big else 2.6
    arm = 6.5 if big else 3.4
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
        # Facing right like every other frame: the front arm punches up and forward, the back arm swings down behind, the
        # front knee is raised forward and the back leg trails. The hands stay clear of the solid head (at +-150 they sat
        # inside it and the arms vanished, Beta 6 #26); both knees bend forward (the back knee used to point backwards).
        p.update(hip=hip, neck=neck, head=head, hands=[a(neck, 100, arm), a(neck, -60, arm)],
                 knees=[a(hip, 75, leg / 2), a(hip, -18, leg / 2)],
                 feet=[(cx + 4.6, hip[1] + leg * 0.75), a(hip, -32, leg * 0.95)])
    elif name == "crouch":
        drop = leg * 0.55
        hip = (cx, fy - leg + drop)
        neck = (cx + 1.5, hip[1] - tor * 0.7); head = (cx + 2.5, neck[1] - r)
        p.update(hip=hip, neck=neck, head=head, hands=[a(neck, 60, arm), a(neck, 100, arm)],
                 feet=[(cx - 3, fy), (cx + 3, fy)], knees=[(cx - 4, fy - leg * 0.45), (cx + 4, fy - leg * 0.45)])
    elif name == "skid":
        neck = (cx - 2.0, hip[1] - tor); head = (cx - 3.0, neck[1] - r)
        p.update(neck=neck, head=head, hands=[a(neck, 40, arm), a(neck, 80, arm)],
                 feet=[(cx + 1, fy), (cx + 5, fy)], knees=[a(hip, 8, leg / 2), a(hip, 26, leg / 2)])
    elif name in ("climb1", "climb2"):
        # Seen from behind, hugging the vine: one hand reaching high, the other low, the opposite knee drawn up. The elbows
        # bend outward so both arms clear the big round head (straight arms were hidden behind it and he seemed to stand).
        f = 1 if name == "climb1" else -1
        up = lambda side: side == -f                       # climb1: left hand high
        sides = (-1, 1)
        p.update(elbows=[(cx + k * 5.5, neck[1] + (-1 if up(k) else 3)) for k in sides],
                 hands=[(cx + k * 6.5, neck[1] + (-7 if up(k) else -1)) for k in sides],
                 knees=[(cx + k * 5.0, hip[1] + (4 if up(k) else 2)) for k in sides],
                 feet=[(cx + k * 2.5, fy - (0 if up(k) else 3)) for k in sides])
    elif name == "die":
        hip = (cx, fy - leg - 2)
        neck = (cx, hip[1] - tor); head = (cx, neck[1] - r)
        p.update(hip=hip, neck=neck, head=head, hands=[a(neck, -130, arm), a(neck, 130, arm)],
                 feet=[a(hip, -25, leg), a(hip, 25, leg)], knees=[a(hip, -18, leg / 2), a(hip, 18, leg / 2)], x=True)
    return p


def _line(px, a, b, col):
    """Bresenham on the 16x16 grid: a clean 1-pixel line, never doubled up."""
    (x0, y0), (x1, y1) = a, b
    dx, dy = abs(x1 - x0), -abs(y1 - y0)
    sx, sy = (1 if x0 < x1 else -1), (1 if y0 < y1 else -1)
    err = dx + dy
    while True:
        if 0 <= x0 < 16 and 0 <= y0 < 16: px[x0, y0] = col
        if (x0, y0) == (x1, y1): break
        e2 = 2 * err
        if e2 >= dy: err += dy; x0 += sx
        if e2 <= dx: err += dx; y0 += sy


# Small figure (16x16): head ring 5x5 at (hx, hy), neck/body/limbs as integer lines. (neck, hip, hands, knees->feet, head)
SMALL = {
    "stand":  dict(h=(7, 4), hip=(7, 11), hands=[(4, 10), (10, 10)], legs=[((5, 13), (5, 15)), ((9, 13), (9, 15))]),
    "walk1":  dict(h=(7, 4), hip=(7, 11), hands=[(5, 11), (10, 9)], legs=[((4, 13), (3, 15)), ((9, 12), (11, 14))]),
    "walk2":  dict(h=(7, 4), hip=(7, 11), hands=[(6, 11), (8, 11)], legs=[((6, 13), (6, 15)), ((8, 13), (8, 15))]),
    "walk3":  dict(h=(7, 4), hip=(7, 11), hands=[(10, 11), (4, 9)], legs=[((10, 13), (11, 15)), ((5, 12), (3, 14))]),
    # jump: faces right like the walk; front arm up and forward, back arm down behind (both clear of the head ring), front
    # knee raised forward with the shin hanging down, back leg trailing (Beta 6 #26: it read as jumping backwards).
    "jump":   dict(h=(7, 3), hip=(7, 10), hands=[(11, 6), (4, 9)], legs=[((10, 11), (10, 13)), ((6, 12), (4, 14))]),
    "crouch": dict(h=(8, 7), hip=(8, 12), hands=[(5, 12), (11, 11)], legs=[((11, 13), (11, 15)), ((5, 13), (5, 15))]),
    "die":    dict(h=(7, 3), hip=(7, 10), hands=[(3, 6), (11, 6)], legs=[((5, 12), (4, 14)), ((9, 12), (10, 14))], x=True),
    "skid":   dict(h=(5, 4), hip=(7, 11), hands=[(9, 9), (11, 11)], legs=[((8, 13), (8, 15)), ((11, 13), (12, 15))]),
    "climb1": dict(h=(7, 4), hip=(7, 11), elbows=[(3, 8), (11, 10)], hands=[(2, 3), (12, 7)], legs=[((4, 13), (5, 15)), ((10, 12), (9, 13))]),
    "climb2": dict(h=(7, 4), hip=(7, 11), elbows=[(3, 10), (11, 8)], hands=[(2, 7), (12, 3)], legs=[((4, 12), (5, 13)), ((10, 13), (9, 15))]),
}


def draw_small(name, band=BAND):
    im = Image.new("RGBA", (16, 16), (0, 0, 0, 0))
    px = im.load()
    p = SMALL[name]
    hx, hy = p["h"]
    for dx, dy in ((-1, -2), (0, -2), (1, -2), (-2, -1), (2, -1), (-2, 0), (2, 0), (-2, 1), (2, 1), (-1, 2), (0, 2), (1, 2)):
        px[hx + dx, hy + dy] = INK
    for dx in (-1, 0, 1):                                           # face: skin inside the outline
        for dy in (-1, 0, 1): px[hx + dx, hy + dy] = SKIN
    neck = (hx if name != "crouch" else hx, hy + 3)
    hip = p["hip"]
    _line(px, neck, hip, INK)
    sh = (neck[0] + (hip[0] - neck[0]) // 4, neck[1] + 1)
    for i, h in enumerate(p["hands"]):
        if "elbows" in p: _line(px, sh, p["elbows"][i], INK); _line(px, p["elbows"][i], h, INK)
        else: _line(px, sh, h, INK)
    for k, f in p["legs"]: _line(px, hip, k, INK); _line(px, k, f, INK)
    for dx in (-2, -1, 0, 1, 2): px[hx + dx, hy - 1] = band        # headband across the forehead
    px[hx - 3, hy] = band; px[hx - 4, hy + 1] = band                # its tail
    if p.get("x"):
        for dx, dy in ((-1, 0), (1, 0), (0, 1), (-1, 2), (1, 2)): px[hx + dx, hy + dy - 1] = INK
    else:
        px[hx + 1, hy] = INK                                        # eye
    return im


def draw(big, name, band=BAND):
    if not big: return draw_small(name, band)
    W, H = 16, (32 if big else 16)
    im = Image.new("RGBA", (W * SS, H * SS), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    p = pose(big, name)
    S = lambda pt: (pt[0] * SS, pt[1] * SS)
    w = int(SS * (1.1 if big else 0.95))
    def line(a, b): d.line([S(a), S(b)], fill=INK, width=w)
    line(p["neck"], p["hip"])
    for i, h in enumerate(p["hands"]):
        if "elbows" in p: line(p["neck"], p["elbows"][i]); line(p["elbows"][i], h)
        else: line(p["neck"], h)
    for k, f in zip(p["knees"], p["feet"]): line(p["hip"], k); line(k, f)
    hx, hy = S(p["head"]); R = p["r"] * SS
    d.ellipse([hx - R, hy - R, hx + R, hy + R], fill=SKIN, outline=INK, width=w)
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
        d.line([(hx - R * .98, by), (hx + R * .98, by)], fill=band, width=int(SS * .9))
        d.line([(hx - R * .98, by), (hx - R * 1.9, by + SS * 1.4)], fill=band, width=int(SS * .8))
    small = im.resize((W, H), Image.BOX)
    px = small.load()
    for y in range(H):                                    # crisp: no half-transparent edge pixels
        for x in range(W):
            r_, g_, b_, a_ = px[x, y]
            if a_ < 120: px[x, y] = (0, 0, 0, 0); continue
            # snap to the three drawing colours so the skin / headband / ink never blend into each other
            px[x, y] = min((INK, SKIN, band), key=lambda c: (c[0] - r_) ** 2 + (c[1] - g_) ** 2 + (c[2] - b_) ** 2)
    if name in GROUNDED:                                  # feet on the cell's last row: no gap under a standing Big Stickman (row 105)
        bb = small.getbbox()
        if bb and bb[3] < H:
            moved = Image.new("RGBA", small.size, (0, 0, 0, 0))
            moved.paste(small, (0, H - bb[3]))
            small = moved
    return small


GROUNDED = {"stand", "walk1", "walk2", "walk3", "crouch", "skid"}   # drawn standing on the ground (jump / die / climb hang in the air)
NAMES =["stand", "walk1", "walk2", "walk3", "jump", "crouch", "die", "skid", "climb1", "climb2"]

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
