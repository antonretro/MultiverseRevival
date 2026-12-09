"""Tiny pixel drawing helpers for the Stickman style (ORIGINAL art, ours). Everything is drawn on the game's own pixel grid:
1-pixel ink lines, flat pale fills, one colour per object so it reads like a pen-and-paper level."""
from PIL import Image, ImageDraw

INK = (20, 20, 28, 255)
PAPER = (246, 244, 236, 255)
TAN = (236, 222, 190, 255)
BRICK = (240, 178, 140, 255)
GOLD = (250, 218, 92, 255)
GOLD_D = (214, 170, 40, 255)
STONE = (206, 200, 188, 255)
GREEN = (150, 214, 150, 255)
GREEN_D = (70, 160, 90, 255)
RED = (230, 50, 50, 255)
BLUE = (96, 150, 220, 255)
BLUE_L = (200, 226, 246, 255)
CLEAR = (0, 0, 0, 0)

# 5x7 pixel font for the few glyphs the art needs ('?', digits, letters used by the HUD)
GLYPHS = {
    "?": ["01110", "10001", "00001", "00110", "00100", "00000", "00100"],
    "0": ["01110", "10001", "10011", "10101", "11001", "10001", "01110"],
    "1": ["00100", "01100", "00100", "00100", "00100", "00100", "01110"],
    "2": ["01110", "10001", "00001", "00010", "00100", "01000", "11111"],
    "3": ["11110", "00001", "00001", "01110", "00001", "00001", "11110"],
    "4": ["00010", "00110", "01010", "10010", "11111", "00010", "00010"],
    "5": ["11111", "10000", "11110", "00001", "00001", "10001", "01110"],
    "6": ["00110", "01000", "10000", "11110", "10001", "10001", "01110"],
    "7": ["11111", "00001", "00010", "00100", "01000", "01000", "01000"],
    "8": ["01110", "10001", "10001", "01110", "10001", "10001", "01110"],
    "9": ["01110", "10001", "10001", "01111", "00001", "00010", "01100"],
}


def new(w=16, h=16, fill=CLEAR):
    return Image.new("RGBA", (w, h), fill)


def put(im, x, y, c=INK):
    if 0 <= x < im.width and 0 <= y < im.height:
        im.putpixel((x, y), c)


def line(im, a, b, c=INK):
    (x0, y0), (x1, y1) = a, b
    dx, dy = abs(x1 - x0), -abs(y1 - y0)
    sx, sy = (1 if x0 < x1 else -1), (1 if y0 < y1 else -1)
    err = dx + dy
    while True:
        put(im, x0, y0, c)
        if (x0, y0) == (x1, y1):
            break
        e2 = 2 * err
        if e2 >= dy:
            err += dy; x0 += sx
        if e2 <= dx:
            err += dx; y0 += sy


def rect(im, x0, y0, x1, y1, outline=INK, fill=None):
    """Inclusive corners."""
    if fill is not None:
        for y in range(y0, y1 + 1):
            for x in range(x0, x1 + 1):
                put(im, x, y, fill)
    if outline is not None:
        for x in range(x0, x1 + 1):
            put(im, x, y0, outline); put(im, x, y1, outline)
        for y in range(y0, y1 + 1):
            put(im, x0, y, outline); put(im, x1, y, outline)


def ellipse(im, x0, y0, x1, y1, outline=INK, fill=None):
    d = ImageDraw.Draw(im)
    d.ellipse([x0, y0, x1, y1], outline=outline, fill=fill)


def glyph(im, ch, x, y, c=INK):
    for ry, row in enumerate(GLYPHS[ch]):
        for rx, v in enumerate(row):
            if v == "1":
                put(im, x + rx, y + ry, c)


def hatch(im, x0, y0, x1, y1, step=4, c=INK, phase=0):
    """Sparse little diagonal strokes (pencil shading) inside a box."""
    for y in range(y0, y1 + 1, step):
        for x in range(x0 + ((y // step + phase) % 2) * (step // 2), x1 + 1, step):
            put(im, x, y, c)
            put(im, x + 1, y - 1, c)


def sheet_from_cells(cells, cols, cw, ch):
    """cells: list of Image (any size <= cw x ch, or None). Returns (sheet, rects) with the frames in a grid."""
    rows = (len(cells) + cols - 1) // cols
    sh = new(cols * cw, rows * ch)
    rects = []
    for i, c in enumerate(cells):
        x, y = (i % cols) * cw, (i // cols) * ch
        if c is not None:
            sh.alpha_composite(c, (x, y))
        rects.append((x, y, x + (c.width if c is not None else cw), y + (c.height if c is not None else ch)))
    return sh, rects


def pack(frames, total, width=256, pad=1):
    """frames: {index: (Image, (ox, oy))}. Shelf-packs them into one sheet; every index below `total` that is not drawn
    gets a 1x1 clear rect at (0, 0), so the original's frame numbers keep their meaning. Returns (sheet, rects, offsets)."""
    x, y, rowh = 2, 0, 1
    placed = {}
    for i in sorted(frames):
        im, off = frames[i]
        if x + im.width + pad > width:
            x, y, rowh = 0, y + rowh + pad, 0
        placed[i] = (x, y)
        x += im.width + pad
        rowh = max(rowh, im.height)
    height = 1
    for i, (px_, py_) in placed.items():
        height = max(height, py_ + frames[i][0].height)
    sheet = new(width, height)
    rects, offs = [], []
    for i in range(total):
        if i in placed:
            im, off = frames[i]
            px_, py_ = placed[i]
            sheet.alpha_composite(im, (px_, py_))
            rects.append((px_, py_, px_ + im.width, py_ + im.height))
            offs.append(off)
        else:
            rects.append((0, 0, 1, 1))
            offs.append((0, 0))
    return sheet, rects, offs
