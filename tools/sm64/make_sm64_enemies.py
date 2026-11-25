"""SM64 style enemies: the real Super Mario 64 models (actor.py) rendered into the game's per-enemy E_<Name> sheets.

    python -I tools/sm64/make_sm64_enemies.py               # every enemy below
    python -I tools/sm64/make_sm64_enemies.py Goomba Koopa  # some

Writes E_<Name>.png + .sprite + @2x.png into tools/sm64/cache/SM64 (env SM64_OUT), git-ignored (Nintendo-derived), and
sm64_enemies.png (a contact sheet, 4x) next to that folder. tools/build_sm64_style.py copies them into the style.

Sheets follow the game's E_ sheet contract (game/objects/Enemy.cpp Enemy::animation, the NSMB E_ sheets): art faces
RIGHT (the game mirrors it), one cell per frame, Offset = the feet. Names per enemy: see ENEMIES. The 3/4 view (yaw
YAW) shows the 64 faces; sizes keep the game's tile grid (Goomba about one tile, Koopa under two).
"""
import json, os, sys
import numpy as np
from PIL import Image, ImageDraw, ImageEnhance, ImageOps

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import render, actor  # noqa: E402

OUT = os.environ.get('SM64_OUT', os.path.join(HERE, 'cache', 'SM64'))
YAW, PITCH = 55, 8          # 3/4 view facing screen right (90 = pure side, 0 = facing the viewer)
HDK = 4                     # HD partner (<name>@2x.png) resolution: 4x, like 64 Mario (make_sm64_style.HDK)


class Sheet:
    def __init__(self, cell, feet):
        self.cell, self.feet = cell, feet
        self.frames, self.names, self.delays = [], {}, {}

    def add(self, name, imgs, delay=0):
        self.names.setdefault(name, [])
        for im in imgs:
            self.names[name].append(len(self.frames)); self.frames.append(im)
        if delay:
            self.delays[name] = delay

    def same(self, name, src):
        self.names[name] = list(self.names[src])
        if src in self.delays:
            self.delays[name] = self.delays[src]

    def save(self, name):
        FW, FH = self.cell
        cols = 8
        rows = -(-len(self.frames) // cols)
        sheet = Image.new('RGBA', (cols * (FW + 1), rows * (FH + 1)), (0, 0, 0, 0))
        hd = Image.new('RGBA', (sheet.width * HDK, sheet.height * HDK), (0, 0, 0, 0))
        fr = []
        for i, (px, big) in enumerate(self.frames):
            x, y = (i % cols) * (FW + 1), (i // cols) * (FH + 1)
            sheet.alpha_composite(px, (x, y))
            hd.alpha_composite(big, (x * HDK, y * HDK))
            fr.append({'Offset': f'{self.feet[0]} {self.feet[1]}', 'Rect': f'{x} {y} {x + FW} {y + FH}'})
        na = []
        for k, v in sorted(self.names.items()):
            e = {'Frames': ','.join(map(str, v)), 'Name': k}
            if self.delays.get(k):
                e['Delay'] = self.delays[k]
            na.append(e)
        os.makedirs(OUT, exist_ok=True)
        sheet.save(os.path.join(OUT, f'E_{name}.png'))
        hd.save(os.path.join(OUT, f'E_{name}@2x.png'))
        json.dump({'Frames': fr, 'NamedAnimations': na, 'SubPositions': '', 'Version': "Neoarc's Sprite v2.0"},
                  open(os.path.join(OUT, f'E_{name}.sprite'), 'w', newline='\n'), indent='\t')
        return sheet


class Shooter:
    """One actor, one camera fitted once (from a reference pose) so every frame shares size and feet."""

    def __init__(self, a, cell, feet, height, ref_anim=None, yaw=YAW, pitch=PITCH, width=None):
        self.a, self.cell, self.feet = a, cell, feet
        render.CUTOUT |= a.cutout
        c0 = render.Cam(yaw=yaw, pitch=pitch)
        pts = np.concatenate([c0.project(t[0]) for t in a.posed(ref_anim, 0, c0.R)])
        sc = height / max(np.ptp(pts[:, 1]), 1e-6)
        if width:
            sc = min(sc, width / max(np.ptp(pts[:, 0]), 1e-6))
        cx = (pts[:, 0].max() + pts[:, 0].min()) / 2
        fx, fy = feet[0] - cx * sc, feet[1] + pts[:, 1].min() * sc
        self.cam = render.Cam(yaw=yaw, pitch=pitch, scale=sc, size=cell, feet=(fx, fy))
        self.hcam = render.Cam(yaw=yaw, pitch=pitch, scale=sc * HDK, size=(cell[0] * HDK, cell[1] * HDK), feet=(fx * HDK, fy * HDK))

    def shot(self, anim, f, yaw=None):
        if yaw is None:
            cam, hcam = self.cam, self.hcam
        else:  # same size and feet, another angle (spinning shells)
            cam = render.Cam(yaw=yaw, pitch=PITCH, scale=self.cam.scale, size=self.cam.size, feet=self.cam.feet)
            hcam = render.Cam(yaw=yaw, pitch=PITCH, scale=self.hcam.scale, size=self.hcam.size, feet=self.hcam.feet)
        p = actor.Posed(self.a, cam.R)
        return render.render(p, anim, f, cam, inner=False), render.render_hd(actor.Posed(self.a, hcam.R), anim, f, hcam)

    def clip(self, anim, n):
        return [self.shot(anim, int(i * anim.frames / n)) for i in range(n)]


# ------------------------------------------------------------------------------------------------- frame effects
def squash(pair, k=0.4):
    """Stomped: flattened onto the feet line (64's goombas squash flat)."""
    out = []
    for im in pair:
        bb = im.getbbox() or (0, 0, im.width, im.height)
        part = im.crop(bb)
        part = part.resize((part.width, max(1, int(part.height * k))), Image.NEAREST if im.width < 64 else Image.BILINEAR)
        o = Image.new('RGBA', im.size, (0, 0, 0, 0))
        o.alpha_composite(part, (bb[0], bb[3] - part.height))
        out.append(o)
    return tuple(out)


def flip(pair):
    """Knocked away: upside down in its cell."""
    return tuple(ImageOps.flip(im) for im in pair)


def tint(pair, rgb, k):
    """Lit fuse: blend towards a colour (keeps alpha)."""
    out = []
    for im in pair:
        a = np.asarray(im).astype(float)
        a[..., :3] = a[..., :3] * (1 - k) + np.array(rgb, float) * k
        out.append(Image.fromarray(a.clip(0, 255).astype(np.uint8), 'RGBA'))
    return tuple(out)


# ------------------------------------------------------------------------------------------------------ enemies
def goomba():
    a = actor.Actor('goomba', 'goomba_geo')
    walk = a.anims[0]
    s = Shooter(a, (24, 24), (12, 23), 18, walk)
    sh = Sheet(s.cell, s.feet)
    sh.add('Walk', s.clip(walk, 8), delay=4)
    sh.add('Idle', [sh.frames[sh.names['Walk'][0]]])
    sh.add('Stomped', [squash(sh.frames[sh.names['Walk'][0]])])
    sh.add('Die', [flip(sh.frames[sh.names['Walk'][0]])])
    return sh


def koopa():
    a = actor.Actor('koopa', 'koopa_with_shell_geo')
    walk = a.anims[9]                                   # koopa_walk: cur_obj_init_animation_with_sound(9)
    s = Shooter(a, (32, 36), (16, 35), 28, walk)
    sh = Sheet(s.cell, s.feet)
    sh.add('Walk', s.clip(walk, 8), delay=4)
    sh.add('Idle', [sh.frames[sh.names['Walk'][0]]])
    shell = actor.Actor('koopa_shell', 'koopa_shell_geo')
    ss = Shooter(shell, s.cell, s.feet, 14, None, width=18)    # a shell is one tile wide
    spin = [ss.shot(None, 0, yaw=y) for y in (YAW, YAW + 90, YAW + 180, YAW + 270)]
    sh.add('ShellSpin', spin)
    sh.same('EmptyShellSpin', 'ShellSpin')
    # waking up: the resting shell rocks a little (offset copies of the rest frame)
    rest = spin[0]
    wob = []
    for dx in (0, 1, 0, -1, 0, 1):
        pair = []
        for im, k in zip(rest, (1, HDK)):
            o = Image.new('RGBA', im.size, (0, 0, 0, 0)); o.alpha_composite(im, (dx * k, 0)); pair.append(o)
        wob.append(tuple(pair))
    sh.add('ShellAwake', wob)
    sh.add('Die', [flip(rest)])
    return sh


def bobomb():
    a = actor.Actor('bobomb', 'black_bobomb_geo')
    walk = a.anims[0]                                   # bobomb walking: cur_obj_init_animation(0)
    s = Shooter(a, (28, 28), (14, 27), 21, walk)
    sh = Sheet(s.cell, s.feet)
    frames = s.clip(walk, 8)
    sh.add('Walk', frames, delay=4)
    sh.add('Idle', [frames[0]])
    sh.add('Jump', [frames[2]])
    sh.add('WalkIgnite1', [tint(f, (255, 60, 40), 0.35) for f in frames], delay=4)
    sh.add('WalkIgnite2', [tint(f, (255, 255, 255), 0.3) for f in frames], delay=4)
    sh.add('JumpIgnited1', [tint(frames[2], (255, 60, 40), 0.35)])
    sh.add('JumpIgnited2', [tint(frames[2], (255, 255, 255), 0.3)])
    sh.add('Damaged', [flip(frames[0])])
    sh.add('DamagedIgnite1', [tint(flip(frames[0]), (255, 60, 40), 0.35)])
    sh.add('DamagedIgnite2', [tint(flip(frames[0]), (255, 255, 255), 0.3)])
    return sh


ENEMIES = {'Goomba': goomba, 'Koopa': koopa, 'Bobomb': bobomb}


def contact(names, width=1400):
    """Every enemy animation, 3x, labelled, flowing left to right: the sheet Anthony checks before a batch is committed."""
    S, pad = 3, 8
    groups = []
    for n in names:
        meta = json.load(open(os.path.join(OUT, f'E_{n}.sprite')))
        img = Image.open(os.path.join(OUT, f'E_{n}.png'))
        cells = [tuple(map(int, f['Rect'].split())) for f in meta['Frames']]
        for an in meta['NamedAnimations']:
            fs = [img.crop(cells[int(i)]) for i in an['Frames'].split(',')]
            groups.append((f'{n} {an["Name"]}', [f.resize((f.width * S, f.height * S), Image.NEAREST) for f in fs]))
    place, x, y, rowh = [], pad, pad, 0
    for label, fs in groups:
        w = max(sum(f.width for f in fs) + 2 * (len(fs) - 1), len(label) * 6)
        h = max(f.height for f in fs) + 14
        if x + w > width and x > pad:
            x, y, rowh = pad, y + rowh + pad, 0
        place.append((x, y, label, fs)); x += w + 3 * pad; rowh = max(rowh, h)
    out = Image.new('RGBA', (width, y + rowh + pad), (92, 148, 252, 255))
    d = ImageDraw.Draw(out)
    for x, y, label, fs in place:
        d.text((x, y), label, fill=(0, 0, 0, 255))
        cx = x
        for f in fs:
            out.alpha_composite(f, (cx, y + 14)); cx += f.width + 2
    p = os.path.join(os.path.dirname(OUT), 'sm64_enemies.png')
    out.save(p)
    return p


if __name__ == '__main__':
    names = sys.argv[1:] or list(ENEMIES)
    for n in names:
        sh = ENEMIES[n]()
        im = sh.save(n)
        print(f'E_{n}: {len(sh.frames)} frames, {len(sh.names)} animations, sheet {im.size}')
    print('contact sheet:', contact(names))
