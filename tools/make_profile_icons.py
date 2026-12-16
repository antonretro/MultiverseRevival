"""Built-in profile icons for Multiverse Revival's base game (original art, no Nintendo).
16 x 16 pixel icons drawn from code, so they can be regenerated and tweaked.
Usage: python -I tools/make_profile_icons.py <out_dir>   -> <out_dir>/icons/NN_name.png + preview.png (8x, labelled grid)
The game reads them from data/ours/Resources/Sprite/ProfileIcons (copy icons/*.png there).
"""
import math, os, sys
from PIL import Image, ImageDraw

N = 16
OUT = (20, 20, 28, 255)        # outline
CLEAR = (0, 0, 0, 0)


def blank():
    return Image.new('RGBA', (N, N), CLEAR)


def disc(im, fill, cx=7.5, cy=7.5, r=7.2, outline=OUT):
    px = im.load()
    for y in range(N):
        for x in range(N):
            d = math.hypot(x - cx, y - cy)
            if d <= r - 1:
                px[x, y] = fill
            elif d <= r:
                px[x, y] = outline


def shade(im, base, dark, cx=7.5, cy=7.5, r=7.2):
    """Darker crescent at the lower right, light dot top left: reads as round at 16 px."""
    px = im.load()
    for y in range(N):
        for x in range(N):
            if px[x, y] == base and math.hypot(x - cx + 2, y - cy + 2) > r - 0.5:
                px[x, y] = dark
    if px[4, 3] == base:
        px[4, 3] = (255, 255, 255, 255)


def put(im, pts, c):
    px = im.load()
    for x, y in pts:
        if 0 <= x < N and 0 <= y < N:
            px[x, y] = c


def rect(im, x0, y0, x1, y1, c):
    put(im, [(x, y) for y in range(y0, y1 + 1) for x in range(x0, x1 + 1)], c)


def grid(im, rows, pal, ox=0, oy=0):
    for y, row in enumerate(rows):
        for x, ch in enumerate(row):
            if ch in pal:
                put(im, [(ox + x, oy + y)], pal[ch])


YEL, YELD = (255, 214, 64, 255), (232, 168, 32, 255)
WHITE, BLACK = (255, 255, 255, 255), OUT
RED, PINK = (226, 60, 60, 255), (255, 128, 160, 255)
BLUE, CYAN = (66, 120, 230, 255), (120, 210, 255, 255)
GREEN, GREEND = (90, 200, 90, 255), (50, 150, 60, 255)


def smiley(base=YEL, dark=YELD):
    im = blank()
    disc(im, base)
    shade(im, base, dark)
    return im


# ---- derpy smileys --------------------------------------------------------------------------------
def happy():
    im = smiley()
    put(im, [(5, 5), (5, 6), (10, 5), (10, 6)], BLACK)
    put(im, [(4, 9), (5, 10), (6, 11), (7, 11), (8, 11), (9, 11), (10, 10), (11, 9)], BLACK)
    return im


def derp():  # one big eye, one tiny, tongue out sideways
    im = smiley()
    rect(im, 3, 4, 6, 7, WHITE); put(im, [(5, 6), (6, 6), (5, 7)], BLACK)
    put(im, [(3, 3), (4, 3), (5, 3), (6, 3), (2, 4), (7, 4), (2, 5), (7, 5), (2, 6), (7, 6), (2, 7), (7, 7), (3, 8), (4, 8), (5, 8), (6, 8)], BLACK)
    put(im, [(10, 6), (11, 6)], BLACK)
    put(im, [(5, 11), (6, 11), (7, 11), (8, 11), (9, 11), (10, 10)], BLACK)
    rect(im, 8, 12, 9, 13, PINK); put(im, [(8, 14), (9, 14)], RED)
    return im


def crosseyed():
    im = smiley()
    rect(im, 3, 4, 6, 7, WHITE); rect(im, 9, 4, 12, 7, WHITE)
    put(im, [(6, 6), (6, 5), (9, 6), (9, 5)], BLACK)
    put(im, [(6, 11), (7, 10), (8, 11), (9, 10), (10, 11)], BLACK)  # wobbly mouth
    return im


def tongue():
    im = smiley()
    put(im, [(4, 5), (5, 4), (6, 5), (9, 5), (10, 4), (11, 5)], BLACK)  # ^ ^ eyes
    rect(im, 4, 9, 11, 9, BLACK)
    rect(im, 6, 10, 9, 12, PINK); put(im, [(7, 11), (7, 12)], RED)
    put(im, [(5, 10), (10, 10), (6, 13), (7, 13), (8, 13), (9, 13)], BLACK)
    return im


def wink():
    im = smiley()
    put(im, [(5, 5), (5, 6)], BLACK)
    put(im, [(9, 6), (10, 5), (11, 6)], BLACK)
    put(im, [(4, 9), (5, 10), (6, 11), (7, 11), (8, 11), (9, 11), (10, 10), (11, 9)], BLACK)
    put(im, [(9, 12), (10, 12), (10, 11)], PINK)
    return im


def cool():
    im = smiley()
    rect(im, 2, 5, 13, 5, BLACK)
    rect(im, 3, 5, 6, 7, BLACK); rect(im, 9, 5, 12, 7, BLACK)
    put(im, [(4, 6), (10, 6)], (120, 120, 160, 255))
    put(im, [(6, 11), (7, 11), (8, 11), (9, 10), (10, 10)], BLACK)  # smirk
    return im


def sleepy():
    im = smiley()
    rect(im, 4, 6, 6, 6, BLACK); rect(im, 9, 6, 11, 6, BLACK)
    rect(im, 6, 10, 9, 12, BLACK); rect(im, 7, 11, 8, 11, (140, 40, 40, 255))
    put(im, [(12, 1), (13, 1), (14, 1), (13, 2), (12, 3), (13, 3), (14, 3)], BLUE)  # z
    return im


def shocked():
    im = smiley()
    rect(im, 3, 3, 6, 7, WHITE); rect(im, 9, 3, 12, 7, WHITE)
    put(im, [(4, 5), (5, 5), (10, 5), (11, 5)], BLACK)
    rect(im, 6, 9, 9, 13, BLACK); rect(im, 7, 10, 8, 12, (140, 40, 40, 255))
    return im


def angry():
    im = smiley(RED, (180, 40, 40, 255))
    put(im, [(3, 4), (4, 5), (5, 5), (6, 6), (12, 4), (11, 5), (10, 5), (9, 6)], BLACK)
    put(im, [(5, 7), (10, 7)], BLACK)
    put(im, [(4, 11), (5, 10), (6, 10), (7, 10), (8, 10), (9, 10), (10, 10), (11, 11)], BLACK)
    return im


def nerd():
    im = smiley()
    for ox in (2, 9):
        put(im, [(ox, 4), (ox + 1, 4), (ox + 2, 4), (ox + 3, 4), (ox, 7), (ox + 1, 7), (ox + 2, 7), (ox + 3, 7),
                 (ox, 5), (ox, 6), (ox + 3, 5), (ox + 3, 6)], BLACK)
        put(im, [(ox + 1, 5), (ox + 2, 5), (ox + 1, 6)], WHITE)
        put(im, [(ox + 2, 6)], BLACK)
    put(im, [(6, 5), (7, 5), (8, 5)], BLACK)
    put(im, [(5, 10), (6, 11), (7, 11), (8, 11), (9, 11), (10, 10)], BLACK)
    rect(im, 7, 12, 8, 12, WHITE)  # buck teeth
    return im


def drool():
    im = smiley()
    put(im, [(4, 6), (5, 5), (6, 6), (9, 6), (10, 5), (11, 6)], BLACK)
    rect(im, 5, 9, 10, 9, BLACK); put(im, [(5, 10), (10, 10), (6, 11), (7, 11), (8, 11), (9, 11)], BLACK)
    put(im, [(10, 11), (10, 12), (10, 13), (11, 14)], CYAN)
    return im


def love():
    im = smiley()
    for ox in (3, 9):
        put(im, [(ox, 4), (ox + 2, 4), (ox - 0, 5), (ox + 1, 5), (ox + 2, 5), (ox + 1, 6)], RED)
        put(im, [(ox + 3, 4), (ox + 3, 5), (ox + 2, 6)], RED)
    put(im, [(4, 9), (5, 10), (6, 11), (7, 11), (8, 11), (9, 11), (10, 10), (11, 9)], BLACK)
    return im


def sick():
    im = smiley(GREEN, GREEND)
    put(im, [(4, 5), (6, 5), (5, 6), (4, 7), (6, 7), (9, 5), (11, 5), (10, 6), (9, 7), (11, 7)], BLACK)  # X X
    put(im, [(4, 11), (5, 10), (6, 11), (7, 10), (8, 11), (9, 10), (10, 11), (11, 10)], BLACK)
    return im


def upside():
    return happy().rotate(180)


def silly_teeth():
    im = smiley(CYAN, (70, 160, 220, 255))
    rect(im, 4, 4, 5, 6, BLACK); put(im, [(10, 5), (11, 5)], BLACK)
    rect(im, 3, 9, 12, 12, BLACK); rect(im, 4, 9, 11, 10, WHITE); put(im, [(6, 10), (9, 10)], BLACK)
    rect(im, 5, 11, 10, 11, (160, 40, 60, 255))
    return im


def melting():
    im = smiley()
    px = im.load()
    for x, depth in ((5, 2), (8, 3), (11, 1)):
        for d in range(depth):
            put(im, [(x, 14 + d) if 14 + d < N else (x, 15)], YEL)
    put(im, [(5, 6), (10, 6)], BLACK)
    put(im, [(5, 10), (6, 10), (7, 9), (8, 9), (9, 10), (10, 10)], BLACK)
    put(im, [(13, 4), (13, 5)], CYAN)  # sweat
    return im


# ---- other stuff ----------------------------------------------------------------------------------
def heart():
    im = blank()
    grid(im, [
        "..xxx....xxx..",
        ".xRRRx..xRRRx.",
        "xRWRRRxxRRRRRx",
        "xRWRRRRRRRRRRx",
        "xRRRRRRRRRRRRx",
        "xRRRRRRRRRRRDx",
        ".xRRRRRRRRRDx.",
        "..xRRRRRRRDx..",
        "...xRRRRRDx...",
        "....xRRRDx....",
        ".....xRDx.....",
        "......xx......",
    ], {'x': OUT, 'R': RED, 'W': WHITE, 'D': (170, 30, 40, 255)}, 1, 2)
    return im


def star():
    im = blank()
    grid(im, [
        ".......x.......",
        "......xYx......",
        "......xYx......",
        ".....xYYYx.....",
        "xxxxxxYYYxxxxxx",
        "xYYYYYYYYYYYYDx",
        ".xYYYxYYYxYYDx.",
        "..xYYxYYYxYDx..",
        "...xYYYYYYDx...",
        "...xYYYYYYDx...",
        "..xYYYYxYYYDx..",
        "..xYYYx.xYYDx..",
        ".xYYx.....xYDx.",
        ".xxx.......xxx.",
    ], {'x': OUT, 'Y': YEL, 'D': YELD}, 0, 1)
    return im


def ghost():
    im = blank()
    grid(im, [
        "....xxxxxx....",
        "...xWWWWWWx...",
        "..xWWWWWWWWx..",
        ".xWWxxWWxxWWx.",
        ".xWWxxWWxxWWx.",
        ".xWWWWWWWWWWx.",
        ".xWWWWxxWWWWx.",
        ".xWWWWxxWWWWx.",
        ".xWWWWWWWWWGx.",
        ".xWWWWWWWWWGx.",
        ".xWWWWWWWWWGx.",
        ".xWWxWWWxWWGx.",
        ".xWx.xWx.xWGx.",
        "..x...x...xx..",
    ], {'x': OUT, 'W': WHITE, 'G': (190, 200, 220, 255)}, 1, 1)
    return im


def cat():
    im = blank()
    O = (255, 160, 70, 255)
    grid(im, [
        ".x..........x.",
        "xOx........xOx",
        "xOOx......xOOx",
        "xOOOxxxxxxOOOx",
        "xOOOOOOOOOOOOx",
        "xOOxxOOOOxxOOx",
        "xOOxWOOOOxWOOx",
        "xOOOOOOOOOOOOx",
        "xPOOOOxxOOOOPx",
        "xOOOOxOOxOOOOx",
        ".xOOOOOOOOOOx.",
        "..xxxxxxxxxx..",
    ], {'x': OUT, 'O': O, 'W': WHITE, 'P': PINK}, 1, 2)
    return im


def slime():
    im = blank()
    grid(im, [
        "......xx......",
        ".....xGGx.....",
        "....xGWGGx....",
        "...xGWGGGGx...",
        "..xGGGGGGGGx..",
        ".xGGxxGGxxGGx.",
        ".xGGxxGGxxGGx.",
        "xGGGGGGGGGGGGx",
        "xGGGGxxxxGGGDx",
        "xGGGGGGGGGGGDx",
        "xDGGGGGGGGGDDx",
        ".xxxxxxxxxxxx.",
    ], {'x': OUT, 'G': GREEN, 'D': GREEND, 'W': (200, 255, 200, 255)}, 1, 3)
    return im


def pizza():
    im = blank()
    C, S, P = (240, 200, 110, 255), (255, 220, 90, 255), (210, 50, 40, 255)
    grid(im, [
        "xxxxxxxxxxxxxx",
        "xCCCCCCCCCCCCx",
        "xCCCCCCCCCCCCx",
        ".xSSPPSSSSSSx.",
        ".xSPPPSSSPPSx.",
        "..xSPSSSSPPx..",
        "..xSSSSSSSSx..",
        "...xSSPPSSx...",
        "...xSSPPSSx...",
        "....xSSSSx....",
        ".....xSSx.....",
        ".....xSSx.....",
        "......xx......",
    ], {'x': OUT, 'C': C, 'S': S, 'P': P}, 1, 1)
    return im


def skull():
    im = blank()
    B = (230, 230, 220, 255)
    grid(im, [
        "...xxxxxxxx...",
        "..xBBBBBBBBx..",
        ".xBBBBBBBBBBx.",
        "xBBBBBBBBBBBBx",
        "xBBxxxBBxxxBBx",
        "xBBxxxBBxxxBBx",
        "xBBxxxBBxxxBBx",
        "xBBBBBxxBBBBBx",
        ".xBBBBBBBBBBx.",
        "..xBxBxBxBxx..",
        "..xBBBBBBBBx..",
        "...xxxxxxxx...",
    ], {'x': OUT, 'B': B}, 1, 2)
    return im


def rocket():
    im = blank()
    grid(im, [
        "......xx......",
        ".....xWWx.....",
        "....xWWWWx....",
        "....xWBBWx....",
        "....xWBBWx....",
        "....xWWWWx....",
        "....xWWWWx....",
        "...xRxWWxRx...",
        "..xRRxWWxRRx..",
        "..xRxxWWxxRx..",
        "...x.xOOx.x...",
        ".....xOYx.....",
        "......xx......",
    ], {'x': OUT, 'W': (230, 235, 245, 255), 'B': CYAN, 'R': RED, 'O': (255, 140, 40, 255), 'Y': YEL}, 1, 1)
    return im


def gamepad():
    im = blank()
    G = (110, 110, 130, 255)
    grid(im, [
        "..xxxxxxxxxx..",
        ".xGGGGGGGGGGx.",
        "xGGxGGGGGGRGGx",
        "xGxxxGGGGBGRGx",
        "xGGxGGxxGGBGGx",
        "xGGGGGGGGGGGGx",
        "xGGGxxxxxxGGGx",
        ".xxx......xxx.",
    ], {'x': OUT, 'G': G, 'R': RED, 'B': BLUE}, 1, 4)
    return im


def crown():
    im = blank()
    grid(im, [
        "x.....xx.....x",
        "xx...xYYx...xx",
        "xYx..xYYx..xYx",
        "xYYx.xYYx.xYYx",
        "xYYYxYYYYxYYYx",
        "xYYYYYYYYYYYYx",
        "xYRYYYBBYYYRYx",
        "xYYYYYYYYYYYDx",
        "xxxxxxxxxxxxxx",
    ], {'x': OUT, 'Y': YEL, 'D': YELD, 'R': RED, 'B': BLUE}, 1, 4)
    return im


def cupcake():
    im = blank()
    grid(im, [
        "......xx......",
        ".....xRRx.....",
        "....xxxxxx....",
        "...xPPPWPPx...",
        "..xPWPPPPPPx..",
        ".xPPPPPPWPPPx.",
        ".xxxxxxxxxxxx.",
        "..xBbBbBbBbx..",
        "..xBbBbBbBbx..",
        "...xBbBbBbx...",
        "...xBbBbBbx...",
        "....xxxxxx....",
    ], {'x': OUT, 'R': RED, 'P': PINK, 'W': WHITE, 'B': (150, 90, 50, 255), 'b': (120, 70, 40, 255)}, 1, 2)
    return im


def robot():
    im = blank()
    M = (160, 170, 190, 255)
    grid(im, [
        "......xx......",
        "......xR......",
        "..xxxxxxxxxx..",
        ".xMMMMMMMMMMx.",
        "xxMxxxMMxxxMxx",
        "xxMxCxMMxCxMxx",
        "xxMxxxMMxxxMxx",
        ".xMMMMMMMMMMx.",
        ".xMMxWxWxWMMx.",
        ".xMMxxxxxxMMx.",
        "..xxxxxxxxxx..",
    ], {'x': OUT, 'M': M, 'R': RED, 'C': CYAN, 'W': WHITE}, 1, 2)
    return im


ICONS = [
    ('happy', happy), ('derp', derp), ('crosseyed', crosseyed), ('tongue', tongue), ('wink', wink), ('cool', cool),
    ('sleepy', sleepy), ('shocked', shocked), ('angry', angry), ('nerd', nerd), ('drool', drool), ('love', love),
    ('sick', sick), ('upside_down', upside), ('silly_teeth', silly_teeth), ('melting', melting),
    ('heart', heart), ('star', star), ('ghost', ghost), ('cat', cat), ('slime', slime), ('pizza', pizza),
    ('skull', skull), ('rocket', rocket), ('gamepad', gamepad), ('crown', crown), ('cupcake', cupcake), ('robot', robot),
]


def main(out):
    os.makedirs(os.path.join(out, 'icons'), exist_ok=True)
    S, cols = 8, 7
    cell = N * S + 24
    rows = (len(ICONS) + cols - 1) // cols
    sheet = Image.new('RGBA', (cols * cell, rows * (cell + 14)), (44, 48, 72, 255))
    d = ImageDraw.Draw(sheet)
    for i, (name, fn) in enumerate(ICONS):
        im = fn()
        im.save(os.path.join(out, 'icons', f'{i:02d}_{name}.png'))
        x, y = (i % cols) * cell + 12, (i // cols) * (cell + 14) + 10
        d.rounded_rectangle([x - 6, y - 6, x + N * S + 6, y + N * S + 6], 10, fill=(70, 76, 110, 255))
        sheet.alpha_composite(im.resize((N * S, N * S), Image.NEAREST), (x, y))
        d.text((x, y + N * S + 8), name.replace('_', ' '), fill=(230, 230, 240, 255))
    sheet.save(os.path.join(out, 'preview.png'))
    print(len(ICONS), 'icons ->', out)


if __name__ == '__main__':
    main(sys.argv[1])
