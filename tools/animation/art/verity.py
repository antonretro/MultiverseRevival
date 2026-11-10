"""Verity (Anthony's character): a bright yellow ball with two tall oval eyes and a long thin smile on the side he faces
(from Anthony's references), a talking mouth while he speaks, and the creepy HUGE smile with teeth ("on day 3 his face
changes... if you get close he gives a big, huge smile"). Plus his cardboard box. Our own pixel art with Mario-compatible
animation names: ep.char(name, 'Verity', x).
Writes art/VerityBig.png/.sprite, art/VerityBox.png, art/VerityBoxOpen.png and out/verity_preview.png.

    python -I tools/animation/art/verity.py
"""
import json, os
from PIL import Image, ImageDraw

HERE = os.path.dirname(os.path.abspath(__file__))
FW, FH = 30, 34                       # frame cell
OX = FW // 2
R = 10                                # ball radius (20 px across, Mario-sized)
YELLOW = (252, 228, 24)
SHADE = (228, 194, 10)
DEEP = (186, 150, 4)
LIGHT = (255, 250, 150)
INK = (26, 20, 4)
TEETH = (250, 250, 240)


def ball(sx=1.0, sy=1.0, face='idle', blink=False, lift=0):
    """One frame. sx/sy squash-stretch; face: idle / talk / wow / happy / grin / grintalk."""
    img = Image.new('RGBA', (FW, FH), (0, 0, 0, 0))
    rx, ry = R * sx, R * sy
    cx, cy = OX - 0.5, FH - 1 - ry - lift
    px = img.load()
    for y in range(FH):
        for x in range(FW):
            dx, dy = (x + 0.5 - (cx + 0.5)) / rx, (y + 0.5 - (cy + 0.5)) / ry
            if dx * dx + dy * dy <= 1.0:
                lit = -dx * 0.5 - dy * 0.8
                c = LIGHT if lit > 0.66 else YELLOW if lit > -0.3 else SHADE if lit > -0.72 else DEEP
                px[x, y] = c + (255,)
    out = img.copy()
    po = out.load()
    for y in range(FH):
        for x in range(FW):
            if px[x, y][3] == 0 and any(0 <= x + a < FW and 0 <= y + b < FH and px[x + a, y + b][3]
                                        for a, b in ((1, 0), (-1, 0), (0, 1), (0, -1))):
                po[x, y] = INK + (255,)
    img = out
    d = ImageDraw.Draw(img)
    # the face sits on the side he faces (right; the renderer mirrors it): eyes near the right rim
    ex0, ex1, ey = round(cx + 3.5 * sx), round(cx + 7.0 * sx), round(cy - 3.5 * sy)
    for ex in (ex0, ex1):
        if blink:
            d.line((ex - 1, ey + 1, ex, ey + 1), fill=INK)
        elif face == 'happy':
            d.line((ex - 1, ey + 1, ex, ey), fill=INK); d.line((ex, ey, ex + 1, ey + 1), fill=INK)
        elif face in ('grin', 'grintalk'):
            d.rectangle((ex, ey - 1, ex, ey + 2), fill=INK)          # thinner, staring eyes
        else:
            d.ellipse((ex - 1, ey - 1, ex, ey + 2), fill=INK)         # tall oval eyes
    my = round(cy + 2.5 * sy)
    l, r_ = round(cx - 5 * sx), round(cx + 9.4 * sx)                # the long smile runs to the rim
    if face in ('idle', 'happy'):
        pts = [(l, my - 1), (l + 2, my + 1), (l + 6, my + 2), (r_ - 4, my + 2), (r_ - 1, my), (r_, my - 2)]
        d.line(pts, fill=INK, width=1)
    elif face == 'talk':
        d.polygon([(l + 1, my), (r_ - 1, my - 1), (r_ - 3, my + 3), (l + 5, my + 3)], fill=INK)
        d.line((l + 5, my + 2, r_ - 4, my + 2), fill=(200, 40, 40))
    elif face == 'wow':
        d.ellipse((round(cx + 3), my - 1, round(cx + 6), my + 3), fill=INK)
    elif face in ('grin', 'grintalk'):                                 # the HUGE smile with teeth
        top, bot = my - 1, my + (5 if face == 'grintalk' else 4)     # below the eyes, so the stare reads
        d.polygon([(l - 2, top), (r_ + 1, top - 1), (r_ - 2, bot), (l + 3, bot)], fill=INK)
        for x in range(l, r_ - 1, 2):
            d.line((x, top, x, top + 1), fill=TEETH)                   # top teeth
            d.point((x + 1, bot - 1), fill=TEETH)                      # bottom teeth
    return img


def box(open_=False, scale=1):
    """His cardboard box, FLAT like the 2D world around it (no 3D side): the front, the dark slot, tape on the lid;
    open = the two lid flaps standing up. 24 x 22 px."""
    W, H = 24, 22
    img = Image.new('RGBA', (W, H), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)
    front, lid, edge, tape, ink = (205, 150, 88), (226, 178, 112), (178, 126, 70), (186, 136, 78), (40, 26, 10)
    y0 = 8
    d.rectangle((0, y0, W - 1, H - 1), fill=front, outline=ink)
    d.line((1, H - 3, W - 2, H - 3), fill=edge)                                   # a little shading at the bottom
    if open_:
        d.rectangle((0, y0 - 7, 9, y0), fill=lid, outline=ink)                     # left flap up
        d.rectangle((W - 10, y0 - 7, W - 1, y0), fill=lid, outline=ink)            # right flap up
    else:
        d.rectangle((0, y0 - 3, W - 1, y0), fill=lid, outline=ink)                 # closed lid
        d.rectangle((W // 2 - 2, y0 - 3, W // 2 + 1, y0 + 3), fill=tape)            # tape
    d.rectangle((W // 2 - 4, y0 + 6, W // 2 + 3, y0 + 8), fill=ink)               # the dark slot
    d.point((3, H - 5), fill=ink); d.point((W - 4, H - 5), fill=ink)
    return img


def build():
    frames, names = [], {}

    def add(name, *imgs):
        names[name] = list(range(len(frames), len(frames) + len(imgs)))
        frames.extend(imgs)

    def same(name, src):
        names[name] = list(names[src])

    add('Idle', ball(), ball(), ball(), ball(blink=True))
    add('Talk', ball(face='talk'), ball(), ball(face='talk', sy=1.04), ball())
    add('Walk', ball(sx=1.12, sy=0.86), ball(sx=0.92, sy=1.1, lift=3), ball(lift=5), ball(sx=0.95, sy=1.06, lift=3))
    for n in ('Run', 'RunMax', 'CarryRun', 'Swim'):
        same(n, 'Walk')
    add('Jump', ball(sx=0.88, sy=1.14))
    add('JumpDown', ball(sx=1.0, sy=1.02))
    add('Crouch', ball(sx=1.18, sy=0.8))
    add('Skid', ball(sx=1.1, sy=0.92, face='wow'))
    add('LookUp', ball(face='wow'))
    add('Happy', ball(face='happy'), ball(face='happy', sy=1.05, lift=1))
    add('Shock', ball(face='wow', sx=0.94, sy=1.08))
    add('Dance', ball(sx=1.08, sy=0.92, face='happy'), ball(sx=0.93, sy=1.08, lift=2, face='happy'))
    add('Grin', ball(face='grin'), ball(face='grin', sx=1.02, sy=1.02))           # the creepy huge smile
    add('GrinTalk', ball(face='grintalk'), ball(face='grin'))
    for n in ('Kick', 'Climb', 'ClimbIdle', 'SwimIdle', 'CarryIdle', 'CarryJump', 'CarryCrouch', 'CarryLookUp',
              'SpinJump', 'GroundPound', 'WallSlide', 'Front', 'Back', 'Wave', 'Head', 'Ride'):
        same(n, 'Idle' if n not in ('SpinJump', 'CarryJump') else 'Jump')
    return frames, names


def save(frames, names):
    cols = 8
    rows = -(-len(frames) // cols)
    sheet = Image.new('RGBA', (cols * (FW + 1), rows * (FH + 1)), (0, 0, 0, 0))
    fr = []
    for i, f in enumerate(frames):
        x, y = (i % cols) * (FW + 1), (i // cols) * (FH + 1)
        sheet.alpha_composite(f, (x, y))
        fr.append({'Offset': f'{OX} {FH}', 'Rect': f'{x} {y} {x + FW} {y + FH}'})
    na = [{'Frames': ','.join(map(str, v)), 'Name': k} for k, v in sorted(names.items())]
    meta = {'Frames': fr, 'NamedAnimations': na, 'SubPositions': '', 'Version': "Neoarc's Sprite v2.0"}
    sheet.save(os.path.join(HERE, 'VerityBig.png'))
    json.dump(meta, open(os.path.join(HERE, 'VerityBig.sprite'), 'w', newline='\n'), indent='\t')
    box(False).save(os.path.join(HERE, 'VerityBox.png'))
    box(True).save(os.path.join(HERE, 'VerityBoxOpen.png'))
    S = 6
    keys = ['Idle', 'Talk', 'Walk', 'Happy', 'Shock', 'Grin', 'GrinTalk']
    prev = Image.new('RGBA', (6 * (FW + 2) * S, (len(keys) + 1) * (FH + 2) * S), (130, 200, 255, 255))
    for r, k in enumerate(keys):
        for j, i in enumerate(names[k]):
            prev.alpha_composite(frames[i].resize((FW * S, FH * S), Image.NEAREST), (j * (FW + 2) * S, r * (FH + 2) * S))
    for j, b in enumerate((box(False), box(True))):
        prev.alpha_composite(b.resize((b.width * S, b.height * S), Image.NEAREST), (j * (FW + 8) * S, len(keys) * (FH + 2) * S))
    os.makedirs(os.path.join(HERE, '..', 'out'), exist_ok=True)
    prev.save(os.path.join(HERE, '..', 'out', 'verity_preview.png'))


if __name__ == '__main__':
    f, n = build()
    save(f, n)
    print(f'VerityBig: {len(f)} frames, {len(n)} animations (+ box)')
