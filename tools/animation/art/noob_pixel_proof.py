"""Proof strips + GIFs for the new Noob sheet: Mario's frames on top, the Noob's below, 4x, and animated GIFs.

    python -I tools/animation/art/noob_pixel_proof.py [out dir]      (default E:/mvr_tmp/noob_new)

Mario's frames are read from the play data (read-only) and only ever drawn into the proof images, never saved in the repo.
"""
import json, os, sys
from PIL import Image, ImageDraw

HERE = os.path.dirname(os.path.abspath(__file__))
OUTDIR = sys.argv[1] if len(sys.argv) > 1 else 'E:/mvr_tmp/noob_new'
MARIO_DIR = 'C:/Users/Anthony/Downloads/Multiverse Revival/Data/Demo 2.1/Resources/Sprite'
BG = (120, 190, 230, 255)
S = 4


def load(png, sprite):
    sh = Image.open(png).convert('RGBA')
    d = json.load(open(sprite))
    fr = []
    for f in d['Frames']:
        x0, y0, x1, y1 = map(int, f['Rect'].split())
        ox, oy = [int(float(v)) for v in f['Offset'].split()]
        fr.append((sh.crop((x0, y0, x1, y1)), ox, oy))
    anims = {a['Name']: [int(i) for i in a['Frames'].split(',')] for a in d['NamedAnimations']}
    return fr, anims


def place(fr, i, cw=34, ch=36, base=33):
    im, ox, oy = fr[i]
    c = Image.new('RGBA', (cw, ch), BG)
    c.alpha_composite(im, (cw // 2 - ox, base - oy))
    return c


def strip(title, mario, noob, mf, nf, name):
    n = max(len(mario), len(noob), 1)
    cw, ch = 34, 36
    img = Image.new('RGBA', (n * (cw + 2) * S + 8, 2 * (ch + 2) * S + 22), (30, 30, 38, 255))
    d = ImageDraw.Draw(img)
    d.text((6, 4), title, fill=(255, 255, 255, 255))
    for row, (idx, fr) in enumerate(((mario, mf), (noob, nf))):
        for j, i in enumerate(idx):
            c = place(fr, i).resize((cw * S, ch * S), Image.NEAREST)
            img.alpha_composite(c, (4 + j * (cw + 2) * S, 18 + row * (ch + 2) * S))
    img.convert('RGB').save(os.path.join(OUTDIR, name))


def gif(items, mf, nf, name, fps=9, scale=8):
    """items: [(mario frames or None, noob frames)] side by side, looped."""
    cw, ch = 34, 36
    nloop = max(max(len(m or []), len(n)) for m, n in items)
    frames = []
    for t in range(nloop * 2):
        row = Image.new('RGBA', (len(items) * 2 * cw, ch), BG)
        for k, (m, n) in enumerate(items):
            if m:
                row.alpha_composite(place(mf, m[t % len(m)]), (k * 2 * cw, 0))
            row.alpha_composite(place(nf, n[t % len(n)]), (k * 2 * cw + cw, 0))
        frames.append(row.resize((row.width * scale // 2, row.height * scale // 2), Image.NEAREST).convert('P', palette=Image.ADAPTIVE))
    frames[0].save(os.path.join(OUTDIR, name), save_all=True, append_images=frames[1:], duration=int(1000 / fps), loop=0, disposal=2)


def main():
    os.makedirs(OUTDIR, exist_ok=True)
    mf, ma = load(os.path.join(MARIO_DIR, 'Costumes', 'Costume000.png'), os.path.join(MARIO_DIR, 'Costume.sprite'))
    nf, na = load(os.path.join(HERE, 'NoobPixel.png'), os.path.join(HERE, 'NoobPixel.sprite'))
    G = lambda a, k: a.get(k, [])
    groups = [
        ('Idle / Crouch / LookUp / Skid / Jump / JumpDown / Kick / Front / Back',
         [G(ma, 'Idle')[0], G(ma, 'Crouch')[0], G(ma, 'Idle')[0], G(ma, 'Skid')[0], G(ma, 'Jump')[0], G(ma, 'JumpDown')[0]],
         [na['Idle'][0], na['Crouch'][0], na['LookUp'][0], na['Skid'][0], na['Jump'][0], na['JumpDown'][0], na['Kick'][0], na['Front'][0], na['Back'][0]],
         'strip_poses.png'),
        ('Walk (Mario 3 frames, Noob 6)', G(ma, 'Walk'), na['Walk'], 'strip_walk.png'),
        ('Run (Mario 3, Noob 6)', G(ma, 'Run'), na['Run'], 'strip_run.png'),
        ('RunMax (Noob 6)', G(ma, 'Run'), na['RunMax'], 'strip_runmax.png'),
        ('Swim (Mario 4, Noob 4)', G(ma, 'Swim'), na['Swim'], 'strip_swim.png'),
        ('Climb (Mario 4, Noob 2)', G(ma, 'Climb'), na['Climb'], 'strip_climb.png'),
        ('Carry idle / run / jump / crouch', [], na['CarryIdle'] + na['CarryRun'] + na['CarryJump'] + na['CarryCrouch'], 'strip_carry.png'),
        ('SpinJump / GroundPound', [], na['SpinJump'] + na['GroundPound'], 'strip_spin.png'),
        ('Turn / Wave / TPose / Dance / Oof / Shock', [], na['Turn'] + na['Wave'] + na['TPose'] + na['Dance'] + na['Oof'] + na['Shock'], 'strip_extras.png'),
    ]
    for t, m, n, name in groups:
        strip(t, m, n, mf, nf, name)
    gif([(G(ma, 'Walk'), na['Walk']), (G(ma, 'Run'), na['RunMax']), ([G(ma, 'Jump')[0]], na['Jump'] + na['JumpDown']),
         (G(ma, 'Swim'), na['Swim']), (G(ma, 'Climb'), na['Climb'])], mf, nf, 'noob_vs_mario.gif')
    gif([(None, na['Walk']), (None, na['RunMax']), (None, na['Swim']), (None, na['Climb']), (None, na['Dance']), (None, na['SpinJump'])],
        mf, nf, 'noob_animations.gif', fps=8)
    print('proof written to', OUTDIR)


if __name__ == '__main__':
    main()
