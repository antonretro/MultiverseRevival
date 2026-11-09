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


def banner():
    W, H = 2560, 1440
    img = logo_still(W, H)
    # the safe area (what phones show): make sure the wordmark sits in it
    img.convert('RGB').save(os.path.join(OUT, 'channel_banner.png'))
    prev = img.copy()
    d = ImageDraw.Draw(prev)
    sx0, sy0 = (W - 1546) // 2, (H - 423) // 2
    d.rectangle((sx0, sy0, sx0 + 1546, sy0 + 423), outline=(255, 0, 0, 255), width=6)
    prev.convert('RGB').resize((W // 2, H // 2)).save(os.path.join(OUT, 'channel_banner_safe_area_check.png'))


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
