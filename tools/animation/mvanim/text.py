"""Hi-res overlays drawn after the pixel-art upscale: captions, reaction bubbles, HUD pills, title cards."""
from functools import lru_cache
from PIL import Image, ImageDraw, ImageFont

FONTS = {
    'impact': 'C:/Windows/Fonts/impact.ttf',
    'black': 'C:/Windows/Fonts/ariblk.ttf',
    'bold': 'C:/Windows/Fonts/segoeuib.ttf',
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
    d.text((padx, pady - desc // 3), text, font=f, fill=color)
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
