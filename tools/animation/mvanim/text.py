"""Hi-res overlays drawn after the pixel-art upscale: captions, reaction bubbles, HUD pills, title cards."""
from functools import lru_cache
from PIL import Image, ImageDraw, ImageFont

FONTS = {
    'impact': 'C:/Windows/Fonts/impact.ttf',
    'black': 'C:/Windows/Fonts/ariblk.ttf',
    'bold': 'C:/Windows/Fonts/segoeuib.ttf',
    'mario': 'C:/Windows/Fonts/GILSANUB.TTF',     # Gill Sans Ultra Bold: the channel's Mario-style title font
}

YELLOW = (255, 221, 0, 255)
WHITE = (255, 255, 255, 255)
RED = (255, 60, 50, 255)
GREEN = (80, 230, 90, 255)
CYAN = (90, 220, 255, 255)
BLACK = (0, 0, 0, 255)


@lru_cache(maxsize=64)
def font(name, size):
    return ImageFont.truetype(FONTS.get(name, name), int(size))


@lru_cache(maxsize=512)
def label(text, size, color=WHITE, fontname='black', stroke=None, stroke_color=BLACK, shadow=True, max_w=None):
    """Outlined text as an RGBA image. Lines split on '\n'. Words wrap to max_w px if given."""
    f = font(fontname, size)
    stroke = max(2, size // 9) if stroke is None else stroke
    lines = []
    for raw in text.split('\n'):
        if max_w:
            cur = ''
            for w in raw.split(' '):
                trial = (cur + ' ' + w).strip()
                if cur and f.getlength(trial) + stroke * 2 > max_w:
                    lines.append(cur)
                    cur = w
                else:
                    cur = trial
            lines.append(cur)
        else:
            lines.append(raw)
    asc, desc = f.getmetrics()
    lh = asc + desc
    widths = [int(f.getlength(l)) for l in lines]
    W = max(widths) + stroke * 2 + 12
    H = lh * len(lines) + stroke * 2 + 12
    img = Image.new('RGBA', (W, H), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)
    for i, l in enumerate(lines):
        x = (W - widths[i]) // 2
        y = stroke + 4 + i * lh
        if shadow:
            d.text((x + stroke, y + stroke + 2), l, font=f, fill=(0, 0, 0, 170), stroke_width=stroke, stroke_fill=(0, 0, 0, 170))
        d.text((x, y), l, font=f, fill=color, stroke_width=stroke, stroke_fill=stroke_color)
    return img


GOLD = ((255, 236, 90), (255, 140, 20), (60, 25, 5))         # gradient top, gradient bottom, outline
SKY = ((255, 255, 255), (150, 210, 255), (10, 30, 90))


@lru_cache(maxsize=256)
def title(text, size, colors=GOLD, soft=False):
    """The channel's Mario-style title text (Anthony picked it): Gill Sans Ultra Bold, vertical gradient, thick dark
    outline, shine on the top half, drop shadow. Used for the counter and the logo."""
    import numpy as np
    top, bot, outline = colors
    f = font('mario', size)
    ow, sh = max(2, int(size * 0.09)), max(2, int(size * 0.07))
    d = ImageDraw.Draw(Image.new('L', (1, 1)))
    x0, y0, x1, y1 = d.textbbox((0, 0), text, font=f, stroke_width=ow)
    pad = sh * 2 if soft else 0                        # soft=True: blurred shadow needs room to spread
    W, H = x1 - x0 + sh + 4 + pad * 2, y1 - y0 + sh + 4 + pad * 2
    off = (2 - x0 + pad, 2 - y0 + pad)
    mask = Image.new('L', (W, H)); ImageDraw.Draw(mask).text(off, text, font=f, fill=255)
    stroke = Image.new('L', (W, H)); ImageDraw.Draw(stroke).text(off, text, font=f, fill=255, stroke_width=ow, stroke_fill=255)
    img = Image.new('RGBA', (W, H))
    shadow = Image.new('RGBA', (W, H), (0, 0, 0, 0)); shadow.putalpha(stroke.point(lambda v: int(v * 0.55)))
    if soft:
        from PIL import ImageFilter
        shadow = Image.new('RGBA', (W, H), (0, 0, 0, 0)); shadow.putalpha(stroke.point(lambda v: int(v * 0.8)))
        soft_sh = Image.new('RGBA', (W, H), (0, 0, 0, 0)); soft_sh.alpha_composite(shadow, (sh // 2, sh))
        img.alpha_composite(soft_sh.filter(ImageFilter.GaussianBlur(sh * 0.7)))
    else:
        img.alpha_composite(shadow, (sh, sh))
    o = Image.new('RGBA', (W, H), tuple(outline) + (255,)); o.putalpha(stroke); img.alpha_composite(o)
    gx0, gy0, gx1, gy1 = mask.getbbox() or (0, 0, W, H)
    ys = np.clip((np.arange(H) - gy0) / max(1, gy1 - gy0), 0, 1)[:, None]
    g = np.zeros((H, W, 4), np.uint8)
    for c in range(3):
        g[..., c] = (top[c] * (1 - ys) + bot[c] * ys).astype(np.uint8)
    m = np.array(mask)
    g[..., 3] = m
    img.alpha_composite(Image.fromarray(g, 'RGBA'))
    hm = m.astype(float); hm[int(gy0 + (gy1 - gy0) * 0.38):, :] = 0
    hl = Image.new('RGBA', (W, H), (255, 255, 255, 0)); hl.putalpha(Image.fromarray((hm * 0.35).astype(np.uint8)))
    img.alpha_composite(hl)
    return img


def counter(text, size):
    """The HUD counter ('JUMPS: 3') - one function for the renderer and the glitch checker."""
    return title(text, int(size * 1.4), GOLD)          # gold pops on every sky (blue was too faint on light skies)


@lru_cache(maxsize=256)
def bubble(text, size, fill=(255, 255, 255, 255), color=BLACK, tail=True):
    """Comic reaction bubble ('!', '?', '...') with a tail pointing down at the speaker."""
    f = font('black', size)
    tw = int(f.getlength(text))
    asc, desc = f.getmetrics()
    pad = size // 3
    bw, bh = max(tw + pad * 2, int(size * 1.25)), asc + desc // 2 + pad
    tail_h = size // 2 if tail else 0
    lw = max(3, size // 12)
    img = Image.new('RGBA', (bw + lw * 2, bh + tail_h + lw * 2), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)
    box = (lw, lw, lw + bw, lw + bh)
    d.rounded_rectangle(box, radius=min(bw, bh) // 2, fill=fill, outline=BLACK, width=lw)
    if tail:
        cx = lw + bw // 2
        pts = [(cx - size // 5, lw + bh - lw), (cx + size // 5, lw + bh - lw), (cx, lw + bh + tail_h)]
        d.polygon(pts, fill=fill)
        d.line([pts[0], pts[2], pts[1]], fill=BLACK, width=lw)
    d.text((lw + (bw - tw) // 2, lw + pad // 2 - desc // 4), text, font=f, fill=color)
    return img


@lru_cache(maxsize=128)
def pill(text, size, bg=(0, 0, 0, 200), color=WHITE, fontname='black', outline=None):
    f = font(fontname, size)
    tw = int(f.getlength(text))
    asc, desc = f.getmetrics()
    padx, pady = size // 2, size // 4
    W, H = tw + padx * 2, asc + desc + pady * 2
    img = Image.new('RGBA', (W, H), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)
    d.rounded_rectangle((0, 0, W - 1, H - 1), radius=H // 2, fill=bg, outline=outline, width=max(2, size // 10) if outline else 0)
    bb = f.getbbox(text)
    ty = round((H - (bb[1] + bb[3])) / 2.0)
    d.text((padx, ty), text, font=f, fill=color)
    return img


def scaled(img, s):
    if abs(s - 1) < 0.01:
        return img
    return img.resize((max(1, int(img.size[0] * s)), max(1, int(img.size[1] * s))), Image.BILINEAR)


def paste_center(dst, img, cx, cy, alpha=1.0):
    if alpha < 1:
        img = img.copy()
        a = img.getchannel('A').point(lambda v: int(v * alpha))
        img.putalpha(a)
    x, y = int(cx - img.size[0] / 2), int(cy - img.size[1] / 2)
    composite(dst, img, x, y)


def composite(dst, img, x, y):
    """alpha_composite at any position, clipped to dst (off-screen parts are skipped)."""
    x, y = int(x), int(y)
    l, t = max(0, -x), max(0, -y)
    r, b = min(img.size[0], dst.size[0] - x), min(img.size[1], dst.size[1] - y)
    if r <= l or b <= t:
        return
    dst.alpha_composite(img, (x + l, y + t), (l, t, r, b))


# ---- the game's own pixel font (Font.png + FontPP.sprite, proportional), for in-world pixel bubbles ----
@lru_cache(maxsize=1)
def _font_frames():
    from . import assets as A
    d = A.load_json(A.SPR + '/FontPP.sprite')
    img = Image.open(A.SPR + '/Font.png').convert('RGBA')
    out = []
    for f in d['Frames']:
        x1, y1, x2, y2 = [int(float(v)) for v in f['Rect'].split()]
        out.append(img.crop((x1, y1, max(x2, x1 + 1), max(y2, y1 + 1))))
    return out


@lru_cache(maxsize=512)
def pixel_text(text, color=(16, 16, 24, 255)):
    """Text in the game's proportional pixel font, recoloured; 1 px between letters, 9 px lines."""
    fr = _font_frames()
    lines = text.split(chr(10))

    def glyph(ch):
        c = ord(ch)
        return fr[c] if c < len(fr) else fr[ord('?')]
    widths = [sum((3 if ch == ' ' else glyph(ch).size[0]) + 1 for ch in l) - 1 for l in lines]
    W, H = max(1, max(widths)), 9 * len(lines) - 1
    img = Image.new('RGBA', (W, H), (0, 0, 0, 0))
    for li, l in enumerate(lines):
        x = (W - widths[li]) // 2
        for ch in l:
            if ch == ' ':
                x += 4
                continue
            g = glyph(ch)
            solid = Image.new('RGBA', g.size, color)
            img.paste(solid, (x, li * 9), g.getchannel('A'))
            x += g.size[0] + 1
    return img


@lru_cache(maxsize=512)
def pixel_bubble(text, fill=(255, 255, 255, 255), ink=(16, 16, 24, 255), outline=(16, 16, 24, 255), tail_dx=0):
    """A speech bubble drawn as game-resolution pixel art: rounded box, 1 px outline, tail pointing down.
    tail_dx moves the tail sideways from the middle (a bubble pushed back on screen still points at its speaker)."""
    t = pixel_text(text.upper() if len(text) > 3 else text, ink)
    pw, ph = t.size[0] + 6, t.size[1] + 5
    pw = max(pw, 11)
    tail = 3
    img = Image.new('RGBA', (pw, ph + tail), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)
    d.rounded_rectangle((0, 0, pw - 1, ph - 1), radius=3, fill=fill, outline=outline)
    cx = min(max(pw // 2 + int(tail_dx), 5), pw - 6)     # stays clear of the rounded corners
    d.polygon([(cx - 2, ph - 2), (cx + 2, ph - 2), (cx, ph + tail - 1)], fill=fill)
    d.line([(cx - 2, ph - 1), (cx, ph + tail - 1), (cx + 2, ph - 1)], fill=outline)
    img.alpha_composite(t, ((pw - t.size[0]) // 2, 3))
    return img
