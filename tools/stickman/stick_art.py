"""Stickman world art: tiles, items, enemies (ORIGINAL pen-and-paper drawings on the game's pixel grid)."""
from stick_draw import *

# ---- tiles (16x16 grid sheet, cell index = row * 16 + column, the original's layout) --------------------------------------
PALETTES = {
    "Overworld": dict(ground=TAN, ink=INK, brick=BRICK),
    "Underground": dict(ground=(112, 122, 146, 255), ink=INK, brick=(150, 140, 170, 255)),
    "Castle": dict(ground=(150, 140, 136, 255), ink=INK, brick=(196, 150, 140, 255)),
    "Underwater": dict(ground=(190, 214, 232, 255), ink=INK, brick=(150, 200, 220, 255)),
}


# Which sides of the original's 71 ground pieces (184..254) are an outer edge (structure read from the sheet layout:
# a piece is flagged when that side of the cell is a surface / wall). The drawing itself is all ours.
GROUND_TOP = [184, 185, 190, 191, 192, 193, 194, 195, 208, 209, 210, 211, 212, 217, 218, 220, 228, 229, 242, 243, 244]
GROUND_LEFT = [184, 186, 188, 202, 203, 204, 208, 209, 212, 213, 214, 216, 218, 222, 224, 226, 242, 245, 248]
GROUND_RIGHT = [185, 187, 189, 205, 206, 207, 208, 211, 212, 213, 214, 215, 217, 221, 225, 227, 244, 247, 250]
GROUND_BOTTOM = [188, 189, 190, 191, 192, 199, 200, 201, 208, 209, 210, 211, 214, 215, 216, 219, 230, 231, 248, 249, 250]


def t_ground(p, i=0):
    ink = p["ink"]
    im = new(16, 16, p["ground"])
    hatch(im, 1, 4, 14, 14, 6, ink, i)
    if i in GROUND_TOP or i == 121:
        for x in range(16):
            put(im, x, 0, ink); put(im, x, 1, ink)
        for x in range(0, 16, 3):
            put(im, x, 2, ink)                       # grass ticks under the surface line
    if i in GROUND_LEFT:
        for y in range(16): put(im, 0, y, ink)
    if i in GROUND_RIGHT:
        for y in range(16): put(im, 15, y, ink)
    if i in GROUND_BOTTOM:
        for x in range(16): put(im, x, 15, ink)
    return im


def t_brick(p):
    im = new(16, 16, p["brick"])
    ink = p["ink"]
    rect(im, 0, 0, 15, 15, ink)
    for y in (5, 10):
        for x in range(16):
            put(im, x, y, ink)
    for x in (4, 12): [put(im, x, y, ink) for y in range(1, 5)]
    for x in (8,): [put(im, x, y, ink) for y in range(6, 10)]
    for x in (4, 12): [put(im, x, y, ink) for y in range(11, 15)]
    return im


def t_q(p, used=False):
    im = new(16, 16, STONE if used else GOLD)
    rect(im, 0, 0, 15, 15, p["ink"])
    for x, y in ((2, 2), (13, 2), (2, 13), (13, 13)):
        put(im, x, y, p["ink"])
    if not used:
        glyph(im, "?", 5, 4, p["ink"])
    return im


def t_hard(p):
    im = new(16, 16, STONE)
    rect(im, 0, 0, 15, 15, p["ink"])
    for x, y in ((2, 2), (13, 2), (2, 13), (13, 13)):
        put(im, x, y, p["ink"])
    line(im, (4, 4), (11, 11), p["ink"]); line(im, (11, 4), (4, 11), p["ink"])
    return im


def t_note(p):
    im = new(16, 16, (250, 250, 244, 255))
    rect(im, 0, 0, 15, 15, p["ink"])
    ellipse(im, 4, 8, 8, 12, p["ink"], p["ink"])
    line(im, (8, 10), (8, 3), p["ink"]); line(im, (8, 3), (12, 5), p["ink"])
    return im


def t_coin(p):
    im = new(16, 16)
    ellipse(im, 4, 2, 11, 13, p["ink"], GOLD)
    line(im, (7, 5), (7, 10), p["ink"]); line(im, (8, 5), (8, 10), p["ink"])
    return im


def t_pipe(p, part):
    """Vertical: head_l/head_r/body_l/body_r.  Horizontal: mouth_t/mouth_b/shaft_t/shaft_b."""
    ink, im = p["ink"], new(16, 16)
    if part in ("head_l", "head_r"):
        left = part == "head_l"
        rect(im, 0, 0, 15, 15, None, GREEN)
        for y in range(16):
            put(im, 0 if left else 15, y, ink)
        for x in range(16):
            put(im, x, 0, ink); put(im, x, 15, ink)
        for y in range(2, 14): put(im, 3 if left else 12, y, GREEN_D)
    elif part in ("body_l", "body_r"):
        left = part == "body_l"
        rect(im, 0, 0, 15, 15, None, GREEN)
        for y in range(16):
            put(im, 1 if left else 14, y, ink)
            put(im, 4 if left else 11, y, GREEN_D)
        if left:
            for y in range(16): put(im, 0, y, CLEAR)
        else:
            for y in range(16): put(im, 15, y, CLEAR)
        if left:
            for y in range(16): im.putpixel((0, y), CLEAR)
    elif part in ("mouth_t", "mouth_b", "mouthr_t", "mouthr_b"):
        top = part.endswith("_t")
        right = part.startswith("mouthr")
        rect(im, 0, 0, 15, 15, None, GREEN)
        for y in range(16): put(im, 15 if right else 0, y, ink)
        for x in range(16): put(im, x, 0 if top else 15, ink)
        for y in range(16): put(im, 12 if right else 3, y, GREEN_D)
    else:
        top = part == "shaft_t"
        rect(im, 0, 0, 15, 15, None, GREEN)
        for x in range(16):
            put(im, x, 1 if top else 14, ink)
            put(im, x, 4 if top else 11, GREEN_D)
        for x in range(16): put(im, x, 0 if top else 15, CLEAR)
    return im


def tiles(name):
    p = PALETTES[name]
    sh = new(256, 256)
    def cell(i, im):
        sh.alpha_composite(im, ((i % 16) * 16, (i // 16) * 16))
    # ground: the original's ground cells all share one look
    for i in [121] + list(range(184, 255)):
        cell(i, t_ground(p, i))
    cell(1, t_brick(p)); cell(2, t_q(p)); cell(3, t_q(p, True)); cell(4, t_note(p)); cell(5, t_q(p, True)); cell(6, t_hard(p))
    cell(7, t_coin(p)); cell(21, t_q(p, True)); cell(20, t_q(p))
    for i in range(160, 164): cell(i, t_q(p))
    for i in range(164, 168): cell(i, t_note(p))
    for i in range(168, 172): cell(i, t_note(p))
    for i in range(172, 176): cell(i, t_note(p))
    # pipes: vertical head 14/15, body 30/31 (+46/47); horizontal mouth 11/27, shaft 12,13 / 28,29
    cell(14, t_pipe(p, "head_l")); cell(15, t_pipe(p, "head_r"))
    cell(30, t_pipe(p, "body_l")); cell(31, t_pipe(p, "body_r"))
    cell(46, t_pipe(p, "head_l")); cell(47, t_pipe(p, "head_r"))     # upside-down pipe heads
    cell(11, t_pipe(p, "mouth_t")); cell(27, t_pipe(p, "mouth_b"))
    cell(13, t_pipe(p, "mouthr_t")); cell(29, t_pipe(p, "mouthr_b"))
    cell(12, t_pipe(p, "shaft_t")); cell(28, t_pipe(p, "shaft_b"))
    return sh


# ---- items (Item.sprite numbering) -----------------------------------------------------------------------------------
def i_coin(w=10):
    im = new(16, 16)
    x0 = 8 - w // 2
    ellipse(im, x0, 2, x0 + w - 1, 13, INK, GOLD)
    if w > 6:
        line(im, (7, 5), (7, 10)); line(im, (8, 5), (8, 10))
    return im


def i_mushroom(red=True):
    """Power-up fruit: a pen-drawn apple with a leaf (original; the slot is the grow-up item)."""
    im = new(16, 16)
    cap = RED if red else (50, 170, 70, 255)
    ellipse(im, 1, 3, 14, 15, INK, cap)
    for p in ((7, 3), (8, 3)): put(im, *p, CLEAR)
    line(im, (7, 4), (6, 4)); line(im, (8, 4), (9, 4))
    line(im, (8, 3), (9, 0)); ellipse(im, 9, 0, 13, 3, INK, GREEN)
    put(im, 4, 6, PAPER); put(im, 4, 7, PAPER)
    if not red: put(im, 11, 8, PAPER)
    return im


def i_flower(f):
    im = new(16, 16)
    col = [RED, (250, 150, 40, 255), GOLD, (250, 250, 250, 255)][f % 4]
    line(im, (8, 15), (8, 8)); line(im, (8, 12), (5, 10)); line(im, (8, 12), (11, 10))
    ellipse(im, 4, 1, 11, 8, INK, col)
    put(im, 7, 4); put(im, 8, 4)
    return im


def i_star(f):
    im = new(16, 16)
    pts = [(8, 1), (10, 6), (15, 6), (11, 9), (13, 14), (8, 11), (3, 14), (5, 9), (1, 6), (6, 6)]
    for a, b in zip(pts, pts[1:] + pts[:1]):
        line(im, a, b)
    fill = [GOLD, (250, 240, 150, 255), (255, 255, 255, 255)][f % 3]
    for y in range(2, 14):
        xs = [x for x in range(16) if im.getpixel((x, y))[3]]
        if len(xs) >= 2:
            for x in range(xs[0] + 1, xs[-1]):
                if not im.getpixel((x, y))[3]: put(im, x, y, fill)
    return im


def i_key():
    im = new(16, 16)
    ellipse(im, 2, 2, 8, 8, INK, GOLD)
    line(im, (8, 8), (13, 13)); line(im, (11, 11), (13, 9)); line(im, (13, 13), (15, 11))
    return im


def items():
    cells = [None] * 85
    cells[1] = i_coin(); cells[13] = i_coin(5); cells[14] = i_coin(2)
    cells[2] = i_mushroom(); cells[3] = i_mushroom(False)
    for k in range(4): cells[4 + k] = i_flower(k)
    for k in range(3): cells[8 + k] = i_star(k)
    for k in range(4): cells[0x16 + k] = i_key()
    sh, rects = sheet_from_cells(cells, 16, 16, 16)
    return sh, rects, [(8, 16)] * len(cells)


# ---- enemies (Enemy.sprite numbering) --------------------------------------------------------------------------------
def _scribble(im, cx, cy, rx, ry, col=INK, n=14, jag=1.6):
    """Ragged pen outline round an ellipse (the ink-blob look)."""
    pts = []
    for i in range(n * 2):
        a = i * math.pi / n
        k = 1.0 + (jag / max(rx, ry)) * (1 if i % 2 else -0.4)
        pts.append((int(round(cx + math.cos(a) * rx * k)), int(round(cy + math.sin(a) * ry * k))))
    for i in range(len(pts)):
        line(im, pts[i], pts[(i + 1) % len(pts)], col)


def e_goomba(step, flat=False):
    """Scribble: a lump of pen ink with white eyes and two stick legs."""
    if flat:
        im = new(16, 8)
        for y in range(3, 8):
            for x in range(1, 15):
                if (x - 7.5) ** 2 / 49 + (y - 7) ** 2 / 20 <= 1: put(im, x, y, INK)
        put(im, 5, 5, PAPER); put(im, 10, 5, PAPER)
        return im
    im = new(16, 16)
    for y in range(0, 12):
        for x in range(0, 16):
            if (x - 7.5) ** 2 / 56 + (y - 6.5) ** 2 / 38 <= 1: put(im, x, y, INK)
    for x in (3, 6, 9, 12): put(im, x, 0, CLEAR); put(im, x - 1, 1, CLEAR) if x == 6 else None
    for p in ((2, 1), (8, 0), (13, 2)): line(im, p, (p[0] + (1 if p[0] < 8 else -1), p[1] - 1)) if p[1] > 0 else None
    for ex in (4, 9):                                              # eyes: white with a pupil dot
        rect(im, ex, 5, ex + 2, 7, PAPER, PAPER); put(im, ex + 1 + (step), 6, INK)
    if step == 0:
        line(im, (5, 12), (3, 15)); line(im, (10, 12), (12, 15))
    else:
        line(im, (5, 12), (6, 15)); line(im, (10, 12), (9, 15))
    return im


def e_koopa(step, col):
    """Stick snail: coiled shell on the back, stalk eyes."""
    im = new(16, 24)
    ellipse(im, 1, 7, 11, 19, INK, col)
    line(im, (6, 13), (8, 13)); line(im, (8, 13), (8, 11)); line(im, (8, 11), (4, 11)); line(im, (4, 11), (4, 16)); line(im, (4, 16), (8, 16))
    line(im, (0, 22), (14, 22)); line(im, (0, 22 - step), (3, 20))      # foot
    line(im, (11, 20), (14, 18)); line(im, (14, 18), (14, 12))           # neck
    line(im, (14, 12), (12, 4)); line(im, (14, 12), (15, 4))             # eye stalks
    put(im, 12, 3); put(im, 15, 3)
    if step: line(im, (2, 23), (12, 23))
    return im


def e_shell(col, f=0):
    im = new(16, 14)
    ellipse(im, 0, 0, 15, 13, INK, col)
    line(im, (7, 6), (9, 6)); line(im, (9, 6), (9, 3)); line(im, (9, 3), (4, 3)); line(im, (4, 3), (4, 10)); line(im, (4, 10), (11, 10)); line(im, (11, 10), (11, 6))
    if f % 2: put(im, 13, 6); put(im, 2, 6)
    return im


def e_spiny(step):
    """Burr: a pen starburst with one eye."""
    im = new(16, 16)
    cx, cy = 7.5, 10.0
    for i in range(10):
        a = math.pi + i * math.pi / 9
        r1, r2 = 5, 8 + (step if i % 2 else 0)
        line(im, (int(cx + math.cos(a) * r1), int(cy + math.sin(a) * r1 * .8)), (int(cx + math.cos(a) * r2), int(cy + math.sin(a) * r2 * .9)))
    ellipse(im, 2, 7, 13, 15, INK, TAN)
    rect(im, 8, 9, 10, 11, INK, PAPER); put(im, 9, 10)
    for x in (3, 5, 11): put(im, x, 13)
    return im


def e_buzzy(step):
    """Ladybird: ink dome with a seam and dots."""
    im = new(16, 16)
    ellipse(im, 0, 3, 15, 22, INK, (216, 196, 226, 255))
    for y in range(14, 23):
        for x in range(0, 16): put(im, x, y, CLEAR)
    line(im, (0, 13), (15, 13)); line(im, (7, 3), (7, 13))
    for p in ((3, 8), (11, 7), (11, 11), (3, 11)): put(im, *p)
    line(im, (13, 6), (15, 3))                                          # feeler
    if step: line(im, (3, 14), (3, 15)); line(im, (12, 14), (12, 15))
    else: line(im, (5, 14), (4, 15)); line(im, (10, 14), (11, 15))
    return im


def e_piranha(step, down=False):
    """Pen chomper: two jaws with zig-zag teeth on a leafy stalk."""
    im = new(16, 24)
    line(im, (8, 23), (8, 15)); line(im, (8, 21), (3, 19)); line(im, (8, 18), (13, 16))
    gap = 4 if step == 0 else 1
    top, bot = 1, 1 + 6 + gap
    for y in range(0, 7):                                           # upper dome
        for x in range(16):
            if (x - 7.5) ** 2 / 56 + (y - 6.5) ** 2 / 42 <= 1: put(im, x, top + y, GREEN)
    for y in range(0, 6):                                           # lower dome (mirrored)
        for x in range(16):
            if (x - 7.5) ** 2 / 56 + (y - 0.0) ** 2 / 36 <= 1: put(im, x, bot + y, GREEN)
    ellipse(im, 0, top, 15, top + 13, None, None)
    for x in range(1, 15):
        put(im, x, top + 6, INK); put(im, x, bot, INK)
    for x in range(1, 15, 3):                                       # teeth
        put(im, x + 1, top + 7, INK); put(im, x + 2, bot - 1, INK) if gap > 1 else None
    line(im, (3, top + 2), (5, top + 3)); put(im, 9, top + 3)       # brow + eye
    for y in range(top, top + 6):
        for x in range(16):
            if im.getpixel((x, y))[3] and (x == 0 or not im.getpixel((x - 1, y))[3]): put(im, x, y, INK)
            if im.getpixel((x, y))[3] and (x == 15 or not im.getpixel((x + 1, y))[3]): put(im, x, y, INK)
    for x in range(16):
        if im.getpixel((x, top))[3]: pass
    for x in range(2, 14): put(im, x, top - 1 if top > 0 else 0) if False else None
    return im


def e_bullet():
    """Paper plane, nose to the left (the engine flips it)."""
    im = new(16, 14)
    for x in range(0, 16):
        h = int((x / 15) * 6)
        for y in range(7 - h, 8 + h): put(im, x, y, PAPER)
    line(im, (0, 7), (15, 1)); line(im, (0, 7), (15, 13)); line(im, (15, 1), (15, 13))
    line(im, (0, 7), (15, 7)); line(im, (4, 7), (10, 4)); line(im, (4, 7), (10, 10))
    return im


def enemies():
    N = 86
    cells = [None] * N
    cells[0] = e_goomba(0); cells[1] = e_goomba(1); cells[2] = e_goomba(0, True); cells[3] = e_goomba(1); cells[4] = e_goomba(0)
    g, r = (90, 180, 100, 255), (230, 70, 70, 255)
    cells[5] = e_koopa(0, g); cells[6] = e_koopa(1, g); cells[7] = e_shell(g)
    for k in range(8, 13): cells[k] = e_shell(g, k)
    cells[13] = e_koopa(0, r); cells[14] = e_koopa(1, r); cells[15] = e_shell(r)
    for k in range(16, 21): cells[k] = e_shell(r, k)
    cells[21] = e_spiny(0); cells[22] = e_spiny(1)
    cells[34] = e_buzzy(0); cells[35] = e_buzzy(1)
    for k in range(36, 41): cells[k] = e_shell((70, 70, 96, 255), k)
    cells[45] = e_piranha(0); cells[46] = e_piranha(1); cells[47] = e_piranha(0, True); cells[48] = e_piranha(1, True)
    cells[51] = e_piranha(0); cells[52] = e_piranha(1)
    cells[85] = e_bullet()
    sh, rects = sheet_from_cells(cells, 12, 24, 24)
    offs = []
    for c in cells:
        offs.append((8, c.height if c is not None else 16))
    # real rects: only the drawn part of each cell
    return sh, rects, offs


def build(save, sprite_json):
    for n in PALETTES:
        save(tiles(n), f"Tile{n}.png")
    sh, rects, offs = items()
    save(sh, "ItemOverworld.png"); sprite_json("Item.sprite", rects, offs)
    sh, rects, offs = enemies()
    save(sh, "EnemyOverworld.png"); sprite_json("Enemy.sprite", rects, offs)
    sh, rects, offs = mapobjects()
    save(sh, "MapObject.png"); sprite_json("MapObject.sprite", rects, offs)
    sh, rects, offs = effects()
    save(sh, "EffectOverworld.png"); sprite_json("Effect.sprite", rects, offs)


# ---- backgrounds (FarBackground<Name>.png, tiled sideways) ----------------------------------------------------------------
import math


def bg_hills(w=256, h=112, ink=INK, fill=(236, 240, 226, 255)):
    """Pencil-outline hills, periodic so it tiles."""
    im = new(w, h)
    def top(x):
        a = 20 * math.sin(2 * math.pi * x / w + 0.6) + 10 * math.sin(2 * math.pi * 2 * x / w + 2.0) + 5 * math.sin(2 * math.pi * 3 * x / w)
        return int(h - 52 + a * 0.9)
    for x in range(w):
        y0 = top(x)
        for y in range(y0, h): put(im, x, y, fill)
    for x in range(w):
        y0, y1 = top(x), top((x + 1) % w)
        line(im, (x, y0), (x + 1, y1), ink)
    # pencil shading: short diagonal strokes inside the hills
    for y in range(h - 40, h, 7):
        for x in range((y // 7 % 2) * 5, w, 10):
            if im.getpixel((x, y))[3] and im.getpixel((x, y))[:3] == fill[:3]:
                line(im, (x, y), (x + 2, y - 2), (190, 196, 180, 255))
    return im


def bg_clouds(w=256, h=240, ink=INK):
    im = new(w, h)
    def cloud(cx, cy, s):
        for dx, dy, r in ((-10, 2, 6), (-2, -3, 8), (8, 0, 7), (15, 3, 5)):
            ellipse(im, int(cx + dx * s - r * s), int(cy + dy * s - r * s), int(cx + dx * s + r * s), int(cy + dy * s + r * s), ink, (252, 252, 250, 255))
        for dx, dy, r in ((-10, 2, 6), (-2, -3, 8), (8, 0, 7), (15, 3, 5)):     # erase inner outlines: fill the union
            ellipse(im, int(cx + dx * s - r * s) + 1, int(cy + dy * s - r * s) + 1, int(cx + dx * s + r * s) - 1, int(cy + dy * s + r * s) - 1, None, (252, 252, 250, 255))
        line(im, (int(cx - 14 * s), int(cy + 7 * s)), (int(cx + 18 * s), int(cy + 7 * s)), ink)
    cloud(50, 44, 1.0); cloud(150, 80, 1.3); cloud(215, 30, 0.8); cloud(112, 20, 0.7)
    return im


def backgrounds():
    return {"FarBackgroundHills.png": bg_hills(), "FarBackgroundClouds.png": bg_clouds()}


# ---- map objects (MapObject.sprite numbering: flagpole 0-2, goal flag 5, checkpoint 36-45, castles 81-84) ------------------
def m_pole():
    im = new(2, 16, INK)
    return im


def m_ball():
    im = new(8, 8)
    ellipse(im, 0, 0, 7, 7, INK, GOLD)
    return im


def m_flag(col=GREEN, w=16):
    im = new(w, 16)
    for x in range(w):                                    # a pennant: top edge, point to the left
        y1 = 8 - int(8 * (w - 1 - x) / (w - 1) * 0) if False else None
    for y in range(1, 15):
        half = (y - 1) if y <= 7 else (14 - y)
        for x in range(w - 1 - min(half, w - 2) * 2, w):
            put(im, x, y, col)
    line(im, (w - 1, 0), (w - 1, 15), INK)
    line(im, (0, 7), (w - 1, 1), INK); line(im, (0, 7), (w - 1, 14), INK)
    return im


def m_goal_flag():
    im = new(13, 14)
    rect(im, 0, 0, 12, 9, INK, PAPER)
    line(im, (3, 2), (9, 7)); line(im, (9, 2), (3, 7))
    return im


def m_checkpoint(k):
    im = new(19, 32)
    line(im, (9, 31), (9, 0), INK)
    wob = (0, 1, 2, 1, 0, -1, -2, -1, 0, 1)[k % 10]
    for y in range(2, 12):
        for x in range(10, 18 + (wob if y < 7 else -wob) // 2 + 1):
            put(im, x, y, RED)
    line(im, (10, 2), (17, 2 + wob // 2 + 3), INK); line(im, (10, 11), (17, 8), INK)
    ellipse(im, 7, 0, 11, 3, INK, GOLD)
    return im


def m_castle(big=False, front=False):
    w, h = (80, 96) if big else (80, 80)
    if front:
        w = 72 if big else 40
    im = new(w, h)
    brick = (232, 190, 160, 255)
    def tower(x0, y0, x1, y1):
        rect(im, x0, y0, x1, y1, INK, brick)
        for x in range(x0, x1 + 1, 6):
            rect(im, x, y0 - 4, min(x + 3, x1), y0, INK, brick)
        for y in range(y0 + 8, y1, 8):
            for x in range(x0 + 1, x1): put(im, x, y, (200, 150, 120, 255))
    if front:
        tower(0, h - 48, w - 2, h - 1)
        rect(im, w // 2 - 7, h - 24, w // 2 + 7, h - 1, INK, INK)
        ellipse(im, w // 2 - 7, h - 31, w // 2 + 7, h - 17, INK, INK)
        for y in range(h - 24, h): 
            for x in range(w // 2 - 6, w // 2 + 7): put(im, x, y, INK)
        return im
    base_top = h - 40
    tower(0, base_top, w - 1, h - 1)
    tower(w // 2 - 16, base_top - 32, w // 2 + 16, base_top)
    for dx in (-8, 8):
        rect(im, w // 2 + dx - 2, base_top - 22, w // 2 + dx + 2, base_top - 12, INK, INK)
    ellipse(im, w // 2 - 7, h - 31, w // 2 + 7, h - 17, INK, INK)
    for y in range(h - 24, h):
        for x in range(w // 2 - 6, w // 2 + 7): put(im, x, y, INK)
    return im


def mapobjects():
    fr = {0: (m_pole(), (1, 16)), 1: (m_ball(), (4, 8)), 2: (m_flag(), (16, 16)), 5: (m_goal_flag(), (6, 14)),
          81: (m_castle(), (40, 80)), 82: (m_castle(front=True), (0, 40)),
          83: (m_castle(big=True), (72, 96)), 84: (m_castle(big=True, front=True), (0, 96))}
    for k in range(10):
        fr[36 + k] = (m_checkpoint(k), (9, 32))
    return pack(fr, 132)


# ---- effects (Effect.sprite numbering: fireboom 15-17, 22, dust 32-35, hit 40, twinkle 46-50, 3UP 151) ------------------------
def f_puff(r):
    im = new(16, 16)
    ellipse(im, 8 - r, 8 - r, 8 + r - 1, 8 + r - 1, INK, (252, 252, 250, 255))
    return im


def f_hit():
    im = new(16, 16)
    for a, b in (((8, 1), (8, 5)), ((8, 10), (8, 14)), ((1, 8), (5, 8)), ((10, 8), (14, 8)), ((3, 3), (6, 6)), ((12, 3), (9, 6)),
                 ((3, 12), (6, 9)), ((12, 12), (9, 9))):
        line(im, a, b, INK)
    return im


def f_twinkle(k):
    im = new(16, 16)
    r = (2, 4, 6, 4, 2)[k % 5]
    line(im, (8 - r, 8), (8 + r, 8), INK); line(im, (8, 8 - r), (8, 8 + r), INK)
    put(im, 8, 8, GOLD)
    return im


def f_boom(k):
    im = new(16, 16)
    r = (3, 5, 7)[k % 3]
    ellipse(im, 8 - r, 8 - r, 8 + r - 1, 8 + r - 1, INK, (250, 170, 60, 255))
    return im


def f_3up():
    im = new(24, 10)
    t = new(24, 10)
    x = 1
    for ch in "3UP":
        from stick_font import glyph_rows, draw_glyph
        draw_glyph(t, glyph_rows(ch), x, 1, (60, 170, 70, 255)); x += 7
    return t


def effects():
    fr = {}
    for k in range(3): fr[15 + k] = (f_boom(k), (8, 8))
    fr[22] = (f_puff(5), (8, 8))
    for k, r in enumerate((3, 5, 6, 7)): fr[32 + k] = (f_puff(r), (8, 8))
    fr[40] = (f_hit(), (8, 8))
    for k in range(5): fr[46 + k] = (f_twinkle(k), (8, 8))
    fr[136] = (f_puff(6), (8, 8))
    fr[151] = (f_3up(), (12, 10))
    return pack(fr, 152)


# ---- editor palette (DesignPalette.png: 16x16 grid of 32x32 slots; slot numbers from game/editor/PaletteData.cpp) ----------
def _big(im, w=32, h=32):
    """Scale a small sprite 2x (nearest) and centre it in a 32x32 slot."""
    bb = im.getbbox()
    if not bb: return new(w, h)
    c = im.crop(bb)
    k = max(1, min(2, w // c.width, h // c.height))
    if c.width > w or c.height > h:
        c.thumbnail((w, h), Image.NEAREST)
    else:
        c = c.resize((c.width * k, c.height * k), Image.NEAREST)
    out = new(w, h)
    out.alpha_composite(c, ((w - c.width) // 2, (h - c.height) // 2))
    return out


def design_palette():
    sheet = new(512, 512)
    def slot(n, im):
        sheet.alpha_composite(_big(im), ((n % 16) * 32, (n // 16) * 32))
    slot(32, i_coin()); slot(33, i_mushroom()); slot(34, i_flower(0)); slot(38, i_star(0)); slot(48, i_coin(7)); slot(49, i_key()); slot(50, i_mushroom(False))
    slot(112, e_goomba(0)); slot(113, e_koopa(0, (90, 180, 100, 255))); slot(114, e_koopa(0, (230, 70, 70, 255)))
    slot(116, e_buzzy(0)); slot(117, e_spiny(0)); slot(119, e_piranha(0)); slot(166, e_bullet())
    slot(173, e_shell((70, 70, 96, 255))); slot(174, e_shell(RED))
    pipe = new(16, 16)
    rect(pipe, 1, 0, 14, 5, INK, GREEN); rect(pipe, 3, 5, 12, 15, INK, GREEN)
    slot(17, pipe)
    body = new(16, 16); rect(body, 3, 0, 12, 15, INK, GREEN); slot(18, body)
    slot(16, m_flag(GOLD, 12) if False else _start_icon())
    slot(84, m_checkpoint(0)); slot(85, m_pole_icon()); slot(86, m_castle())
    return sheet


def _start_icon():
    im = new(16, 16)
    line(im, (3, 15), (3, 1)); line(im, (3, 1), (12, 4)); line(im, (12, 4), (3, 7))
    return im


def m_pole_icon():
    im = new(16, 16)
    line(im, (4, 15), (4, 0)); line(im, (5, 15), (5, 0))
    for y in range(1, 7):
        for x in range(6, 6 + 8 - y): put(im, x, y, GREEN_D)
    return im
