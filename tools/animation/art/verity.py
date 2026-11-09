"""Verity (Anthony's character from Circle of Eggs): a round yellow ball with a black line face that switches to a
talking face while Verity speaks. Drawn here as pixel art (our own art) with Mario-compatible animation names, so it
works as ep.char(name, 'Verity', x). Writes art/VerityBig.png/.sprite and out/verity_preview.png.

    python -I tools/animation/art/verity.py
"""
import json, math, os
from PIL import Image, ImageDraw

HERE = os.path.dirname(os.path.abspath(__file__))
FW, FH = 30, 34                       # frame cell
OX = FW // 2
R = 10                                # ball radius (20 px across, Mario-sized)
YELLOW = (255, 220, 40)
SHADE = (222, 168, 18)
DEEP = (176, 120, 10)
LIGHT = (255, 246, 170)
INK = (34, 24, 6)


def ball(sx=1.0, sy=1.0, face='idle', look=0, blink=False, lift=0):
    """One frame. sx/sy squash-stretch, face idle/talk/wow/happy, look = face shift (+ = towards facing)."""
    img = Image.new('RGBA', (FW, FH), (0, 0, 0, 0))
    rx, ry = R * sx, R * sy
    cx, cy = OX - 0.5, FH - 1 - ry - lift          # sits on the bottom row
    px = img.load()
    for y in range(FH):
        for x in range(FW):
            dx, dy = (x + 0.5 - (cx + 0.5)) / rx, (y + 0.5 - (cy + 0.5)) / ry
            d = dx * dx + dy * dy
            if d <= 1.0:
                # light from the top-left: highlight, base, shade, deep shade at the bottom-right rim
                lit = -dx * 0.55 - dy * 0.8
                c = LIGHT if lit > 0.62 else YELLOW if lit > -0.25 else SHADE if lit > -0.7 else DEEP
                px[x, y] = c + (255,)
    # outline: any empty pixel touching the ball
    out = img.copy()
    po = out.load()
    for y in range(FH):
        for x in range(FW):
            if px[x, y][3] == 0 and any(0 <= x + a < FW and 0 <= y + b < FH and px[x + a, y + b][3]
                                        for a, b in ((1, 0), (-1, 0), (0, 1), (0, -1))):
                po[x, y] = INK + (255,)
    img = out
    d = ImageDraw.Draw(img)
    fx, fy = cx + 1.5 + look, cy - 1                   # face centre (a little towards the facing side)
    ex = 3.2 * sx
    for s in (-1, 1):                                 # eyes
        x = round(fx + s * ex)
        if blink:
            d.line((x - 1, round(fy - 2), x + 1, round(fy - 2)), fill=INK)
        elif face == 'happy':
            d.line((x - 1, round(fy - 1), x, round(fy - 2)), fill=INK); d.line((x, round(fy - 2), x + 1, round(fy - 1)), fill=INK)
        else:
            d.rectangle((x, round(fy - 4), x, round(fy - 2)), fill=INK)
    my = round(fy + 2)
    if face == 'talk':                                # open mouth
        d.ellipse((round(fx - 2), my - 1, round(fx + 2), my + 3), fill=INK)
        d.point((round(fx), my + 2), fill=(200, 40, 40))
    elif face == 'wow':
        d.ellipse((round(fx - 1), my - 1, round(fx + 1), my + 2), fill=INK)
    else:                                             # smile line
        d.line((round(fx - 3), my, round(fx - 1), my + 2), fill=INK)
        d.line((round(fx - 1), my + 2, round(fx + 1), my + 2), fill=INK)
        d.line((round(fx + 1), my + 2, round(fx + 3), my), fill=INK)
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
    hop = [ball(sx=1.12, sy=0.86), ball(sx=0.92, sy=1.1, lift=3), ball(lift=5), ball(sx=0.95, sy=1.06, lift=3)]
    add('Walk', *hop)
    for n in ('Run', 'RunMax', 'CarryRun', 'Swim'):
        same(n, 'Walk')
    add('Jump', ball(sx=0.88, sy=1.14))
    add('JumpDown', ball(sx=1.0, sy=1.02))
    add('Crouch', ball(sx=1.18, sy=0.8))
    add('Skid', ball(sx=1.1, sy=0.92, face='wow'))
    add('LookUp', ball(look=1, face='wow'))
    add('Happy', ball(face='happy'), ball(face='happy', sy=1.05, lift=1))
    add('Shock', ball(face='wow', sx=0.94, sy=1.08))
    add('Dance', ball(sx=1.08, sy=0.92, face='happy'), ball(sx=0.93, sy=1.08, lift=2, face='happy'))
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
    S = 6
    keys = ['Idle', 'Talk', 'Walk', 'Jump', 'Crouch', 'Happy', 'Shock', 'Dance']
    prev = Image.new('RGBA', (8 * (FW + 2) * S, len(keys) * (FH + 2) * S), (0, 238, 255, 255))
    for r, k in enumerate(keys):
        for j, i in enumerate(names[k]):
            prev.alpha_composite(frames[i].resize((FW * S, FH * S), Image.NEAREST), (j * (FW + 2) * S, r * (FH + 2) * S))
    os.makedirs(os.path.join(HERE, '..', 'out'), exist_ok=True)
    prev.save(os.path.join(HERE, '..', 'out', 'verity_preview.png'))


if __name__ == '__main__':
    f, n = build()
    save(f, n)
    print(f'VerityBig: {len(f)} frames, {len(n)} animations')
