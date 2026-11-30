"""Pixel art sample for Multiverse Revival's own default style (F3): original hero, tiles, blocks, enemy, pickup, sky.
Draws a 320x180 scene at 1x, writes it 4x (1280x720) with nearest-neighbour scaling."""
from PIL import Image
import sys, random

W, H = 320, 180
img = Image.new("RGBA", (W, H))
px = img.load()

def put(x, y, c):
    if 0 <= x < W and 0 <= y < H and c is not None:
        px[x, y] = c

def sprite(rows, pal, ox, oy, flip=False):
    for y, row in enumerate(rows):
        for x, ch in enumerate(row):
            c = pal.get(ch)
            if c is not None:
                put(ox + ((len(row) - 1 - x) if flip else x), oy + y, c)

# ---- palette (soft dusk, our own) ----
SKY = [(255, 196, 140), (250, 170, 150), (214, 150, 182), (150, 128, 196), (96, 104, 180)]
HILL_FAR = (126, 110, 186); HILL_FAR_HI = (150, 134, 206)
HILL_NEAR = (78, 140, 150); HILL_NEAR_HI = (104, 170, 166)
GRASS = (92, 214, 150); GRASS_HI = (170, 244, 190); GRASS_DK = (48, 150, 120)
DIRT = (120, 78, 92); DIRT_HI = (150, 100, 110); DIRT_DK = (84, 52, 72); PEB = (176, 132, 128)
OUT = (34, 28, 48)

# ---- sky gradient with dithering ----
bands = [0, 30, 60, 95, 130, 180]
for y in range(H):
    for i in range(5):
        if y < bands[i + 1]:
            t = (y - bands[i]) / (bands[i + 1] - bands[i])
            a, b = SKY[4 - i] if False else SKY[i], SKY[min(i + 1, 4)]
            break
    for x in range(W):
        # 2-colour ordered dither between band colours
        th = ((x & 1) * 2 + (y & 1)) / 4
        put(x, y, b + (255,) if t > 0.5 + (th - 0.375) * 0.6 else a + (255,))

# sun
for y in range(-14, 15):
    for x in range(-14, 15):
        d = x * x + y * y
        if d <= 196:
            put(250 + x, 48 + y, (255, 238, 190, 255) if d < 120 else (255, 214, 160, 255))

# clouds (rounded, two-tone)
def cloud(cx, cy, w):
    for x in range(-w, w + 1):
        h = int(5 * (1 - (x / w) ** 2) ** 0.5) + 2
        for y in range(-h, 3):
            put(cx + x, cy + y, (255, 240, 236, 255) if y < 1 else (240, 210, 222, 255))
cloud(60, 34, 22); cloud(84, 30, 14); cloud(176, 22, 18); cloud(300, 74, 16)

# far hills
random.seed(3)
for x in range(W):
    h = 112 + int(10 * __import__("math").sin(x / 23.0) + 6 * __import__("math").sin(x / 9.0 + 1))
    for y in range(h, H):
        put(x, y, (HILL_FAR_HI if y < h + 2 else HILL_FAR) + (255,))
# near hills with little trees
import math
for x in range(W):
    h = 128 + int(8 * math.sin(x / 31.0 + 2) + 4 * math.sin(x / 13.0))
    for y in range(h, H):
        put(x, y, (HILL_NEAR_HI if y < h + 2 else HILL_NEAR) + (255,))
for tx in (24, 70, 140, 210, 268, 300):
    base = 128 + int(8 * math.sin(tx / 31.0 + 2) + 4 * math.sin(tx / 13.0))
    for y in range(base - 10, base):
        r = (y - (base - 10)) // 2 + 1
        for x in range(-r, r + 1):
            put(tx + x, y, (60, 120, 130, 255))

# ---- ground tiles: 16x16, top row of grass with tufts ----
GROUND_Y = 148
def ground_tile(ox, oy, top):
    for y in range(16):
        for x in range(16):
            c = DIRT
            if (x * 7 + y * 3) % 11 == 0: c = DIRT_DK
            if (x + y * 5) % 13 == 0: c = DIRT_HI
            put(ox + x, oy + y, c + (255,))
    for (x, y) in [(3, 9), (11, 5), (7, 13), (13, 12)]:
        put(ox + x, oy + y, PEB + (255,)); put(ox + x + 1, oy + y, PEB + (255,))
    if top:
        for x in range(16):
            gh = 4 + (1 if x % 5 in (1, 2) else 0)
            for y in range(gh):
                put(ox + x, oy + y, (GRASS_HI if y == 0 else GRASS if y < gh - 1 else GRASS_DK) + (255,))
        for x in (2, 9, 14):
            put(ox + x, oy - 1, GRASS + (255,)); put(ox + x, oy - 2, GRASS_HI + (255,))

for tx in range(0, W, 16):
    if 160 <= tx < 192:  # a pit
        continue
    for ty, top in ((GROUND_Y, True), (GROUND_Y + 16, False)):
        ground_tile(tx, ty, top)
# raised step
for tx in range(240, 288, 16):
    ground_tile(tx, GROUND_Y - 16, True); ground_tile(tx, GROUND_Y, False)

# ---- blocks: "spark block" (our item block) and a cracked stone block ----
SPARK = ["OOOOOOOOOOOOOOOO",
         "OyyyyyyyyyyyyyyO",
         "Oy..........ttyO",
         "Oy.....w.....tyO",
         "Oy....www.....yO",
         "Oy..wwwwwww...yO",
         "Oy...wwwww....yO",
         "Oy....w.w.....yO",
         "Oy...w...w....yO",
         "Oy............yO",
         "Oy............yO",
         "Oy............yO",
         "Oyb..........byO",
         "Oybbbbbbbbbbbb.O",
         "O.............OO",
         "OOOOOOOOOOOOOOOO"]
spal = {"O": OUT + (255,), "y": (120, 210, 255, 255), ".": (70, 150, 230, 255), "t": (200, 240, 255, 255),
        "w": (255, 255, 255, 255), "b": (40, 96, 180, 255)}
STONE = ["OOOOOOOOOOOOOOOO",
         "OhhhhhhhOhhhhhhO",
         "Ohsssss.Ohssss.O",
         "Ohsssss.Ohssss.O",
         "Oh.....dOh....dO",
         "OOOOOOOOOOOOOOOO",
         "OhhhOhhhhhhhOhhO",
         "Ohs.Ohssssss.Oh.O"[:16],
         "Ohs.Ohssssss.OhsO",
         "Oh.dOh......dOh.O",
         "OOOOOOOOOOOOOOOO",
         "OhhhhhhOhhhhhhhO",
         "Ohsssss.Ohsssss.O"[:16],
         "Ohsssss.Ohsssss.O"[:16],
         "Oh....dOh.....dO",
         "OOOOOOOOOOOOOOOO"]
stpal = {"O": OUT + (255,), "h": (214, 190, 214, 255), "s": (180, 150, 186, 255), ".": (150, 118, 160, 255), "d": (120, 92, 136, 255)}
for bx in (96, 112, 128):
    sprite(STONE, stpal, bx, 96)
sprite(SPARK, spal, 112, 96)
sprite(SPARK, spal, 256, 80)

# ---- pickup: star-gem ----
GEM = ["...OO...",
       "..OwgO..",
       ".OwggGO.",
       "OwggggGO",
       "OggggGGO",
       ".OgGGGO.",
       "..OGGO..",
       "...OO..."]
gpal = {"O": OUT + (255,), "w": (255, 250, 220, 255), "g": (255, 200, 90, 255), "G": (230, 140, 60, 255)}
for gx in (100, 116, 132, 176, 192):
    sprite(GEM, gpal, gx + 4, 78 if gx < 150 else 112)

# ---- enemy: "Puff", a grumpy dust-cloud blob ----
PUFF = ["....OOOOOO....",
        "..OOppppppOO..",
        ".OppPPppppppO.",
        "OppPPpppppppqO",
        "OpppwwppwwppqO",
        "OppwOwppwOwpqO",
        "OppwOwppwOwpqO",
        "OpppppOOppppqO",
        "OqpppppppppqqO",
        ".OqqpppppqqqO.",
        "..OO.OOO.OO...",
        "..O...O...O..."]
ppal = {"O": OUT + (255,), "p": (240, 120, 150, 255), "P": (255, 190, 200, 255), "q": (190, 80, 120, 255), "w": (255, 255, 255, 255)}
sprite(PUFF, ppal, 214, GROUND_Y - 12)

# ---- hero: "Revi", a small adventurer with a teal hood, big eyes and a trailing scarf (not Mario) ----
HERO = ["......OOOOO.....",
        "....OOhhhhhOO...",
        "...OhhHHhhhhhO..",
        "..OhhHHhhhhhhhO.",
        "..OhhhhhhhhhhhO.",
        "..OhOOOOOOOOOhO.",
        ".OhOffffffffOhO.",
        ".OhOfwOffwOffOO.",
        ".OhOfwOffwOffO..",
        "..OOffffffffO...",
        "sssOOffrrffO....",
        "SsssOOOOOOO.....",
        "..OjjjjjjjjO....",
        ".OjjJjjjjjjjO...",
        ".OjjJjjjjjjjO...",
        "..OOjjjOOjjO....",
        "...ObbO..ObbO...",
        "...OOOO..OOOO..."]
hpal = {"O": OUT + (255,), "h": (60, 200, 190, 255), "H": (150, 240, 220, 255), "f": (255, 214, 180, 255),
        "w": (255, 255, 255, 255), "r": (230, 120, 110, 255), "s": (255, 160, 60, 255), "S": (230, 110, 40, 255),
        "j": (250, 236, 210, 255), "J": (255, 255, 240, 255), "b": (110, 70, 60, 255)}
sprite(HERO, hpal, 52, GROUND_Y - 18)

# ---- HUD sample (our own pixel font is out of scope: simple gem counter bars) ----
for x in range(8, 64):
    for y in range(6, 18):
        put(x, y, (34, 28, 48, 200))
sprite(GEM, gpal, 12, 8)
for i, x in enumerate(range(26, 58, 8)):  # "x 12" stand-in blocks
    for y in range(10, 15):
        for xx in range(x, x + 5):
            put(xx, y, (255, 240, 220, 255))

out = sys.argv[1]
img.convert("RGB").resize((W * 4, H * 4), Image.NEAREST).save(out)
print("wrote", out)
