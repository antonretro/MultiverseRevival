"""Check built theme packs against the play copy: every file in a pack, read the way the game reads it (link entries
resolved through MarioCore, zlib inflated), must be byte-identical to the same file in the play folder, and every
game-readable file of the pack's folders must be in it.

Usage: python -I tools/check_theme_pack.py --play "<play folder>" --packs E:\\mvr_theme_packs\\packs [--only SMB3 ...]
Exit 1 on any difference.
"""
import argparse
import json
import os
import struct
import sys
import zlib


def read_pak(path):
    """{lower path: (path, method, bytes-or-target, raw)} from an MVRPACK1 file."""
    with open(path, 'rb') as fh:
        data = fh.read()
    if data[-8:] != b'MVRPACK1':
        raise ValueError('not a pak: ' + path)
    start, ioff, isize = struct.unpack('<QQQ', data[-32:-8])
    idx = data[ioff:ioff + isize]
    (count,) = struct.unpack_from('<I', idx, 0)
    p = 4
    out = {}
    for _ in range(count):
        (n,) = struct.unpack_from('<H', idx, p)
        p += 2
        name = idx[p:p + n].decode('utf-8')
        p += n
        off, stored, raw, method = struct.unpack_from('<QQQB', idx, p)
        p += 25
        blob = data[start + off:start + off + stored]
        out[name.lower()] = (name, method, blob, raw)
    return out


def content(entry, core):
    name, method, blob, raw = entry
    if method == 0:
        return blob
    if method == 1:
        return zlib.decompress(blob)
    if method == 2:
        t = core.get(blob.decode('utf-8').lower())
        if t is None:
            raise KeyError('dangling link %s -> %s' % (name, blob.decode('utf-8')))
        return content(t, core)
    raise ValueError('unknown method %d in %s' % (method, name))


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--play', required=True)
    ap.add_argument('--packs', required=True)
    ap.add_argument('--only', nargs='*', default=[])
    ap.add_argument('--console', action='store_true',
                    help='the shrunk 3DS/Wii packs (packs/3ds): big PNGs only need the same picture at 1/2, 1/4...; no @2x files')
    a = ap.parse_args()
    sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
    from make_theme_packs import KEEP_EXT, left_out, plan_groups, walk
    files = sorted(f for f in os.listdir(a.packs) if f.endswith('.mvrpack'))
    core_file = next((f for f in files if f.startswith('MarioCore-')), None)
    core = read_pak(os.path.join(a.packs, core_file)) if core_file else {}
    groups = {g.id: g for g in plan_groups(a.play, set())}
    bad = 0
    for f in files:
        pid = f.rsplit('-', 1)[0]
        if a.only and pid not in a.only:
            continue
        pak = read_pak(os.path.join(a.packs, f))
        man = json.loads(content(pak['themepacks/%s/pack.json' % pid.lower()], core))
        links = sum(1 for e in pak.values() if e[1] == 2)
        n = 0
        for key, e in pak.items():
            if key.startswith('themepacks/'):
                continue
            src = os.path.join(a.play, e[0])
            try:
                got = content(e, core)
            except Exception as ex:
                print('  BAD', f, ex)
                bad += 1
                continue
            if not os.path.isfile(src) or open(src, 'rb').read() != got:
                # optimized PNGs differ in bytes but not in pixels: compare pixels
                ok = False
                if e[0].lower().endswith('.png') and os.path.isfile(src):
                    try:
                        import io
                        from PIL import Image
                        x, y = Image.open(src), Image.open(io.BytesIO(got))
                        if a.console and x.size != y.size:
                            k = x.size[0] // max(1, y.size[0])
                            ok = k in (2, 4, 8, 16) and (x.size[0] + k - 1) // k == y.size[0] and (x.size[1] + k - 1) // k == y.size[1]
                        else:
                            ok = x.size == y.size and x.convert('RGBA').tobytes() == y.convert('RGBA').tobytes()
                        if not ok and a.console and y.size[0] * 4 == x.size[0]:
                            ok = True  # our 4x title logos ship at 1x on consoles (make_3ds_data.logo_1x)
                    except Exception:
                        ok = False
                if not ok:
                    print('  DIFF', f, e[0])
                    bad += 1
            n += 1
        missing = 0
        g = groups.get(pid)
        if g:
            for folder in g.folders:
                for rel, _ in walk(os.path.join(a.play, folder), folder):
                    if left_out(g.kind, rel):
                        continue
                    if a.console and '@2x' in rel.lower():
                        continue
                    if os.path.splitext(rel)[1].lower() in KEEP_EXT and os.path.basename(rel).lower() not in ('thumbs.db', 'desktop.ini') \
                            and rel.lower() not in pak:
                        missing += 1
                        if missing <= 3:
                            print('  MISSING', f, rel)
        bad += missing
        print(f'{f:36s} {n:6d} files ok-checked, {links:5d} links, {missing} missing, requires {man.get("requires")}')
    print('FAILED' if bad else 'all packs match the play copy')
    sys.exit(1 if bad else 0)


if __name__ == '__main__':
    main()
