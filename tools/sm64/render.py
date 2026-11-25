"""Rasterise a posed SM64 Mario straight to pixel art.

Draw at SS x the target size with a z-buffer, toon-shade each triangle (3 bands from the model's own light colours,
like noob3d's front / side / top), blend the face textures over the skin (G_CC_BLENDRGBFADEA), then shrink by taking
the most common colour of each SS x SS block. Finish with noob3d's look: 1 px dark outline round the silhouette and
inner lines where a limb crosses in front of the body.
"""
import math
import numpy as np
from PIL import Image
import rom

SS = 4                       # supersampling factor
CUTOUT = set()               # textures drawn with alpha cut-out (alpha-layer cards); actor renders add theirs
OUTLINE = (24, 16, 20)
LIGHT = np.array([0.45, 0.75, 0.55]); LIGHT /= np.linalg.norm(LIGHT)   # camera space: from the upper front-left

# The model's diffuse colours are pure N64 primaries; map each to a hand-picked 3-tone ramp (shadow, base, light)
RAMPS = {
    (0x00, 0x00, 0xff): ((24, 40, 150), (40, 80, 216), (96, 140, 248)),       # overalls blue
    (0xff, 0x00, 0x00): ((150, 16, 24), (216, 32, 40), (252, 96, 88)),        # shirt / cap red
    (0xff, 0xff, 0xff): ((176, 176, 192), (236, 236, 244), (255, 255, 255)),  # gloves
    (0x72, 0x1c, 0x0e): ((72, 28, 16), (116, 50, 26), (156, 84, 44)),         # shoes
    (0xfe, 0xc1, 0x79): ((214, 140, 84), (252, 196, 128), (255, 226, 176)),   # skin
    (0x73, 0x06, 0x00): ((64, 16, 8), (104, 36, 16), (140, 60, 30)),          # hair
}


def _ramp(diffuse):
    if diffuse in RAMPS:
        return RAMPS[diffuse]
    c = np.array(diffuse, float)
    return tuple(tuple(int(v) for v in np.clip(c * k, 0, 255)) for k in (0.62, 0.86, 1.0))


class Cam:
    """yaw 0 = Mario faces the viewer; -90 = faces screen right. pitch tilts the camera down (deg)."""

    def __init__(self, yaw=-90, pitch=8, scale=0.062, size=(48, 48), feet=(24, 46)):
        y, p = math.radians(yaw), math.radians(pitch)
        ry = np.array([[math.cos(y), 0, -math.sin(y)], [0, 1, 0], [math.sin(y), 0, math.cos(y)]])
        rx = np.array([[1, 0, 0], [0, math.cos(p), math.sin(p)], [0, -math.sin(p), math.cos(p)]])
        self.R = ry @ rx
        self.scale, self.size, self.feet = scale, size, feet

    def project(self, v):
        """world (n,3) -> camera space (x right, y up, z toward the viewer)."""
        return v @ self.R


def _tex_sample(tex_img, st, w):
    """st (n,2) texel coords -> rgba (n,4) float, clamped like G_TX_CLAMP."""
    a = np.asarray(tex_img, float)
    h, ww = a.shape[:2]
    s = np.clip(st[:, 0].astype(int), 0, ww - 1)
    t = np.clip(st[:, 1].astype(int), 0, h - 1)
    return a[t, s]


def draw(tris, cam, ss=SS):
    """tris from model.Model.posed() -> (rgba image at target size, part-id map, depth map)."""
    W, H = cam.size[0] * ss, cam.size[1] * ss
    fx, fy = cam.feet[0] * ss, cam.feet[1] * ss
    zbuf = np.full((H, W), -1e9)
    col = np.zeros((H, W, 3))
    part = np.full((H, W), -1, int)
    detail = np.zeros((H, W), bool)      # a face / button texel with real colour (not the skin under it)
    texcache = {}
    for v, n, st, tex, light, pid in tris:
        c = cam.project(v)
        sx = fx + c[:, 0] * cam.scale * ss
        sy = fy - c[:, 1] * cam.scale * ss
        sz = c[:, 2]
        x0, x1 = int(max(0, math.floor(sx.min()))), int(min(W - 1, math.ceil(sx.max())))
        y0, y1 = int(max(0, math.floor(sy.min()))), int(min(H - 1, math.ceil(sy.max())))
        if x0 > x1 or y0 > y1:
            continue
        area = (sx[1] - sx[0]) * (sy[2] - sy[0]) - (sx[2] - sx[0]) * (sy[1] - sy[0])
        if abs(area) < 1e-9:
            continue
        gx, gy = np.meshgrid(np.arange(x0, x1 + 1) + 0.5, np.arange(y0, y1 + 1) + 0.5)
        w0 = ((sx[1] - gx) * (sy[2] - gy) - (sx[2] - gx) * (sy[1] - gy)) / area
        w1 = ((sx[2] - gx) * (sy[0] - gy) - (sx[0] - gx) * (sy[2] - gy)) / area
        w2 = 1 - w0 - w1
        inside = (w0 >= -1e-6) & (w1 >= -1e-6) & (w2 >= -1e-6)
        if not inside.any():
            continue
        z = w0 * sz[0] + w1 * sz[1] + w2 * sz[2]
        sub = zbuf[y0:y1 + 1, x0:x1 + 1]
        win = inside & (z > sub)
        if not win.any():
            continue
        # flat toon shade from the face normal (vertex normals are smooth; the face normal gives cleaner bands)
        fn = np.cross(v[1] - v[0], v[2] - v[0])
        ln = np.linalg.norm(fn)
        nrm = (n.mean(0) if ln < 1e-9 else fn / ln) @ cam.R
        if np.dot(nrm, n.mean(0) @ cam.R) < 0:
            nrm = -nrm
        d = float(np.dot(nrm / (np.linalg.norm(nrm) + 1e-9), LIGHT))
        ramp = _ramp(tuple(light[1]))
        base = np.array(ramp[2] if d > 0.55 else ramp[1] if d > -0.05 else ramp[0], float)
        px = np.broadcast_to(base, win.shape + (3,)).copy()
        det = np.zeros(win.shape, bool)
        if tex:
            if tex not in texcache:
                texcache[tex] = rom.texture(tex)
            ws = np.stack([w0[win], w1[win], w2[win]], -1)
            stp = ws @ st
            tc = _tex_sample(texcache[tex], stp, None)
            al = tc[:, 3:4] / 255.0
            if tex in CUTOUT:                    # alpha-layer card (e.g. the Goomba's body): see-through texels drawn as nothing
                keep = al[:, 0] > 0.5
                yy, xx = np.nonzero(win)
                win = win.copy(); win[yy[~keep], xx[~keep]] = False
                tc, al = tc[keep], al[keep]
            shade = base / np.array(ramp[1], float).clip(1)
            if tex in CUTOUT:                    # cards are unlit decals in the game (G_CC_DECALRGBA, no G_LIGHTING)
                shade = np.ones(3)
            px[win] = (px[win] * (1 - al) + (tc[:, :3] * shade.clip(0.6, 1.1)) * al).clip(0, 255)
            det[win] = al[:, 0] > 0.5
        sub[win] = z[win]
        col[y0:y1 + 1, x0:x1 + 1][win] = px[win]
        part[y0:y1 + 1, x0:x1 + 1][win] = pid
        detail[y0:y1 + 1, x0:x1 + 1][win] = det[win]
    return _shrink(col, zbuf, part, detail, ss, cam.size)


GROUP = {0: 0, 1: 0, 2: 0, 3: 1, 4: 2, 5: 2, 6: 2, 7: 2, 8: 3, 9: 3, 10: 3, 11: 3,
         12: 4, 13: 4, 14: 4, 15: 4, 16: 5, 17: 5, 18: 5, 19: 5}   # body, head, l arm, r arm, l leg, r leg


def _shrink(col, zbuf, part, detail, ss, size, detail_min=4):
    W, H = size
    cov = (zbuf > -1e8).reshape(H, ss, W, ss).swapaxes(1, 2).reshape(H, W, ss * ss)
    c = np.round(col).astype(int).reshape(H, ss, W, ss, 3).swapaxes(1, 2).reshape(H, W, ss * ss, 3)
    p = part.reshape(H, ss, W, ss).swapaxes(1, 2).reshape(H, W, ss * ss)
    z = zbuf.reshape(H, ss, W, ss).swapaxes(1, 2).reshape(H, W, ss * ss)
    dt = detail.reshape(H, ss, W, ss).swapaxes(1, 2).reshape(H, W, ss * ss)
    out = np.zeros((H, W, 4), np.uint8)
    pid = np.full((H, W), -1, int)
    dep = np.full((H, W), -1e9)
    key = (c[..., 0] << 16) | (c[..., 1] << 8) | c[..., 2]
    for yy in range(H):
        for xx in range(W):
            m = cov[yy, xx]
            if m.sum() * 2 < ss * ss:
                continue
            dm = m & dt[yy, xx]
            # face / button details win when they cover a quarter of the pixel: keeps eyes and buttons from vanishing
            pick = dm if dm.sum() >= detail_min else m
            ks, cnt = np.unique(key[yy, xx][pick], return_counts=True)
            k = ks[np.argmax(cnt)]
            out[yy, xx] = ((k >> 16) & 255, (k >> 8) & 255, k & 255, 255)
            pp = p[yy, xx][m]
            pid[yy, xx] = np.bincount(pp).argmax()
            dep[yy, xx] = z[yy, xx][m].max()
    return out, pid, dep


def finish(rgba, pid, dep, inner=True, depth_gap=40.0):
    """noob3d-style: outline outside the silhouette + inner lines where one limb group sits in front of another."""
    a = rgba[..., 3] > 0
    out = rgba.copy()
    if inner:
        g = np.vectorize(lambda v: GROUP.get(v, -1))(pid)
        for dy, dx in ((0, 1), (0, -1), (1, 0), (-1, 0)):
            ng = np.roll(np.roll(g, dy, 0), dx, 1)
            nd = np.roll(np.roll(dep, dy, 0), dx, 1)
            na = np.roll(np.roll(a, dy, 0), dx, 1)
            # this pixel is behind its neighbour's (different) group by a clear gap -> dark line on the far side
            edge = a & na & (ng != g) & (nd - dep > depth_gap)
            out[edge, :3] = (out[edge, :3] * 0.45 + np.array(OUTLINE) * 0.55).astype(np.uint8)
    p = np.pad(a, 1)
    ring = ~a & (p[:-2, 1:-1] | p[2:, 1:-1] | p[1:-1, :-2] | p[1:-1, 2:])
    out[ring] = OUTLINE + (255,)
    return Image.fromarray(out, 'RGBA')


def render(model, anim=None, frame=0, cam=None, **kw):
    cam = cam or Cam()
    rgba, pid, dep = draw(model.posed(anim, frame), cam)
    return finish(rgba, pid, dep, **kw)


# ------------------------------------------------------------------------------------------------------------ HD
# The HD (@2x) look: like the real N64 game rather than pixel art - smooth (Gouraud) shading from the vertex normals,
# bilinear face textures, and soft anti-aliased edges (each pixel = the average of its SS x SS samples, coverage as
# alpha). A faint dark rim keeps him readable over the sky. Same camera as the pixel frames, at twice the size.
RIM = (24, 16, 20, 120)


def _smooth_col(ramp, d):
    """Continuous light ramp: shadow at d<=-0.4, base at d~0.25, light at d>=0.85."""
    sh, ba, li = (np.array(c, float) for c in ramp)
    d = np.asarray(d, float)[..., None]
    lo = sh + (ba - sh) * ((d + 0.4) / 0.65).clip(0, 1)
    return np.where(d < 0.25, lo, ba + (li - ba) * ((d - 0.25) / 0.6).clip(0, 1))


def _tex_bilinear(img, st):
    a = np.asarray(img.convert('RGBA'), float)
    h, w = a.shape[:2]
    u = np.clip(st[:, 0] - 0.5, 0, w - 1)          # st are texel coords, clamped like G_TX_CLAMP
    v = np.clip(st[:, 1] - 0.5, 0, h - 1)
    x0, y0 = np.floor(u).astype(int), np.floor(v).astype(int)
    fx, fy = (u - x0)[:, None], (v - y0)[:, None]
    x1 = np.minimum(x0 + 1, w - 1); y1 = np.minimum(y0 + 1, h - 1)
    return (a[y0, x0] * (1 - fx) * (1 - fy) + a[y0, x1] * fx * (1 - fy) +
            a[y1, x0] * (1 - fx) * fy + a[y1, x1] * fx * fy)


def draw_hd(tris, cam, ss=SS):
    W, H = cam.size[0] * ss, cam.size[1] * ss
    fx, fy = cam.feet[0] * ss, cam.feet[1] * ss
    zbuf = np.full((H, W), -1e9)
    col = np.zeros((H, W, 3))
    texcache = {}
    for v, n, st, tex, light, pid in tris:
        c = cam.project(v)
        sx = fx + c[:, 0] * cam.scale * ss
        sy = fy - c[:, 1] * cam.scale * ss
        sz = c[:, 2]
        x0, x1 = int(max(0, math.floor(sx.min()))), int(min(W - 1, math.ceil(sx.max())))
        y0, y1 = int(max(0, math.floor(sy.min()))), int(min(H - 1, math.ceil(sy.max())))
        if x0 > x1 or y0 > y1:
            continue
        area = (sx[1] - sx[0]) * (sy[2] - sy[0]) - (sx[2] - sx[0]) * (sy[1] - sy[0])
        if abs(area) < 1e-9:
            continue
        gx, gy = np.meshgrid(np.arange(x0, x1 + 1) + 0.5, np.arange(y0, y1 + 1) + 0.5)
        w0 = ((sx[1] - gx) * (sy[2] - gy) - (sx[2] - gx) * (sy[1] - gy)) / area
        w1 = ((sx[2] - gx) * (sy[0] - gy) - (sx[0] - gx) * (sy[2] - gy)) / area
        w2 = 1 - w0 - w1
        inside = (w0 >= -1e-6) & (w1 >= -1e-6) & (w2 >= -1e-6)
        if not inside.any():
            continue
        z = w0 * sz[0] + w1 * sz[1] + w2 * sz[2]
        sub = zbuf[y0:y1 + 1, x0:x1 + 1]
        win = inside & (z > sub)
        if not win.any():
            continue
        # Gouraud: light each vertex from its own normal, interpolate across the triangle
        nv = n @ cam.R
        nv = nv / (np.linalg.norm(nv, axis=1, keepdims=True) + 1e-9)
        fn = np.cross(v[1] - v[0], v[2] - v[0]) @ cam.R
        if np.dot(fn, nv.sum(0)) < 0 and np.linalg.norm(fn) > 1e-9:
            pass
        dv = nv @ LIGHT
        ws = np.stack([w0[win], w1[win], w2[win]], -1)
        d = ws @ dv
        ramp = _ramp(tuple(light[1]))
        px = _smooth_col(ramp, d)
        if tex:
            if tex not in texcache:
                texcache[tex] = rom.texture(tex)
            tc = _tex_bilinear(texcache[tex], ws @ st)
            al = tc[:, 3:4] / 255.0
            if tex in CUTOUT:
                keep = al[:, 0] > 0.5
                yy, xx = np.nonzero(win)
                win = win.copy(); win[yy[~keep], xx[~keep]] = False
                tc, al, px = tc[keep], al[keep], px[keep]
            shade = px / np.array(ramp[1], float).clip(1)
            if tex in CUTOUT:
                shade = np.ones_like(shade)
            px = (px * (1 - al) + (tc[:, :3] * shade.clip(0.6, 1.15)) * al).clip(0, 255)
        sub[win] = z[win]
        col[y0:y1 + 1, x0:x1 + 1][win] = px
    cov = (zbuf > -1e8).astype(float)
    Wt, Ht = cam.size
    a = cov.reshape(Ht, ss, Wt, ss).mean((1, 3))
    rgb = (col * cov[..., None]).reshape(Ht, ss, Wt, ss, 3).sum((1, 3)) / (cov.reshape(Ht, ss, Wt, ss).sum((1, 3))[..., None] + 1e-9)
    out = np.zeros((Ht, Wt, 4))
    out[..., :3] = rgb
    out[..., 3] = a * 255
    # faint rim just outside the silhouette (soft: weighted by how much of the neighbourhood is covered)
    p = np.pad(a, 1)
    near = np.maximum.reduce([p[:-2, 1:-1], p[2:, 1:-1], p[1:-1, :-2], p[1:-1, 2:]])
    rim = (near - a).clip(0, 1) * (RIM[3] / 255.0)
    tot = a + rim * (1 - a)
    rgbo = np.where(tot[..., None] > 0, (rgb * a[..., None] + np.array(RIM[:3], float) * (rim * (1 - a))[..., None]) /
                    (tot[..., None] + 1e-9), 0)
    out[..., :3] = rgbo
    out[..., 3] = tot * 255
    return Image.fromarray(out.round().clip(0, 255).astype(np.uint8), 'RGBA')


def render_hd(model, anim=None, frame=0, cam=None):
    cam = cam or Cam()
    return draw_hd(model.posed(anim, frame), cam)
