"""Channel art for Multiverse Mayhem: profile picture (800x800) and banner (2560x1440, logo inside the 1546x423 area
that shows on every device). Same look as the intro sting in mvanim/cards.py.

    python -I branding.py        -> out/channel_icon.png, out/channel_banner.png
"""
import os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from PIL import Image, ImageDraw
from mvanim import assets as A, cards, text as X

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'out')


class _Grab:
    """Just enough of an Episode to capture the logo sting's drawing function."""
    def __init__(self):
        self.fn = None

    def sfx(self, *a, **k):
        pass

    def overlay(self, t0, t1, fn, z=50):
        self.fn = fn


def logo_still(W, H, u=2.0):
    g = _Grab()
    cards.logo_sting(g, 0.0, 2.6, still=True)   # a fresh ? block, no coin
    img = Image.new('RGBA', (W, H), (0, 0, 0, 255))
    g.fn(img, u, None)
    return img


BANNER_W, BANNER_H = 2560, 1440      # YouTube template: TV shows all of it
STRIP_H = 423                        # desktop shows a 2560 x 423 strip across the middle
SAFE_W = 1546                        # phones show the middle 1546 x 423: logo + characters live here


def banner():
    """Built for YouTube's banner template: the whole design sits in the centre strip (y 508-931): six game worlds side
    by side with their Mario + Goomba standing on the strip's bottom edge, a one-line wordmark above them. Above and
    below the strip is just more scenery for TVs."""
    W, H = BANNER_W, BANNER_H
    top = (H - STRIP_H) // 2
    bottom = top + STRIP_H
    scale = 5
    n = len(cards.LOGO_STYLES)
    sw = -(-W // n)
    img = Image.new('RGBA', (W, H), (0, 0, 0, 255))
    for i, th in enumerate(cards.LOGO_STYLES):
        # each world's ground line sits just above the strip's bottom edge, so the characters stand inside it
        s = cards._strip(th, sw, bottom + 110, scale)          # ground top ~45 px above the strip's bottom edge
        img.alpha_composite(s, (i * sw, 0))
        floor = s.crop((0, s.size[1] - 150 + 30, sw, s.size[1]))  # keep filling with that world's ground for TVs
        y = bottom + 110
        while y < H:
            img.alpha_composite(floor, (i * sw, y))
            y += floor.size[1]
    k = 1.0
    d = ImageDraw.Draw(img)
    for i in range(1, n):
        d.rectangle((i * sw - 3, 0, i * sw + 2, H), fill=(15, 15, 30, 255))
    # wordmark band in the top part of the strip, centred, inside the phone-safe width
    band_h = 150
    band = Image.new('RGBA', (W, band_h), (0, 0, 0, 120))
    img.alpha_composite(band, (0, top + 25))
    multi = X.label('MULTIVERSE', 112, X.WHITE, 'black', stroke=9, stroke_color=(20, 30, 90, 255))
    may = X.label('MAYHEM', 112, X.YELLOW, 'black', stroke=9, stroke_color=(150, 30, 20, 255))
    gap = 26
    total = multi.size[0] + gap + may.size[0]
    assert total <= SAFE_W, 'wordmark wider than the phone-safe area'
    x0 = (W - total) // 2
    cy = top + 25 + band_h // 2
    X.paste_center(img, multi, x0 + multi.size[0] / 2, cy)
    X.paste_center(img, may, x0 + multi.size[0] + gap + may.size[0] / 2, cy)
    img.convert('RGB').save(os.path.join(OUT, 'channel_banner.png'))
    # previews: exactly what each device shows
    full = img.convert('RGB')
    full.resize((W // 4, H // 4)).save(os.path.join(OUT, 'banner_preview_tv.png'))
    full.crop((0, top, W, bottom)).resize((W // 2, STRIP_H // 2)).save(os.path.join(OUT, 'banner_preview_desktop.png'))
    sx = (W - SAFE_W) // 2
    full.crop((sx, top, sx + SAFE_W, bottom)).resize((SAFE_W // 2, STRIP_H // 2)).save(os.path.join(OUT, 'banner_preview_phone.png'))


def icon():
    S = 800
    img = Image.new('RGBA', (S, S), (92, 148, 252, 255))
    # soft light from the top
    glow = Image.new('RGBA', (S, S), (0, 0, 0, 0))
    ImageDraw.Draw(glow).ellipse((-200, -420, S + 200, S // 2), fill=(255, 255, 255, 50))
    img.alpha_composite(glow)
    # ground strip from SMB1 at the bottom
    lvl = Image.new('RGBA', (S // 10, 16), (0, 0, 0, 0))
    for x in range(0, S // 10, 16):
        lvl.alpha_composite(A.tile(None, 200), (x, 0))
    img.alpha_composite(lvl.resize((S, 160), Image.NEAREST), (0, S - 140))
    # big ? block + a coin popping out
    blk = A.tile(None, 2).resize((360, 360), Image.NEAREST)
    X.paste_center(img, blk, S / 2, S * 0.53)
    coin = A.sheet('Item').frame(1)[0]
    coin = coin.resize((coin.size[0] * 14, coin.size[1] * 14), Image.NEAREST)
    X.paste_center(img, coin, S / 2, S * 0.17)
    img.convert('RGB').save(os.path.join(OUT, 'channel_icon.png'))
    # how it looks as the small circle YouTube shows
    c = img.resize((176, 176), Image.LANCZOS)
    m = Image.new('L', (176, 176), 0)
    ImageDraw.Draw(m).ellipse((0, 0, 175, 175), fill=255)
    prev = Image.new('RGBA', (176, 176), (255, 255, 255, 0))
    prev.paste(c, (0, 0), m)
    prev.save(os.path.join(OUT, 'channel_icon_circle_preview.png'))


if __name__ == '__main__':
    os.makedirs(OUT, exist_ok=True)
    icon()
    banner()
    print('out/channel_icon.png, out/channel_banner.png')
