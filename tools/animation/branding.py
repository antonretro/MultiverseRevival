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


def _world_column(theme, w, h, ground_y, scale):
    """One game world, w x h px: sky, far background sitting on the ground, a deep auto-tiled ground starting at
    ground_y, and that style's Mario + Goomba standing on it."""
    from mvanim import world as Wd
    from mvanim.core import ENEMY_STYLE_FALLBACK
    wn, hn = -(-w // scale), -(-h // scale)
    gy = ground_y // scale
    c = Image.new('RGBA', (wn, hn), A.sky(theme) + (255,))
    try:
        far = A.sheet('Far', theme).image
    except FileNotFoundError:
        far = A.sheet('Far', None).image
    X.composite(c, far, (wn - far.size[0]) // 2, gy + 16 - far.size[1])
    rows = -(-(hn - gy) // 16) + 1
    lv = Wd.Level(-(-wn // 16) + 2, height=rows + 1, ground_row=1, seed=3).ground(0, 999)
    X.composite(c, Wd.render(lv, theme), -16, gy - 16)
    m, ox, oy = A.sheet('MarioBig', theme).frame(0)
    X.composite(c, m, wn // 2 - 10 - ox, gy - oy)
    g, gox, goy = A.sheet('Enemy', ENEMY_STYLE_FALLBACK.get(theme, theme)).frame(0)
    X.composite(c, g.transpose(Image.FLIP_LEFT_RIGHT), wn // 2 + 14 - (g.size[0] - gox), gy - goy)
    from mvanim.core import HD_STYLES            # HD styles (NSMB / Wii / U) are smooth, pixel styles crisp
    return c.resize((wn * scale, hn * scale), Image.BILINEAR if theme in HD_STYLES else Image.NEAREST).crop((0, 0, w, h))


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
        # each world's ground line sits just above the strip's bottom edge (characters stand inside the strip);
        # below it, real deep ground from the game's own auto-tiler: the grass/edge row once, solid earth underneath
        img.alpha_composite(_world_column(th, sw, H, bottom - 45, scale), (i * sw, 0))
    d = ImageDraw.Draw(img)
    for i in range(1, n):
        d.rectangle((i * sw - 3, 0, i * sw + 2, H), fill=(15, 15, 30, 255))
    # wordmark band in the top part of the strip, centred, inside the phone-safe width
    band_h = 150
    band = Image.new('RGBA', (W, band_h), (0, 0, 0, 120))
    img.alpha_composite(band, (0, top + 25))
    gap, size = 26, 112
    while True:                                         # biggest size that fits the phone-safe width
        multi = X.title('MULTIVERSE', size, X.SKY)      # the channel's Mario-style title font
        may = X.title('MAYHEM', size, X.GOLD)
        total = multi.size[0] + gap + may.size[0]
        if total <= SAFE_W * 0.94 or size <= 40:
            break
        size -= 4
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


def banner_subscribe(theme='SMB3', scale=4):
    """Banner v2 (Anthony liked the Ep 2 end frame): the cast all bonking the pixel SUBSCRIBE button (cards.subscribe_bonk)
    at the moment their heads hit it, in a real game world, with the wordmark above. Same YouTube template rules as
    banner(): everything important inside the 1546 x 423 phone-safe middle of the strip."""
    from mvanim import core, world as Wd
    W, H = BANNER_W, BANNER_H
    top = (H - STRIP_H) // 2
    bottom = top + STRIP_H
    ground_at = bottom - 24                          # ground line just above the strip's bottom edge
    # the camera keeps the ground at 82% of the frame or lower, so render a tall frame and cut the banner out of it
    vw, vh = W // scale, 768
    ep = core.Episode('banner', view=(vw, vh), out=(W, vh * scale), level=Wd.Level(vw // 16 + 8).ground(0, 999))
    ep.set_theme(0, theme)
    cx = vw / 2 + 64
    cy = ep.gy + vh / 2 - 0.82 * vh                  # ground exactly at 82% of the tall frame
    ep.cam_set(0, cx, cy, 1.0)
    cast = [ep.enemy('goomba', 'goomba', cx - 36), ep.char('luigi', 'Luigi', cx - 12),
            ep.char('toad', 'Toad', cx + 12), ep.char('mario', 'Mario', cx + 36)]
    ep.auto_fx = False
    cards.subscribe_bonk(ep, 0.5, cast)
    hit = [k for k, w, a in ep.event_log if w == 'block hit'][0]
    frame = ep.frame(hit - 0.004, clean=True).convert('RGBA')  # heads ON the button, still red SUBSCRIBE
    g_screen = round(0.82 * vh * scale)
    img = frame.crop((0, g_screen - ground_at, W, g_screen - ground_at + H))
    btn = [a for a in ep.actors if a.name.startswith('subscribe')][0]
    button_top = ground_at - (ep.gy - btn.bounds(hit - 0.004)[1]) * scale   # in banner pixels
    # wordmark band at the top of the strip, inside the phone-safe width
    band_h, size, gap = 96, 84, 20
    band_y = top + 6
    band = Image.new('RGBA', (W, band_h), (0, 0, 0, 110))
    img.alpha_composite(band, (0, band_y))
    while True:
        multi = X.title('MULTIVERSE', size, X.SKY)
        may = X.title('MAYHEM', size, X.GOLD)
        total = multi.size[0] + gap + may.size[0]
        if (total <= SAFE_W * 0.9 and multi.size[1] <= band_h + 10) or size <= 40:
            break
        size -= 4
    x0 = (W - total) // 2
    cyb = band_y + band_h // 2
    assert button_top > band_y + band_h + 4, 'wordmark band would cover the SUBSCRIBE button'
    X.paste_center(img, multi, x0 + multi.size[0] / 2, cyb)
    X.paste_center(img, may, x0 + multi.size[0] + gap + may.size[0] / 2, cyb)
    img.convert('RGB').save(os.path.join(OUT, 'channel_banner_subscribe.png'))
    full = img.convert('RGB')
    full.crop((0, top, W, bottom)).resize((W // 2, STRIP_H // 2)).save(os.path.join(OUT, 'banner_subscribe_preview_desktop.png'))
    sx = (W - SAFE_W) // 2
    full.crop((sx, top, sx + SAFE_W, bottom)).resize((SAFE_W // 2, STRIP_H // 2)).save(os.path.join(OUT, 'banner_subscribe_preview_phone.png'))
    full.resize((W // 4, H // 4)).save(os.path.join(OUT, 'banner_subscribe_preview_tv.png'))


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
