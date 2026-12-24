#!/usr/bin/env python3
"""The rest of Wonder's MapObject sheet, from YOUR OWN dump: after make_wonder_actors.goal() and make_wonder_objects.build() every frame
that still showed another game's picture. Rects and anchors stay (they are the game's), only the pictures change. Where Wonder has no
such object, one of its own that does the same job stands in: the axe is the Royal Seed (what ends a castle there), the goal posts are
its race gate, the bumper its pinball peg.

    python -I make_wonder_gizmos.py <MapObject folder in> <out folder>
"""
import json
import sys
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import actors  # noqa: E402
import make_wonder_actors  # noqa: E402
import make_wonder_blocks as B  # noqa: E402

actors.RAW = HERE / "cache" / "raw"
K = 4


def actor(model, part=None, yaw=0, pitch=0, hide=()):
    a = actors.Actor(model, yaw=yaw, pitch=pitch)
    if part:
        a.shapes = [s for s in a.shapes if s["model"] == part]
    a.shapes = [s for s in a.shapes if not any(h in s["material"] for h in hide)]
    return a


def cut(a, *args):
    """A picture of the model with its colour maps' own see-through parts cut out (the renderer draws cards solid): the same view drawn
    with the maps' alpha as colour, over the same view drawn white."""
    pic = a.shot(*args).convert("RGBA")
    keep = a.tex
    if all(v[..., 3].min() > 0.98 for n, v in keep.items() if "_Alb" in n):
        return pic
    lum = []
    for f in (lambda v: v[..., 3:4], lambda v: np.ones_like(v[..., 3:4])):
        a.tex = {n: np.concatenate([np.repeat(f(v), 3, -1), v[..., 3:4]], -1) if "_Alb" in n else v for n, v in keep.items()}
        lum.append(np.asarray(a.shot(*args).convert("RGB")).astype(np.float32).mean(-1))
    a.tex = keep
    out = np.asarray(pic).copy()
    m = np.clip((lum[0] / np.maximum(lum[1], 8) - 0.35) / 0.3, 0, 1)
    out[..., 3] = (out[..., 3] * m).astype(np.uint8)
    return Image.fromarray(out, "RGBA")


def shot(a, w, h, clip=None, f=0, sit="feet", stretch=False, ref=None):
    """The model in a w x h px frame at K scale; ref = (clip, frame) whose size sets the scale (so moving frames do not pump)."""
    pts = lambda c, t: np.concatenate([q[0] for q in a.parts(a.pose(c, t) if c else {})[0]])
    p = pts(*(ref or (clip, f)))
    lo, hi = p.min(0), p.max(0)
    sx, sy = (hi[0] - lo[0]) / w, (hi[1] - lo[1]) / h
    if stretch:
        big = cut(a, clip, f, (lo[0], lo[1], hi[0], hi[1]), 2 * K / min(sx, sy))
        return big.resize((w * K, h * K), Image.LANCZOS)
    s = max(sx, sy)
    cx = (lo[0] + hi[0]) / 2
    y0 = lo[1] if sit == "feet" else (lo[1] + hi[1]) / 2 - s * h / 2
    return cut(a, clip, f, (cx - s * w / 2, y0, cx + s * w / 2, y0 + s * h), 2 * K / s).resize((w * K, h * K), Image.LANCZOS)


def tex(model, name):
    return B.tex_of(model)[1][name].convert("RGBA")


def belt(cap, phase):
    """A conveyor tile (ObjectBeltConveyor): its top band is one tile wide and half a tile high; the ends are rounded, with its screw."""
    t = tex("ObjectBeltConveyor", "ObjectBeltConveyorBodyUeMat_Alb")
    band = t.crop((0, 0, 512, 256)).resize((16 * K, 8 * K), Image.LANCZOS)
    arrows = tex("ObjectBeltConveyor", "ObjectBeltConveyorBodyUeMat_Emi").convert("L").crop((0, 0, 512, 256)).resize((16 * K, 8 * K), Image.LANCZOS)
    a = np.asarray(band).astype(np.float32)
    e = np.asarray(arrows).astype(np.float32)[..., None] / 255
    a[..., :3] = a[..., :3] * (1 - 0.35 * e) + np.array((120, 235, 120)) * 0.35 * e       # const_color0 = green
    a[..., 3] = 255
    band = Image.fromarray(np.roll(a.clip(0, 255).astype(np.uint8), -phase * 2 * K, 1), "RGBA")
    im = Image.new("RGBA", (16 * K, 16 * K))
    im.paste(band, (0, 0))
    im.paste(band.transpose(Image.ROTATE_180), (0, 8 * K))
    if cap:
        m = Image.new("L", (32 * K, 16 * K))
        ImageDraw.Draw(m).rounded_rectangle((0, 0, 32 * K - 1, 16 * K - 1), 8 * K, fill=255)
        im.putalpha(m.crop((0, 0, 16 * K, 16 * K) if cap == "L" else (16 * K, 0, 32 * K, 16 * K)))
        neji = t.crop((310, 310, 460, 460)).resize((6 * K, 6 * K), Image.LANCZOS)
        im.alpha_composite(neji, (5 * K, 5 * K))
    return im


def vine():
    """Wonder's climbing vine (ObjectBlockTsuru): body, its lower end, and the leaves; lit like the blocks."""
    body, end = (tex("ObjectBlockTsuru", f"BlockTsuru{n}Mat_Alb") for n in ("Body", "BodyEnd"))
    leaf = tex("ObjectBlockTsuru", "BlockTsuruLeafMat_Alb")
    leaf = leaf.crop((0, 0, 128, 128)).resize((7 * K, 7 * K), Image.LANCZOS)

    def lit(im, w, h):
        im = im.resize((w * K, h * K), Image.LANCZOS)
        a = np.asarray(im).astype(np.float32)
        x = np.linspace(-1, 1, w * K)[None, :, None]
        a[..., :3] = a[..., :3] * (1.12 - 0.35 * x)
        return Image.fromarray(a.clip(0, 255).astype(np.uint8), "RGBA")

    def with_leaf(im, x, y, flip):
        im.alpha_composite(leaf.transpose(Image.FLIP_LEFT_RIGHT) if flip else leaf, (x * K, y * K))
        return im
    return body, end, lit, with_leaf


def build(src: Path, out: Path):
    meta = json.loads((src / "MapObject.sprite").read_text(encoding="utf-8-sig"))
    R = [tuple(map(int, f["Rect"].split())) for f in meta["Frames"]]
    O = [tuple(map(float, f["Offset"].split())) for f in meta["Frames"]]
    px, hd = (Image.open(src / f"MapObject{s}.png").convert("RGBA") for s in ("", "@2x"))
    size = lambda i: (R[i][2] - R[i][0], R[i][3] - R[i][1])
    art = {}

    def put(ids, make):
        for i in ids:
            w, h = size(i)
            art[i] = make(i, w, h)

    lift = actor("ObjectLiftNormal")                                       # 3 tiles long: its ends and its middle
    bar = shot(lift, 48, 16, stretch=True)
    put((8, 9, 10, 11), lambda i, w, h: bar.crop({8: (0, 0, 32, 64), 9: (64, 0, 96, 64), 10: (160, 0, 192, 64), 11: (64, 0, 128, 64)}[i]).resize((w * K, h * K), Image.LANCZOS))
    rope = lambda i, w, h: Image.new("RGBA", (w * K, h * K), (236, 236, 236, 255))
    put((12, 13), rope)
    peg = shot(actor("ObjectPachinkoNail"), 9, 9, stretch=True)

    def pulley(i, w, h):
        im = Image.new("RGBA", (w * K, h * K))
        x = 0 if i == 14 else w - 2
        im.paste((236, 236, 236, 255), (x * K, 4 * K, (x + 2) * K, h * K))
        im.alpha_composite(B.chamfer(peg, 0.29), (0, 0))
        return im
    put((14, 15), pulley)

    spring = actor("ObjectBlockSpring")                                    # Wonder's blue spring, squeezed to the frame like the old one
    put(range(16, 22), lambda i, w, h: shot(spring, w, h, stretch=True))
    put(range(22, 26), lambda i, w, h: shot(spring, h, w, stretch=True).rotate(90, expand=True))

    def deck(i, w, h):
        im = Image.new("RGBA", (w * K, h * K))
        im.alpha_composite(B.bridge(0).resize((16 * K, 16 * K), Image.LANCZOS))
        return im
    put((26,), deck)
    seed = actor("ItemGrandSeed")
    ref = ("Wait", 0)
    put((28, 29, 30, 66, 67, 68), lambda i, w, h: shot(seed, w, h, "Wait", {29: 12, 30: 24, 67: 12, 68: 24}.get(i, 0), ref=ref))
    put((33,), lambda i, w, h: shot(actor("NpcKinopioCaptain", yaw=0), w, h))
    peach = actor("PlayerPeachSuper", yaw=30)
    clip = next(c for c in ("Wait", "WaitNormal", "Idle") if c in peach.anim.by_name)
    put((34, 35), lambda i, w, h: shot(peach, w, h, clip, 0))

    def flag(symbol, i, w, h, f, clip="Wait"):
        a = actor("ObjectFlagMiddle", yaw=-90)
        for m in a.tex:
            if m.startswith("FlagMiddleSymbolMat_Alb.") and m.endswith(f".{symbol}"):
                keep = a.tex[m]
        for m in list(a.tex):
            if m.startswith("FlagMiddleSymbolMat_Alb."):
                a.tex[m] = keep
        q = np.concatenate([v[0] for v in a.parts({})[0]])
        s = (q[:, 1].max() - q[:, 1].min()) / (h - 1)
        ax = O[i][0]
        pole = 0.0                                                         # the pole stands on the anchor, the cloth beside it
        return a.shot(clip, f, (pole - ax * s, q[:, 1].min(), pole + (w - ax) * s, q[:, 1].min() + h * s), 2 * K / s).convert("RGBA").resize((w * K, h * K), Image.LANCZOS)
    n = actor("ObjectFlagMiddle").frames("Wait")

    def wave(im, phase, x0, amount=0.9):                                   # the cloth ripples; its first column stays on the pole
        a = np.asarray(im)
        out_a = a.copy()
        for x in range(x0, a.shape[1]):
            d = (x - x0) / max(a.shape[1] - x0, 1)
            out_a[:, x] = np.roll(a[:, x], int(round(np.sin(d * 5 - phase * 2 * np.pi) * amount * K * d)), 0)
        return Image.fromarray(out_a, "RGBA")
    still = {}

    def check(symbol, i, w, h, phase, f=0):
        key = (symbol, w, h, O[i], f)
        if key not in still:
            still[key] = flag(symbol, i, w, h, f)
        return wave(still[key], phase, int((O[i][0] + 1) * K))
    put(range(36, 39), lambda i, w, h: check(0, i, w, h, (i - 36) / 3))
    put(range(39, 42), lambda i, w, h: check(0, i, w, h, 0, n * (0.12 + 0.11 * (i - 39))))
    put(range(42, 46), lambda i, w, h: check(1, i, w, h, (i - 42) / 4))

    def goal(part, symbol, w, h):
        a = actor("ObjectGoalFlag", part)
        pick = a.tex[f"GoalFlagMat_Alb.{symbol}"]
        for m in list(a.tex):
            if m.startswith("GoalFlagMat_Alb"):
                a.tex[m] = pick
        return shot(a, w, h, stretch=True)
    put((3, 4), lambda i, w, h: goal("GoalFlagKoopa", 0, w, h))
    put(range(85, 89), lambda i, w, h: wave(goal("GoalFlagPlayer", 2, w, h).transpose(Image.FLIP_LEFT_RIGHT), (i - 85) / 4, 0).transpose(Image.FLIP_LEFT_RIGHT))

    def star(i, w, h):                                                     # over the goal house: Wonder's own star flag, on a short pole
        im = Image.new("RGBA", (w * K, h * K))
        im.paste((236, 236, 236, 255), (0, 0, 2 * K, h * K))
        cloth = goal("GoalFlagPlayer", 14, w - 2, h - 5).transpose(Image.FLIP_LEFT_RIGHT)
        im.alpha_composite(wave(cloth, (i - 5) / 3, 0), (2 * K, 0))
        return im
    put((5, 6, 7), star)
    pole = {p: actor("ObjectGoalPole", hide=()) for p in "MT"}
    for p, a in pole.items():
        a.shapes = [m for m in a.shapes if f"GoalPole{p}" in m["material"] + m["shape"] + m["model"]] or a.shapes
    put((0,), lambda i, w, h: shot(pole["M"], w, h, stretch=True))
    put((1,), lambda i, w, h: shot(pole["T"], w, h, stretch=True))
    button = actor("ObjectSwitch")

    def p_switch(i, w, h):
        im = shot(button, w, h, stretch=True)
        if h > 10:
            from make_wonder_objects import _p_mark
            im = _p_mark(im)
        return im
    put((54, 55, 56), p_switch)
    put((116,), lambda i, w, h: shot(lift, w, h, stretch=True))
    arrow = actor("ObjectYajirushi", "ObjectYajirushi")
    put((64, 65), lambda i, w, h: shot(arrow, w, h))

    body, end, lit, leafy = vine()
    head = actor("ObjectBlockTsuru")

    def top(i, w, h):
        p = np.concatenate([q[0] for q in head.parts({})[0]])
        y1 = p[:, 1].max()
        return cut(head, None, 0, (-0.5, y1 - 14 / 13, 0.5, y1), 13 * 2 * K).resize((w * K, h * K), Image.LANCZOS)
    put((46, 47), top)
    put((48, 49), lambda i, w, h: leafy(lit(body, w, h), 0 if i == 48 else 6, 5, i == 49))
    put((50, 51), lambda i, w, h: leafy(lit(body.crop((0, 0, 256, 240)), w, h), 6 if i == 50 else 0, 3, i == 50))

    sign = actor("ObjectYajirushi", "ObjectYajirushi")
    board = shot(sign, 24, 24, stretch=True)

    def wall(i, w, h):                                                     # one-way wall: Wonder's hard block, two high, with its arrow
        im = Image.new("RGBA", (w * K, h * K))
        hard = B.BLOCKS["hard"]().resize((16 * K, 16 * K), Image.LANCZOS)
        for x in (0, 16):
            for y in (2, 18):
                im.alpha_composite(hard, (x * K, y * K))
        im.alpha_composite(board, (4 * K, 6 * K))
        return im
    put(range(69, 74), wall)
    put((75,), lambda i, w, h: shot(actor("ObjectWireSling"), w, h, stretch=True))

    gate = {s: actor("ObjectRaceGoalGate", f"ObjectRaceGoalGate{s}") for s in ("Back", "Front")}
    strip = {s: shot(a, 16, 16 * 5, stretch=True) for s, a in gate.items()}
    for s, cap, post in (("Back", 76, 77), ("Front", 78, 79)):
        put((cap,), lambda i, w, h, s=s: strip[s].crop((0, 0, 16 * K, 9 * K)))
        put((post,), lambda i, w, h, s=s: strip[s].crop((0, 24 * K, 16 * K, 40 * K)))
    put((80,), lambda i, w, h: bar.crop((0, 0, 192, 64)).resize((w * K, h * K), Image.LANCZOS))

    # the goal house (the Poplin house at the end of W1-1), standing on its own floor
    home = actor("ObjectGoalToride", "ObjectGoalNPCHouse", pitch=make_wonder_actors.PITCH)
    put((81,), lambda i, w, h: shot(home, w, h))
    # the piece in front of Mario as he walks in: the same house, not another castle
    x0, y0, _, _ = R[81]
    dx, dy = O[81][0] - O[82][0], O[81][1] - O[82][1]

    def front(i, w, h):
        house = art[81]
        im = Image.new("RGBA", (w * K, h * K))
        im.paste(house, (int(-dx * K), int(-dy * K)))
        cut = int((O[82][0] + 4) * K)
        im.paste((0, 0, 0, 0), (0, 0, cut, h * K))
        return im
    put((82,), front)
    for f in range(8):
        art[89 + f], art[97 + f], art[105 + f] = belt("L", f), belt(None, f), belt("R", f)
    if size(104)[1] == 17:
        im = Image.new("RGBA", (16 * K, 17 * K))
        im.paste(art[104], (0, 0))
        art[104] = im
    put((113,), lambda i, w, h: shot(actor("ObjectBurner", "Burner"), w, h, stretch=True))
    nail = B.chamfer(shot(actor("ObjectPachinkoNail"), 48, 48, stretch=True), 0.29)

    def bump(i, w, h):
        a = np.asarray(nail.resize((w * K, h * K), Image.LANCZOS)).astype(np.float32)
        if i == 115:
            a[..., :3] = a[..., :3] * 0.7 + 90
        return Image.fromarray(a.clip(0, 255).astype(np.uint8), "RGBA")
    put((114, 115), bump)

    cloud = B.BLOCKS["cloud"]()

    def cloud_lift(i, w, h):
        im = Image.new("RGBA", (w * K, h * K))
        for x in range(3):
            im.alpha_composite(cloud.resize((17 * K, 16 * K), Image.LANCZOS), (x * 16 * K, 0))
        return im
    put((129,), cloud_lift)
    capsule = actor("ItemHatenaCapsule")
    ball = shot(capsule, 16, 16, sit="mid")

    def lamp(i, w, h):
        a = np.asarray(ball.resize((w * K, h * K), Image.LANCZOS)).astype(np.float32)
        if i == 131:
            a[..., :3] *= 0.45
        return Image.fromarray(a.clip(0, 255).astype(np.uint8), "RGBA")
    put((130, 131), lamp)
    one = src / "O_OneWayWall.sprite"                                      # the one-way wall's own sheet: the same block and arrow
    if one.exists():
        om = json.loads(one.read_text(encoding="utf-8-sig"))
        op = Image.open(src / "O_OneWayWall.png")
        sheet = Image.new("RGBA", (op.width * K, op.height * K))
        for f in om["Frames"]:
            r = tuple(map(int, f["Rect"].split()))
            sheet.paste(wall(69, 32, 36).crop((0, 2 * K, 32 * K, 34 * K)), (r[0] * K, r[1] * K))
        sheet.save(out / "O_OneWayWall@2x.png")
        sheet.resize(op.size, Image.BOX).save(out / "O_OneWayWall.png")
    dots = B.flat("BlockDottedLine", "BlockDottedLineMat")

    def ghost_door(i, w, h):                                               # the editor's outline of a door that is not there yet
        im = dots.resize((w * K, h * K), Image.LANCZOS)
        if i == 124:
            key = shot(actor("ObjectKeyColor", "KeyRed"), 10, 10, "Wait", 0, sit="mid")
            im.alpha_composite(key, (3 * K, 11 * K))
        return im
    put((120, 124), ghost_door)

    k2 = hd.width // px.width
    hd = hd.resize((px.width * K, px.height * K), Image.LANCZOS) if k2 != K else hd
    for i, pic in art.items():
        x0, y0, x1, y1 = R[i]
        w, h = x1 - x0, y1 - y0
        pic = pic if pic.size == (w * K, h * K) else pic.resize((w * K, h * K), Image.LANCZOS)
        hd.paste(pic, (x0 * K, y0 * K))
        px.paste(pic.resize((w, h), Image.BOX), (x0, y0))
    out.mkdir(parents=True, exist_ok=True)
    px.save(out / "MapObject.png", optimize=True)
    hd.save(out / "MapObject@2x.png", optimize=True)
    (out / "MapObject.sprite").write_text(json.dumps(meta, indent="\t"), encoding="utf-8")
    left = [i for i in range(len(R)) if i not in art and px.crop(R[i]).getbbox()] if len(R) else []
    print(f"MapObject: {len(art)} frames drawn; kept from the earlier Wonder scripts: {left}")


if __name__ == "__main__":
    build(Path(sys.argv[1]), Path(sys.argv[2]))
