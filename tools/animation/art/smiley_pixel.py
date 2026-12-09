"""Smiley costume sheet (Anthony's character Verity, renamed): a round yellow ball with a simple black-line smiley face.
Drawn from scratch as pixel art over the costume template (same layout as Costume1003: 55 frames, 25x22 cell, offset 12 22).

Every frame is its own pose, rendered from a tiny 3D model: a shaded sphere plus a face drawn ON the sphere (two eye strokes
and a smile line, projected, so the face turns with yaw / pitch / roll and hides when it faces away). The ball squashes and
stretches (sx, sy), rocks (roll) while it walks, and sprouts small round hands only where a pose needs them (carry, climb,
swim, wave, T-pose, dance). The bottom of the ball always sits on the last row of the cell (row 21 = outline): zero-row gap.
Look: yellow (255,220,40) ball, soft light/shade bands, dark outline, black-line face.

    python -I tools/animation/art/smiley_pixel.py                  -> art/SmileyPixel.png + .sprite
    python -I tools/animation/art/smiley_pixel.py --install ID     -> also copies it over data/ours/.../Costume<ID>.png/.sprite

Nothing here uses Nintendo pixels. The costume has ONE sheet (Mario's Small/Big forms share the cell scale here, ball ~19 px).
"""
import json, math, os, shutil, sys
import numpy as np
from PIL import Image, ImageDraw

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE, '..', '..', '..'))
COSTUME_DIR = os.path.join(ROOT, 'data', 'ours', 'Resources', 'Sprite', 'Costumes')

FW, FH = 25, 22
CX = 12.5                # ball centre column (pixel 12 is the centre of the cell)
GROUND = 21.0            # bottom edge of the body; the outline fills row 21
R = 7.5                  # ball radius (Small Mario is ~16 px tall: ball 15 + outline 2)
SS = 8
COLS, STRIDE_X, STRIDE_Y = 10, 26, 23

OUT = (44, 32, 6)
INK = (22, 18, 16)
BASE, LIGHT, SHADE, DEEP = (255, 220, 40), (255, 244, 150), (230, 186, 20), (190, 144, 8)
HAND_FAR = (226, 186, 24)


def mask_of(draw_fn):
    im = Image.new('L', (FW * SS, FH * SS), 0)
    draw_fn(ImageDraw.Draw(im))
    a = np.asarray(im, dtype=np.float32).reshape(FH, SS, FW, SS).mean(axis=(1, 3)) / 255.0
    return a >= 0.5


def nb(m):
    p = np.pad(m, 1)
    return p[:-2, 1:-1], p[2:, 1:-1], p[1:-1, :-2], p[1:-1, 2:]


def dilate(m):
    u, d, l, r = nb(m)
    return m | u | d | l | r


def ellipse_mask(cx, cy, rx, ry):
    return mask_of(lambda d: d.ellipse([(cx - rx) * SS, (cy - ry) * SS, (cx + rx) * SS, (cy + ry) * SS], fill=255))


def shade_ball(canvas, m, cx, cy, rx, ry):
    """Light from the upper left: light band, base, shade band, deep rim."""
    ys, xs = np.nonzero(m)
    for y, x in zip(ys, xs):
        dx, dy = (x + 0.5 - cx) / rx, (y + 0.5 - cy) / ry
        lit = -dx * 0.5 - dy * 0.8
        c = LIGHT if lit > 0.62 else BASE if lit > -0.3 else SHADE if lit > -0.74 else DEEP
        canvas[y, x] = c + (255,)


def pose(**k):
    d = dict(sx=1.0, sy=1.0, yaw=38.0, pitch=0.0, roll=0.0, face='smile', hands=())
    d.update(k)
    return d


def render(P):
    rx, ry = R * P['sx'], R * P['sy']
    cx, cy = CX, GROUND - ry
    canvas = np.zeros((FH, FW, 4), np.uint8)
    body = ellipse_mask(cx, cy, rx, ry)
    # hands: (dx, dy, near) relative to the centre; far hands sit behind the body in a darker yellow
    hmasks = [(near, ellipse_mask(cx + hx * R / 8.5, cy + hy * R / 8.5, 1.6, 1.6)) for hx, hy, near in P['hands']]
    occ = body.copy()
    for _, m in hmasks:
        occ |= m
    canvas[dilate(occ) & ~occ] = OUT + (255,)
    for near, m in hmasks:
        if not near:
            canvas[m & ~body] = HAND_FAR + (255,)
    shade_ball(canvas, body, cx, cy, rx, ry)
    for near, m in hmasks:
        if near:
            canvas[dilate(m) & ~m & body] = OUT + (255,)
            canvas[m] = BASE + (255,)
    a, p, r = math.radians(P['yaw']), math.radians(P['pitch']), math.radians(P['roll'])

    def proj(lon, lat):
        x, y, z = math.cos(lat) * math.sin(lon), math.sin(lat), math.cos(lat) * math.cos(lon)
        x, z = x * math.cos(a) + z * math.sin(a), -x * math.sin(a) + z * math.cos(a)
        y, z = y * math.cos(p) + z * math.sin(p), z * math.cos(p) - y * math.sin(p)
        x, y = x * math.cos(r) - y * math.sin(r), x * math.sin(r) + y * math.cos(r)
        return (cx + x * rx) * SS, (cy + y * ry) * SS, z

    def runs(pts):
        cur, out = [], []
        for lon, lat in pts:
            X, Y, z = proj(lon, lat)
            if z > 0.06:
                cur.append((X, Y))
            else:
                if len(cur) > 1:
                    out.append(cur)
                cur = []
        if len(cur) > 1:
            out.append(cur)
        return out

    def poly_of(pts):
        q = [proj(lon, lat) for lon, lat in pts]
        return [(X, Y) for X, Y, z in q if z > 0.06]

    def draw_face(d):
        w = int(SS * 1.15)
        face = P['face']
        if face == 'none':
            return
        for ex in (-0.34, 0.34):
            if face in ('wow', 'shock'):
                e = [(ex + 0.10 * math.cos(t), -0.26 + 0.17 * math.sin(t)) for t in np.linspace(0, 2 * math.pi, 14)]
                pl = poly_of(e)
                if len(pl) > 2:
                    d.polygon(pl, fill=255)
            else:
                for run in runs([(ex, -0.42), (ex, -0.12)]):
                    d.line(run, fill=255, width=w, joint='curve')
        if face in ('smile', 'grit', 'talk'):
            ls = np.linspace(-0.62, 0.62, 16)
            if face == 'grit':
                curve = [(l, 0.40) for l in ls]
            else:
                curve = [(l, 0.20 + 0.26 * (1 - (l / 0.62) ** 2)) for l in ls]
            if face == 'talk':
                lower = [(l, 0.20 + 0.46 * (1 - (l / 0.62) ** 2)) for l in ls[::-1]]
                pl = poly_of(curve + lower)
                if len(pl) > 2:
                    d.polygon(pl, fill=255)
            for run in runs(curve):
                d.line(run, fill=255, width=w, joint='curve')
        else:
            pl = poly_of([(0.20 * math.cos(t), 0.40 + 0.20 * math.sin(t)) for t in np.linspace(0, 2 * math.pi, 16)])
            if len(pl) > 2:
                d.polygon(pl, fill=255)

    canvas[mask_of(draw_face) & body] = INK + (255,)
    return Image.fromarray(canvas, 'RGBA')


def build():
    F, names = [], {}

    def add(name, *poses):
        names.setdefault(name, [])
        for p in poses:
            names[name].append(len(F))
            F.append(render(p))

    def same(name, src, first=False):
        names[name] = names[src][:1] if first else list(names[src])

    def gait(i, squash, rock, yaw, lean):
        ph = 2 * math.pi * i / 3
        return pose(sx=1.0 + squash * 0.8 * math.cos(ph), sy=1.0 - squash * math.cos(ph),
                    roll=lean + rock * math.sin(2 * math.pi * i / 6 + 0.6), yaw=yaw + 6 * math.sin(2 * math.pi * i / 6))

    add('Idle', pose())
    add('Walk', *[gait(i, 0.07, 7, 40, 2) for i in range(6)])
    same('Run', 'Walk')
    add('RunMax', *[gait(i, 0.10, 14, 50, 8) for i in range(6)])
    add('Jump', pose(sx=0.88, sy=1.15, yaw=46, roll=10))
    add('JumpDown', pose(sx=0.93, sy=1.11, yaw=42, roll=-6, pitch=8))
    add('Skid', pose(sx=1.10, sy=0.92, roll=-14, yaw=52, face='grit'))
    add('Crouch', pose(sx=1.18, sy=0.74, yaw=38, pitch=6))
    add('LookUp', pose(pitch=-26, yaw=14))
    add('Kick', pose(sx=1.05, sy=0.96, roll=8, yaw=50))
    cl = lambda up: pose(yaw=0, roll=-6 if up else 6, sy=1.04 if up else 0.97, sx=0.98,
                         hands=((-6.5, -6.0, 1), (6.5, 3.0, 1)) if up else ((-6.5, 3.0, 1), (6.5, -6.0, 1)))
    add('Climb', cl(1), cl(0))
    same('ClimbIdle', 'Climb', first=True); same('ClimbBack', 'Climb')

    def swim(k):
        ph = k * math.pi / 2
        s, c = math.sin(ph), math.cos(ph)
        return pose(roll=18 + 4 * s, sx=1.0 + 0.06 * c, sy=1.0 - 0.06 * c, yaw=48,
                    hands=((6.0 + 2.0 * c, 7.0 + 1.5 * s, 1), (-6.0 - 2.0 * c, 7.0 - 1.5 * s, 0)))
    add('Swim', *[swim(k) for k in range(4)])
    same('SwimIdle', 'Swim')
    ch = lambda dy=0.0: ((-7.2, -5.2 + dy, 0), (7.2, -5.2 + dy, 1))
    add('CarryIdle', pose(hands=ch()))
    add('CarryRun', pose(sx=1.06, sy=0.94, roll=-5, hands=ch(1.0)), pose(sx=0.95, sy=1.06, roll=5, hands=ch(-1.0)))
    add('CarryJump', pose(sx=0.9, sy=1.13, yaw=62, hands=ch(-2.0)))
    add('CarryCrouch', pose(sx=1.26, sy=0.66, hands=((-8.6, -2.0, 0), (8.6, -2.0, 1))))
    same('CarryLookUp', 'CarryIdle'); same('CarrySwim', 'Swim')
    add('SpinJump', *[pose(yaw=45 + k * 90, roll=k * 6, sx=0.94, sy=1.08) for k in range(4)])
    same('AirSpin', 'SpinJump')
    add('GroundPound', pose(sx=0.88, sy=1.14, pitch=26, yaw=40, face='grit'))
    for n in ('Head', 'Ride', 'RideCommand', 'ToGiant'):
        same(n, 'Idle')
    same('WallSlide', 'Skid')
    add('Front', pose(yaw=0))
    add('Back', pose(yaw=180, face='none'))
    add('Turn', *[pose(yaw=a) for a in (0, 22, 45, 68, 90, 112, 135, 158, 180)])
    add('Wave', pose(yaw=20, hands=((8.0, -8.0, 0),)), pose(yaw=20, hands=((9.2, -5.6, 0),)))
    add('TPose', pose(yaw=0, hands=((-9.6, 0.5, 1), (9.6, 0.5, 1))))
    add('Dance',
        pose(sx=0.95, sy=1.06, roll=-10, yaw=40, hands=((-7.0, -9.5, 1), (7.0, 1.0, 0))),
        pose(sx=1.08, sy=0.92, roll=8, yaw=60, face='talk', hands=((-8.0, -2.0, 0), (8.0, -9.0, 1))),
        pose(sx=0.95, sy=1.06, roll=10, yaw=30, hands=((-7.0, -9.5, 1), (7.0, -9.5, 1))),
        pose(sx=1.06, sy=0.94, roll=-8, yaw=0, face='talk', hands=((-9.0, 0.0, 1), (9.0, 0.0, 1))))
    add('Oof', pose(sx=1.14, sy=0.84, roll=-8, yaw=30, face='wow'))
    add('Shock', pose(sx=0.92, sy=1.10, yaw=18, face='shock'))
    return F, names


def save(frames, names, out_dir=HERE, stem='SmileyPixel'):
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
    print(f'SmileyPixel: {len(frames)} frames, sheet {sh.size}')
    if '--install' in sys.argv:
        i = sys.argv.index('--install')
        if i + 1 >= len(sys.argv):
            sys.exit('--install needs a costume id, e.g. --install 1004')
        cid = sys.argv[i + 1]
        for ext in ('png', 'sprite'):
            shutil.copy(os.path.join(HERE, f'SmileyPixel.{ext}'), os.path.join(COSTUME_DIR, f'Costume{cid}.{ext}'))
        print(f'installed over Costume{cid}')
