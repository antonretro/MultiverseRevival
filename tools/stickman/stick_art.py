"""Stickman world art: tiles, items, enemies (ORIGINAL pen-and-paper drawings on the game's pixel grid)."""
from stick_draw import *

# ---- tiles (16x16 grid sheet, cell index = row * 16 + column, the original's layout) --------------------------------------
PALETTES = {
    "Overworld": dict(ground=TAN, ink=INK, brick=BRICK),
    "Underground": dict(ground=(120, 124, 140, 255), ink=(235, 235, 245, 255), brick=(150, 140, 170, 255)),
    "Castle": dict(ground=(176, 170, 164, 255), ink=INK, brick=(196, 150, 140, 255)),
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
    elif part in ("mouth_t", "mouth_b"):
        top = part == "mouth_t"
        rect(im, 0, 0, 15, 15, None, GREEN)
        for y in range(16): put(im, 0, y, ink)
        for x in range(16): put(im, x, 0 if top else 15, ink)
        for y in range(16): put(im, 3, y, GREEN_D)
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
    for i in (30, 46): cell(i, t_pipe(p, "body_l"))
    for i in (31, 47): cell(i, t_pipe(p, "body_r"))
    cell(11, t_pipe(p, "mouth_t")); cell(27, t_pipe(p, "mouth_b"))
    for i in (12, 13): cell(i, t_pipe(p, "shaft_t"))
    for i in (28, 29): cell(i, t_pipe(p, "shaft_b"))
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
    im = new(16, 16)
    cap = RED if red else (50, 170, 70, 255)
    ellipse(im, 1, 2, 14, 11, INK, cap)
    for y in range(7, 12):
        for x in range(0, 16): put(im, x, y, CLEAR)
    rect(im, 1, 7, 14, 7, None, None)
    line(im, (1, 7), (14, 7)); line(im, (1, 7), (1, 8)); line(im, (14, 7), (14, 8))
    rect(im, 4, 8, 11, 14, INK, PAPER)
    put(im, 6, 10); put(im, 9, 10)
    for x, y in ((4, 4), (10, 3), (7, 5)): put(im, x, y, PAPER)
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
def e_goomba(step, flat=False):
    im = new(16, 16)
    if flat:
        im = new(16, 8)
        ellipse(im, 1, 1, 14, 7, INK, (214, 160, 110, 255))
        line(im, (4, 3), (6, 4)); line(im, (11, 3), (9, 4))
        return im
    ellipse(im, 1, 0, 14, 12, INK, (214, 160, 110, 255))
    line(im, (3, 4), (6, 6)); line(im, (12, 4), (9, 6))          # angry brows
    put(im, 5, 7); put(im, 10, 7)                                # eyes
    line(im, (6, 10), (9, 10))                                   # frown
    if step == 0:
        line(im, (4, 12), (3, 15)); line(im, (11, 12), (12, 15)); line(im, (3, 15), (1, 15)); line(im, (12, 15), (14, 15))
    else:
        line(im, (5, 12), (5, 15)); line(im, (10, 12), (10, 15)); line(im, (5, 15), (3, 15)); line(im, (10, 15), (12, 15))
    return im


def e_koopa(step, col):
    im = new(16, 24)
    ellipse(im, 1, 10, 14, 21, INK, col)                          # shell
    line(im, (3, 13), (12, 13)); line(im, (8, 10), (8, 21)); line(im, (3, 18), (12, 18))
    ellipse(im, 8, 0, 14, 7, INK, (240, 220, 140, 255))           # head
    put(im, 12, 3)
    line(im, (9, 7), (9, 10)); line(im, (10, 7), (10, 10))
    if step == 0:
        line(im, (4, 21), (3, 23)); line(im, (11, 21), (12, 23))
    else:
        line(im, (5, 21), (5, 23)); line(im, (10, 21), (10, 23))
    return im


def e_shell(col, f=0):
    im = new(16, 14)
    ellipse(im, 0, 0, 15, 13, INK, col)
    line(im, (3, 4), (12, 4)); line(im, (3, 9), (12, 9))
    x = 4 + (f % 4) * 2
    line(im, (x, 0), (x, 13))
    return im


def e_spiny(step):
    im = new(16, 16)
    ellipse(im, 1, 5, 14, 15, INK, RED)
    for x in (3, 6, 9, 12):
        line(im, (x, 6), (x + 1 - (step * 2), 0 + step))
    put(im, 12, 10)
    return im


def e_buzzy(step):
    im = new(16, 16)
    ellipse(im, 0, 2, 15, 19, INK, (70, 70, 96, 255))
    for y in range(13, 20):
        for x in range(0, 16): put(im, x, y, CLEAR)
    line(im, (0, 11), (15, 11))
    put(im, 11, 8); put(im, 5, 8)
    if step: line(im, (3, 12), (3, 15)); line(im, (12, 12), (12, 15))
    else: line(im, (5, 12), (4, 15)); line(im, (10, 12), (11, 15))
    return im


def e_piranha(step, down=False):
    im = new(16, 24)
    line(im, (8, 23), (8, 12)); line(im, (8, 20), (4, 18)); line(im, (8, 17), (12, 15))
    ellipse(im, 1, 1 + step, 14, 12 + step, INK, RED)
    for x in (4, 7, 10): put(im, x, 5 + step, PAPER)
    line(im, (2, 8 + step), (13, 8 + step))
    for x in (3, 5, 7, 9, 11): put(im, x, 9 + step, INK)
    return im


def e_bullet():
    im = new(16, 14)
    ellipse(im, 0, 0, 15, 13, INK, (60, 60, 80, 255))
    for y in range(14):
        for x in range(0, 7): put(im, x, y, im.getpixel((x, y)) if y in (0, 13) else CLEAR)
    rect(im, 0, 0, 6, 13, INK, (60, 60, 80, 255))
    ellipse(im, 9, 3, 13, 7, INK, PAPER); put(im, 11, 5)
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
