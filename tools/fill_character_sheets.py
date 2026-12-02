#!/usr/bin/env python3
"""Fill missing Toad sheets with the nearest REAL Toad art (docs/character_coverage.md), no recolours.
A style without its own ToadSmall wears the Toad of a same-family style (map below), scaled by the ratio of the two styles'
Mario heights so Toad matches the target style's pixel size (nearest neighbour; ratio 0.9-1.1 copies as is).
Peach has real art only in the packs and Wonder (proportions too far), so Peach keeps the shared Demo 2.1 fallback.
Derived art: data folders only, never git. Every created file is listed in --log.

  python tools/fill_character_sheets.py --data "<...>/Data/Classic 2019" [--data ...] --log made.txt [--dry-run]
"""
import argparse, json, os, re, shutil, sys
from PIL import Image

FAMILY = {  # target style -> source style that has a real Toad
    'NSMBR': 'NSMB', 'NSMBU': 'NSMB', 'NSMBWii': 'NSMB', 'City': 'NSMB',
    'SML2Color': 'SML2', 'CandyArcade': 'MarioArcade',
}
FILES = ['ToadSmall.sprite', 'ToadSmall.png', 'ToadSmallMask.png', 'ToadSmall@2x.png']


def mario_h(d):
    p = os.path.join(d, 'MarioSmall.sprite')
    if not os.path.exists(p):
        return None
    raw = open(p, 'rb').read().decode('utf-8-sig', 'replace')
    try:
        x1, y1, x2, y2 = map(int, json.loads(raw)['Frames'][0]['Rect'].split())
    except Exception:
        for line in raw.splitlines():
            q = line.split()
            if len(q) >= 4:
                x1, y1, x2, y2 = (int(v) for v in q[:4])
                break
        else:
            return None
    return y2 - y1


def scale_sprite(src, dst, k):
    raw = open(src, 'rb').read().decode('utf-8-sig', 'replace')
    try:
        j = json.loads(raw)
    except Exception:
        out = []
        for line in raw.splitlines():
            q = line.split()
            out.append(' '.join(str(round(int(v) * k)) if re.fullmatch(r'-?\d+', v) else v for v in q) if q else line)
        open(dst, 'w', encoding='utf-8').write('\n'.join(out) + '\n')
        return
    f = lambda s: ' '.join(str(round(float(v) * k)) for v in s.split())
    for fr in j['Frames']:
        fr['Rect'] = f(fr['Rect'])
        if 'Offset' in fr:
            fr['Offset'] = f(fr['Offset'])
        for sp in fr.get('SubPositions', []):
            sp['Position'] = f(sp['Position'])
    open(dst, 'w', encoding='utf-8').write(json.dumps(j, indent='\t'))


def styles(data):
    gt = os.path.join(data, 'Resources', 'GameThemes')
    return {s: os.path.join(gt, s, 'Sprite') for s in os.listdir(gt)} if os.path.isdir(gt) else {}


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--data', action='append', required=True)
    ap.add_argument('--log')
    ap.add_argument('--dry-run', action='store_true')
    a = ap.parse_args()
    allst = {}
    for d in a.data:
        for s, p in styles(d).items():
            allst.setdefault(s, []).append(p)
    log = open(a.log, 'a', encoding='utf-8') if a.log and not a.dry_run else None
    made = 0
    for tgt, src in FAMILY.items():
        for td in allst.get(tgt, []):
            if os.path.exists(os.path.join(td, 'ToadSmall.sprite')):
                continue
            sd = next((p for p in allst.get(src, []) if os.path.exists(os.path.join(p, 'ToadSmall.sprite'))), None)
            th, sh = mario_h(td), mario_h(sd) if sd else None
            if not sd or not th or not sh:
                continue
            k = th / sh
            if 0.9 <= k <= 1.1:
                k = 1.0
            print(('would fill' if a.dry_run else 'filling'), f'{tgt} <- {src} Toad x{k:.2f}')
            if a.dry_run:
                continue
            files = []
            for n in FILES:
                s = os.path.join(sd, n)
                if not os.path.exists(s):
                    continue
                t = os.path.join(td, n)
                if n.endswith('.sprite'):
                    if k == 1.0:
                        shutil.copyfile(s, t)
                    else:
                        scale_sprite(s, t, k)
                else:
                    kk = k
                    im = Image.open(s)
                    if k != 1.0:
                        im = im.resize((max(1, round(im.width * kk)), max(1, round(im.height * kk))), Image.NEAREST)
                    im.save(t)
                files.append(t)
            if log:
                log.write('\n'.join(files) + '\n')
            made += 1
    print(made, 'style(s)', 'would be filled' if a.dry_run else 'filled')


if __name__ == '__main__':
    sys.exit(main())
