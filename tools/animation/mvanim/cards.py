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
    from .core import HD_STYLES, _sharp_hd
    if theme in HD_STYLES and A.hd_sheet('MarioBig', theme) is not None:
        # HD styles (NSMB / Wii / U): the SAME little scene drawn from the game's @2x textures, so Mario, the Goomba
        # and the ground are HD like in the game - not the small art blown up (it looked NES-blocky, Anthony)
        c2 = Image.new('RGBA', (wn * 2, hn * 2), A.sky(theme) + (255,))
        hf = A.hd_sheet('Far', theme)
        f2 = hf.image if hf is not None else far.resize((far.size[0] * 2, far.size[1] * 2), Image.LANCZOS)
        X.composite(c2, f2, (wn * 2 - f2.size[0]) // 2, (gy + 16) * 2 - f2.size[1])
        l2 = Wd.render_hd(lv, theme)
        X.composite(c2, l2 if l2 is not None else Wd.render(lv, theme).resize((lv.w * 32, lv.h * 32)), -32, (gy - 16) * 2)
        m2, mox, moy = A.hd_sheet('MarioBig', theme).frame(0)
        X.composite(c2, m2, (wn // 2 - 10) * 2 - int(mox), gy * 2 - int(moy))
        et = ENEMY_STYLE_FALLBACK.get(theme, theme)
        he = A.hd_sheet('Enemy', et)
        if he is not None and len(he.frames) > 0:
            g2, g2x, g2y = he.frame(0)
        else:
            g2, g2x, g2y = g.resize((g.size[0] * 2, g.size[1] * 2), Image.NEAREST), gox * 2, goy * 2
        X.composite(c2, g2.transpose(Image.FLIP_LEFT_RIGHT), (wn // 2 + 14) * 2 - (g2.size[0] - int(g2x)), gy * 2 - int(g2y))
        big = _sharp_hd(c2, (wn * scale, hn * scale))
    else:                                        # pixel styles: crisp big pixels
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
        # Align the band to the settled wordmark's visible bounds.
        if u >= 1.0:
            a = ease(min(1.0, (u - 1.0) / 0.25), 'out')
            lines = []
            for label, size, colors, center, start, duration, pop in (
                ('MULTIVERSE', 118, X.SKY, 0.41 if W > H else 0.42, 1.0, 0.2, 0.25),
                ('MAYHEM', 150, X.GOLD, 0.55 if W > H else 0.49, 1.15, 0.22, 0.35),
            ):
                # blurred drop shadow (Anthony picked it over the hard offset one). The crop keeps the LETTERS in
                # the middle of the image, so the soft shadow never pulls the wordmark off-centre on its band.
                title = X.title(label, int(size * k), colors, soft=True)
                lb = title.getchannel('A').point(lambda v: 255 if v >= 250 else 0).getbbox()
                m = min(lb[0], lb[1], title.width - lb[2], title.height - lb[3])
                title = title.crop((lb[0] - m, lb[1] - m, lb[2] + m, lb[3] + m))
                lines.append((title, H * center, start, duration, pop, lb[3] - lb[1]))
            top = min(y - lh / 2 for _, y, *_, lh in lines)
            bottom = max(y + lh / 2 for _, y, *_, lh in lines)
            padding = round(H * (0.023 if W > H else 0.015))
            band_top = math.floor(top) - padding
            band_bottom = math.ceil(bottom) + padding
            band = Image.new('RGBA', (W, band_bottom - band_top), (0, 0, 0, int(120 * a)))
            L.alpha_composite(band, (0, band_top))
            for title, y, start, duration, pop, _ in lines:
                if u >= start:
                    scale = 1 + pop * (1 - ease(min(1.0, (u - start) / duration), 'back'))
                    X.paste_center(L, X.scaled(title, scale), W / 2, y)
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


# Layout guides for the 16:9 artwork. Check actual element placement in YouTube Studio's preview.
END_SLOTS = {
    'video1': (80 / 1920, 340 / 1080, 624 / 1920, None),                                        # x, y, w (h follows 16:9)
    'video2': (1216 / 1920, 340 / 1080, 624 / 1920, None),
    'subscribe': (0.5, 515 / 1080, 148 / 1080, None),                                      # centre x, centre y, radius (of H)
}


def end_slots(W, H):
    """Pixel boxes of the end-screen slots for a W x H frame."""
    out = {}
    for k in ('video1', 'video2'):
        x, y, w, _ = END_SLOTS[k]
        bw = int(W * w); bh = bw * 9 // 16
        out[k] = (int(W * x), int(H * y), bw, bh)
    cx, cy, r, _ = END_SLOTS['subscribe']
    out['subscribe'] = (int(W * cx), int(H * cy), int(H * r))
    return out


def end_card(ep, t0, dur, next_title=None, preview=None, **_old):
    """End-screen artwork with soft backplates for two videos and Subscribe over the blurred last scene.
    Use end_screen_guide for approximate placement, then check the overlays in YouTube Studio."""
    from PIL import ImageFilter
    ep.sfx(t0 + 0.3, 'ItemPop', vol=0.5)          # one soft pop (Anthony: the old pop-pop-coin was spam)
    ep.music_fade_end = 2.0                        # the music fades out over the last 2 s instead of stopping dead

    def slot_box(w, h, k, a):
        box = Image.new('RGBA', (w, h), (0, 0, 0, 0))
        d = ImageDraw.Draw(box)
        d.rounded_rectangle((0, 0, w - 1, h - 1), radius=int(22 * k), fill=(10, 10, 30, int(150 * a)))
        return box

    def fn(img, t, ep):
        W, H = img.size
        portrait = H > W
        k = (W if portrait else H) / 1080
        u = t - t0
        a_in = ease(min(1.0, u / 0.35), 'out')
        img.paste(img.filter(ImageFilter.GaussianBlur(10 * k)))
        img.alpha_composite(Image.new('RGBA', img.size, (8, 8, 24, int(120 * a_in))))
        X.paste_center(img, X.title('THANKS FOR WATCHING!', int(70 * k), X.GOLD), W / 2, H * 0.13 - 60 * k * (1 - a_in))
        if portrait:                                   # (Shorts have no end screens; keep it simple)
            return
        sl = end_slots(W, H)
        for n, (key, label) in enumerate((('video1', 'WATCH NEXT'), ('video2', 'MORE MAYHEM'))):
            a = ease(min(1.0, max(0.0, (u - 0.1 - n * 0.2) / 0.3)), 'out')
            if a <= 0:
                continue
            x, y, w, h = sl[key]
            X.composite(img, slot_box(w, h, k, a), x, y + int(30 * k * (1 - a)))
            tag = X.pill(label, int(34 * k), bg=(230, 30, 30, 255), color=X.WHITE)
            # the red label sits fully ABOVE its box (Anthony): the box itself stays clear for YouTube's element
            X.composite(img, tag, x, y - tag.size[1] - int(10 * k) + int(30 * k * (1 - a)))
        cx, cy, r = sl['subscribe']
        pop = ease(min(1.0, max(0.0, (u - 0.5) / 0.35)), 'back')
        if pop > 0.02:
            rr = max(2, int(r * pop))
            ring = Image.new('RGBA', (rr * 2 + 1, rr * 2 + 1), (0, 0, 0, 0))
            ImageDraw.Draw(ring).ellipse((0, 0, rr * 2, rr * 2), fill=(10, 10, 30, 150))
            X.paste_center(img, ring, cx, cy)
            X.paste_center(img, X.label('SUBSCRIBE', int(30 * k), X.WHITE, 'black', stroke=int(4 * k)),
                           cx, cy + r + int(42 * k))
    return ep.overlay(t0, t0 + dur, fn, z=95)


def end_screen_guide(path, W=1920, H=1080):
    """A 1920x1080 picture of where to drag each YouTube end-screen element (with % positions)."""
    img = Image.new('RGB', (W, H), (30, 34, 60))
    d = ImageDraw.Draw(img)
    sl = end_slots(W, H)
    f = X.font('black', 30)
    for key, name in (('video1', 'Element 1: Video > Best for viewer'), ('video2', 'Element 2: Video > Most recent upload')):
        x, y, w, h = sl[key]
        d.rounded_rectangle((x, y, x + w, y + h), radius=20, outline=(255, 255, 255), width=6)
        d.text((x + 20, y + 20), name, font=f, fill=(255, 220, 0))
        d.text((x + 20, y + 60), f'left {x / W:.0%}  top {y / H:.0%}  width {w / W:.0%}', font=f, fill=(255, 255, 255))
    cx, cy, r = sl['subscribe']
    d.ellipse((cx - r, cy - r, cx + r, cy + r), outline=(255, 255, 255), width=6)
    d.text((cx, cy + r + 22), 'Element 3: Subscribe', anchor='mt', font=f, fill=(255, 220, 0))
    d.text((cx, cy + r + 62), f'{2 * r} px across at {W} x {H}', anchor='mt', font=f, fill=(255, 255, 255))
    d.text((40, 30), 'YouTube Studio > Content > (video) > Editor > End screen: last 8 seconds', font=f, fill=(255, 255, 255))
    img.save(path)


# ---- Subscribe bonk ---------------------------------------------------------------------------------------------------
# Anthony: a pixel-art YouTube SUBSCRIBE button that a character bonks like a ? block: it turns grey "SUBSCRIBED" and a
# bell pops out. 2-3 s. Placement rule (README): main episodes only, right after the first big payoff (20-40 s in,
# never in the hook); the end-card subscribe circle stays. Shorts: none (or only as a last beat that keeps the loop).
_BELL = ['....##....',
         '...#ww#...',
         '..#wyyy#..',
         '.#yyyyyy#.',
         '.#yyyyyy#.',
         '.#yyyyyy#.',
         '#yyyyyyyy#',
         '##########',
         '....##....']


def _subscribe_art(done=False, w=None):
    """The button at game resolution: red SUBSCRIBE, or grey SUBSCRIBED once hit (same size, so it never jumps).
    w: a wider button (a whole group bonks it at once)."""
    label = 'SUBSCRIBED' if done else 'SUBSCRIBE'
    body, dark, light, ink = (((112, 112, 112, 255), (48, 48, 48, 255), (168, 168, 168, 255), (232, 232, 232, 255)) if done
                              else ((228, 30, 24, 255), (110, 8, 8, 255), (255, 120, 104, 255), (255, 255, 255, 255)))
    w = max(int(w or 0), X.pixel_text('SUBSCRIBED').size[0] + 10)
    txt = X.pixel_text(label, ink)
    h = txt.size[1] + 7
    img = Image.new('RGBA', (w, h), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)
    d.rounded_rectangle((0, 0, w - 1, h - 1), radius=3, fill=body, outline=dark)
    d.line([(3, 1), (w - 4, 1)], fill=light)              # top shine, like a block's lit edge
    d.line([(3, h - 2), (w - 4, h - 2)], fill=dark)       # bottom shade
    img.alpha_composite(txt, ((w - txt.size[0]) // 2, 3))
    return img


def _bell_art():
    cols = {'#': (90, 56, 0, 255), 'y': (255, 204, 40, 255), 'w': (255, 255, 220, 255)}
    img = Image.new('RGBA', (len(_BELL[0]), len(_BELL)), (0, 0, 0, 0))
    for y, row in enumerate(_BELL):
        for x, c in enumerate(row):
            if c in cols:
                img.putpixel((x, y), cols[c])
    return img


def subscribe_bonk(ep, t, actors, gap=14, hold=1.0):
    """A SUBSCRIBE button pops in above `actors` (one actor or a list), who all jump and bonk it from below at the same
    moment, like a ? block: it turns grey SUBSCRIBED, a bell pops out (block bump + coin + 1-UP sounds), then it puffs
    away. Returns the end time (~2.5 s). Each jump is aimed at that actor's real head and the hit is logged, so the
    glitch checker verifies the contact."""
    from .core import Actor
    group = list(actors) if isinstance(actors, (list, tuple)) else [actors]
    talk = [b for b in ep.actors if b.above in group]      # wait for the jumpers' own speech bubbles to close
    while any(b.visible(t + k * 0.1) for b in talk for k in range(10)):
        t += 0.05
    boxes = [a.bounds(t, tight=True) for a in group]
    x0, x1 = min(b[0] for b in boxes), max(b[2] for b in boxes)
    x = (x0 + x1) / 2
    under = min(b[1] for b in boxes) - gap                 # the button's underside, above the tallest head
    art = _subscribe_art(False, x1 - x0 + 8)
    btn = Actor(ep, f'subscribe{t:.2f}', 'image', x=x, y=under, image=art, z=5, visible=False)
    btn.show(t); btn.grow(t, 0.25, 0.3, 1.0, 'back')
    j = t + 0.45
    dur = 0.4
    hit = j + dur / 2                                      # at the top of every jump: all heads on the button
    for a, b in zip(group, boxes):
        a.jump(j, h=b[1] - under, dur=dur, sfx=None)
    ep.sfx(j, 'JumpBig')                                   # one jump sound for the group (not four stacked)
    ep.event_log.append((hit, 'block hit', btn))
    btn.move(hit, 0.06, y=under - 5, kind='out'); btn.move(hit + 0.06, 0.08, y=under, kind='in')
    btn.set_anim(hit, _subscribe_art(True, art.size[0]))
    ep.sfx(hit, 'HitBlock')                                # bonk + 1-UP only: no pop/coin pile-up (Anthony)
    top = under - art.size[1]
    bell = Actor(ep, f'bell{t:.2f}', 'image', x=x, y=top, image=_bell_art(), z=4, visible=False)
    bell.show(hit + 0.05); bell.move(hit + 0.05, 0.4, y=top - 14, kind='out')
    ep.sfx(hit + 0.25, '1UP', vol=0.8)
    ep.effect(hit + 0.45, 'sparkle', x, top - 18, dur=0.35)
    bell.hide(hit + 0.9)
    end = hit + 0.3 + hold
    ep.effect(end, 'puff', x, under - 4, dur=0.25)
    btn.hide(end + 0.05)
    return end + 0.3
