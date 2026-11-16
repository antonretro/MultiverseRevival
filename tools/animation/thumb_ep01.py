"""Ep 1 thumbnail v2 (more clickable): game-style slices, Mario changing at every jump, giant Wario at the end."""
import os, sys, math
ANIM = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [ANIM]
from PIL import Image, ImageDraw, ImageFilter
import mvanim.assets as A
from mvanim import world as Wd, text as X
from mvanim.core import HD_STYLES

W, H = 1920, 1080
STYLES = [None, 'SMB3', 'SMW', 'NSMBU', 'WarioLand']


def scene(theme, w, h, scale):
    """Sky + far background + ground of one game style, no characters."""
    wn, hn = -(-w // scale), -(-h // scale)
    c = Image.new('RGBA', (wn, hn), A.sky(theme) + (255,))
    try:
        far = A.sheet('Far', theme).image
    except FileNotFoundError:
        far = A.sheet('Far', None).image
    gy = hn - 30
    X.composite(c, far, (wn - far.size[0]) // 2, gy + 16 - far.size[1])
    lv = Wd.Level(-(-wn // 16) + 2, height=4, ground_row=1, seed=3).ground(0, 99)
    X.composite(c, Wd.render(lv, theme), -16, gy - 16)
    big = c.resize((wn * scale, hn * scale), Image.BILINEAR if theme in HD_STYLES else Image.NEAREST)
    return big.crop((0, big.size[1] - h, w, big.size[1]))


def mario(theme, pose, px_h):
    """Mario's sprite in one style, scaled to px_h tall (HD art for HD styles)."""
    hd = A.hd_sheet('MarioBig', theme) if theme in HD_STYLES else None
    sh = hd or A.sheet('MarioBig', theme)
    lo = A.sheet('MarioBig', theme)
    i = lo.anims[pose][0][0]
    img = sh.frame(i)[0]
    img = img.crop(img.getbbox())
    k = px_h / img.size[1]
    return img.resize((max(1, int(img.size[0] * k)), px_h), Image.LANCZOS if hd else Image.NEAREST)


def outline(img, r, color=(255, 255, 255, 255)):
    """Thick sticker outline around a sprite so it pops off any background."""
    pad = r + 2
    a = img.getchannel('A')
    big = Image.new('L', (img.size[0] + pad * 2, img.size[1] + pad * 2))
    big.paste(a, (pad, pad))
    grown = big.filter(ImageFilter.MaxFilter(r * 2 + 1))
    out = Image.new('RGBA', big.size, (0, 0, 0, 0))
    sh = Image.new('RGBA', big.size, (0, 0, 0, 0)); sh.putalpha(grown.point(lambda v: int(v * 0.55)))
    out.alpha_composite(sh.filter(ImageFilter.GaussianBlur(r)), (r // 2, r))
    o = Image.new('RGBA', big.size, color); o.putalpha(grown)
    out.alpha_composite(o)
    out.alpha_composite(img, (pad, pad))
    return out


def build():
    img = Image.new('RGBA', (W, H), (0, 0, 0, 255))
    n = len(STYLES)
    slant = 160
    sw = W // n
    for i, th in enumerate(STYLES):                     # slanted slices of each game
        s = scene(th, sw + slant * 2 + 40, H, 6)
        m = Image.new('L', (W, H), 0)
        x0 = i * sw
        L0, L1 = (x0 + slant, x0 - slant) if i else (0, 0)          # first/last slices reach the frame edges
        R0, R1 = (x0 + sw + slant + 4, x0 + sw - slant + 4) if i < n - 1 else (W, W)
        ImageDraw.Draw(m).polygon([(L0, 0), (R0, 0), (R1, H), (L1, H)], fill=255)
        layer = Image.new('RGBA', (W, H), (0, 0, 0, 0)); layer.paste(s, (max(0, x0 - slant - 20) if i < n - 1 else W - s.size[0], 0))
        img.paste(layer, (0, 0), m)
    d = ImageDraw.Draw(img)
    for i in range(1, n):                               # bright dividers
        x0 = i * sw
        d.line([(x0 + slant, 0), (x0 - slant, H)], fill=(255, 255, 255, 255), width=12)
        d.line([(x0 + slant, 0), (x0 - slant, H)], fill=(20, 20, 30, 255), width=4)
    img.alpha_composite(Image.new('RGBA', (W, H), (0, 0, 0, 40)))

    # Mario jumping from game to game, getting bigger, along one arc; giant Wario at the end
    hops = [(None, 'Jump', 190, 210, 820), ('SMB3', 'Jump', 230, 560, 640), ('SMW', 'Jump', 260, 930, 640),
            ('NSMBU', 'Jump', 320, 1270, 600)]
    pts = []
    for th, pose, ph, cx, cy in hops:
        sp = outline(mario(th, pose, ph), 10)
        img.alpha_composite(sp, (int(cx - sp.size[0] / 2), int(cy - sp.size[1] / 2)))
        pts.append((cx, cy))
    war = outline(mario('WarioLand', 'Idle', 540), 14)
    wx, wy = 1660, H - 30 - war.size[1] // 2
    # dotted jump arc behind the trail
    d = ImageDraw.Draw(img)
    path = pts + [(wx - 140, wy - 180)]
    for (x0, y0), (x1, y1) in zip(path, path[1:]):
        for k in range(1, 12):
            u = k / 12
            x = x0 + (x1 - x0) * u
            y = y0 + (y1 - y0) * u - 110 * 4 * u * (1 - u)
            d.ellipse((x - 9, y - 9, x + 9, y + 9), fill=(255, 255, 255, 230), outline=(20, 20, 30, 255), width=3)
    for th, pose, ph, cx, cy in hops:                   # redraw Marios over the dots
        sp = outline(mario(th, pose, ph), 10)
        img.alpha_composite(sp, (int(cx - sp.size[0] / 2), int(cy - sp.size[1] / 2)))
    img.alpha_composite(war, (int(wx - war.size[0] / 2), int(wy - war.size[1] / 2)))

    # red arrow at Wario
    ar = Image.new('RGBA', (420, 200), (0, 0, 0, 0))
    ad = ImageDraw.Draw(ar)
    body = [(10, 75), (270, 75), (270, 20), (410, 100), (270, 180), (270, 125), (10, 125)]
    ad.polygon(body, fill=(235, 30, 30, 255), outline=(255, 255, 255, 255), width=10)
    ar = ar.rotate(-28, expand=True, resample=Image.BICUBIC)
    img.alpha_composite(ar, (1080, 700))
    # the one text
    t1 = X.label('EVERY JUMP =', 150, X.YELLOW, 'impact', stroke=14)
    t2 = X.label('NEW GAME?!', 190, X.YELLOW, 'impact', stroke=16)
    img.alpha_composite(t1, (60, 20))
    img.alpha_composite(t2, (60, 20 + t1.size[1] - 30))
    return img.convert('RGB')


if __name__ == '__main__':
    out = sys.argv[1]
    build().save(out)
    print('saved', out)
