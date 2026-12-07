"""Builds the Revival ability cards (SlopeSlide redone, DoubleJump, LongJump, TripleJump) from the game's OWN art:
the existing card template of AbilityFlag.png (Demo 2.1: same bezel, header, sky, bricks), real SMB1 Mario frames
(MarioSmall.sprite) and real SMB1 tiles (TileOverworld.png ground + the 45 degree slope tile gen_slopes.py makes from it).
All of it is Nintendo-derived, so the PNGs are local only (git-ignored): data/ours/Resources/Sprite/AbilityCard<Name>.png
Usage: python -I tools/make_ability_cards.py <Demo 2.1 data folder> [slopes dir] [out dir]
  slopes dir: python -I tools/gen_slopes.py --data recovery/data/v5.22 --out <dir>   (uses SMBLL__TileOverworld.png)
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


def card_double():
    t = base(); c = t.copy()
    paste(c, patch('GroundPound', (4, 24, 11, 30)), 5, 25)   # real star-puff from the template
    paste(c, patch('GroundPound', (24, 24, 31, 30)), 23, 25)
    paste(c, mario('Idle'), 11, 16)                          # first jump, landing
    paste(c, mario('Jump'), 11, 3 + 7)                       # second jump, higher
    return clip_scene(c, t)


def card_long():
    t = base(); c = t.copy()
    paste(c, patch('AutoAccel', (4, 14, 13, 21)), 4, 14)     # speed lines (real, the Auto-run card)
    paste(c, mario('Jump'), 14, 14)
    paste(c, patch('GroundPound', (24, 24, 31, 30)), 23, 25)
    return clip_scene(c, t)


def card_triple():
    t = base(); c = t.copy()
    paste(c, mario('Jump'), 2, 17)
    paste(c, mario('JumpDown'), 9, 11)
    paste(c, mario('SpinJump', 1), 16, 5)
    return clip_scene(c, t)


def card_slope():
    t = base()
    sl = Image.open(os.path.join(SLOPES, 'SMBLL__TileOverworld.png')).convert('RGBA')
    down = sl.crop((16, 0, 32, 16))  # tile 769: the real 45 degree "\" slope, 1:1
    tiles = Image.open(os.path.join(SPR, 'TileOverworld.png')).convert('RGBA')
    ground = tiles.crop((128, 176, 144, 192))  # tile 184, the plain ground
    c = t.copy()
    paste(c, down, 3, 12)                 # one clean slope tile: the surface drops 1 px per px
    paste(c, ground, 19, 28)              # flat ground where the slope ends
    paste(c, ground.crop((0, 0, 12, 16)), 19, 28)
    paste(c, ground, 3, 28)               # ground under the slope
    paste(c, mario('Crouch'), 9, 12 + 6 - 5)  # sliding down it
    return clip_scene(c, t)


def main():
    os.makedirs(OUT, exist_ok=True)
    cards = [('SlopeSlide', card_slope), ('DoubleJump', card_double), ('LongJump', card_long), ('TripleJump', card_triple)]
    for n, fn in cards:
        fn().save(os.path.join(OUT, 'AbilityCard%s.png' % n))
    print('wrote', [n for n, _ in cards])


if __name__ == '__main__':
    main()
