"""Builds the Revival ability cards (SlopeSlide redone, DoubleJump, LongJump, TripleJump) from the game's OWN art:
the existing card template of AbilityFlag.png (Demo 2.1: same bezel, header, sky, bricks), real SMB1 Mario frames
(MarioSmall.sprite) and real SMB1 tiles (TileOverworld.png ground + the 45 degree slope tile gen_slopes.py makes from it).
All of it is Nintendo-derived, so the PNGs are local only (git-ignored): data/ours/Resources/Sprite/AbilityCard<Name>.png
Usage: python -I tools/make_ability_cards.py <Demo 2.1 data folder> [slopes dir] [out dir]
  slopes dir: python -I tools/gen_slopes.py --data recovery/data/v5.22 --out <dir>   (uses SMA4__TileOverworld.png)
"""
import json, os, sys
from PIL import Image

DATA = sys.argv[1]
SLOPES = sys.argv[2] if len(sys.argv) > 2 else 'shots_b55/slopes_out'
OUT = sys.argv[3] if len(sys.argv) > 3 else os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'data', 'ours', 'Resources', 'Sprite')
SPR = os.path.join(DATA, 'Resources', 'Sprite')
SKY = (118, 134, 255, 255)


def load_sheet(name):
    s = json.load(open(os.path.join(SPR, name + '.sprite')))
    return s, Image.open(os.path.join(SPR, name + '.png')).convert('RGBA')


def frame(s, im, idx):
    x0, y0, x1, y1 = map(int, s['Frames'][idx]['Rect'].split())
    return im.crop((x0, y0, x1, y1))


def anim_frame(s, im, name, k=0):
    for a in s['NamedAnimations']:
        if a['Name'] == name:
            return frame(s, im, int(a['Frames'].split(',')[k]))
    raise KeyError(name)


ab_s, ab_im = load_sheet('AbilityFlag')
mario_s, mario_im = load_sheet('MarioSmall')


def card(name):
    return anim_frame(ab_s, ab_im, name)


def base():
    """The template: a real card with its scene wiped to flat sky (header, bezel, brick floor stay)."""
    c = card('GroundPound').copy()
    for y in range(12, 32):
        for x in range(3, 31):
            c.putpixel((x, y), SKY)
    return c


def paste(dst, src, x, y):
    dst.alpha_composite(src, (x, y))


def mario(anim, k=0):
    return anim_frame(mario_s, mario_im, anim, k)


def patch(name, box):
    """A bit of a real card (white puff / speed lines) copied as it is; the card's own background becomes the sky."""
    p = card(name).crop(box)
    for y in range(p.height):
        for x in range(p.width):
            r, g, b, a = p.getpixel((x, y))
            if (r, g, b) in ((0, 0, 0), (31, 31, 31), (80, 165, 148), (65, 111, 113), (86, 98, 185)):
                p.putpixel((x, y), SKY)
    return p


def clip_scene(c, t):
    """Only the scene area (y 12..31, x 3..30) of c goes onto the template, so nothing leaks over the bezel."""
    out = t.copy()
    out.paste(c.crop((3, 12, 31, 32)), (3, 12))
    return out


def lines(c, spots):
    """Speed lines like the existing cards': 1 px white bars, (x, y, length)."""
    for x, y, n in spots:
        for i in range(n):
            c.putpixel((x + i, y), (255, 255, 255, 255))


def puff(n=5):
    return patch('GroundPound', (4, 24, 11, 24 + n))  # the template's own dust star


def card_double():
    t = base(); c = t.copy()
    paste(c, mario('Jump'), 9, 12)                 # ONE whole Mario, high
    paste(c, puff(6), 3, 25)                      # the dust puffs of a jump, beside him
    paste(c, puff(6), 23, 25)
    paste(c, puff(5), 3, 15)                      # and the mid-air puff of the second jump
    return clip_scene(c, t)


def card_long():
    t = base(); c = t.copy()
    for x in range(11, 22):                        # a gap in the floor
        for y in range(32, 36):
            c.putpixel((x, y), (86, 98, 185, 255))
    paste(c, mario('Jump'), 15, 15)               # low and far forward
    lines(c, [(3, 19, 8), (5, 23, 7), (3, 27, 8)])  # three speed lines behind him
    return clip_scene(c, t)


def card_triple():
    t = base(); c = t.copy()
    paste(c, mario('Jump'), 17, 12)               # one whole Mario, high
    paste(c, puff(5), 3, 26)                      # three dust puffs stepping up: 1, 2, 3
    paste(c, puff(5), 8, 22)
    paste(c, puff(5), 12, 18)
    return clip_scene(c, t)


def card_slope():
    t = base()
    sl = Image.open(os.path.join(SLOPES, 'SMA4__TileOverworld.png')).convert('RGBA')
    down = sl.crop((16, 0, 32, 16)).resize((8, 8), Image.NEAREST)  # tile 769: the real 45 degree "\" slope, half size like the bricks
    ground = Image.new('RGBA', (8, 8), sl.getpixel((17, 15)))  # the slope tile's own body colour fills under it
    c = t.copy()
    for y in range(32, 36):                       # the brick floor goes: this card is one long hill
        for x in range(3, 31):
            c.putpixel((x, y), SKY)
    for i in range(3):                            # three slope tiles, one step per tile: exactly 45 degrees corner to corner
        x, y = 4 + i * 8, 16 + i * 8
        paste(c, down, x, y)
        for yy in range(y + 8, 36, 8):
            paste(c, ground, x, yy)
    paste(c, mario('Crouch'), 8, 14)            # sliding down it, feet on the surface
    lines(c, [(3, 12, 6), (3, 14, 3)])            # small speed lines
    out = t.copy()
    out.paste(c.crop((3, 12, 31, 36)), (3, 12))
    return out


def main():
    os.makedirs(OUT, exist_ok=True)
    cards = [('SlopeSlide', card_slope), ('DoubleJump', card_double), ('LongJump', card_long), ('TripleJump', card_triple)]
    for n, fn in cards:
        fn().save(os.path.join(OUT, 'AbilityCard%s.png' % n))
    print('wrote', [n for n, _ in cards])


if __name__ == '__main__':
    main()
