"""Ep 2 thumbnail v2, cinematic (Anthony: "more cinematic, more epic"). Low camera, blurred background (depth of field),
rim light and glow, a strong colour grade; the Goomba mid-jump in front, Mario transforming behind him. One title only.

    python -I thumb_ep02.py            -> out/ep02_thumb_A.png, out/ep02_thumb_B.png   (1280 x 720)
"""
import os, sys, math, random
ANIM = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [ANIM]
from PIL import Image, ImageDraw, ImageFilter, ImageEnhance, ImageChops
import mvanim.assets as A
from mvanim import text as X
from thumb_ep01 import scene

W, H = 1280, 720
OUT = os.path.join(ANIM, 'out')


def sprite(sheet, theme, anim, px_h, flip=False, idx=0):
    sh = A.sheet(sheet, theme)
    i = sh.anims[anim][0][idx] if anim else idx
    img = sh.frame(i)[0]
    img = img.crop(img.getbbox())
    k = px_h / img.size[1]
    img = img.resize((max(1, round(img.size[0] * k)), px_h), Image.NEAREST)
    return img.transpose(Image.FLIP_LEFT_RIGHT) if flip else img


def goomba(px_h, flip=False):
    img = A.sheet('Enemy', 'SMB3').frame(0)[0]
    img = img.crop(img.getbbox())
    k = px_h / img.size[1]
    img = img.resize((round(img.size[0] * k), px_h), Image.NEAREST)
    return img.transpose(Image.FLIP_LEFT_RIGHT) if flip else img


def pad(img, p):
    out = Image.new('RGBA', (img.size[0] + 2 * p, img.size[1] + 2 * p), (0, 0, 0, 0))
    out.alpha_composite(img, (p, p))
    return out


def lit(img, light=(255, 200, 90), glow=(255, 150, 40), rim=8, glow_r=28, dx=1, dy=-1, shade=0.35):
    """Rim light from the (dx, dy) side + an outer glow + the far side shaded, so a flat sprite reads as lit in 3D."""
    p = glow_r * 2
    img = pad(img, p)
    a = img.getchannel('A')
    # shade the side away from the light
    far = ImageChops.subtract(a, ImageChops.offset(a, -dx * rim * 3, -dy * rim * 3)).filter(ImageFilter.GaussianBlur(rim * 2))
    dark = Image.new('RGBA', img.size, (10, 10, 40, 0)); dark.putalpha(ImageChops.multiply(far.point(lambda v: int(v * shade)), a))
    # rim on the lit edge
    edge = ImageChops.subtract(a, ImageChops.offset(a, dx * rim, dy * rim)).filter(ImageFilter.GaussianBlur(rim * 0.4))
    edge = ImageChops.multiply(edge, a)
    r = Image.new('RGBA', img.size, light + (0,)); r.putalpha(edge.point(lambda v: min(255, int(v * 0.9))))
    # outer glow
    g = Image.new('RGBA', img.size, glow + (0,)); g.putalpha(a.filter(ImageFilter.MaxFilter(9)).filter(ImageFilter.GaussianBlur(glow_r)).point(lambda v: int(v * 0.85)))
    out = Image.new('RGBA', img.size, (0, 0, 0, 0))
    out.alpha_composite(g)
    out.alpha_composite(img)
    out.alpha_composite(dark)
    out = Image.alpha_composite(out, r)
    return out, p


def place(canvas, img, cx, cy):
    canvas.alpha_composite(img, (int(cx - img.size[0] / 2), int(cy - img.size[1] / 2)))


def background(theme='SMB3', scale=9, blur=7, horizon=0.86):
    """Low camera: the ground is a thin strip at the bottom, huge sky; blurred for depth of field, then graded."""
    s = scene(theme, W, int(H / horizon) + 40, scale).convert('RGBA')
    bg = s.crop((0, s.size[1] - H, W, s.size[1]))
    bg = bg.filter(ImageFilter.GaussianBlur(blur))
    bg = ImageEnhance.Contrast(bg).enhance(1.25)
    bg = ImageEnhance.Color(bg).enhance(1.3)
    # sunset grade: warm from the top right, cool/dark low left
    grade = Image.new('RGBA', (W, H))
    gd = ImageDraw.Draw(grade)
    for y in range(H):
        u = y / H
        gd.line([(0, y), (W, y)], fill=(255 - int(150 * u), 120 - int(60 * u), 40 + int(80 * u), 110))
    bg = Image.blend(bg, Image.alpha_composite(bg, grade), 0.85)
    return bg


def rays(cx, cy, color=(255, 230, 150), n=18, alpha=70, spin=0.0):
    lay = Image.new('RGBA', (W, H), (0, 0, 0, 0))
    d = ImageDraw.Draw(lay)
    R = 2000
    for i in range(n):
        a0 = spin + i * 2 * math.pi / n
        a1 = a0 + math.pi / n * 0.55
        d.polygon([(cx, cy), (cx + R * math.cos(a0), cy + R * math.sin(a0)), (cx + R * math.cos(a1), cy + R * math.sin(a1))],
                  fill=color + (alpha,))
    lay = lay.filter(ImageFilter.GaussianBlur(6))
    glow = Image.new('RGBA', (W, H), (0, 0, 0, 0))
    ImageDraw.Draw(glow).ellipse((cx - 260, cy - 260, cx + 260, cy + 260), fill=color + (150,))
    lay.alpha_composite(glow.filter(ImageFilter.GaussianBlur(90)))
    return lay


def vignette(img, strength=200):
    m = Image.new('L', (W, H), 0)
    ImageDraw.Draw(m).ellipse((-W * 0.15, -H * 0.25, W * 1.15, H * 1.25), fill=255)
    m = m.filter(ImageFilter.GaussianBlur(140))
    dark = Image.new('RGBA', (W, H), (5, 0, 20, strength))
    dark.putalpha(ImageChops.invert(m).point(lambda v: int(v * strength / 255)))
    img.alpha_composite(dark)


def speed_lines(img, cx, cy, n=26, r0=170, r1=700, color=(255, 255, 255), seed=2, spread=(math.pi * 0.25, math.pi * 0.75)):
    """Motion streaks under the jumper (pointing down = he came up fast)."""
    rnd = random.Random(seed)
    lay = Image.new('RGBA', (W, H), (0, 0, 0, 0))
    d = ImageDraw.Draw(lay)
    for _ in range(n):
        a = rnd.uniform(*spread)
        ra = rnd.uniform(r0, r0 + 80); rb = rnd.uniform(r1 * 0.6, r1)
        w = rnd.randint(3, 9)
        d.line([(cx + ra * math.cos(a), cy + ra * math.sin(a)), (cx + rb * math.cos(a), cy + rb * math.sin(a))],
               fill=color + (rnd.randint(90, 200),), width=w)
    img.alpha_composite(lay.filter(ImageFilter.GaussianBlur(1.5)))


def motion_ghosts(img, spr, cx, cy, dx, dy, n=4):
    for k in range(n, 0, -1):
        g = spr.copy()
        g.putalpha(g.getchannel('A').point(lambda v, k=k: int(v * 0.16 * (n + 1 - k) / n)))
        place(img, g.filter(ImageFilter.GaussianBlur(3)), cx + dx * k, cy + dy * k)


def glitch(spr, shift=10):
    """RGB split for the 'transforming' look."""
    r, g, b, a = spr.split()
    out = Image.new('RGBA', (spr.size[0] + shift * 2, spr.size[1]), (0, 0, 0, 0))
    red = Image.merge('RGBA', (r, Image.new('L', spr.size, 0), Image.new('L', spr.size, 0), a.point(lambda v: v * 0.7)))
    cyan = Image.merge('RGBA', (Image.new('L', spr.size, 0), g, b, a.point(lambda v: v * 0.7)))
    out.alpha_composite(red, (0, 0))
    out.alpha_composite(cyan, (shift * 2, 0))
    out.alpha_composite(spr, (shift, 0))
    return out


def sparkles(img, pts, color=(255, 255, 210)):
    d = ImageDraw.Draw(img)
    for x, y, s in pts:
        d.polygon([(x, y - s), (x + s * 0.25, y - s * 0.25), (x + s, y), (x + s * 0.25, y + s * 0.25), (x, y + s),
                   (x - s * 0.25, y + s * 0.25), (x - s, y), (x - s * 0.25, y - s * 0.25)], fill=color + (255,))


def title(img, text, size=96, y=18, x=None, color=X.YELLOW):
    t = X.label(text, size, color, 'impact', stroke=10)
    while t.size[0] > W - 40:
        size -= 4
        t = X.label(text, size, color, 'impact', stroke=10)
    img.alpha_composite(t, (int((W - t.size[0]) / 2) if x is None else x, y))
    return t.size


def option_a():
    """Goomba leaps at the camera (low angle, tilted, huge), Mario behind him mid-transformation: half Mario, half Wario,
    split by a crackling glow line, RGB glitch."""
    img = background()
    img.alpha_composite(rays(880, 300, spin=0.1))
    # Mario transforming, behind (mid depth, slight blur, big)
    mh = 520
    m = sprite('MarioBig', 'SMB3', 'Idle', mh, flip=True)
    w = sprite('MarioBig', 'WarioLand', 'Idle', mh, flip=True)
    cw = max(m.size[0], w.size[0])
    morph = Image.new('RGBA', (cw, mh), (0, 0, 0, 0))
    morph.alpha_composite(m, ((cw - m.size[0]) // 2, 0))
    wl = Image.new('RGBA', (cw, mh), (0, 0, 0, 0)); wl.alpha_composite(w, ((cw - w.size[0]) // 2, 0))
    cut = Image.new('L', (cw, mh), 0)                   # zig-zag split: right half becomes Wario
    zz = [(cw * 0.52 + (18 if i % 2 else -18), mh * i / 10) for i in range(11)]
    ImageDraw.Draw(cut).polygon(zz + [(cw, mh), (cw, 0)], fill=255)
    morph.paste(wl, (0, 0), cut)
    md = ImageDraw.Draw(morph)
    md.line(zz, fill=(255, 255, 255, 255), width=8)
    md.line(zz, fill=(255, 230, 120, 255), width=4)
    morph = glitch(morph, 8)
    morph, _ = lit(morph, light=(255, 240, 180), glow=(255, 120, 60), rim=6, glow_r=30, dx=-1, dy=-1)
    place(img, morph.filter(ImageFilter.GaussianBlur(0.6)), 930, H - 0.14 * H - mh / 2 + 70)
    sparkles(img, [(760, 260, 22), (1110, 230, 16), (1150, 420, 26), (800, 520, 14)])
    # Goomba: foreground, huge, tilted up and toward us, motion streaks + ghost trail
    g = goomba(400, flip=False).rotate(-10, expand=True, resample=Image.NEAREST)
    gl, _ = lit(g, light=(255, 230, 140), glow=(255, 170, 60), rim=10, glow_r=26, dx=1, dy=-1)
    gx, gy = 360, 450
    speed_lines(img, gx, gy + 40, spread=(math.pi * 0.35, math.pi * 0.85))
    motion_ghosts(img, gl, gx, gy, -14, 30)
    place(img, gl, gx, gy)
    vignette(img)
    title(img, 'EVERY JUMP = WEIRDER', 100, 14)
    return img


def option_b():
    """Close-up: Weird Mario's face fills the right side, eyes wide; the Goomba springs past the camera on the left with
    the transformation trail (Mario -> tiny -> giant -> Wario) arcing between them."""
    img = background(blur=9)
    img.alpha_composite(rays(980, 330, color=(200, 160, 255), spin=0.25, alpha=60))
    # huge face close-up (cropped by the frame: chin + body below the edge)
    fh = 940
    face = sprite('MarioWeird', 'SMB3', 'Idle', fh, flip=True)
    face, _ = lit(face, light=(220, 200, 255), glow=(170, 90, 255), rim=12, glow_r=40, dx=-1, dy=-1, shade=0.45)
    face = glitch(face, 12)
    img.alpha_composite(face, (W - face.size[0] + 150, 40))
    # transformation trail behind the Goomba
    trail = [('MarioBig', 'SMB3', 90, 420, 270), ('MarioBig', 'SMB3', 50, 520, 200), ('MarioWeird', 'SMB3', 130, 640, 210),
             ('MarioBig', 'WarioLand', 160, 760, 300)]
    for sh, th, h_, x, y in trail:
        s = sprite(sh, th, 'Jump', h_, flip=True)
        s, _ = lit(s, light=(255, 255, 255), glow=(255, 200, 120), rim=4, glow_r=12)
        s.putalpha(s.getchannel('A').point(lambda v: int(v * 0.9)))
        place(img, s.filter(ImageFilter.GaussianBlur(1.5)), x, y)
    d = ImageDraw.Draw(img)
    for (_, _, _, x0, y0), (_, _, _, x1, y1) in zip(trail, trail[1:]):
        for k in range(1, 6):
            u = k / 6
            x = x0 + (x1 - x0) * u; y = y0 + (y1 - y0) * u - 50 * 4 * u * (1 - u)
            d.ellipse((x - 5, y - 5, x + 5, y + 5), fill=(255, 255, 255, 220))
    # Goomba mid-jump in front, close to the camera
    g = goomba(380).rotate(8, expand=True, resample=Image.NEAREST)
    gl, _ = lit(g, light=(255, 230, 150), glow=(255, 150, 50), rim=10, glow_r=24, dx=1, dy=-1)
    gx, gy = 260, 500
    speed_lines(img, gx, gy + 30, spread=(math.pi * 0.4, math.pi * 0.9), seed=5)
    motion_ghosts(img, gl, gx, gy, -10, 34)
    place(img, gl, gx, gy)
    vignette(img, 210)
    title(img, 'EVERY JUMP = WEIRDER', 80, 14, x=24)
    return img


if __name__ == '__main__':
    os.makedirs(OUT, exist_ok=True)
    for name, fn in (('A', option_a), ('B', option_b)):
        p = os.path.join(OUT, f'ep02_thumb_{name}.png')
        fn().convert('RGB').save(p)
        print('saved', p)
