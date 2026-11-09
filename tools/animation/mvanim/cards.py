"""Channel branding for Multiverse Mayhem: logo sting, "To Be Continued", end card. Reused by every episode."""
import math
from PIL import Image, ImageDraw
from . import assets as A, text as X
from .core import ease

CHANNEL = 'MULTIVERSE MAYHEM'


def _bg(img, top=(30, 10, 60), bottom=(5, 5, 20)):
    W, H = img.size
    g = Image.new('RGBA', (1, 256))
    for y in range(256):
        k = y / 255
        g.putpixel((0, y), tuple(int(a + (b - a) * k) for a, b in zip(top, bottom)) + (255,))
    img.alpha_composite(g.resize((W, H), Image.BILINEAR))


def _rays(img, t, color=(255, 255, 255, 18)):
    W, H = img.size
    d = ImageDraw.Draw(img, 'RGBA')
    cx, cy, R = W / 2, H * 0.42, max(W, H)
    for i in range(16):
        a = t * 0.4 + i * math.pi / 8
        d.polygon([(cx, cy), (cx + R * math.cos(a), cy + R * math.sin(a)), (cx + R * math.cos(a + 0.12), cy + R * math.sin(a + 0.12))], fill=color)


def _big_sprite(img, sprite, scale):
    return sprite.resize((sprite.size[0] * scale, sprite.size[1] * scale), Image.NEAREST)


LOGO_STYLES = [None, 'SMB3', 'SMW', 'NSMBU', 'YoshiIsland', 'WarioLand']   # the stripes behind the logo


def _strip(theme, w, h, scale):
    """A tiny scene from one game style (sky, far background, ground, its Mario and Goomba), pixel-scaled to w x h."""
    from . import world as Wd
    from .core import ENEMY_STYLE_FALLBACK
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
    m, ox, oy = A.sheet('MarioBig', theme).frame(0)
    X.composite(c, m, wn // 2 - 10 - ox, gy - oy)
    g, gox, goy = A.sheet('Enemy', ENEMY_STYLE_FALLBACK.get(theme, theme)).frame(0)
    X.composite(c, g.transpose(Image.FLIP_LEFT_RIGHT), wn // 2 + 14 - (g.size[0] - gox), gy - goy)
    big = c.resize((wn * scale, hn * scale), Image.NEAREST)
    return big.crop((0, big.size[1] - h, w, big.size[1]))


def logo_sting(ep, t0, dur=2.6, still=False):
    """Channel intro: six game styles slide in as stripes, Mario bonks a big ? block, a coin pops,
    the MULTIVERSE / MAYHEM wordmark lands on a soft band, then it crossfades into the episode."""
    ep.sfx(t0 + 0.05, 'SceneCut', vol=0.6)
    ep.sfx(t0 + 0.4, 'ItemPop', vol=0.6); ep.sfx(t0 + 0.75, 'HitBlock'); ep.sfx(t0 + 0.78, 'Coin')
    ep.sfx(t0 + 1.25, '1UP', vol=0.6)
    cache = {}

    def layer(W, H, u):
        k = (H if W > H else W) / 1080
        L = Image.new('RGBA', (W, H), (0, 0, 0, 255))
        n = len(LOGO_STYLES)
        sw = -(-W // n)
        for i, th in enumerate(LOGO_STYLES):
            key = ('strip', th, sw, H)
            if key not in cache:
                cache[key] = _strip(th, sw, H, max(2, round(6 * k)))
            d = ease(min(1.0, max(0.0, (u - i * 0.05) / 0.4)), 'out')
            dy = int((1 - d) * H * (1 if i % 2 else -1))
            L.alpha_composite(cache[key], (i * sw, 0) if dy == 0 else (i * sw, max(0, dy)), (0, max(0, -dy)))
        for i in range(1, n):  # thin dividers between the worlds
            L.alpha_composite(Image.new('RGBA', (max(2, int(5 * k)), H), (15, 15, 30, 255)), (i * sw - int(2 * k), 0))
        L.alpha_composite(Image.new('RGBA', (W, H), (10, 10, 30, 40)))
        # big ? block pops in, bonks, a coin flies out
        sc = max(4, int(11 * k))
        bx, by = W / 2, H * 0.19
        hit = 0.75
        if u >= 0.35:
            pop = ease(min(1.0, (u - 0.35) / 0.25), 'back')
            bump = 34 * k * math.sin(min(1.0, (u - hit) / 0.16) * math.pi) if hit <= u < hit + 0.16 else 0
            tile = _big_sprite(L, A.tile(None, 2 if (u < hit or still) else 5), sc)
            X.paste_center(L, X.scaled(tile, pop), bx, by - bump)
        if hit <= u < hit + 0.7 and not still:
            cu = (u - hit) / 0.7
            coin = A.sheet('Item').frame([1, 13, 14, 13][int(u * 20) % 4])[0]
            X.paste_center(L, _big_sprite(L, coin, sc), bx, by - 8 * sc - 150 * k * math.sin(cu * math.pi))
        # wordmark
        if u >= 1.0:
            a = ease(min(1.0, (u - 1.0) / 0.25), 'out')
            band = Image.new('RGBA', (W, int(H * (0.29 if W > H else 0.17))), (0, 0, 0, int(120 * a)))
            L.alpha_composite(band, (0, int(H * (0.33 if W > H else 0.37))))
            s1 = 1.25 - 0.25 * ease(min(1.0, (u - 1.0) / 0.2), 'back')
            X.paste_center(L, X.scaled(X.label('MULTIVERSE', int(118 * k), X.WHITE, 'black', stroke=int(9 * k),
                                               stroke_color=(20, 30, 90, 255)), s1), W / 2, H * (0.41 if W > H else 0.42))
        if u >= 1.15:
            s2 = 1.35 - 0.35 * ease(min(1.0, (u - 1.15) / 0.22), 'back')
            X.paste_center(L, X.scaled(X.label('MAYHEM', int(150 * k), X.YELLOW, 'black', stroke=int(11 * k),
                                               stroke_color=(150, 30, 20, 255)), s2), W / 2, H * (0.55 if W > H else 0.49))
        return L

    def fn(img, t, ep):
        W, H = img.size
        u = t - t0
        L = layer(W, H, u)
        fade = 1.0 if u < dur - 0.35 else max(0.0, (dur - u) / 0.35)
        if fade < 1.0:                     # fade to BLACK (never back to the scene that was under the logo)
            img.alpha_composite(Image.new('RGBA', img.size, (0, 0, 0, 255)))
            L.putalpha(L.getchannel('A').point(lambda v, f=fade: int(v * f)))
        img.alpha_composite(L)
    fade_in(ep, t0 + dur)                  # ...then the next scene fades in from black
    return ep.overlay(t0, t0 + dur, fn, z=90)


def fade_in(ep, t0, dur=0.35):
    """Black that clears over dur: the start of a new scene."""
    def fn(img, t, ep):
        a = 1.0 - min(1.0, max(0.0, (t - t0) / dur))
        img.alpha_composite(Image.new('RGBA', img.size, (0, 0, 0, int(255 * a))))
    return ep.overlay(t0, t0 + dur, fn, z=89)


def fade_cut(ep, t, half=0.3):
    """Scene change: fade to black ending at t, cut (move the camera / actors at t), fade in from black."""
    def fn(img, tt, ep):
        a = min(1.0, max(0.0, (tt - (t - half)) / half))
        img.alpha_composite(Image.new('RGBA', img.size, (0, 0, 0, int(255 * a))))
    ep.overlay(t - half, t, fn, z=89)
    return fade_in(ep, t, half)


def to_be_continued(ep, t0, dur=3.0, text='TO BE CONTINUED...'):
    ep.sfx(t0, 'CutScene', vol=0.9)

    def fn(img, t, ep):
        W, H = img.size
        k = H / 1080 if W > H else W / 1080
        dark = Image.new('RGBA', img.size, (40, 25, 0, 140))
        img.alpha_composite(dark)
        u = t - t0
        x = W * 0.5 - (W * 0.6) * (1 - ease(min(1, u / 0.35), 'out'))
        X.paste_center(img, X.label(text, int(110 * k), (255, 200, 40, 255), 'impact', stroke=int(9 * k)), x, H * 0.78)
    return ep.overlay(t0, t0 + dur, fn, z=85)


def _rounded(img, radius):
    m = Image.new('L', img.size, 0)
    ImageDraw.Draw(m).rounded_rectangle((0, 0, img.size[0] - 1, img.size[1] - 1), radius=radius, fill=255)
    out = img.convert('RGBA')
    out.putalpha(m)
    return out


def _cover(src, w, h):
    sw, sh = src.size
    k = max(w / sw, h / sh)
    r = src.resize((max(1, int(sw * k)), max(1, int(sh * k))), Image.LANCZOS)
    x, y = (r.size[0] - w) // 2, (r.size[1] - h) // 2
    return r.crop((x, y, x + w, y + h))


def _pointer(size):
    s = size
    pts = [(0, 0), (0, s), (s * 0.28, s * 0.74), (s * 0.48, s * 1.12), (s * 0.62, s * 1.05), (s * 0.44, s * 0.68), (s * 0.78, s * 0.68)]
    im = Image.new('RGBA', (int(s * 0.9) + 8, int(s * 1.2) + 8), (0, 0, 0, 0))
    ImageDraw.Draw(im).polygon([(x + 4, y + 4) for x, y in pts], fill=(255, 255, 255, 255), outline=(0, 0, 0, 255), width=max(2, s // 14))
    return im


def end_card(ep, t0, dur, next_title, preview=None, **_old):
    """YouTube-style end screen over the blurred last scene: 'WATCH NEXT' video box (left) and a channel-logo
    subscribe circle (right), where YouTube's clickable end-screen elements get placed on upload.
    preview: a PIL image or a path (loaded when first drawn; a '?' placeholder if missing)."""
    from PIL import ImageFilter
    import os
    ep.sfx(t0 + 0.15, 'ItemPop'); ep.sfx(t0 + 0.45, 'ItemPop')
    ep.sfx(t0 + 1.55, 'MenuTak'); ep.sfx(t0 + 1.6, 'Coin')
    cache = {}

    def prev_img(w, h):
        key = (w, h)
        if key not in cache:
            src = preview
            if isinstance(src, str):
                src = Image.open(src).convert('RGB') if os.path.exists(src) else None
            if src is None:
                ph = Image.new('RGBA', (w, h), (25, 25, 45, 255))
                X.paste_center(ph, X.label('?', int(h * 0.6), X.YELLOW, 'impact'), w / 2, h / 2)
                src = ph
            cache[key] = _cover(src, w, h)
        return cache[key]

    def fn(img, t, ep):
        W, H = img.size
        portrait = H > W
        k = (W if portrait else H) / 1080
        u = t - t0
        a_in = ease(min(1.0, u / 0.35), 'out')
        blurred = img.filter(ImageFilter.GaussianBlur(10 * k))
        img.paste(blurred)
        img.alpha_composite(Image.new('RGBA', img.size, (8, 8, 24, int(120 * a_in))))
        # title
        X.paste_center(img, X.label('THANKS FOR WATCHING!', int(64 * k), X.WHITE, 'black', stroke=int(6 * k)),
                       W / 2, H * (0.12 if not portrait else 0.10) - 60 * k * (1 - a_in))
        # watch-next box
        bw = int(W * (0.46 if not portrait else 0.84))
        bh = bw * 9 // 16
        bx = int(W * 0.06) if not portrait else (W - bw) // 2
        by = int(H * 0.25) if not portrait else int(H * 0.17)
        slide = int(-W * 0.6 * (1 - ease(min(1.0, max(0.0, (u - 0.1) / 0.35)), 'out')))
        border = max(4, int(7 * k))
        shadow = Image.new('RGBA', (bw + border * 2, bh + border * 2), (0, 0, 0, 0))
        ImageDraw.Draw(shadow).rounded_rectangle((0, 0, shadow.size[0] - 1, shadow.size[1] - 1), radius=int(28 * k), fill=(255, 255, 255, 255))
        X.composite(img, shadow, bx - border + slide, by - border)
        X.composite(img, _rounded(prev_img(bw, bh), int(24 * k)), bx + slide, by)
        tag = X.pill('WATCH NEXT', int(34 * k), bg=(230, 30, 30, 255), color=X.WHITE)
        X.composite(img, tag, bx + slide + int(18 * k), by - tag.size[1] // 2)
        X.paste_center(img, X.label(next_title, int(50 * k), X.YELLOW, 'black', stroke=int(5 * k), max_w=bw),
                       bx + slide + bw / 2, by + bh + 60 * k)
        # subscribe circle with the channel logo
        cx = W * 0.76 if not portrait else W / 2
        cy = H * 0.47 if not portrait else H * 0.66
        r = int((H * 0.19) if not portrait else W * 0.2)
        pop = ease(min(1.0, max(0.0, (u - 0.4) / 0.35)), 'back')
        if pop > 0.02:
            rr = max(2, int(r * pop))
            disc = Image.new('RGBA', (rr * 2 + 1, rr * 2 + 1), (0, 0, 0, 0))
            dd = ImageDraw.Draw(disc)
            dd.ellipse((0, 0, rr * 2, rr * 2), fill=(255, 255, 255, 255))
            inner = int(rr * 0.92)
            logo = Image.new('RGBA', (inner * 2, inner * 2), (92, 148, 252, 255))
            blk = A.tile(None, 2).resize((int(inner * 1.15), int(inner * 1.15)), Image.NEAREST)
            logo.alpha_composite(blk, ((inner * 2 - blk.size[0]) // 2, (inner * 2 - blk.size[1]) // 2))
            m = Image.new('L', logo.size, 0)
            ImageDraw.Draw(m).ellipse((0, 0, inner * 2 - 1, inner * 2 - 1), fill=255)
            logo.putalpha(m)
            disc.alpha_composite(logo, (rr - inner, rr - inner))
            X.paste_center(img, disc, cx, cy)
        if u > 0.7:
            clicked = u > 1.55
            pressed = 1.5 < u < 1.62
            label = 'SUBSCRIBED' if clicked else 'SUBSCRIBE'
            btn = X.pill(label, int(46 * k), bg=(90, 90, 100, 255) if clicked else (230, 30, 30, 255), color=X.WHITE)
            X.paste_center(img, X.scaled(btn, 0.92 if pressed else 1.0), cx, cy + r + 60 * k)
            X.paste_center(img, X.label(CHANNEL, int(32 * k), X.WHITE, 'black', stroke=int(4 * k)), cx, cy + r + 130 * k)
            # a cursor glides in and clicks the button
            if u < 2.6:
                pu = ease(min(1.0, (u - 0.7) / 0.8), 'inout')
                px = cx + 260 * k * (1 - pu) + 20 * k
                py = cy + r + 200 * k * (1 - pu) + 60 * k
                X.composite(img, _pointer(int(56 * k)), px, py)
    return ep.overlay(t0, t0 + dur, fn, z=95)
