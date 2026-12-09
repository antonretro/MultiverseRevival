"""Ep 3 thumbnail, in the Ep 2 cinematic style (Anthony: "way better... kind of in the style of the other two").
Low camera, blurred SMW backdrop (depth of field), bright Mario-blue sky, white sticker outlines, ONE title.
The hook: a Roblox noob in Mario's world. The portal is cut from our own Roblox Studio footage.

    python -I thumb_ep03.py          -> out/ep03_thumb_A.png, out/ep03_thumb_B.png   (1280 x 720)
    python -I thumb_ep03.py final A  -> out/ep03_thumb_final.png
"""
import os, sys, math, subprocess
ANIM = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [ANIM]
from PIL import Image, ImageDraw, ImageFilter
import thumb_ep02 as T2
import thumb_ep01 as T1

T2.STICKER = True                                  # Ep 2's final look: bright blue sky, white sticker outlines
W, H = T2.W, T2.H
OUT = T2.OUT
ROBLOX_CLIP = os.environ.get('MM_ROBLOX_CLIP', 'E:/mvr_c/roblox-coldopen/coldopen_v2.mp4')
TITLE = 'ROBLOX NOOB IN MARIO?!'


def noob(anim, px_h, flip=False):
    return hard(T2.sprite('NoobBig', 'SMW', anim, px_h, flip=flip))


def mario(anim, px_h, flip=False):
    return hard(T2.sprite('MarioBig', 'SMW', anim, px_h, flip=flip))


def hard(img):
    """Hard alpha: near-transparent sheet pixels otherwise get a sticker outline as a faint box around the sprite."""
    a = img.getchannel('A').point(lambda v: 255 if v >= 128 else 0)
    img.putalpha(a)
    return img.crop(a.getbbox())


def portal(d):
    """The real Roblox portal (a frame of our Roblox Studio footage), cut out as a disc with a soft glow."""
    tmp = os.path.join(OUT, 'ep03_portal_frame.png')
    if not os.path.exists(tmp):
        subprocess.run(['ffmpeg', '-v', 'error', '-y', '-ss', '22.4', '-i', ROBLOX_CLIP, '-frames:v', '1', tmp], check=True)
    fr = Image.open(tmp).convert('RGBA')
    # the portal disc in that frame (1920x1080 source)
    cx, cy, r = 866, 474, 202
    disc = fr.crop((cx - r, cy - r, cx + r, cy + r)).resize((d, d), Image.LANCZOS)
    m = Image.new('L', (d, d), 0)
    ImageDraw.Draw(m).ellipse((2, 2, d - 3, d - 3), fill=255)
    disc.putalpha(m)
    p = d // 4
    out = Image.new('RGBA', (d + 2 * p, d + 2 * p), (0, 0, 0, 0))
    g = Image.new('L', out.size, 0)
    ImageDraw.Draw(g).ellipse((p - 10, p - 10, p + d + 10, p + d + 10), fill=255)
    glow = Image.new('RGBA', out.size, (200, 120, 255, 0))
    glow.putalpha(g.filter(ImageFilter.GaussianBlur(p * 0.6)).point(lambda v: int(v * 0.9)))
    out.alpha_composite(glow)
    out.alpha_composite(disc, (p, p))
    return out


def option_a():
    """The noob tumbles out of the portal in the sky toward the camera (T-pose, tilted, huge); Mario below, looking up."""
    img = T2.background('SMW', blur=9)
    n = noob('TPose', 470).rotate(-18, expand=True, resample=Image.NEAREST)
    n = T1.outline(n, 12)
    nx, ny = 760, 420
    T2.speed_lines(img, nx + 120, ny - 120, spread=(-math.pi * 0.45, -math.pi * 0.05), seed=7)   # behind the portal
    T2.place(img, portal(300), 980, 250)
    T2.motion_ghosts(img, n, nx, ny, 24, -26)
    T2.place(img, n, nx, ny)
    m = T1.outline(mario('LookUp', 330), 10)       # Mario, close to the camera, looking up at him
    img.alpha_composite(m, (110, H - m.size[1] + 40))
    T2.vignette(img, 110)
    T2.title(img, TITLE, 84, 14, x=24)
    return img


def option_b():
    """Close-up: the noob's big smiling face fills the right side; small shocked Mario jumps on the left; the portal behind."""
    img = T2.background('SMW', blur=9)
    pt = portal(260)
    T2.place(img, pt, 560, 300)
    face = noob('Front', 1020)                     # cropped by the frame: smile + shoulders
    face = T1.outline(face, 14)
    img.alpha_composite(face, (W - face.size[0] + 70, 140))
    m = T1.outline(mario('Jump', 300, flip=False), 10)
    mx, my = 250, 470
    T2.speed_lines(img, mx, my + 40, spread=(math.pi * 0.4, math.pi * 0.9), seed=5)
    T2.place(img, m, mx, my)
    T2.vignette(img, 110)
    T2.title(img, TITLE, 84, 14, x=24)
    return img


if __name__ == '__main__':
    os.makedirs(OUT, exist_ok=True)
    opts = {'A': option_a, 'B': option_b}
    if 'final' in sys.argv:
        pick = sys.argv[-1] if sys.argv[-1] in opts else 'A'
        p = os.path.join(OUT, 'ep03_thumb_final.png')
        opts[pick]().convert('RGB').save(p)
        print('saved', p, '(option', pick + ')')
        sys.exit(0)
    for k, fn in opts.items():
        p = os.path.join(OUT, f'ep03_thumb_{k}.png')
        fn().convert('RGB').save(p)
        print('saved', p)
