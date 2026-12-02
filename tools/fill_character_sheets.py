#!/usr/bin/env python3
"""Fill missing Toad / Peach sheets with REAL Toad / Peach art, never a Mario recolour (docs/character_coverage.md).
Per gap (a style with a Mario sheet but no sheet for the character):
  1. real art from the same game / family, used as it is (SMB3 / SMAS Peach from the SMASSMB3 pack; NSMB Toad for the NSMB family ...)
  2. otherwise the closest real sheet (the SMASSMB3 pack for 8/16-bit styles, Creepers_NSMBU for the NSMB family), palette-mapped
     to the target style's own colours (nearest colour of its Mario / Luigi sheets) and scaled to its pixel size
  3. otherwise nothing is written: the game uses the shared SMB1 Toad / Peach.
Derived art: data folders only, never git. Every created file goes into --log.
  python tools/fill_character_sheets.py --data <Data/Classic 2019> --data <Data/Styles> ... --packs-root <Data/Styles> --log made.txt [--dry-run]
"""
import argparse, json, os, re, shutil, sys
from collections import Counter
from PIL import Image

DIRECT = {  # (style, character) -> (source style, kind) used as it is
    ('SMB3', 'Peach'): 'SMASSMB3', ('SMAS', 'Peach'): 'SMASSMB3', ('SMA4', 'Peach'): 'SMASSMB3',
    ('NSMBR', 'Toad'): 'NSMB', ('NSMBU', 'Toad'): 'NSMB', ('NSMBWii', 'Toad'): 'NSMB', ('City', 'Toad'): 'NSMB',
    ('SML2Color', 'Toad'): 'SML2', ('CandyArcade', 'Toad'): 'MarioArcade',
}
NSMB_FAMILY = {'NSMB', 'NSMBR', 'NSMBU', 'NSMBWii', 'City', 'SMO'}
SKIP = {'SM64', 'Wonder'}


def rect0(sp):
    raw = open(sp, 'rb').read().decode('utf-8-sig', 'replace')
    try:
        return tuple(map(int, json.loads(raw)['Frames'][0]['Rect'].split()))
    except Exception:
        for line in raw.splitlines():
            q = line.split()
            if len(q) >= 4:
                try: return tuple(int(v) for v in q[:4])
                except ValueError: pass
    return None


def hgt(d, name):
    p = os.path.join(d, name + '.sprite')
    r = rect0(p) if os.path.exists(p) else None
    return r[3] - r[1] if r else None


def scale_sprite(src, dst, k):
    raw = open(src, 'rb').read().decode('utf-8-sig', 'replace')
    try:
        j = json.loads(raw)
    except Exception:
        if k == 1.0:
            shutil.copyfile(src, dst); return
        out = []
        for line in raw.splitlines():
            q = line.split()
            out.append(' '.join(str(round(int(v) * k)) if re.fullmatch(r'-?\d+', v) else v for v in q) if q else line)
        open(dst, 'w', encoding='utf-8').write('\n'.join(out) + '\n'); return
    if k != 1.0:
        f = lambda s: ' '.join(str(round(float(v) * k)) for v in s.split())
        for fr in j['Frames']:
            fr['Rect'] = f(fr['Rect'])
            if 'Offset' in fr: fr['Offset'] = f(fr['Offset'])
            for sp in fr.get('SubPositions') or []: sp['Position'] = f(sp['Position'])
        for sp in (j.get('SubPositions') if isinstance(j.get('SubPositions'), list) else []):
            if 'Position' in sp: sp['Position'] = f(sp['Position'])
    open(dst, 'w', encoding='utf-8').write(json.dumps(j, indent='\t'))


def palette_of(d):
    cnt = Counter()
    for c in ('Mario', 'Luigi', 'Toad', 'Peach'):
        p = os.path.join(d, c + 'Small.png')
        if os.path.exists(p):
            im = Image.open(p).convert('RGBA')
            for px in im.getdata():
                if px[3] > 200: cnt[px[:3]] += 1
    return [c for c, n in cnt.items() if n >= 3] or list(cnt)


def remap(im, pal):
    im = im.convert('RGBA'); px = im.load(); cache = {}
    for y in range(im.height):
        for x in range(im.width):
            r, g, b, a = px[x, y]
            if a == 0: continue
            if (r, g, b) not in cache:
                dist = lambda c: 2 * (c[0] - r) ** 2 + 4 * (c[1] - g) ** 2 + 3 * (c[2] - b) ** 2
                best = min(pal, key=dist)
                cache[(r, g, b)] = best if dist(best) <= 7000 else (r, g, b)  # no close colour in the style: keep the character's own (pink dress stays pink)
            px[x, y] = cache[(r, g, b)] + (a,)
    return im


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--data', action='append', required=True, help='a data folder with Resources/GameThemes (repeatable)')
    ap.add_argument('--packs', help='the Styles folder (packs, used as sources; their own gaps are filled too)')
    ap.add_argument('--log'); ap.add_argument('--dry-run', action='store_true')
    ap.add_argument('--direct-only', action='store_true', help='only rule 1 (same-game real art as it is); the rest is left to make_yellow_toad.py')
    a = ap.parse_args()
    st = {}
    for d in a.data:
        gt = os.path.join(d, 'Resources', 'GameThemes')
        if os.path.isdir(gt):
            for s in os.listdir(gt):
                p = os.path.join(gt, s, 'Sprite')
                if os.path.isdir(p): st.setdefault(s, []).append(p)
    packs = {}
    if a.packs and os.path.isdir(a.packs):
        for s in os.listdir(a.packs):
            p = os.path.join(a.packs, s, 'Sprite')
            if os.path.isdir(p): packs[s] = p
    def src_dir(name, ch):
        for p in st.get(name, []) + ([packs[name]] if name in packs else []):
            if os.path.exists(os.path.join(p, ch + 'Small.sprite')): return p
    log = open(a.log, 'a', encoding='utf-8') if a.log and not a.dry_run else None
    made = 0
    targets = [(s, p) for s, ps in st.items() for p in ps]
    for ch in ('Toad', 'Peach'):
        for tgt, td in sorted(targets):
            if tgt in SKIP or os.path.exists(os.path.join(td, ch + 'Small.sprite')) or not os.path.exists(os.path.join(td, 'MarioSmall.sprite')):
                continue
            if any(os.path.exists(os.path.join(o, ch + 'Small.sprite')) for o in st[tgt]): continue  # another data folder has it
            direct = DIRECT.get((tgt, ch))
            sd = src_dir(direct, ch) if direct else None
            mapped = False
            if not sd and a.direct_only: continue
            if not sd:
                sd = src_dir('Creepers_NSMBU', ch) if tgt in NSMB_FAMILY else src_dir('SMASSMB3', ch)
                mapped = True
            if not sd: continue
            pal = palette_of(td) if mapped else None
            if mapped and not pal:
                print(f'skip {tgt}: no palette in its Mario sheet'); continue
            did = False
            for form in sorted(f[len(ch):-7] for f in os.listdir(sd) if f.startswith(ch) and f.endswith('.sprite')):
                th, sh = hgt(td, 'Mario' + form), hgt(sd, 'Mario' + form) or hgt(sd, ch + form)
                if not th or not sh or not os.path.exists(os.path.join(td, 'Mario' + form + '.sprite')): continue
                k = th / sh
                k = 1.0 if 0.8 <= k <= 1.25 else float(round(k)) if k > 1.25 and abs(k - round(k)) < 0.2 else k
                print(('would fill' if a.dry_run else 'filling'), f'{tgt}: {ch}{form} <- {direct if not mapped else os.path.basename(os.path.dirname(sd))}'
                      f'{" (palette-mapped)" if mapped else ""} x{k:.2f}')
                if a.dry_run: continue
                files = []
                for n in (ch + form + '.sprite', ch + form + '.png', ch + form + 'Mask.png', ch + form + '@2x.png'):
                    s_ = os.path.join(sd, n)
                    if not os.path.exists(s_): continue
                    t_ = os.path.join(td, n)
                    if n.endswith('.sprite'): scale_sprite(s_, t_, k)
                    else:
                        im = Image.open(s_)
                        if mapped and 'Mask' not in n: im = remap(im, pal)
                        if k != 1.0: im = im.resize((max(1, round(im.width * k)), max(1, round(im.height * k))), Image.NEAREST)
                        im.save(t_)
                    files.append(t_)
                if log and files: log.write('\n'.join(files) + '\n')
                did = True
            made += did
    print(made, 'style folder(s)', 'would be filled' if a.dry_run else 'filled')


if __name__ == '__main__':
    sys.exit(main())
