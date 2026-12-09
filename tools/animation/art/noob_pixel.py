"""Brand-new Noob costume sheet (Costume1003 layout), drawn from scratch as pixel art. Task #102.

Not the old box-render. This is a small articulated puppet: every limb has two segments (thigh/shin, upper arm/forearm) so
knees and elbows really bend, the torso leans and twists against the hips, the head tilts, and the whole body squashes and
stretches. Parts are projected from a tiny 3D skeleton (so the same code makes side, 3/4, front, back and turning frames),
filled with a supersampled mask, shaded with a light top/left edge and a dark bottom/right edge, and outlined where parts
overlap and around the silhouette. Look: yellow head and arms, blue torso, green legs, dark outline, simple face, no badge.

    python -I tools/animation/art/noob_pixel.py            -> art/NoobPixel.png + .sprite (+ E:/mvr_tmp/noob_new proof if present)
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
OX, OY = 12, 21          # feet anchor (screen x centre, y of the ground line; the outline fills row 21)
SS = 8                   # supersample for the part masks
COLS, STRIDE_X, STRIDE_Y = 10, 26, 23

OUT = (24, 22, 30)
SKIN = ((246, 206, 48), (255, 236, 130), (206, 150, 22))     # base, light, dark
SHIRT = ((34, 104, 206), (96, 156, 240), (20, 62, 142))
PANTS = ((70, 160, 58), (132, 204, 100), (38, 100, 34))
FACE = (24, 22, 30)

# body size in pixels (front view), a Roblox noob with a slightly big head
LEG_T, LEG_S, LEG_W = 3.9, 3.7, 2.6
TORSO_H, TORSO_W, TORSO_D = 5.3, 6.2, 4.0
ARM_U, ARM_L, ARM_W = 3.0, 3.0, 2.2
HEAD_W, HEAD_H = 6.0, 5.0
HIP_X, SHO_X = 1.7, 5.0
SIDE = 60.0              # gameplay yaw: 0 = faces the camera, 90 = faces right, 180 = back


def rad(a):
    return math.radians(a)


def limb_dir(s, o, side):
    """Unit vector of a limb hanging from its joint. s = swing forward (+z) in degrees, o = raised sideways, side = -1/+1."""
    s, o = rad(s), rad(o)
    return (side * math.sin(o), -math.cos(o) * math.cos(s), math.cos(o) * math.sin(s))


def pose(**k):
    d = dict(yaw=SIDE, lean=0.0, twist=0.0, legtw=0.0, tilt=0.0, hx=0.0, hy=0.0, face='smile', fdy=0.0, hyaw=-26.0, dx=0.0, lift=None,
             sx=1.0, sy=1.0, near_leg=(0, 0, 0, 0), far_leg=(0, 0, 0, 0), near_arm=(0, 0, 0, 0), far_arm=(0, 0, 0, 0),
             flat=False, hip=None)
    d.update(k)
    return d


def mask_poly(pts):
    """Supersampled polygon -> boolean mask at cell size (pixel on when more than half covered)."""
    im = Image.new('L', (FW * SS, FH * SS), 0)
    ImageDraw.Draw(im).polygon([(x * SS, y * SS) for x, y in pts], fill=255)
    a = np.asarray(im, dtype=np.float32).reshape(FH, SS, FW, SS).mean(axis=(1, 3)) / 255.0
    return a >= 0.5


def dilate(m, cross=True):
    p = np.pad(m, 1)
    r = m | p[:-2, 1:-1] | p[2:, 1:-1] | p[1:-1, :-2] | p[1:-1, 2:]
    if not cross:
        r = r | p[:-2, :-2][:, :] [:FH, :FW] if False else r
    return r


def shave(m):
    """Cut the single corner pixels off a block (Roblox parts have soft corners)."""
    p = np.pad(m, 1)
    up, dn, lf, rt = p[:-2, 1:-1], p[2:, 1:-1], p[1:-1, :-2], p[1:-1, 2:]
    corner = m & ((up.astype(int) + dn + lf + rt) == 2) & ~(up & dn) & ~(lf & rt)
    return m & ~corner


def paint(canvas, owner, m, cols, order, shade=True):
    """Paint mask m with cols = (base, light, dark). Draw an outline ring on whatever it overlaps."""
    occupied = canvas[..., 3] > 0
    ring = dilate(m) & ~m & occupied
    canvas[ring] = OUT + (255,)
    p = np.pad(m, 1)
    up, dn, lf, rt = p[:-2, 1:-1], p[2:, 1:-1], p[1:-1, :-2], p[1:-1, 2:]
    col = np.zeros(canvas.shape, np.uint8)
    col[...] = cols[0] + (255,)
    if shade:
        wide = m.sum() > 14
        light = m & (~up) & wide
        light |= m & (~lf) & wide
        dark = m & ((~dn) | (~rt)) & wide
        col[light & ~dark] = cols[1] + (255,)
        col[dark] = cols[2] + (255,)
    canvas[m] = col[m]
    owner[m] = order


def render(P):
    th = P['yaw']
    thu, thl = th + P['twist'], th + P['legtw']
    sx_s, sy_s = P['sx'], P['sy']

    def proj(x, y, z, t):
        c, s = math.cos(rad(t)), math.sin(rad(t))
        return x * c + z * s, y, z * c - x * s            # screen x, height, depth (bigger = nearer us)

    def scr(sx, y):
        return OX + (sx + P['dx']) * sx_s, OY - y * sy_s

    # ---- legs: pick the hip height so the lowest foot stands on the ground (unless airborne) ----
    def leg_pts(side, spec):
        s, o, bs, bo = spec
        d1 = limb_dir(s, o, side)
        d2 = limb_dir(s + bs, o + bo, side)
        hip = (side * HIP_X, 0.0, 0.0)
        knee = tuple(hip[i] + d1[i] * LEG_T for i in range(3))
        foot = tuple(knee[i] + d2[i] * LEG_S for i in range(3))
        return hip, knee, foot

    # legs are listed near (x-) first; near = the one whose x is -1
    lN, lF = leg_pts(-1, P['near_leg']), leg_pts(1, P['far_leg'])
    low = min(lN[2][1], lF[2][1], lN[1][1], lF[1][1])       # lowest point below the hip (negative)
    hipY = -low if P['hip'] is None else P['hip']
    if P['lift'] is not None:
        hipY = (-min(lN[2][1], lF[2][1])) + P['lift']
    parts = []   # (depth, mask, colours)

    def seg(p0, p1, w, t, cols, ext0=0.0, ext1=0.0, hy=0.0, rnd=False):
        """A limb segment: quad between two 3D points with on-screen width w."""
        a, b = proj(*p0, t), proj(*p1, t)
        ax, ay = scr(a[0], a[1] + hy)
        bx, by = scr(b[0], b[1] + hy)
        dxv, dyv = bx - ax, by - ay
        ln = math.hypot(dxv, dyv) or 1.0
        ux, uy = dxv / ln, dyv / ln
        ax, ay = ax - ux * ext0, ay - uy * ext0
        bx, by = bx + ux * ext1, by + uy * ext1
        nx, ny = -uy * w / 2, ux * w / 2
        m = mask_poly([(ax + nx, ay + ny), (bx + nx, by + ny), (bx - nx, by - ny), (ax - nx, ay - ny)])
        if rnd:
            m = shave(m)
        parts.append(((a[2] + b[2]) / 2, m, cols))

    def wproj(wx, wz, t):
        return abs(wx * math.cos(rad(t))) + abs(wz * math.sin(rad(t)))

    # legs
    for (hip, knee, foot), side in ((lN, -1), (lF, 1)):
        w = max(2.0, wproj(LEG_W, LEG_W * 0.9, thl))
        h0 = proj(hip[0], hip[1], hip[2], thl)
        # the leg hangs from the hip joint; hip x offset rotates with the legs' yaw
        seg(hip, knee, w, thl, PANTS, ext0=0.8, ext1=0.3, hy=hipY)
        seg(knee, foot, w, thl, PANTS, ext0=0.4, ext1=0.0, hy=hipY)

    # ---- upper body: torso with lean, arms, head ----
    lean = rad(P['lean'])

    def up(x, y, z):
        """Upper-body local point -> model point (leaned about the hip)."""
        return (x, y * math.cos(lean) - z * math.sin(lean), y * math.sin(lean) + z * math.cos(lean))

    base = up(0, 0, 0)
    top = up(0, TORSO_H, 0)
    tw = wproj(TORSO_W, TORSO_D, thu)
    # torso as one box segment from base to top (extended a touch so it overlaps the legs)
    seg(base, top, tw, thu, SHIRT, ext0=0.0, ext1=0.0, hy=hipY)

    sho_y = TORSO_H - 1.5
    for side, key, dep in ((-1, 'near_arm', 0), (1, 'far_arm', 0)):
        s, o, bs, bo = P[key]
        sh = up(side * SHO_X, sho_y, 0)
        d1 = limb_dir(s, o, side)
        d2 = limb_dir(s + bs, o + bo, side)
        el = tuple(sh[i] + d1[i] * ARM_U for i in range(3))
        ha = tuple(el[i] + d2[i] * ARM_L for i in range(3))
        w = max(2.0, wproj(ARM_W, ARM_W * 0.9, thu))
        seg(sh, el, w, thu, SKIN, ext0=1.2, ext1=0.8, hy=hipY)
        seg(el, ha, w, thu, SKIN, ext0=0.6, ext1=0.6, hy=hipY)

    # head: rounded block sitting on the torso, tilted by shifting its centre
    hc = up(0, TORSO_H + HEAD_H / 2 - 0.4, 0)
    hcx, hcy = proj(*hc, thu)[:2]
    hxs, hys = scr(hcx + P['hx'], hcy + hipY + P['hy'])
    tilt = P['tilt']
    t = rad(tilt)
    hw, hh = HEAD_W / 2, HEAD_H / 2
    corners = [(-hw, -hh), (hw, -hh), (hw, hh), (-hw, hh)]
    pts = [(hxs + x * math.cos(t) - y * math.sin(t), hys + x * math.sin(t) + y * math.cos(t)) for x, y in corners]
    hm = shave(mask_poly(pts))
    parts.append((proj(*hc, thu)[2] + 0.05, hm, SKIN))

    parts.sort(key=lambda p: p[0])
    canvas = np.zeros((FH, FW, 4), np.uint8)
    owner = np.full((FH, FW), -1, np.int32)
    for i, (dep, m, cols) in enumerate(parts):
        paint(canvas, owner, m, cols, i)
    # face on the head
    head_i = len(parts) - 1 - [p[1] is hm for p in reversed(parts)].index(True)
    head_i = [i for i, p in enumerate(parts) if p[1] is hm][0]
    face = P['face']
    r = HEAD_W / 2
    eye_h = 0.7 + P['fdy']
    mouth_h = -1.2 + P['fdy']

    def feat(phi, hgt, col=FACE, vis=0.22):
        a = rad(phi) + rad(thu + P['hyaw'])
        depth = math.cos(a)
        if depth <= vis:
            return
        x = hxs + (r * 0.92) * math.sin(a) * sx_s
        y = hys - hgt * sy_s
        px, py = int(math.floor(x)), int(math.floor(y))
        if 0 <= px < FW and 0 <= py < FH and owner[py, px] == head_i:
            canvas[py, px] = col + (255,)

    if face == 'oof':
        for sgn in (-1, 1):
            for dy in (0.9, 0.0):
                feat(sgn * 28, eye_h + dy - 0.3)
        feat(0, mouth_h)
    else:
        for sgn in (-1, 1):
            feat(sgn * 26, eye_h)
            if face in ('wow', 'smile'):
                feat(sgn * 28, eye_h + 0.9 if face == 'smile' else eye_h + 1.0)
        if face == 'smile':
            feat(-16, mouth_h + 0.4)
            feat(0, mouth_h)
            feat(16, mouth_h + 0.4)
        elif face == 'wow':
            feat(0, mouth_h)
            feat(0, mouth_h - 1.0)
    # silhouette outline
    occ = canvas[..., 3] > 0
    ring = dilate(occ) & ~occ
    canvas[ring] = OUT + (255,)
    return Image.fromarray(canvas, 'RGBA')


# ---------------------------------------------------------------------------------------------------------------------
# poses. Limb spec = (swing forward, sideways raise, extra swing for the lower segment, extra sideways for the lower one).
# near_* is the limb on the camera side (x-); far_* is behind the body.

def walk_pose(ph, big=1.0, run=False):
    s = math.sin(ph)
    c = math.cos(ph)
    A = (46 if not run else 56) * big
    K = (24 if not run else 70) * big
    knee_n = K * max(0.0, c)                          # the leg swinging forward folds its knee
    knee_f = K * max(0.0, -c)
    arm = (36 if not run else 52) * big
    bend = 12 if not run else 78
    return pose(near_leg=(A * s, 0, -knee_n, 0), far_leg=(-A * s, 0, -knee_f, 0),
                near_arm=(-arm * s, 0, bend * (0.4 + 0.6 * max(0.0, -s)) if run else 10 * max(0.0, -s), 0),
                far_arm=(arm * s, 0, bend * (0.4 + 0.6 * max(0.0, s)) if run else 10 * max(0.0, s), 0),
                twist=-9 * s * big, legtw=4 * s * big, lean=(4 if not run else 14 * big) + 0 * c,
                hy=0.0, tilt=-2 * s, lift=None)


def build():
    F = []
    names = {}

    def add(name, *poses):
        names.setdefault(name, [])
        for p in poses:
            names[name].append(len(F))
            F.append(render(p))

    def same(name, src, first=False):
        names[name] = names[src][:1] if first else list(names[src])

    add('Idle', pose(lean=2, near_arm=(4, 6, 8, 0), far_arm=(-4, 6, 0, 0), near_leg=(2, 3, 0, 0), far_leg=(-2, 3, 0, 0), tilt=1))
    add('Walk', *[walk_pose(i * math.pi / 3 + math.pi / 2) for i in range(6)])
    same('Run', 'Walk')
    add('RunMax', *[walk_pose(i * math.pi / 3 + math.pi / 2, 1.2, True) for i in range(6)])
    # the 6-frame RunMax is a flight cycle: lift both feet at the passing phases
    # jump (frame 13): the classic noob jump, arms straight up, one knee tucked
    add('Jump', pose(near_arm=(172, 12, -8, 0), far_arm=(168, 14, -8, 0), near_leg=(35, 0, -60, 0), far_leg=(-20, 0, -30, 0),
                     lift=2.5, lean=-4, sy=1.05, sx=0.96, tilt=-6, fdy=0.4))
    add('JumpDown', pose(near_arm=(125, 40, -10, 20), far_arm=(110, 38, -10, 20), near_leg=(12, 6, -16, 0), far_leg=(-6, 6, -10, 0),
                         lift=2.0, lean=3, sy=1.04, sx=0.97, face='wow'))
    add('Skid', pose(lean=-22, twist=6, near_arm=(-52, 18, -12, 0), far_arm=(-34, 14, -12, 0),
                     near_leg=(48, 0, -4, 0), far_leg=(28, 0, -8, 0), face='wow', tilt=-8, dx=-0.5))
    add('Crouch', pose(lean=22, near_arm=(36, 4, 40, 0), far_arm=(30, 4, 40, 0), near_leg=(78, 3, -118, 0), far_leg=(68, 3, -112, 0),
                       tilt=-16, sy=0.97, sx=1.04, hy=-0.3))
    add('LookUp', pose(lean=-3, tilt=-26, fdy=1.2, hy=0.5, near_arm=(4, 8, 0, 0), far_arm=(-4, 8, 0, 0), face='smile'))
    add('Kick', pose(lean=-8, twist=-10, near_arm=(-48, 10, 40, 0), far_arm=(54, 12, 50, 0),
                     near_leg=(4, 0, 0, 0), far_leg=(92, 0, -6, 0), tilt=-4))
    # climb: seen from behind (back view, slightly turned), hands alternate, knees alternate
    cl = lambda a: pose(yaw=180 - 22, lean=6,
                        near_arm=(175, 8, 0, 0) if a else (118, 10, 30, 0), far_arm=(118, 10, 30, 0) if a else (175, 8, 0, 0),
                        near_leg=(10, 0, -4, 0) if a else (60, 0, -70, 0), far_leg=(60, 0, -70, 0) if a else (10, 0, -4, 0), tilt=0)
    add('Climb', cl(1), cl(0))
    same('ClimbIdle', 'Climb', first=True); same('ClimbBack', 'Climb')
    # swim: a breaststroke. The body floats (no ground), arms sweep out and back, legs flutter
    def swim(k):
        ph = k * math.pi / 2
        sn, cs = math.sin(ph), math.cos(ph)
        # crawl stroke: one arm reaches forward while the other pulls back; legs flutter
        return pose(lean=32 + 3 * cs, hip=9.0 + 0.6 * cs, yaw=SIDE + 4,
                    near_arm=(95 + 75 * sn, 8, -10 + 24 * max(0.0, cs), 0),
                    far_arm=(95 - 75 * sn, 8, -10 + 24 * max(0.0, -cs), 0),
                    near_leg=(-30 + 34 * cs, 0, -34 - 22 * max(0.0, sn), 0),
                    far_leg=(-30 - 34 * cs, 0, -34 - 22 * max(0.0, -sn), 0),
                    tilt=-24, face='smile', hy=0.3)
    add('Swim', *[swim(k) for k in range(4)])
    same('SwimIdle', 'Swim')
    # carry: both hands straight up holding the thing over his head
    cu = dict(near_arm=(166, 34, 6, -22), far_arm=(160, 36, 6, -22))
    add('CarryIdle', pose(**cu, near_leg=(2, 3, 0, 0), far_leg=(-2, 3, 0, 0), lean=-1))
    add('CarryRun', *[pose(**cu, near_leg=(36 * math.sin(p), 0, -50 * max(0.0, math.cos(p)), 0),
                           far_leg=(-36 * math.sin(p), 0, -50 * max(0.0, -math.cos(p)), 0), lean=6, twist=-5 * math.sin(p))
                      for p in (0.6, 0.6 + math.pi)])
    add('CarryJump', pose(**cu, near_leg=(30, 0, -56, 0), far_leg=(-18, 0, -26, 0), lift=2.2, sy=1.04, sx=0.97))
    add('CarryCrouch', pose(**cu, near_leg=(74, 3, -112, 0), far_leg=(64, 3, -106, 0), lean=14, sy=0.97, sx=1.04, hy=-0.2))
    same('CarryLookUp', 'CarryIdle'); same('CarrySwim', 'Swim')
    # spin jump: a full turn, arms flung out, knees tucked a little
    add('SpinJump', *[pose(yaw=SIDE + k * 90, near_arm=(0, 84, 0, 0), far_arm=(0, 84, 0, 0), near_leg=(14, 4, -34, 0),
                           far_leg=(-14, 4, -34, 0), lift=2.0, face='smile', tilt=0) for k in range(4)])
    same('AirSpin', 'SpinJump')
    # ground pound: tucked into a ball, head down
    add('GroundPound', pose(lean=34, tilt=18, near_arm=(70, 8, 64, 0), far_arm=(62, 8, 64, 0),
                            near_leg=(88, 2, -122, 0), far_leg=(78, 2, -116, 0), lift=1.5, sy=0.95, sx=1.06))
    for n in ('Head', 'Ride', 'RideCommand', 'ToGiant'):
        same(n, 'Idle')
    same('WallSlide', 'Skid')
    # extras for the cartoons
    front = dict(yaw=0)
    add('Front', pose(**front, near_arm=(0, 8, 0, 0), far_arm=(0, 8, 0, 0), near_leg=(0, 2, 0, 0), far_leg=(0, 2, 0, 0)))
    add('Back', pose(yaw=180, near_arm=(0, 8, 0, 0), far_arm=(0, 8, 0, 0), near_leg=(0, 2, 0, 0), far_leg=(0, 2, 0, 0)))
    add('Turn', *[pose(yaw=a, near_arm=(-8 * math.sin(rad(a)), 8, 6, 0), far_arm=(8 * math.sin(rad(a)), 8, 6, 0),
                       near_leg=(0, 2, 0, 0), far_leg=(0, 2, 0, 0), twist=-6 * math.sin(rad(a)))
                  for a in (0, 22, 45, 68, 90, 112, 135, 158, 180)])
    add('Wave', pose(yaw=18, near_arm=(0, 8, 0, 0), far_arm=(0, 150, 0, 24), tilt=4),
       pose(yaw=18, near_arm=(0, 8, 0, 0), far_arm=(0, 150, 0, -24), tilt=-4))
    add('TPose', pose(yaw=0, near_arm=(0, 90, 0, 0), far_arm=(0, 90, 0, 0), near_leg=(0, 3, 0, 0), far_leg=(0, 3, 0, 0)))
    add('Dance',
        pose(yaw=-12 + 20, near_arm=(150, 30, 0, 0), far_arm=(10, 34, 40, 0), near_leg=(18, 6, -30, 0), far_leg=(-6, 4, -10, 0), lean=5, twist=14, dx=-0.6, tilt=6),
        pose(yaw=20, near_arm=(110, 70, 0, 0), far_arm=(30, 60, 30, 0), near_leg=(4, 4, -4, 0), far_leg=(34, 6, -50, 0), lean=-4, twist=-14, dx=0.6, tilt=-6, sy=1.03),
        pose(yaw=10, near_arm=(172, 24, 0, 0), far_arm=(170, 24, 0, 0), near_leg=(14, 8, -26, 0), far_leg=(-8, 8, -24, 0), lean=0, twist=0, sy=1.06, sx=0.97),
        pose(yaw=-10, near_arm=(10, 80, 0, 0), far_arm=(10, 84, 0, 0), near_leg=(0, 10, -40, 0), far_leg=(0, 10, -40, 0), lean=2, hy=0, sy=0.95, sx=1.05))
    oof = render(pose(yaw=90, face='oof', near_arm=(0, 0, 0, 0)))
    add('Oof', pose(yaw=60, face='oof', near_arm=(168, 18, 0, 0), far_arm=(160, 26, 0, 0), near_leg=(-18, 8, 0, 0), far_leg=(30, 12, 0, 0),
                    lean=-12, tilt=-14, lift=1.0))
    add('Shock', pose(yaw=20, near_arm=(168, 26, 8, 0), far_arm=(168, 26, 8, 0), near_leg=(0, 6, 0, 0), far_leg=(0, 6, 0, 0),
                      face='wow', sy=1.08, sx=0.95, tilt=-4))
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
