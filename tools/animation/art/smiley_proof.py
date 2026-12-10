"""Proof strips + GIF for the Smiley sheet, 4x, labelled. Mario's frames are read from the play data at runtime and only drawn
into the proof images, never saved in the repo.

    python -I tools/animation/art/smiley_proof.py [out dir]      (default E:/mvr_tmp/smiley)

Writes strip_costume.png (every frame, labelled), strip_<group>.png (Mario row over Smiley row), smiley_vs_mario.gif.
Also checks that every frame's lowest opaque pixel is on the last row (zero-row gap).
"""
import json, os, sys
from PIL import Image, ImageDraw

HERE = os.path.dirname(os.path.abspath(__file__))
OUTDIR = sys.argv[1] if len(sys.argv) > 1 else 'E:/mvr_tmp/smiley'
MARIO_DIR = 'C:/Users/Anthony/Downloads/Multiverse Revival/Data/Demo 2.1/Resources/Sprite'
BG = (120, 190, 230, 255)
S = 4
CW, CH, BASE = 34, 36, 33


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


def place(fr, i):
    im, ox, oy = fr[i]
    c = Image.new('RGBA', (CW, CH), BG)
    c.alpha_composite(im, (CW // 2 - ox, BASE - oy))
    return c


def strip(title, rows, name):
    n = max(len(r[0]) for r in rows)
    img = Image.new('RGBA', (n * (CW + 2) * S + 8, len(rows) * (CH + 2) * S + 22), (30, 30, 38, 255))
    d = ImageDraw.Draw(img)
    d.text((6, 4), title, fill=(255, 255, 255, 255))
    for row, (idx, fr) in enumerate(rows):
        for j, i in enumerate(idx):
            img.alpha_composite(place(fr, i).resize((CW * S, CH * S), Image.NEAREST), (4 + j * (CW + 2) * S, 18 + row * (CH + 2) * S))
    img.convert('RGB').save(os.path.join(OUTDIR, name))


def grid(sf, sa):
    owner = {}
    for k, v in sa.items():
        for i in v:
            owner.setdefault(i, k)
    cols = 10
    cw, ch = (CW + 2) * 3, (CH + 2) * 3 + 14
    rows = -(-len(sf) // cols)
    img = Image.new('RGBA', (cols * cw, rows * ch), (30, 30, 38, 255))
    d = ImageDraw.Draw(img)
    for i in range(len(sf)):
        x, y = (i % cols) * cw, (i // cols) * ch
        img.alpha_composite(place(sf, i).resize((CW * 3, CH * 3), Image.NEAREST), (x, y + 12))
        d.text((x + 2, y), f'{i} {owner.get(i, "")}', fill=(255, 255, 255, 255))
    img.convert('RGB').save(os.path.join(OUTDIR, 'strip_costume.png'))


def gif(items, mf, sf, name, fps=9, scale=4):
    nloop = max(max(len(m or []), len(n)) for m, n in items)
    frames = []
    for t in range(nloop * 2):
        row = Image.new('RGBA', (len(items) * 2 * CW, CH), BG)
        for k, (m, n) in enumerate(items):
            if m:
                row.alpha_composite(place(mf, m[t % len(m)]), (k * 2 * CW, 0))
            row.alpha_composite(place(sf, n[t % len(n)]), (k * 2 * CW + CW, 0))
        frames.append(row.resize((row.width * scale, row.height * scale), Image.NEAREST).convert('P', palette=Image.ADAPTIVE))
    frames[0].save(os.path.join(OUTDIR, name), save_all=True, append_images=frames[1:], duration=int(1000 / fps), loop=0, disposal=2)


def main():
    os.makedirs(OUTDIR, exist_ok=True)
    mf, ma = load(os.path.join(MARIO_DIR, 'Costumes', 'Costume000.png'), os.path.join(MARIO_DIR, 'Costume.sprite'))
    sf, sa = load(os.path.join(HERE, 'SmileyPixel.png'), os.path.join(HERE, 'SmileyPixel.sprite'))
    G = lambda a, k: a.get(k, [])
    bad = [i for i, (im, ox, oy) in enumerate(sf) if (im.getchannel('A').getbbox() or (0, 0, 0, 0))[3] != im.height]
    print('frames whose lowest pixel is not on the last row:', bad or 'none')
    grid(sf, sa)
    groups = [
        ('Idle / Crouch / LookUp / Skid / Jump / JumpDown / Kick / Front / Back',
         [G(ma, 'Idle')[0], G(ma, 'Crouch')[0], G(ma, 'Idle')[0], G(ma, 'Skid')[0], G(ma, 'Jump')[0], G(ma, 'JumpDown')[0]],
         [sa['Idle'][0], sa['Crouch'][0], sa['LookUp'][0], sa['Skid'][0], sa['Jump'][0], sa['JumpDown'][0], sa['Kick'][0], sa['Front'][0], sa['Back'][0]], 'strip_poses.png'),
        ('Walk', G(ma, 'Walk'), sa['Walk'], 'strip_walk.png'),
        ('RunMax', G(ma, 'Run'), sa['RunMax'], 'strip_runmax.png'),
        ('Swim', G(ma, 'Swim'), sa['Swim'], 'strip_swim.png'),
        ('Climb', G(ma, 'Climb'), sa['Climb'], 'strip_climb.png'),
        ('Carry idle / run / jump / crouch', [], sa['CarryIdle'] + sa['CarryRun'] + sa['CarryJump'] + sa['CarryCrouch'], 'strip_carry.png'),
        ('SpinJump / GroundPound', [], sa['SpinJump'] + sa['GroundPound'], 'strip_spin.png'),
        ('Turn / Wave / TPose / Dance / Oof / Shock', [], sa['Turn'] + sa['Wave'] + sa['TPose'] + sa['Dance'] + sa['Oof'] + sa['Shock'], 'strip_extras.png'),
    ]
    for t, m, n, name in groups:
        rows = ([(m, mf)] if m else []) + [(n, sf)]
        strip(t, rows, name)
    gif([(G(ma, 'Walk'), sa['Walk']), (G(ma, 'Run'), sa['RunMax']), ([G(ma, 'Jump')[0]], sa['Jump'] + sa['JumpDown']),
         (G(ma, 'Swim'), sa['Swim']), (G(ma, 'Climb'), sa['Climb'])], mf, sf, 'smiley_vs_mario.gif')
    print('proof written to', OUTDIR)


if __name__ == '__main__':
    main()
