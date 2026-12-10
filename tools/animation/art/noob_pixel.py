"""Brand-new Noob costume sheet (Costume1003 layout), drawn from scratch as pixel art. Task #102.

An authentic R6 Roblox noob: five rigid boxes (head, torso, two arms, two legs). Limbs turn only at the shoulder and the hip,
there are no knees or elbows. Every side frame uses the same 3/4 view facing right and the same head with the same face
(2 eyes + smile). Parts are rotated rectangles filled from a supersampled mask, the far limbs are a darker shade behind the
body, parts that overlap get a 1 px dark outline, and a cleanup pass removes stray pixels and closes outline gaps.
Look: yellow head and arms, blue torso, green legs, dark outline, no badge.

    python -I tools/animation/art/noob_pixel.py            -> art/NoobPixel.png + .sprite
    python -I tools/animation/art/noob_pixel.py --install  -> also copies it over data/ours/.../Costume1003.png/.sprite

Frame list, order and animation names are exactly the existing Costume1003 layout (55 frames, 25x22 cell, offset 12 22,
feet on the bottom row). Nothing here uses Nintendo pixels.
"""
import json, math, os, shutil, sys
import numpy as np
from PIL import Image, ImageDraw

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE, '..', '..', '..'))
COSTUME_DIR = os.path.join(ROOT, 'data', 'ours', 'Resources', 'Sprite', 'Costumes')

FW, FH = 25, 22          # cell
OX, OY = 12, 21          # feet anchor (x centre, ground line; the outline fills row 21)
SS = 8                   # supersample for the part masks
COLS, STRIDE_X, STRIDE_Y = 10, 26, 23

OUT = (24, 22, 30)
SKIN = ((246, 206, 48), (255, 236, 130), (206, 150, 22))     # base, light edge, dark edge
SHIRT = ((34, 104, 206), (96, 156, 240), (20, 62, 142))
PANTS = ((70, 160, 58), (132, 204, 100), (38, 100, 34))


def darker(cols, k=0.68):
    return tuple(tuple(int(v * k) for v in c) for c in cols)


SKIN_B, PANTS_B = darker(SKIN), darker(PANTS)               # limbs behind the body

LEG_L, LEG_W = 6.2, 3.4
TORSO_H, TORSO_W, TORSO_D = 5.6, 6.0, 4.0
ARM_L, ARM_W = 5.4, 2.6
HEAD_W, HEAD_H = 6, 6
HIP_X, SHO_X = 1.8, 4.9
SIDE = 45.0              # the one gameplay view: wide 3/4 facing right (0 = faces the camera, 90 = side, 180 = back)


def rad(a):
    return math.radians(a)


def limb_dir(s, o, side):
    """Unit vector of a rigid limb hanging from its joint. s = swing forward (+z), o = raised sideways, degrees."""
    s, o = rad(s), rad(o)
    return (side * math.sin(o), -math.cos(o) * math.cos(s), math.cos(o) * math.sin(s))


def pose(**k):
    d = dict(yaw=SIDE, lean=0.0, dx=0.0, lift=None, hip=None, sx=1.0, sy=1.0, hy=0.0, legscale=1.0, face='smile',
             near_leg=(0, 2), far_leg=(0, 2), near_arm=(0, 6), far_arm=(0, 6), foot=None, hand=None, bob=0.0)
    d.update(k)
    return d


def mask_poly(pts):
    im = Image.new('L', (FW * SS, FH * SS), 0)
    ImageDraw.Draw(im).polygon([(x * SS, y * SS) for x, y in pts], fill=255)
    a = np.asarray(im, dtype=np.float32).reshape(FH, SS, FW, SS).mean(axis=(1, 3)) / 255.0
    return a >= 0.5


def nb(m):
    p = np.pad(m, 1)
    return p[:-2, 1:-1], p[2:, 1:-1], p[1:-1, :-2], p[1:-1, 2:]


def dilate(m):
    up, dn, lf, rt = nb(m)
    return m | up | dn | lf | rt


def shave(m):
    up, dn, lf, rt = nb(m)
    corner = m & ((up.astype(int) + dn + lf + rt) == 2) & ~(up & dn) & ~(lf & rt)
    return m & ~corner


def paint(canvas, owner, m, cols, order):
    occupied = canvas[..., 3] > 0
    ring = dilate(m) & ~m & occupied
    canvas[ring] = OUT + (255,)
    up, dn, lf, rt = nb(m)
    col = np.zeros(canvas.shape, np.uint8)
    col[...] = cols[0] + (255,)
    wide = m.sum() > 14
    light = m & ~up & wide
    dark = m & (~dn | ~rt) & wide
    col[light & ~dark] = cols[1] + (255,)
    col[dark] = cols[2] + (255,)
    canvas[m] = col[m]
    owner[m] = order


def cleanup(canvas):
    """Remove stray pixels (0-1 neighbours) and fill pinholes, so the silhouette is solid before outlining."""
    for _ in range(2):
        a = canvas[..., 3] > 0
        up, dn, lf, rt = nb(a)
        n = up.astype(int) + dn + lf + rt
        canvas[a & (n <= 1)] = 0
        a = canvas[..., 3] > 0
        up, dn, lf, rt = nb(a)
        n = up.astype(int) + dn + lf + rt
        hole = ~a & (n >= 3)
        for dy, dx in ((0, 1), (1, 0), (0, -1), (-1, 0)):
            src = np.roll(np.roll(canvas, dy, 0), dx, 1)
            take = hole & (src[..., 3] > 0)
            canvas[take] = src[take]
            hole &= ~take


def render(P):
    th = P['yaw']
    sx_s, sy_s = P['sx'], P['sy']
    lean = rad(P['lean'])

    def proj(x, y, z):
        c, s = math.cos(rad(th)), math.sin(rad(th))
        return x * c + z * s, y, z * c - x * s            # screen x, height, depth (bigger = nearer us)

    def scr(sx, y):
        return OX + (sx + P['dx']) * sx_s, OY - y * sy_s

    leg_len = LEG_L * P['legscale']
    low = min(limb_dir(*P[k], side)[1] * leg_len for k, side in (('near_leg', -1), ('far_leg', 1)))
    hipY = -low if P['hip'] is None else P['hip']
    if P['foot'] is not None:
        hipY = LEG_L + P['bob']
    if P['lift'] is not None:
        hipY = -low + P['lift']
    parts = []

    def seg(p0, p1, w, cols, ext0=0.0):
        a, b = proj(*p0), proj(*p1)
        ax, ay = scr(a[0], a[1] + hipY)
        bx, by = scr(b[0], b[1] + hipY)
        dxv, dyv = bx - ax, by - ay
        ln = math.hypot(dxv, dyv) or 1.0
        ux, uy = dxv / ln, dyv / ln
        ax, ay = ax - ux * ext0, ay - uy * ext0
        nx, ny = -uy * w / 2, ux * w / 2
        m = mask_poly([(ax + nx, ay + ny), (bx + nx, by + ny), (bx - nx, by - ny), (ax - nx, ay - ny)])
        parts.append(((a[2] + b[2]) / 2, m, cols))

    def seg2d(ax, ay, bx, by, w, cols, depth, ext0=0.0):
        dxv, dyv = bx - ax, by - ay
        ln = math.hypot(dxv, dyv) or 1.0
        ux, uy = dxv / ln, dyv / ln
        ax, ay = ax - ux * ext0, ay - uy * ext0
        nx, ny = -uy * w / 2, ux * w / 2
        parts.append((depth, mask_poly([(ax + nx, ay + ny), (bx + nx, by + ny), (bx - nx, by - ny), (ax - nx, ay - ny)]), cols))

    def wproj(wx, wz):
        return abs(wx * math.cos(rad(th))) + abs(wz * math.sin(rad(th)))

    if P['foot'] is not None:
        # pixel-artist walk: the feet slide along the ground by whole pixels instead of the legs rotating
        ndx, nrise, fdx, frise = P['foot']
        for side, dxf, rise, cols in ((-1, ndx, nrise, PANTS), (1, fdx, frise, PANTS_B)):
            hx = OX + proj(side * HIP_X, 0, 0)[0] + P['dx']
            seg2d(hx, OY - hipY, hx + dxf, OY - rise, 3.2, cols, side * -5.0, ext0=0.6)
    for side, key, cols in (() if P['foot'] is not None else ((-1, 'near_leg', PANTS), (1, 'far_leg', PANTS_B))):
        d = limb_dir(*P[key], side)
        hip = (side * HIP_X, 0.0, 0.0)
        foot = tuple(hip[i] + d[i] * leg_len for i in range(3))
        seg(hip, foot, max(3.0, min(3.6, wproj(LEG_W - 0.4, LEG_W - 0.6))), cols, ext0=0.6)

    def up(x, y, z):
        return (x, y * math.cos(lean) - z * math.sin(lean), y * math.sin(lean) + z * math.cos(lean))

    seg(up(0, 0, 0), up(0, TORSO_H, 0), wproj(TORSO_W, TORSO_D), SHIRT)
    if P['hand'] is not None:
        for side, dxh, cols in ((-1, P['hand'][0], SKIN), (1, P['hand'][1], SKIN_B)):
            sx0 = OX + proj(*up(side * SHO_X, TORSO_H - 0.6, 0))[0] + P['dx']
            sy0 = OY - (hipY + up(side * SHO_X, TORSO_H - 0.6, 0)[1])
            seg2d(sx0, sy0, sx0 + dxh, sy0 + ARM_L * 0.95, 3.0, cols, side * -5.5, ext0=0.6)
    for side, key, cols in (() if P['hand'] is not None else ((-1, 'near_arm', SKIN), (1, 'far_arm', SKIN_B))):
        sh = up(side * SHO_X, TORSO_H - 0.6, 0)
        d = limb_dir(*P[key], side)
        ha = tuple(sh[i] + d[i] * ARM_L for i in range(3))
        seg(sh, ha, max(3.0, min(3.6, wproj(ARM_W, ARM_W - 0.4))), cols, ext0=0.6)

    # head: the same 6x5 block every frame, pixel-aligned above the torso
    tx, ty = proj(*up(0, TORSO_H, 0))[:2]
    cx, cy = scr(tx, ty + hipY)
    x0 = int(round(cx - HEAD_W / 2))
    y0 = int(round(cy - HEAD_H - P['hy']))
    hm = np.zeros((FH, FW), bool)
    hm[max(y0, 0):max(y0 + HEAD_H, 0), max(x0, 0):max(x0 + HEAD_W, 0)] = True
    hm = shave(hm)
    parts.append((99.0, hm, SKIN))     # drawn last: the face is never covered by an arm

    parts.sort(key=lambda p: p[0])
    canvas = np.zeros((FH, FW, 4), np.uint8)
    owner = np.full((FH, FW), -1, np.int32)
    for i, (dep, m, cols) in enumerate(parts):
        paint(canvas, owner, m, cols, i)
    head_i = [i for i, p in enumerate(parts) if p[1] is hm][0]
    cleanup(canvas)
    occ = canvas[..., 3] > 0
    canvas[dilate(occ) & ~occ] = OUT + (255,)

    # face, fixed on the head block: side profile (one eye + smile corner), 3/4, front, or hidden when turned away
    face = P['face']
    t360 = th % 360

    def dot(px, py):
        if 0 <= px < FW and 0 <= py < FH:
            canvas[py, px] = OUT + (255,)

    big = face in ('wow', 'oof')
    if t360 < 22 or t360 > 338:
        pts = [(1, 1), (4, 1), (1, 3), (4, 3), (2, 4), (3, 4)] if not big else [(1, 1), (4, 1), (1, 2), (4, 2), (2, 4), (3, 4)]
        mirror = False
    elif 22 <= t360 < 70 or 290 < t360 <= 338:
        pts = [(2, 1), (4, 1), (2, 3), (4, 3), (3, 4)] if not big else [(2, 1), (4, 1), (2, 2), (4, 2), (3, 4)]
        mirror = t360 > 180
    elif 70 <= t360 <= 112 or 248 <= t360 <= 290:
        pts = [(4, 1), (4, 2), (3, 4), (4, 4), (5, 3)] if not big else [(4, 1), (4, 2), (4, 3), (4, 4)]
        mirror = t360 > 180
    else:
        pts = []
    for px, py in pts:
        dot(x0 + (HEAD_W - 1 - px if mirror else px), y0 + py)
    return Image.fromarray(canvas, 'RGBA')


# ---------------------------------------------------------------------------------------------------------------------
# poses. Limb spec = (swing forward, raise sideways) in degrees; near_* is the limb on the camera side.

def walk(i, amp, lean, hop=0.0):
    """Pixel-artist 3/4 walk: the near foot goes -a, -a/2, +a/4, +a, +a/2, -a/4 px from the hip and the far foot the opposite;
    the foot that is swinging forward rises 1-2 px; the body bobs up 1 px on the two passing frames; hands swing opposite."""
    k = amp / 4.0
    near = [-4, -2, 1, 4, 2, -1][i] * k
    rise_n = [0, 1.2, 2.0, 0, 0, 0][i] * (k if amp > 4 else 1.0) ** 0.5
    rise_f = [0, 0, 0, 0, 1.2, 2.0][i] * (k if amp > 4 else 1.0) ** 0.5
    bob = (1.0 if i in (2, 5) else 0.0) + (hop if hop else 0.0) * (1.0 if i in (1, 4) else 0.0)
    return pose(foot=(near, rise_n, -near, rise_f), hand=(-near * 0.75, near * 0.75), bob=bob, lean=lean)


def lie_down(im):
    """Classic R6 fall-over: the whole standing noob tips over backwards (head to the left), flat on the ground."""
    c = im.crop(im.getbbox()).rotate(90, resample=Image.NEAREST, expand=True)
    out = Image.new('RGBA', (FW, FH), (0, 0, 0, 0))
    out.alpha_composite(c, ((FW - c.width) // 2, FH - c.height))
    return out


def build():
    F, names = [], {}

    def add(name, *poses):
        names.setdefault(name, [])
        for p in poses:
            names[name].append(len(F))
            F.append(render(p))

    def same(name, src, first=False):
        names[name] = names[src][:1] if first else list(names[src])

    add('Idle', pose(near_arm=(4, 6), far_arm=(-4, 6), near_leg=(2, 3), far_leg=(-2, 3), lean=2))
    add('Walk', *[walk(i, 4, 3) for i in range(6)])
    same('Run', 'Walk')
    add('RunMax', *[walk(i, 6, 9, hop=1.0) for i in range(6)])
    add('Jump', pose(near_arm=(168, 6), far_arm=(-30, 6), near_leg=(62, 2), far_leg=(-32, 2), lift=2.0, sy=1.03, sx=0.98))
    add('JumpDown', pose(near_arm=(172, 16), far_arm=(172, 16), near_leg=(2, 2), far_leg=(-2, 2), lift=2.0, sy=1.04, sx=0.97))
    add('Skid', pose(lean=-14, near_leg=(60, 2), far_leg=(-14, 2), near_arm=(-50, 8), far_arm=(-38, 8), face='wow'))
    add('Crouch', pose(legscale=0.42, hip=2.6, near_arm=(38, 4), far_arm=(30, 4), near_leg=(70, 2), far_leg=(62, 2), sy=0.97, sx=1.04))
    add('LookUp', pose(near_arm=(0, 5), far_arm=(0, 5), face='wow'))
    add('Kick', pose(lean=-6, near_leg=(2, 2), far_leg=(84, 2), near_arm=(-40, 8), far_arm=(40, 8)))
    cl = lambda a: pose(yaw=180, near_arm=(0, 168) if a else (0, 28), far_arm=(0, 28) if a else (0, 168),
                        near_leg=(52, 4) if a else (0, 4), far_leg=(0, 4) if a else (52, 4))
    add('Climb', cl(1), cl(0))
    same('ClimbIdle', 'Climb', first=True); same('ClimbBack', 'Climb')

    def swim(k):
        ph = k * math.pi / 2
        sn, cs = math.sin(ph), math.cos(ph)
        return pose(lean=62, hip=9.5, yaw=SIDE, near_arm=(95 + 80 * sn, 4), far_arm=(95 - 80 * sn, 4),
                    near_leg=(-62 + 22 * cs, 2), far_leg=(-62 - 22 * cs, 2))
    add('Swim', *[swim(k) for k in range(4)])
    same('SwimIdle', 'Swim')
    cu = dict(near_arm=(178, 12), far_arm=(178, 12))
    add('CarryIdle', pose(**cu))
    add('CarryRun', pose(**cu, near_leg=(28, 2), far_leg=(-28, 2), lean=3), pose(**cu, near_leg=(-28, 2), far_leg=(28, 2), lean=3))
    add('CarryJump', pose(**cu, near_leg=(26, 2), far_leg=(-20, 2), lift=2.0))
    add('CarryCrouch', pose(**cu, legscale=0.42, hip=2.6, near_leg=(70, 2), far_leg=(62, 2)))
    same('CarryLookUp', 'CarryIdle'); same('CarrySwim', 'Swim')
    add('SpinJump', *[pose(yaw=SIDE + k * 90, near_arm=(0, 84), far_arm=(0, 84), near_leg=(14, 8), far_leg=(-14, 8), lift=2.0)
                      for k in range(4)])
    same('AirSpin', 'SpinJump')
    add('GroundPound', pose(lean=16, legscale=0.55, hip=3.6, near_arm=(60, 4), far_arm=(52, 4), near_leg=(66, 2), far_leg=(58, 2), sy=0.96, sx=1.05))
    for n in ('Head', 'Ride', 'RideCommand', 'ToGiant'):
        same(n, 'Idle')
    same('WallSlide', 'Skid')
    add('Front', pose(yaw=0, near_arm=(0, 5), far_arm=(0, 5), near_leg=(0, 2), far_leg=(0, 2)))
    add('Back', pose(yaw=180, near_arm=(0, 5), far_arm=(0, 5), near_leg=(0, 2), far_leg=(0, 2)))
    add('Turn', *[pose(yaw=a, near_arm=(0, 5), far_arm=(0, 5), near_leg=(0, 2), far_leg=(0, 2))
                  for a in (0, 22, 45, 68, 90, 112, 135, 158, 180)])
    add('Wave', pose(yaw=18, far_arm=(0, 150)), pose(yaw=18, far_arm=(0, 126)))
    add('TPose', pose(yaw=0, near_arm=(0, 90), far_arm=(0, 90), near_leg=(0, 3), far_leg=(0, 3)))
    add('Dance',
        pose(near_arm=(150, 30), far_arm=(0, 30), near_leg=(24, 6), far_leg=(-8, 4), lean=4, dx=-0.5),
        pose(near_arm=(110, 70), far_arm=(30, 60), near_leg=(0, 6), far_leg=(36, 6), lean=-4, dx=0.5),
        pose(yaw=20, near_arm=(172, 24), far_arm=(172, 24), near_leg=(14, 10), far_leg=(-10, 10), lift=1.0),
        pose(yaw=0, near_arm=(0, 80), far_arm=(0, 80), near_leg=(0, 14), far_leg=(0, 14)))
    oof = render(pose(face='oof', near_arm=(-20, 8), far_arm=(-30, 8), near_leg=(8, 2), far_leg=(-6, 2)))
    names['Oof'] = [len(F)]
    F.append(lie_down(oof))
    add('Shock', pose(yaw=20, near_arm=(168, 26), far_arm=(168, 26), near_leg=(0, 6), far_leg=(0, 6), face='wow', sy=1.06, sx=0.96))
    return F, names


def save(frames, names, out_dir=HERE, stem='NoobPixel'):
    rows = -(-len(frames) // COLS)
    sheet = Image.new('RGBA', (COLS * STRIDE_X, rows * STRIDE_Y), (0, 0, 0, 0))
    fr = []
    for i, f in enumerate(frames):
        x, y = (i % COLS) * STRIDE_X, (i // COLS) * STRIDE_Y
        sheet.alpha_composite(f, (x, y))
        fr.append({'Offset': f'{FW // 2} {FH}', 'Rect': f'{x} {y} {x + FW} {y + FH}'})
    na = [{'Frames': ','.join(map(str, v)), 'Name': k} for k, v in sorted(names.items())]
    meta = {'Frames': fr, 'NamedAnimations': na, 'SubPositions': '', 'Version': "Neoarc's Sprite v2.0"}
    sheet.save(os.path.join(out_dir, stem + '.png'))
    with open(os.path.join(out_dir, stem + '.sprite'), 'w', newline='\n') as f:
        json.dump(meta, f, indent='\t')
    return sheet


if __name__ == '__main__':
    frames, names = build()
    sh = save(frames, names)
    print(f'NoobPixel: {len(frames)} frames, sheet {sh.size}')
    if '--install' in sys.argv:
        for ext in ('png', 'sprite'):
            shutil.copy(os.path.join(HERE, f'NoobPixel.{ext}'), os.path.join(COSTUME_DIR, f'Costume1003.{ext}'))
        print('installed over Costume1003')
