"""Sketchbook Valley: our own live 3D world for the Stickman style (made from scratch here, no game's assets).

A desk of art supplies drawn with ink: folded paper hills, pencils and crayons for trees, books for cliffs, a ruler fence,
a paper river with boats, paper planes. Colours and pencil ticks are those of the style's own tiles.

usage: python -I tools/world3d/sketchbook_valley.py [out.mvb3]
Units: tiles; x right, y up, z = 0 the play plane, the world starts at z = -5 (LevelViewer::kGroundDepth3d).
"""
import io
import math
import os
import random
import struct
import sys

from PIL import Image, ImageDraw

OUT = 'data/ours/Resources/GameThemes/Stickman/Backdrop3D/Overworld.mvb3'
WIDTH = 160.0   # tiles until the world repeats
INK, TAN, GREEN, ORANGE, BLUE = (20, 20, 28), (237, 221, 190), (150, 216, 150), (240, 178, 140), (200, 226, 246)
YELLOW, RED, WHITE, WOOD, PINK, GREY = (250, 218, 94), (232, 92, 84), (252, 250, 244), (232, 196, 148), (244, 160, 176), (206, 200, 190)
DEEP, TEAL, LILAC = (96, 176, 120), (112, 176, 214), (190, 172, 226)
rnd = random.Random(12)


def sheet(colour, ticks=0, size=64, lines=None, grain=3):
    """A sheet of paper: a little grain, the style's pencil ticks, optional ruled lines."""
    r = random.Random(str((colour, ticks, lines)))
    im = Image.new('RGB', (size, size), colour)
    px = im.load()
    for y in range(size):
        for x in range(size):
            g = r.randint(-grain, grain)
            px[x, y] = tuple(max(0, min(255, c + g)) for c in px[x, y])
    d = ImageDraw.Draw(im)
    if lines:
        step, lc = lines
        for y in range(step // 2, size, step):
            d.line([(0, y), (size, y)], fill=lc)
    n = math.ceil(math.sqrt(ticks))
    cells = [(i, j) for i in range(n) for j in range(n)]             # one tick a cell: no clumps that repeat
    for i, j in r.sample(cells, ticks):
        x, y = int((i + r.uniform(.1, .6)) * size / n), int((j + r.uniform(.4, .9)) * size / n)
        d.line([(x, y), (x + 3, y - 3)], fill=INK, width=1)
    return im


def ruler():
    im = sheet(YELLOW, size=64)
    d = ImageDraw.Draw(im)
    for i in range(8):
        d.line([(i * 8 + 1, 0), (i * 8 + 1, 34 if i % 4 == 0 else 18)], fill=INK, width=2)
    return im


def blocks(colour, gap):
    im = sheet(colour)
    d = ImageDraw.Draw(im)
    for y in range(0, 64, 32):
        d.line([(0, y), (63, y)], fill=gap, width=2)
        for x in range(0, 64, 32):
            d.line([((x + y // 2) % 64, y), ((x + y // 2) % 64, y + 31)], fill=gap, width=2)
    return im


TEX = {'top': sheet(GREEN, 7), 'fill': sheet(TAN, 24), 'hard': blocks(GREY, INK), 'brick': blocks(ORANGE, INK),
       'ruler': ruler(), 'pages': sheet(WHITE, lines=(6, (190, 186, 178))), 'river': sheet(BLUE, 5, lines=(16, WHITE)),
       'note': sheet(WHITE, lines=(12, (150, 190, 226)))}
FLAT = {'ink': INK, 'tan': TAN, 'green': GREEN, 'deep': DEEP, 'orange': ORANGE, 'yellow': YELLOW, 'red': RED, 'white': WHITE, 'wood': WOOD,
        'pink': PINK, 'grey': GREY, 'teal': TEAL, 'lilac': LILAC, 'blue': BLUE}
TEX.update({k: sheet(c, size=16, grain=4 if k != 'ink' else 0) for k, c in FLAT.items()})
# Further back = nearer to the paper's own colour, so coins, blocks and enemies stand out: (behind this z, share of paper).
PAPER = (247, 244, 236)
FADE = ((-53, .66), (-36, .56), (-18, .44), (-8, .20))


def fade(z):
    return next((k for limit, k in FADE if z < limit), 0)


def faded(tex, z):
    """The picture for a piece at depth z: the same one mixed with paper."""
    share = fade(z)
    if not share or (tex == 'top' and z > -18):                      # the near bank goes on from the level's own grass
        return tex
    if tex == 'ink':
        share *= .8                                                  # the drawing stays a drawing
    name = f'{tex}~{round(share * 100)}'
    if name not in TEX:
        TEX[name] = Image.blend(TEX[tex], Image.new('RGB', TEX[tex].size, PAPER), share)
    return name




class Model:
    def __init__(self):
        self.parts = {}

    def poly(self, tex, pts, uv=None, shade=None):
        """A flat polygon lit by its own angle; uv: per corner, or a size in tiles for one repeat of the picture."""
        a, b, c = pts[0], pts[1], pts[2]
        u, v = [b[i] - a[i] for i in range(3)], [c[i] - a[i] for i in range(3)]
        n = [u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0]]
        size = math.sqrt(sum(k * k for k in n)) or 1
        n = [k / size for k in n]
        if n[2] < -1e-6 or (abs(n[2]) <= 1e-6 and n[1] < 0):      # the camera looks along -z: light the side it sees
            n = [-k for k in n]
        s = shade if shade is not None else 168 + 87 * max(0.0, 0.50 * n[0] + 0.70 * n[1] + 0.51 * n[2])
        s = int(max(0, min(255, s)))
        if uv is None or isinstance(uv, (int, float)):
            k = 1 / (uv or 4)
            flat = abs(n[1]) > 0.8
            uv = [((p[0] + (0 if abs(n[0]) < 0.8 else p[2])) * k, (p[2] if flat else -p[1]) * k) for p in pts]
        depth = sum(p[2] for p in pts) / len(pts)
        if shade is None:
            s = int(s + (255 - s) * fade(depth) * .8)                # shadows soften too, else far paper turns grey
        tex = faded(tex, depth)
        verts, idx = self.parts.setdefault(tex, ([], []))
        base = len(verts)
        for p, t in zip(pts, uv):
            verts.append((p, struct.pack('<12f4B', *p, 0, 0, 1, 1, 0, 0, 1, *t, s, s, s, 255)))
        for i in range(1, len(pts) - 1):
            idx += [base, base + i, base + i + 1]

    def ink(self, p, q, w=0.09):
        """An ink line: a ribbon that faces the camera, a touch in front of its edge."""
        dx, dy = q[0] - p[0], q[1] - p[1]
        size = math.hypot(dx, dy)
        w *= 1 + max(0, -p[2] - 5) * 0.018                          # far lines keep some weight
        nx, ny = ((-dy / size, dx / size) if size > 1e-4 else (0, 1))
        nx, ny, lift = nx * w / 2, ny * w / 2, 0.06
        self.poly('ink', [(p[0] - nx, p[1] - ny, p[2] + lift), (q[0] - nx, q[1] - ny, q[2] + lift), (q[0] + nx, q[1] + ny, q[2] + lift),
                          (p[0] + nx, p[1] + ny, p[2] + lift)], shade=255)

    def box(self, x, y, z, w, h, d, front, side=None, top=None, turn=0.0, uv=4, line=0.09):
        """x, z: the middle; y: the bottom; turn: about the upright axis (radians)."""
        c, s = math.cos(turn), math.sin(turn)
        def at(i, j, k):
            a, b = (i - .5) * w, (k - .5) * d
            return (x + a * c + b * s, y + j * h, z - a * s + b * c)
        P = {(i, j, k): at(i, j, k) for i in (0, 1) for j in (0, 1) for k in (0, 1)}
        for tex, q in ((front, [(0, 0, 1), (1, 0, 1), (1, 1, 1), (0, 1, 1)]), (side or front, [(1, 0, 1), (1, 0, 0), (1, 1, 0), (1, 1, 1)]),
                       (side or front, [(0, 0, 1), (0, 0, 0), (0, 1, 0), (0, 1, 1)]), (top or side or front, [(0, 1, 1), (1, 1, 1), (1, 1, 0), (0, 1, 0)])):
            self.poly(tex, [P[k] for k in q], uv)
        for a, b in ((0, 0, 1), (1, 0, 1)), ((1, 0, 1), (1, 1, 1)), ((1, 1, 1), (0, 1, 1)), ((0, 1, 1), (0, 0, 1)), ((1, 1, 1), (1, 1, 0)), \
                ((0, 1, 1), (0, 1, 0)), ((0, 1, 0), (1, 1, 0)), ((1, 0, 0), (1, 1, 0)), ((0, 0, 0), (0, 1, 0)):
            self.ink(P[a], P[b], line)

    def stick(self, x, y, z, n, rings, lean=0.0, line=0.08):
        """A many-sided stick; rings: (height, radius, texture of the piece above). lean: x per unit of height."""
        def at(i, h, r):
            a = 2 * math.pi * (i + .5) / n
            return (x + lean * h + r * math.cos(a), y + h, z + r * math.sin(a))
        for (h0, r0, tex), (h1, r1, _) in zip(rings, rings[1:]):
            for i in range(n):
                q = [at(i, h0, r0), at(i + 1, h0, r0), at(i + 1, h1, r1), at(i, h1, r1)]
                if math.sin(2 * math.pi * (i + 1) / n) > -0.3:         # the back is never seen
                    self.poly(tex, q if r1 > 0.01 else q[:3])
            if h0 > 0 or r1 != r0:
                for i in range(n):
                    if math.sin(2 * math.pi * (i + 1) / n) > 0.05:
                        self.ink(at(i, h0, r0), at(i + 1, h0, r0), line)
            for side in (-1, 1):
                self.ink((x + lean * h0 + side * r0, y + h0, z), (x + lean * h1 + side * r1, y + h1, z), line * 1.3)

    def fold(self, x, y, z, w, h, tex, cap=None, seed=0):
        """A folded paper hill: a peak, a ridge to the front, creases to both sides."""
        r = random.Random(seed)
        px, base = x + r.uniform(-.12, .12) * w, y - 1.0
        peak = (px, y + h, z)
        L, R = (x - w / 2, base, z + r.uniform(0, 1)), (x + w / 2, base, z + r.uniform(0, 1))
        foot = (x + r.uniform(-.15, .15) * w, base, z + w * .28)
        ml = (x - w * .27, y + h * r.uniform(.38, .55), z + w * .09)
        mr = (x + w * .27, y + h * r.uniform(.38, .55), z + w * .09)
        for t in ([L, ml, foot], [ml, peak, foot], [foot, peak, mr], [foot, mr, R], [L, ml, peak], [peak, mr, R]):
            self.poly(tex, t, 8)
        for a, b in ((L, ml), (ml, peak), (peak, mr), (mr, R), (peak, foot), (ml, foot), (mr, foot)):
            self.ink(a, b, .10 if b is foot else .15)
        if cap:
            def mix(a, k): return tuple(peak[i] + (a[i] - peak[i]) * k + (.05 if i == 2 else 0) for i in range(3))
            zig = [mix(ml, .5), mix(foot, .2), mix(foot, .32), mix(mr, .5)]
            zig[1] = tuple((zig[0][i] + zig[2][i]) / 2 + (h * .05 if i == 1 else 0) for i in range(3))
            self.poly(cap, [mix(ml, 0), zig[0], zig[1], zig[2]]); self.poly(cap, [mix(ml, 0), zig[2], zig[3]])
            for a, b in zip(zig, zig[1:]):
                self.ink(a, b, .10)

    # ---- the desk's things
    def pencil(self, x, y, z, h, colour, r=.5, lean=0.0):
        self.stick(x, y, z, 6, [(0, r, 'pink'), (h * .07, r, 'grey'), (h * .13, r, colour), (h * .80, r, 'wood'), (h * .94, r * .32, 'ink'), (h, 0, 'ink')], lean)

    def crayon(self, x, y, z, h, colour, r=.55, lean=0.0):
        self.stick(x, y, z, 8, [(0, r, colour), (h * .1, r, 'white'), (h * .16, r, colour), (h * .66, r, 'white'), (h * .72, r, colour),
                                (h * .80, r * .8, colour), (h, r * .28, colour), (h * 1.001, 0, colour)], lean)

    def tree(self, x, y, z, h, tex='green'):
        self.stick(x, y, z, 6, [(0, h * .055, 'wood'), (h * .3, h * .055, 'wood')], line=.06)
        for k, (lo, hi, r) in enumerate(((.2, .56, .30), (.42, .78, .24), (.64, 1.0, .17))):
            n, y0, y1 = 5, y + h * lo, y + h * hi
            pts = [(x + h * r * math.cos(2 * math.pi * (i + .3 * k) / n + .3), y0, z + h * r * math.sin(2 * math.pi * (i + .3 * k) / n + .3)) for i in range(n)]
            for i in range(n):
                self.poly(tex, [pts[i], pts[(i + 1) % n], (x, y1, z)])
                if pts[i][2] + pts[(i + 1) % n][2] > 2 * z - .2 * h * r:
                    self.ink(pts[i], pts[(i + 1) % n], .07)
                if pts[i][2] > z - .5 * h * r:
                    self.ink(pts[i], (x, y1, z), .07)

    def books(self, x, y, z, w, count, r):
        colours = ['red', 'teal', 'yellow', 'lilac', 'deep', 'orange']
        for _ in range(count):
            bw, bh, bd, turn, c = w * r.uniform(.78, 1), r.uniform(.8, 1.5), w * r.uniform(.45, .6), r.uniform(-.28, .28), r.choice(colours)
            ox = x + r.uniform(-.06, .06) * w
            self.box(ox, y, z, bw, bh * .16, bd, c, turn=turn)
            self.box(ox, y + bh * .16, z, bw * .95, bh * .68, bd * .93, 'pages', turn=turn, uv=2, line=.05)
            self.box(ox, y + bh * .84, z, bw, bh * .16, bd, c, turn=turn)
            y += bh
        return y

    def cup(self, x, y, z, colour, r):
        for k in range(5):
            a = k * 1.35
            (self.pencil if k % 2 else self.crayon)(x + .75 * math.cos(a), y + .5, z + .5 * math.sin(a) - .3, r.uniform(4.2, 5.8), ['yellow', 'red', 'teal', 'orange', 'lilac'][k], .27, .16 * math.cos(a))
        self.stick(x, y, z, 10, [(0, 1.35, colour), (2.0, 1.5, 'white'), (2.4, 1.52, colour), (3.0, 1.56, colour)])

    def eraser(self, x, y, z, w, turn):
        self.box(x, y, z, w, w * .42, w * .5, 'pink', turn=turn)
        self.box(x - w * .16 * math.cos(turn), y - .02, z + w * .16 * math.sin(turn), w * .62, w * .45, w * .53, 'blue', turn=turn)

    def boat(self, x, y, z, s):
        a, b, c, d = (x - s, y + .55 * s, z), (x + s, y + .55 * s, z), (x + .55 * s, y, z), (x - .55 * s, y, z)
        m, t = (x, y + .5 * s, z + .25), (x, y + 1.5 * s, z - .05)
        l, r = (x - .5 * s, y + .5 * s, z - .05), (x + .5 * s, y + .5 * s, z - .05)
        self.poly('white', [l, r, t]); self.poly('note', [a, d, c, b], 2); self.poly('white', [a, d, m]); self.poly('white', [m, c, b])
        for p, q in ((a, d), (d, c), (c, b), (a, m), (m, b), (l, t), (t, r), (d, m), (m, c)):
            self.ink(p, q, .07)

    def plane(self, x, y, z, s):
        nose, tail = (x + 1.6 * s, y + .1 * s, z), (x - 1.2 * s, y, z)
        up, dn, keel = (x - 1.3 * s, y + .75 * s, z - .9 * s), (x - 1.5 * s, y + .1 * s, z + .9 * s), (x - 1.1 * s, y - .5 * s, z + .1)
        self.poly('white', [nose, tail, up]); self.poly('note', [nose, tail, keel], 2, 205); self.poly('white', [nose, tail, dn])
        for p, q in ((nose, up), (up, tail), (nose, tail), (nose, dn), (dn, tail), (nose, keel), (keel, tail)):
            self.ink(p, q, .06)


def valley():
    m, r = Model(), rnd
    # the page: near bank, river, far bank; long strips that repeat with the world
    step = 10.0
    for i in range(int(WIDTH / step)):
        x0, x1 = i * step, (i + 1) * step
        for tex, z0, z1, y in (('top', -5, -13, 0.0), ('river', -13, -18, -.35), ('top', -18, -70, 0.0)):
            m.poly(tex, [(x0, y, z0), (x1, y, z0), (x1, y, z1), (x0, y, z1)], [(x0 / 4, -z0 / 4), (x1 / 4, -z0 / 4), (x1 / 4, -z1 / 4), (x0 / 4, -z1 / 4)], 249)
        m.poly('fill', [(x0, -9, -5), (x1, -9, -5), (x1, 0, -5), (x0, 0, -5)], 4)       # seen through pits
        m.poly('fill', [(x0, -.35, -18), (x1, -.35, -18), (x1, 0, -18), (x0, 0, -18)], 4)
        m.ink((x0, 0, -13), (x1, 0, -13), .12); m.ink((x0, 0, -18), (x1, 0, -18), .12)
    # far: folded paper mountains in two rows, pale at the back
    x = 0.0
    while x < WIDTH - 6:
        w = r.uniform(20, 30); m.fold(x + w / 2, 0, -62, w, r.uniform(15, 25), r.choice(['blue', 'white', 'lilac']), 'white', r.random()); x += w * .72
    x = -4.0
    while x < WIDTH - 8:
        w = r.uniform(13, 20); m.fold(x + w / 2, 0, -44, w, r.uniform(7, 13), r.choice(['green', 'orange', 'green', 'tan']), None, r.random()); x += w * .86
    # middle: books as cliffs, a cup, paper trees, big crayons
    x = 5.0
    while x < WIDTH - 6:
        kind = r.choice(['books', 'trees', 'cup', 'crayons', 'trees', 'books'])
        z = r.uniform(-31, -24)
        if kind == 'books':
            top = m.books(x + 3.5, 0, z, 8, r.randint(3, 6), r); m.tree(x + 3 + r.uniform(-1, 1), top, z, r.uniform(2.6, 3.8)); x += 12
        elif kind == 'trees':
            for k in range(3): m.tree(x + k * 2.6, 0, z + r.uniform(-3, 3), r.uniform(4.5, 8), r.choice(['green', 'deep', 'green']))
            x += 10
        elif kind == 'cup':
            m.cup(x + 2, 0, z + 2, r.choice(['red', 'teal', 'yellow']), r); x += 8
        else:
            for k, c in enumerate(r.sample(['red', 'teal', 'orange', 'lilac', 'yellow'], 3)): m.crayon(x + k * 2.1, 0, z + (k % 2) * 2, r.uniform(6, 9.5), c, .8, r.uniform(-.06, .06))
            x += 9
    # the river's boats
    for x in (18, 57, 96, 139): m.boat(x + r.uniform(-4, 4), -.35, -15.5, 1.5)
    # near: a ruler fence, pencils, erasers, small trees (low, so the play stays readable)
    x = 3.0
    while x < WIDTH - 9:
        kind = r.choice(['fence', 'pencils', 'eraser', 'tree', 'gap', 'pencils'])
        z = r.uniform(-11.5, -9)
        if kind == 'fence':
            for k in range(5): m.pencil(x + k * 2, 0, z, 1.9, ['yellow', 'red', 'teal', 'yellow', 'orange'][k], .2)
            m.box(x + 4, .75, z + .28, 9.4, .55, .12, 'ruler', 'yellow', 'yellow', uv=2, line=.06); x += 13
        elif kind == 'pencils':
            for k in range(2): m.pencil(x + k * 1.7, 0, z - k, r.uniform(4, 6.5), r.choice(['yellow', 'red', 'teal', 'deep']), .42, r.uniform(-.05, .05))
            x += 8
        elif kind == 'eraser':
            m.eraser(x + 1.5, 0, z, 3.0, r.uniform(-.4, .4)); x += 7
        elif kind == 'tree':
            m.tree(x + 1, 0, z, r.uniform(3, 4.5), 'deep'); x += 6
        else:
            x += 6
    return m


def write(path):
    models = [valley(), Model()]
    for k, (x, y, z, s) in enumerate(((0, 11.5, -22, 1.1), (34, 9.6, -30, 1.3), (71, 12.4, -26, 1.0))):
        models[1].plane(x, y, z, s)
    NAMES = list(TEX)                                                # with the faded ones the models asked for
    P = [0.0] * 48
    P[2] = 15.0
    P[3] = 7.5 / math.tan(math.radians(22.5))
    P[15], P[16] = 1e6, 2e6
    P[45] = 1.0                                                      # inked: the level's own shapes get outlines too
    P[40] = 1.0                                                      # texture x shade, 45 degree lens, the 2D sky behind
    for slot, key in ((41, 'top'), (42, 'fill'), (43, 'hard'), (44, 'brick')):
        P[slot] = NAMES.index(key) + 1.0
    out = [b'MVB3', struct.pack('<I', 2), struct.pack('<48f', *P), struct.pack('<64f', *([0.0] * 64)), struct.pack('<I', len(NAMES))]
    for n in NAMES:
        b = io.BytesIO()
        TEX[n].convert('RGBA').save(b, 'PNG', optimize=True)
        out += [struct.pack('<4I', *TEX[n].size, 0, len(b.getvalue())), b.getvalue()]
    meshes, lists = [], []
    for model in models:
        mine = []
        for tex, (verts, idx) in model.parts.items():
            groups = {}                                              # cut along x, so pieces off the screen are skipped
            for i in range(0, len(idx), 3):
                groups.setdefault(int(verts[idx[i]][0][0] // 40), []).append(idx[i:i + 3])
            for tris in groups.values():
                order = {}
                flat = [order.setdefault(j, len(order)) for t in tris for j in t]
                meshes.append(struct.pack('<3iI2f8f2I', NAMES.index(tex), -1, -1, 8, 0, 0, *([0.0] * 8), len(order), len(tris)) +
                              b''.join(verts[j][1] for j in order) + struct.pack(f'<{len(flat)}I', *flat))
                mine.append(len(meshes) - 1)
        lists.append(mine)
    out += [struct.pack('<I', len(meshes)), *meshes, struct.pack('<I', len(lists))]
    for mine in lists:
        out.append(struct.pack(f'<I{len(mine)}I', len(mine), *mine))
    inst = [(0, k * WIDTH, 0.0) for k in range(-1, 5)] + [(1, k * 105.0, .35) for k in range(-9, 7)]   # the planes drift right
    out.append(struct.pack('<I', len(inst)))
    for model, x, drift in inst:
        out.append(struct.pack('<I9f3ff', model, 1, 0, 0, 0, 1, 0, 0, 0, 1, x, 3.0, 0, drift))
    os.makedirs(os.path.dirname(path) or '.', exist_ok=True)
    with open(path, 'wb') as f:
        f.write(b''.join(out))
    tris = sum(len(i) // 3 for m in models for _, i in m.parts.values())
    print(f'{path}: {os.path.getsize(path) // 1024} KB, {len(NAMES)} textures, {len(meshes)} pieces, {tris} triangles')


if __name__ == '__main__':
    write(sys.argv[1] if len(sys.argv) > 1 else OUT)
