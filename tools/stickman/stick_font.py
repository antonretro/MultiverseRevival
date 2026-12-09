"""Stickman pixel font + HUD sheet (ORIGINAL, ours). A 5x7 upper-case font (lower case shares the shapes), white with the
engine adding its own outline, laid out as the original's Font.png: 16x16 grid of 8x8 cells, one per character code."""
from stick_draw import *

G = {
 "A": "01110/10001/10001/11111/10001/10001/10001", "B": "11110/10001/10001/11110/10001/10001/11110",
 "C": "01110/10001/10000/10000/10000/10001/01110", "D": "11110/10001/10001/10001/10001/10001/11110",
 "E": "11111/10000/10000/11110/10000/10000/11111", "F": "11111/10000/10000/11110/10000/10000/10000",
 "G": "01110/10001/10000/10111/10001/10001/01111", "H": "10001/10001/10001/11111/10001/10001/10001",
 "I": "01110/00100/00100/00100/00100/00100/01110", "J": "00111/00010/00010/00010/00010/10010/01100",
 "K": "10001/10010/10100/11000/10100/10010/10001", "L": "10000/10000/10000/10000/10000/10000/11111",
 "M": "10001/11011/10101/10101/10001/10001/10001", "N": "10001/11001/10101/10011/10001/10001/10001",
 "O": "01110/10001/10001/10001/10001/10001/01110", "P": "11110/10001/10001/11110/10000/10000/10000",
 "Q": "01110/10001/10001/10001/10101/10010/01101", "R": "11110/10001/10001/11110/10100/10010/10001",
 "S": "01111/10000/10000/01110/00001/00001/11110", "T": "11111/00100/00100/00100/00100/00100/00100",
 "U": "10001/10001/10001/10001/10001/10001/01110", "V": "10001/10001/10001/10001/10001/01010/00100",
 "W": "10001/10001/10001/10101/10101/11011/10001", "X": "10001/10001/01010/00100/01010/10001/10001",
 "Y": "10001/10001/01010/00100/00100/00100/00100", "Z": "11111/00001/00010/00100/01000/10000/11111",
 "0": "01110/10001/10011/10101/11001/10001/01110", "1": "00100/01100/00100/00100/00100/00100/01110",
 "2": "01110/10001/00001/00010/00100/01000/11111", "3": "11110/00001/00001/01110/00001/00001/11110",
 "4": "00010/00110/01010/10010/11111/00010/00010", "5": "11111/10000/11110/00001/00001/10001/01110",
 "6": "00110/01000/10000/11110/10001/10001/01110", "7": "11111/00001/00010/00100/01000/01000/01000",
 "8": "01110/10001/10001/01110/10001/10001/01110", "9": "01110/10001/10001/01111/00001/00010/01100",
 " ": "00000/00000/00000/00000/00000/00000/00000", ".": "00000/00000/00000/00000/00000/01100/01100",
 ",": "00000/00000/00000/00000/01100/00100/01000", "!": "00100/00100/00100/00100/00100/00000/00100",
 "?": "01110/10001/00001/00110/00100/00000/00100", ":": "00000/01100/01100/00000/01100/01100/00000",
 ";": "00000/01100/01100/00000/01100/00100/01000", "-": "00000/00000/00000/11111/00000/00000/00000",
 "+": "00000/00100/00100/11111/00100/00100/00000", "=": "00000/00000/11111/00000/11111/00000/00000",
 "*": "00000/10101/01110/11111/01110/10101/00000", "/": "00001/00001/00010/00100/01000/10000/10000",
 "\\": "10000/10000/01000/00100/00010/00001/00001", "(": "00010/00100/01000/01000/01000/00100/00010",
 ")": "01000/00100/00010/00010/00010/00100/01000", "[": "01110/01000/01000/01000/01000/01000/01110",
 "]": "01110/00010/00010/00010/00010/00010/01110", "'": "00100/00100/01000/00000/00000/00000/00000",
 "\"": "01010/01010/00000/00000/00000/00000/00000", "%": "11001/11010/00010/00100/01000/01011/10011",
 "#": "01010/01010/11111/01010/11111/01010/01010", "&": "01100/10010/10100/01000/10101/10010/01101",
 "@": "01110/10001/10111/10101/10111/10000/01110", "_": "00000/00000/00000/00000/00000/00000/11111",
 "<": "00010/00100/01000/10000/01000/00100/00010", ">": "01000/00100/00010/00001/00010/00100/01000",
 "{": "00110/00100/00100/01000/00100/00100/00110", "}": "01100/00100/00100/00010/00100/00100/01100",
 "|": "00100/00100/00100/00100/00100/00100/00100", "~": "00000/00000/01000/10101/00010/00000/00000",
 "^": "00100/01010/10001/00000/00000/00000/00000", "`": "01000/00100/00000/00000/00000/00000/00000",
}


def glyph_rows(ch):
    key = ch.upper() if ch.upper() in G else ch
    return G.get(key, G["?"]).split("/")


def draw_glyph(im, rows, x, y, col=(255, 255, 255, 255)):
    for ry, row in enumerate(rows):
        for rx, v in enumerate(row):
            if v == "1":
                put(im, x + rx, y + ry, col)


def font():
    """Font.png (128x128) and FontPP.sprite frames (trimmed to the ink)."""
    im = new(128, 128)
    frames = []
    for code in range(256):
        cx, cy = (code % 16) * 8, (code // 16) * 8
        ch = chr(code)
        if code == 3:                                    # the font's coin ('$' in a level's text)
            ellipse(im, cx + 1, cy, cx + 6, cy + 7, (255, 255, 255, 255), (255, 255, 255, 255))
            line(im, (cx + 3, cy + 2), (cx + 3, cy + 5), (200, 150, 30, 255)); line(im, (cx + 4, cy + 2), (cx + 4, cy + 5), (200, 150, 30, 255))
        elif 32 <= code < 127:
            draw_glyph(im, glyph_rows(ch), cx + 1, cy)
        # ink bounds for the proportional sheet
        xs = [x for x in range(8) for y in range(8) if im.getpixel((cx + x, cy + y))[3]]
        if xs:
            x0, x1 = min(xs), max(xs) + 1
        else:
            x0, x1 = 0, 3                                  # a space is 3 wide
        frames.append((cx + x0, cy, cx + x1, cy + 8))
    return im, frames


# ---- HUD sheet (Hud.sprite numbering, see game/ui/Hud.h) -------------------------------------------------------------------
W = (255, 255, 255, 255)


def hud_digit(ch):
    """White digit on an ink outline: reads on paper and on dark stages. 7x9, anchor top-left."""
    d = new(7, 9)
    draw_glyph(d, glyph_rows(ch), 1, 1, W)
    return d


def outlined(im):
    return im


def _outlined_unused(im):
    """Adds a 1 px ink outline around the non-clear pixels of `im` (grown by 1 on every side)."""
    out = new(im.width + 2, im.height + 2)
    src = new(im.width + 2, im.height + 2)
    src.alpha_composite(im, (1, 1))
    for y in range(src.height):
        for x in range(src.width):
            if src.getpixel((x, y))[3]:
                for dx in (-1, 0, 1):
                    for dy in (-1, 0, 1):
                        if 0 <= x + dx < src.width and 0 <= y + dy < src.height and not src.getpixel((x + dx, y + dy))[3]:
                            put(out, x + dx, y + dy, INK)
    out.alpha_composite(src)
    return out


def banner(text, w):
    im = new(w, 12)
    x = (w - (len(text) * 6 - 1)) // 2
    t = new(w + 4, 14)
    for ch in text:
        if ch != " ":
            draw_glyph(t, glyph_rows(ch), x + 2, 3, W)
        x += 6
    return outlined(t.crop((1, 1, w + 3, 13)))


def head(col):
    im = new(12, 12)
    ellipse(im, 2, 1, 9, 8, W, W)
    for x in range(2, 10): put(im, x, 3, col); put(im, x, 4, col)
    put(im, 1, 4, col); put(im, 0, 6, col)
    line(im, (5, 9), (5, 11), W); line(im, (6, 9), (6, 11), W)
    return im


def hud():
    cells = {}
    anchors = {}
    for i, ch in enumerate("0123456789"):
        cells[i] = hud_digit(ch); anchors[i] = (0, 0)
    cells[10] = new(5, 1, W); anchors[10] = (1, 3)            # '-'
    clock = new(7, 9); ellipse(clock, 0, 0, 6, 6, W, W); line(clock, (3, 3), (3, 1), (110, 110, 120, 255)); line(clock, (3, 3), (5, 3), (110, 110, 120, 255))
    cells[11] = clock; anchors[11] = (0, 0)
    for k, w in enumerate((7, 4, 7)):                                  # coin spin 12,13,14 (13 narrow)
        c = new(7, 9)
        ellipse(c, (7 - w) // 2, 0, (7 - w) // 2 + w - 1, 8, GOLD, GOLD)
        cells[12 + k] = c; anchors[12 + k] = (0, 0)
    cells[15] = outlined(glyph_im("{")); cells[16] = outlined(glyph_im("+")); cells[17] = outlined(glyph_im("=")); cells[18] = outlined(glyph_im("}"))
    cells[19] = outlined(glyph_im("[")); cells[20] = outlined(glyph_im("~")); cells[21] = outlined(glyph_im("`")); cells[22] = outlined(glyph_im("]"))
    for i in range(15, 23): anchors[i] = (0, 0)
    def arrow(col):
        a = new(7, 9)
        for k in range(4):
            line(a, (k, 1 + k), (k, 7 - k), col)
        return outlined(a.crop((0, 0, 4, 9)))
    cells[23] = arrow(W); anchors[23] = (0, 0)
    cells[24] = arrow(RED); anchors[24] = (0, 0)
    cells[25] = head(RED); anchors[25] = (6, 12)
    x = new(7, 9); draw_glyph(x, ["00000"] * 1 + ["10001", "01010", "00100", "01010", "10001"], 1, 1, W)
    cells[26] = outlined(glyph_im("X")); anchors[26] = (0, 0)
    box = new(28, 28); rect(box, 0, 0, 27, 27, W, None); rect(box, 1, 1, 26, 26, (180, 176, 168, 255), None)
    cells[27] = box; anchors[27] = (14, 28)
    cells[28] = outlined(glyph_im("/")); anchors[28] = (0, 0)
    for k, (t, w) in enumerate((("GAME OVER", 85), ("TIME UP", 70), ("STAGE CLEAR", 94), ("HURRY UP", 80))):
        cells[29 + k] = banner(t, w); anchors[29 + k] = (cells[29 + k].width // 2, cells[29 + k].height)
    lab = outlined(glyph_im("H")); cells[33] = lab; anchors[33] = (0, 0)
    for k, col in enumerate((RED, (200, 196, 186, 255), (130, 130, 140, 255))):
        h = new(9, 8)
        ellipse(h, 0, 0, 4, 4, col, col); ellipse(h, 4, 0, 8, 4, col, col)
        for y in range(3, 8):
            for x in range(0, 9): put(h, x, y, CLEAR)
        line(h, (0, 3), (4, 7), col); line(h, (8, 3), (4, 7), col)
        for y in range(1, 4): put(h, 3, y, col)
        cells[34 + k] = h; anchors[34 + k] = (0, 0)
    cells[37] = outlined(glyph_im(":")); cells[38] = outlined(glyph_im(".")); anchors[37] = anchors[38] = (0, 0)
    cells[39] = clock; anchors[39] = (0, 0)
    cells[40] = head((50, 170, 70, 255)); cells[41] = head((60, 110, 220, 255)); cells[42] = head((150, 150, 160, 255)); cells[43] = head((240, 150, 190, 255))
    for i in (40, 41, 42, 43): anchors[i] = (6, 12)
    return cells, anchors


def glyph_im(ch):
    im = new(5, 7)
    draw_glyph(im, glyph_rows(ch), 0, 0, W)
    return im
