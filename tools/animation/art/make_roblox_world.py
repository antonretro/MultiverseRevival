"""Our own Roblox-STYLE world (drawn in code, no Roblox files): studded grey baseplate, coloured parts, glowing red kill
bricks, and a blocky skyline. It plugs into the kit as a game style called 'Roblox' (art/themes/Roblox/).

Tile ids follow the game's template so levels work unchanged:
  ground 121 (auto-tiled 184-254) -> baseplate | 1 brick -> blue part | 2 ?-block -> yellow part | 5 used -> grey part
  6 hard block -> KILL BRICK (red neon) | 160-163 ?-anim -> yellow part

    python -I art/make_roblox_world.py
"""
import os
from PIL import Image, ImageDraw

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, 'themes', 'Roblox')


def part(base, stud=True, glow=False):
    """One 16x16 Roblox-style part: flat colour, light top-left edge, dark bottom-right edge, studs on top."""
    r, g, b = base
    im = Image.new('RGBA', (16, 16), base + (255,))
    d = ImageDraw.Draw(im)
    light = (min(255, r + 40), min(255, g + 40), min(255, b + 40), 255)
    dark = (int(r * 0.62), int(g * 0.62), int(b * 0.62), 255)
    d.line([(0, 0), (15, 0)], fill=light); d.line([(0, 0), (0, 15)], fill=light)
    d.line([(0, 15), (15, 15)], fill=dark); d.line([(15, 0), (15, 15)], fill=dark)
    if stud:
        for cx in (4, 11):
            for cy in (4, 11):
                d.ellipse((cx - 2, cy - 2, cx + 2, cy + 2), fill=light)
                d.point([(cx + 1, cy + 2), (cx + 2, cy + 1)], fill=dark)
    if glow:   # neon kill brick: bright core lines
        for y in range(3, 14, 4):
            d.line([(2, y), (13, y)], fill=(255, 140, 120, 255))
    return im


def tiles():
    sheet = Image.new('RGBA', (256, 256), (0, 0, 0, 0))
    plate = part((163, 162, 165))
    blue = part((13, 105, 172))
    yellow = part((245, 205, 48))
    grey = part((99, 95, 98))
    kill = part((255, 40, 30), stud=False, glow=True)

    def put(tid, im):
        sheet.alpha_composite(im, ((tid % 16) * 16, (tid // 16) * 16))
    for tid in range(184, 256):
        put(tid, plate)
    put(1, blue); put(2, yellow); put(5, grey); put(6, kill)
    for tid in (160, 161, 162, 163):
        put(tid, yellow)
    return sheet


def skyline():
    W, H = 512, 432
    im = Image.new('RGBA', (W, H), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    # sky gradient (top transparent -> the style's sky colour shows; bottom paler)
    for y in range(H):
        k = y / H
        d.line([(0, y), (W, y)], fill=(int(120 + 110 * k), int(180 + 60 * k), 255, int(255 * min(1, k * 1.6))))
    # far blocky towers and a floating obby in the distance
    import random
    rnd = random.Random(4)
    x = 0
    while x < W:
        w = rnd.randint(18, 46)
        h = rnd.randint(60, 190)
        c = rnd.choice([(150, 170, 200), (170, 185, 210), (135, 155, 190)])
        d.rectangle((x, H - h, x + w, H), fill=c + (255,))
        d.line([(x, H - h), (x + w, H - h)], fill=(200, 215, 235, 255))
        x += w + rnd.randint(4, 20)
    for i in range(6):
        bx, by = 40 + i * 78, 120 + (i % 3) * 30
        d.rectangle((bx, by, bx + 22, by + 8), fill=(200, 80, 80, 255) if i % 2 else (90, 150, 220, 255))
    return im


if __name__ == '__main__':
    os.makedirs(OUT, exist_ok=True)
    tiles().save(os.path.join(OUT, 'TileOverworld.png'))
    skyline().save(os.path.join(OUT, 'FarBackgroundOverworld.png'))
    print('art/themes/Roblox: TileOverworld.png, FarBackgroundOverworld.png')
