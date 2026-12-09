"""Reusable scene transitions for Multiverse Mayhem (screen-space overlays, work in every episode and Short).

    transitions.portal_swirl(ep, t0, dur=1.3)                 # arrive: full-screen portal colour -> swirl + pixelate-in -> scene
    transitions.portal_swirl(ep, t0, dur=1.0, reverse=True)    # leave: the scene swirls and pixelates into the portal colour
    transitions.placeholder_card(ep, 0, 6.0, 'ROBLOX COLD OPEN')   # a labelled slot where a real recorded clip gets cut in

portal_swirl is built for cutting straight from a real recording: the clip ends on the portal colour (PORTAL_COLORS), the
episode starts on the same colour, so the cut is invisible. The scene underneath is pixelated to chunky blocks that shrink
to nothing while a spiral twist unwinds; the portal's spiral arms fade out last.
"""
import math
import numpy as np
from PIL import Image, ImageDraw
from .core import ease
from . import text as X

# dark rim, violet, bright violet, cyan, white core: the same palette as the portal sprite in ep03
PORTAL_COLORS = [(30, 10, 60), (120, 40, 220), (200, 90, 255), (120, 220, 255), (255, 255, 255)]


def _palette(v):
    """v in 0..1 -> portal colour (smooth ramp through PORTAL_COLORS)."""
    v = np.clip(v, 0, 1) * (len(PORTAL_COLORS) - 1)
    i = np.minimum(v.astype(int), len(PORTAL_COLORS) - 2)
    f = (v - i)[..., None]
    pal = np.array(PORTAL_COLORS, dtype=np.float32)
    return pal[i] * (1 - f) + pal[i + 1] * f


def swirl_frame(img, u, t, max_block=44, turns=1.6, arms=5):
    """Draw one transition frame onto img (RGBA, in place). u: 0 = full portal colour, 1 = the untouched scene."""
    W, H = img.size
    if u >= 1.0:
        return
    k = (1 - u)
    block = max(1, int(round(max_block * k ** 2.2 * W / 1920)))
    w, h = max(2, W // block), max(2, H // block)
    low = np.asarray(img.convert('RGB').resize((w, h), Image.BILINEAR), dtype=np.float32)
    yy, xx = np.mgrid[0:h, 0:w].astype(np.float32)
    dx, dy = (xx - w / 2) / (h / 2), (yy - h / 2) / (h / 2)
    r = np.sqrt(dx * dx + dy * dy)
    th = np.arctan2(dy, dx)
    # twist: the centre turns most, the turn unwinds to 0 as u -> 1
    ang = turns * 2 * math.pi * k ** 1.5 * np.exp(-r * 0.9)
    sx = np.cos(ang) * dx - np.sin(ang) * dy
    sy = np.sin(ang) * dx + np.cos(ang) * dy
    ix = np.clip((sx * (h / 2) + w / 2).astype(int), 0, w - 1)
    iy = np.clip((sy * (h / 2) + h / 2).astype(int), 0, h - 1)
    scene = low[iy, ix]
    # the portal: spiral arms that spin, bright in the middle
    spin = t * 3.0
    arm = 0.5 + 0.5 * np.sin(arms * th + 7.0 * np.log1p(r * 3) - spin * (1 + k))
    v = np.clip(0.25 + 0.55 * arm + 0.55 * np.exp(-r * 1.6) * (0.5 + 0.5 * k), 0, 1)
    pcol = _palette(v)
    cover = np.clip(k * 1.55 - r * 0.35 * (1 - k) - 0.1, 0, 1) ** 0.8     # covers the screen first, clears from the edge in
    out = scene * (1 - cover[..., None]) + pcol * cover[..., None]
    res = Image.fromarray(out.astype(np.uint8), 'RGB').resize((W, H), Image.NEAREST).convert('RGBA')
    img.paste(res)


def portal_swirl(ep, t0, dur=1.3, reverse=False, sfx=True, **kw):
    """Arrive from (or leave into) a full-screen portal. Returns the end time. Put your first scene action AT t0."""
    def fn(img, t, e):
        u = min(1.0, max(0.0, (t - t0) / dur))
        u = ease(u, 'out') if not reverse else 1 - ease(u, 'in')
        swirl_frame(img, u, t, **kw)
    if sfx:
        ep.sfx(t0, 'CircleOut' if not reverse else 'PipeEnter', vol=0.8)
    return ep.overlay(t0, t0 + dur, fn, z=91)   # above the logo sting fade-in


def portal_hold(ep, t0, t1):
    """Pure portal colour from t0 to t1 (what a real clip's last frame matches)."""
    def fn(img, t, e):
        swirl_frame(img, 0.0, t)
    return ep.overlay(t0, t1, fn, z=91)


def placeholder_card(ep, t0, dur, text='ROBLOX COLD OPEN', note='REAL ROBLOX STUDIO CLIP GOES HERE'):
    """An opaque labelled slot (with a countdown) over [t0, t0 + dur): replace it with the recorded clip at edit time."""
    def fn(img, t, e):
        W, H = img.size
        k = H / 1080 if W > H else W / 1080
        d = ImageDraw.Draw(img)
        d.rectangle((0, 0, W, H), fill=(18, 18, 24, 255))
        s = int(64 * k)                                       # a baseplate-grey checker so it reads as the Roblox slot
        for gy in range(0, H // s + 2):
            for gx in range(0, W // s + 2):
                if (gx + gy) % 2:
                    d.rectangle((gx * s, gy * s, gx * s + s, gy * s + s), fill=(26, 26, 34, 255))
        X.paste_center(img, X.label(text, int(120 * k), X.WHITE, 'impact', stroke=int(9 * k)), W / 2, H * 0.44)
        X.paste_center(img, X.label(note, int(44 * k), (160, 170, 190, 255), 'impact', stroke=int(4 * k)), W / 2, H * 0.58)
        left = max(0.0, t0 + dur - t)
        X.paste_center(img, X.label(f'{left:0.1f}s', int(60 * k), (120, 220, 255, 255), 'impact', stroke=int(5 * k)), W / 2, H * 0.70)
    return ep.overlay(t0, t0 + dur, fn, z=95)


class _ClipReader:
    """Sequential ffmpeg frame reader with seek fallback, so render order and random stills both work."""
    def __init__(self, path, size, fps):
        self.path, self.size, self.fps = path, size, fps
        self.p = None
        self.next = None

    def _start(self, i):
        import subprocess
        self.close()
        W, H = self.size
        self.p = subprocess.Popen(['ffmpeg', '-v', 'error', '-ss', f'{i / self.fps:.4f}', '-i', self.path, '-an',
                                   '-vf', f'fps={self.fps},scale={W}:{H}', '-f', 'rawvideo', '-pix_fmt', 'rgb24', '-'],
                                  stdout=subprocess.PIPE, stderr=subprocess.DEVNULL)
        self.next = i

    def close(self):
        if self.p:
            self.p.stdout.close(); self.p.kill(); self.p.wait()
        self.p = None

    def frame(self, i):
        if self.p is None or i != self.next:
            self._start(i)
        W, H = self.size
        raw = self.p.stdout.read(W * H * 3)
        self.next = i + 1
        if len(raw) < W * H * 3:
            return None
        return Image.frombytes('RGB', (W, H), raw)


def video_clip(ep, t0, dur, path, fps=30):
    """Play a real recorded clip (its own audio is added by the caller via ep.sounds) over [t0, t0 + dur), full frame."""
    rd = _ClipReader(path, ep.out, fps)
    last = [None]
    def fn(img, t, e):
        i = int(round((t - t0) * fps + 1e-6))
        fr = rd.frame(i)
        if fr is None:
            fr = last[0]
        if fr is None:
            return
        last[0] = fr
        img.paste(fr.convert('RGBA'), (0, 0))
    return ep.overlay(t0, t0 + dur, fn, z=95)
