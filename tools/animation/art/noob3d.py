"""A 3D Roblox-style noob (boxes + a cylinder head, like R6) rendered straight to pixel art.

Every frame is a real 3D pose seen from any angle, so he can turn around (front / 3-4 / side / back) and his limbs swing
in depth. Each part is drawn flat-shaded (front = base colour, sides = shade) with its own dark outline, like the
hand-drawn reference. Colours / face can be swapped for ones sampled from Anthony's art (see PALETTE).

    python -I tools/animation/art/noob3d.py      -> art/NoobBig.png + .sprite, game Costume1003, out/noob_preview.png
"""
import json, math, os, shutil
from PIL import Image, ImageDraw, ImageFilter

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE, '..', '..', '..'))
COSTUME_DIR = os.path.join(ROOT, 'data', 'ours', 'Resources', 'Sprite', 'Costumes')
COSTUME_ID = 1003  # ours: Revival costumes are 1000+ (was 165)

PALETTE = {
    'outline': (24, 22, 30),
    'skin': ((250, 210, 50), (214, 160, 24), (250, 226, 120)),    # front, side, top
    'shirt': ((32, 100, 200), (20, 66, 146), (70, 140, 230)),
    'pants': ((84, 160, 56), (52, 112, 34), (120, 190, 90)),
    'badge': (222, 40, 40), 'badge2': (255, 255, 255), 'face': (24, 22, 30),
}

U = 7                       # 1 Roblox stud = 7 px
FW, FH = 54, 46             # frame cell (T-pose arms fit)
OX, OY = 27, 44             # feet anchor (bottom centre)
LEG = 2 * U                 # legs 1x2x1 studs, torso 2x2x1, arms 1x2x1, head = cylinder


def rot_x(p, a, pivot):
    """Rotate point p about the X axis through pivot by a degrees (+ = swing forward, toward -Z)."""
    y, z = p[1] - pivot[1], p[2] - pivot[2]
    c, s = math.cos(math.radians(a)), math.sin(math.radians(a))
    return (p[0], pivot[1] + y * c + z * s, pivot[2] - y * s + z * c)


def rot_z(p, a, pivot):
    """Rotate about the Z axis (arms out sideways, + = away from the body on the +x side)."""
    x, y = p[0] - pivot[0], p[1] - pivot[1]
    c, s = math.cos(math.radians(a)), math.sin(math.radians(a))
    return (pivot[0] + x * c + y * s, pivot[1] - x * s + y * c, p[2])


def box(cx, top, cz, w, h, d):
    """8 corners of a box hanging down from (cx, top, cz). Y is up."""
    x0, x1, y0, y1, z0, z1 = cx - w / 2, cx + w / 2, top - h, top, cz - d / 2, cz + d / 2
    return [(x, y, z) for x in (x0, x1) for y in (y0, y1) for z in (z0, z1)]


FACES = [((0, 1, 3, 2), (-1, 0, 0)), ((4, 6, 7, 5), (1, 0, 0)), ((0, 4, 5, 1), (0, -1, 0)),
         ((2, 3, 7, 6), (0, 1, 0)), ((0, 2, 6, 4), (0, 0, -1)), ((1, 5, 7, 3), (0, 0, 1))]


class Cam:
    def __init__(self, yaw):
        self.c, self.s = math.cos(math.radians(yaw)), math.sin(math.radians(yaw))

    def view(self, p):           # -> (screen x, screen y, depth: bigger = nearer the camera)
        x, y, z = p
        xr = x * self.c + z * self.s
        zr = -x * self.s + z * self.c
        return OX + xr, OY - y, -zr

    def nvec(self, n):
        x, y, z = n
        return x * self.c + z * self.s, y, -(-x * self.s + z * self.c)


def shade_for(nv, cols):
    front, side, top = cols
    if nv[1] > 0.6:
        return top
    return front if nv[2] > 0.55 else side


def round_corners(mask):
    """Shave the corner pixels off a part's silhouette (Roblox parts have soft, rounded corners)."""
    import numpy as np
    a = np.array(mask) > 0
    p = np.pad(a, 1)
    up, down, left, right = p[:-2, 1:-1], p[2:, 1:-1], p[1:-1, :-2], p[1:-1, 2:]
    n = up.astype(int) + down + left + right
    corner = a & (n == 2) & ~(up & down) & ~(left & right)
    a = a & ~corner
    return Image.fromarray((a * 255).astype('uint8'), 'L')


def _mix(c, to, k):
    return tuple(int(a + (b - a) * k) for a, b in zip(c, to))


def bevel(layer, mask):
    """Bevel the pixels under mask like a block: light 1 px edge top/left, dark edge bottom/right. Works on the layer's own colours (so one call can cover a whole cylinder head)."""
    import numpy as np
    a = np.array(mask) > 0
    if a.sum() < 20:
        return
    p = np.pad(a, 1)
    up, down, left, right = p[:-2, 1:-1], p[2:, 1:-1], p[1:-1, :-2], p[1:-1, 2:]
    light = a & (~up | ~left)
    dark = a & (~down | ~right)
    px = np.array(layer).astype(float)
    rgb = px[..., :3]
    rgb[light & ~dark] = rgb[light & ~dark] + (255 - rgb[light & ~dark]) * 0.28
    rgb[dark] = rgb[dark] * 0.8
    px[..., :3] = rgb
    layer.paste(Image.fromarray(px.clip(0, 255).astype('uint8'), 'RGBA'))


def fill_gaps(layer, mask):
    """Any pixel inside the part's silhouette that no face covered takes a neighbour's colour (never the outline)."""
    import numpy as np
    px = np.array(layer)
    inside = np.array(mask) > 0
    for _ in range(3):
        hole = inside & (px[..., 3] == 0)
        if not hole.any():
            break
        for dy, dx in ((0, 1), (0, -1), (1, 0), (-1, 0)):
            src = np.roll(np.roll(px, dy, 0), dx, 1)
            take = hole & (src[..., 3] > 0)
            px[take] = src[take]
            hole &= ~take
    layer.paste(Image.fromarray(px, 'RGBA'))


def draw_part(canvas, polys, outline, per_face=True):
    """polys: list of (points2d, colour). One part = its faces + its own outline."""
    W, H = canvas.size
    m = Image.new('L', (W, H), 0)
    md = ImageDraw.Draw(m)
    layer = Image.new('RGBA', (W, H), (0, 0, 0, 0))
    ld = ImageDraw.Draw(layer)
    for pts, col in polys:
        md.polygon(pts, fill=255, outline=255)
        ld.polygon(pts, fill=col + (255,), outline=col + (255,))   # edges included: no seams between faces
        if per_face:
            fm = Image.new('L', (W, H), 0)
            ImageDraw.Draw(fm).polygon(pts, fill=255)
            bevel(layer, fm)
    fill_gaps(layer, m)
    m = round_corners(m)
    if not per_face:
        bevel(layer, m)
    layer.putalpha(Image.composite(layer.getchannel('A'), Image.new('L', (W, H), 0), m))
    ring = m.filter(ImageFilter.MaxFilter(3))
    out = Image.new('RGBA', (W, H), (0, 0, 0, 0))
    out.paste(outline + (255,), (0, 0), ring)
    out.alpha_composite(layer)
    canvas.alpha_composite(out)


def render(yaw=0.0, arm_l=0.0, arm_r=0.0, leg_l=0.0, leg_r=0.0, out_l=0.0, out_r=0.0, bob=0, crouch=0,
           face='smile', head_yaw=0.0, lie=False):
    """yaw: 0 = facing the camera, -90 = facing right, 180 = back. Limb angles: + = swing forward; out_* = raise sideways."""
    P = PALETTE
    cam = Cam(yaw)
    hip = LEG - crouch + bob
    parts = []  # (depth, polys) - drawn far to near

    def add_box(corners, cols):
        """A true 3D box: each face's outward normal comes from its rotated corners, so raised or swung limbs show
        exactly the faces that point at the camera (their ends included)."""
        cen = [sum(c[i] for c in corners) / 8 for i in range(3)]
        polys = []
        for idx, _ in FACES:
            q = [corners[i] for i in idx]
            u = [q[1][i] - q[0][i] for i in range(3)]
            v = [q[3][i] - q[0][i] for i in range(3)]
            n = [u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0]]
            fc = [sum(p[i] for p in q) / 4 for i in range(3)]
            if sum(n[i] * (fc[i] - cen[i]) for i in range(3)) < 0:
                n = [-x for x in n]
            ln = math.sqrt(sum(x * x for x in n)) or 1
            nv = cam.nvec(tuple(x / ln for x in n))
            if nv[2] <= 0.02:      # faces away from the camera
                continue
            polys.append((nv[2], [cam.view(c)[:2] for c in q], shade_for(nv, cols)))
        polys.sort(key=lambda p: p[0])             # most-tilted faces first, the face pointing at us last
        depth = sum(cam.view(c)[2] for c in corners) / 8
        parts.append((depth, [(pts, col) for _, pts, col in polys], None))

    def limb(cx, top, w, d, length, swing, out, cols, side):
        corners = box(cx, top, 0, w, length, d)
        piv = (cx, top - U * 0.3, 0)
        corners = [rot_z(rot_x(c, swing, piv), -out * side, (cx - side * w / 2, top, 0)) for c in corners]
        add_box(corners, cols)

    # legs
    limb(-U / 2, hip, U, U, LEG - crouch * 0.5, leg_l, 0, P['pants'], -1)
    limb(U / 2, hip, U, U, LEG - crouch * 0.5, leg_r, 0, P['pants'], 1)
    # torso (+ badge)
    torso_top = hip + 2 * U
    add_box(box(0, torso_top, 0, 2 * U, 2 * U, U), P['shirt'])
    # arms
    limb(-1.5 * U, torso_top, U, U, 2 * U, arm_l, out_l, P['skin'], -1)
    limb(1.5 * U, torso_top, U, U, 2 * U, arm_r, out_r, P['skin'], 1)
    # head: a 12-sided cylinder
    r, hh, n = U * 0.78, U * 1.15, 12
    base = torso_top + 1
    ring_lo = [(r * math.sin(2 * math.pi * k / n), base, -r * math.cos(2 * math.pi * k / n)) for k in range(n)]
    ring_hi = [(x, base + hh, z) for x, _, z in ring_lo]
    hp = []
    for k in range(n):
        k2 = (k + 1) % n
        mid = 2 * math.pi * (k + 0.5) / n
        nv = cam.nvec((math.sin(mid), 0, -math.cos(mid)))
        if nv[2] <= 0:
            continue
        pts = [cam.view(p)[:2] for p in (ring_lo[k], ring_lo[k2], ring_hi[k2], ring_hi[k])]
        col = P['skin'][0] if nv[2] > 0.5 else P['skin'][1]
        hp.append((pts, col))
    top_nv = cam.nvec((0, 1, 0))
    head_depth = cam.view((0, base, 0))[2] + 0.5
    parts.append((head_depth, hp, 'head'))

    # draw far -> near; torso features after the torso
    canvas = Image.new('RGBA', (FW, FH), (0, 0, 0, 0))
    torso_depth = None
    for depth, polys, tag in sorted(parts, key=lambda p: p[0]):
        if polys:
            draw_part(canvas, polys, P['outline'], per_face=tag != 'head')
    d = ImageDraw.Draw(canvas)

    def surface(px, py, pz):
        x, y, dz = cam.view((px, py, pz))
        return int(round(x)), int(round(y)), dz

    # badge on the torso front (only if the front faces us)
    if cam.nvec((0, 0, -1))[2] > 0.3:
        bx, by, _ = surface(-U * 0.55, torso_top - U * 0.35, -U / 2 - 0.01)
        d.rectangle([bx - 1, by - 1, bx + 1, by + 1], fill=P['badge'])
        d.point([(bx, by)], fill=P['badge2'])
    # face on the cylinder: features as points on its surface, drawn when they face us
    def curve(fn, n=24):
        return [fn(i / (n - 1)) for i in range(n)]
    eyes = curve(lambda u: (-0.42, 0.52 + 0.22 * u), 6) + curve(lambda u: (0.42, 0.52 + 0.22 * u), 6)
    feats = {
        'smile': eyes + curve(lambda u: (-0.58 + 1.16 * u, 0.30 - 0.16 * math.sin(math.pi * u))),
        'wow': eyes + curve(lambda u: (0.14 * math.cos(2 * math.pi * u), 0.22 + 0.1 * math.sin(2 * math.pi * u))),
        'oof': curve(lambda u: (-0.55 + 0.25 * u, 0.62), 6) + curve(lambda u: (0.3 + 0.25 * u, 0.62), 6)
               + curve(lambda u: (0.12 * math.cos(2 * math.pi * u), 0.24 + 0.1 * math.sin(2 * math.pi * u))),
    }[face]
    for ang, hgt in feats:
        a = ang * 0.9 + math.radians(head_yaw)
        nv = cam.nvec((math.sin(a), 0, -math.cos(a)))
        if nv[2] > 0.25:
            x, y, _ = surface(r * math.sin(a), base + hh * hgt, -r * math.cos(a))
            d.point([(x, y)], fill=P['face'])
    if lie:
        canvas = canvas.crop(canvas.getbbox()).rotate(90, resample=Image.NEAREST, expand=True)
        out = Image.new('RGBA', (FW, FH), (0, 0, 0, 0))
        out.alpha_composite(canvas, ((FW - canvas.size[0]) // 2, OY + 1 - canvas.size[1]))
        canvas = out
    return canvas


SIDE = -62   # gameplay yaw: mostly side-on facing right, so which way he faces always reads (Anthony: -38 looked front-on)


def build():
    frames, names = [], {}

    def add(name, *imgs):
        names.setdefault(name, [])
        for im in imgs:
            names[name].append(len(frames)); frames.append(im)

    def same(name, src, first=False):
        names[name] = names[src][:1] if first else list(names[src])

    R = lambda **k: render(yaw=SIDE, **k)
    add('Idle', R())
    add('Walk', *[R(arm_l=-30 * math.sin(p), arm_r=30 * math.sin(p), leg_l=32 * math.sin(p), leg_r=-32 * math.sin(p),
                    bob=-1 if abs(math.sin(p)) < 0.5 else 0) for p in [i * math.pi / 3 for i in range(6)]])
    same('Run', 'Walk')
    add('RunMax', *[R(arm_l=-55 * math.sin(p), arm_r=55 * math.sin(p), leg_l=48 * math.sin(p), leg_r=-48 * math.sin(p))
                    for p in [i * math.pi / 3 for i in range(6)]])
    # Roblox rule: outside walking/running, the legs stay flush under the body (never kicked out in front)
    add('Jump', R(arm_l=180, arm_r=180, out_l=18, out_r=18, bob=-1))      # the classic noob jump: arms straight up, legs straight
    add('JumpDown', R(arm_l=160, arm_r=160, out_l=25, out_r=25))
    add('Skid', R(arm_l=-40, arm_r=-40, face='wow'))
    add('Crouch', R(arm_l=10, arm_r=10, crouch=5))
    add('LookUp', R(face='wow'))
    add('Kick', R(arm_l=-30, arm_r=30, leg_r=80))
    add('Climb', R(arm_l=170, arm_r=110), R(arm_l=110, arm_r=170))
    same('ClimbIdle', 'Climb', first=True); same('ClimbBack', 'Climb')
    add('Swim', *[R(arm_l=100 + 60 * math.sin(p), arm_r=100 - 60 * math.sin(p), leg_l=20 * math.sin(p), leg_r=-20 * math.sin(p))
                  for p in [i * math.pi / 2 for i in range(4)]])
    same('SwimIdle', 'Swim')
    add('CarryIdle', R(arm_l=180, arm_r=180))
    add('CarryRun', R(arm_l=180, arm_r=180, leg_l=30, leg_r=-30), R(arm_l=180, arm_r=180, leg_l=-30, leg_r=30))
    add('CarryJump', R(arm_l=180, arm_r=180))
    add('CarryCrouch', R(arm_l=180, arm_r=180, crouch=5))
    same('CarryLookUp', 'CarryIdle'); same('CarrySwim', 'Swim')
    add('SpinJump', *[render(yaw=SIDE + k * 90, out_l=80, out_r=80) for k in range(4)])
    same('AirSpin', 'SpinJump')
    add('GroundPound', R(arm_l=120, arm_r=120, crouch=3))
    for n in ('Head', 'Ride', 'RideCommand', 'ToGiant'):
        same(n, 'Idle')
    same('WallSlide', 'Skid')
    # noob extras for the cartoons
    add('Front', render(yaw=0))
    add('Back', render(yaw=180))
    add('Turn', *[render(yaw=a) for a in (0, -20, -40, -60, -80, -100, -130, -160, -180)])
    add('Wave', render(yaw=-15, out_r=150, arm_r=10), render(yaw=-15, out_r=120, arm_r=10))
    add('TPose', render(yaw=0, out_l=90, out_r=90))
    add('Dance', render(yaw=-10, arm_l=150, out_r=30), render(yaw=10, arm_r=150, out_l=30),
        render(yaw=-10, arm_l=170, arm_r=170, out_l=20, out_r=20), render(yaw=10, out_l=40, out_r=40))
    add('Oof', render(yaw=-90, face='oof', lie=True))
    add('Shock', render(yaw=-15, arm_l=170, arm_r=170, out_l=25, out_r=25, face='wow'))
    return frames, names


def save(frames, names, form='Big', extras=True):
    cols = 10
    rows = -(-len(frames) // cols)
    feet = frames[names['Idle'][0]].getbbox()[3]     # anchor = his lowest visible row, so he stands ON the ground
    sheet = Image.new('RGBA', (cols * (FW + 1), rows * (FH + 1)), (0, 0, 0, 0))
    fr = []
    for i, f in enumerate(frames):
        x, y = (i % cols) * (FW + 1), (i // cols) * (FH + 1)
        sheet.alpha_composite(f, (x, y))
        fr.append({'Offset': f'{OX} {feet}', 'Rect': f'{x} {y} {x + FW} {y + FH}'})
    na = [{'Frames': ','.join(map(str, v)), 'Name': k} for k, v in sorted(names.items())]
    meta = {'Frames': fr, 'NamedAnimations': na, 'SubPositions': '', 'Version': "Neoarc's Sprite v2.0"}
    sheet.save(os.path.join(HERE, f'Noob{form}.png'))
    json.dump(meta, open(os.path.join(HERE, f'Noob{form}.sprite'), 'w', newline='\n'), indent='\t')
    if not extras:
        return sheet
    S = 4
    order = list(names.items())
    pw = max(len(v) for k, v in order) * (FW + 2) * S + 200
    prev = Image.new('RGBA', (pw, len(order) * (FH + 2) * S), (0, 238, 255, 255))
    d = ImageDraw.Draw(prev)
    for r_, (k, idx) in enumerate(order):
        d.text((6, r_ * (FH + 2) * S + 8), k, fill=(0, 0, 0, 255))
        for j, i in enumerate(idx):
            prev.alpha_composite(frames[i].resize((FW * S, FH * S), Image.NEAREST), (200 + j * (FW + 2) * S, r_ * (FH + 2) * S))
    os.makedirs(os.path.join(HERE, '..', 'out'), exist_ok=True)
    prev.save(os.path.join(HERE, '..', 'out', 'noob_preview.png'))
    return sheet


# Power-up forms: same model, other colours / size (like Mario's forms). Used as ep.char(..., 'Noob', form=...).
BASE_PALETTE = dict(PALETTE)
FORMS = {
    'Big': ({}, 7),
    'Small': ({}, 5),                                                        # after taking a hit
    'Fire': ({'shirt': ((236, 236, 240), (186, 186, 200), (255, 255, 255)),
              'pants': ((222, 44, 40), (160, 24, 22), (252, 96, 90))}, 7),   # Fire Mario colours
    'Star1': ({'shirt': ((226, 40, 40), (160, 24, 22), (252, 96, 90)),
               'pants': ((250, 210, 50), (214, 160, 24), (250, 226, 120))}, 7),
    'Star2': ({'skin': ((255, 255, 255), (200, 200, 210), (255, 255, 255)),
               'shirt': ((40, 170, 60), (24, 120, 40), (90, 210, 110))}, 7),
    'Star3': ({'shirt': ((40, 40, 50), (20, 20, 30), (80, 80, 90)),
               'pants': ((250, 140, 30), (200, 100, 20), (255, 180, 80))}, 7),
}


def build_form(form):
    global U, LEG, PALETTE
    over, unit = FORMS[form]
    PALETTE = dict(BASE_PALETTE, **over)
    U, LEG = unit, 2 * unit
    try:
        return build()
    finally:
        PALETTE, U, LEG = dict(BASE_PALETTE), 7, 14


# The GAME costume (Costume1003) is its own, smaller render: the video sheets above stay as they are. A worn costume stands about as
# tall as the original ones: Demo 2.1 Costume000-010 Idle frames are 15-23 px tall (most 16), MarioSmall 16, MarioBig 32 (measured
# 2026-12-02). At 7 px a stud the noob was 41 px tall ("way too big", Anthony); GAME_UNIT 3 makes him about 18.
GAME_UNIT = 3


def build_game():
    global U, LEG, FW, FH, OX, OY
    saved = U, LEG, FW, FH, OX, OY
    k = GAME_UNIT / 7
    U, LEG = GAME_UNIT, 2 * GAME_UNIT
    FW, FH = max(16, round(54 * k) + 2), max(16, round(46 * k) + 2)  # the cell keeps the T-pose arms, scaled with the stud
    OX, OY = FW // 2, FH - 2
    try:
        return build()
    finally:
        U, LEG, FW, FH, OX, OY = saved


def save_game():
    global FW, FH, OX, OY
    f, n = build_game()
    saved = FW, FH, OX, OY
    k = GAME_UNIT / 7
    FW, FH = max(16, round(54 * k) + 2), max(16, round(46 * k) + 2)
    OX, OY = FW // 2, FH - 2
    try:
        sh = save(f, n, 'Game', extras=False)
    finally:
        FW, FH, OX, OY = saved
    os.makedirs(COSTUME_DIR, exist_ok=True)
    for ext in ('png', 'sprite'):
        shutil.copy(os.path.join(HERE, f'NoobGame.{ext}'), os.path.join(COSTUME_DIR, f'Costume{COSTUME_ID:03d}.{ext}'))
    h = f[n['Idle'][0]].getbbox()
    print(f'game costume Costume{COSTUME_ID}: {len(f)} frames, Idle {h[3] - h[1]} px tall, sheet {sh.size}')


if __name__ == '__main__':
    import sys
    if '--game-only' not in sys.argv:
        for form in FORMS:
            f, n = build_form(form)
            sh = save(f, n, form, extras=(form == 'Big'))
            print(f'Noob{form}: {len(f)} frames, {len(n)} animations, sheet {sh.size}')
    save_game()
