"""Beta 7 base release check (tools/make_release.ps1 -Base runs it; a failure stops the release).

  python -I tools/check_base_release.py --play "%USERPROFILE%\\Downloads\\Multiverse Revival" [--sums SHA256SUMS.txt]
         [--cache C:\\mvr_tmp\\base_check_cache.json] FILE...

The base game ships with NO Nintendo-derived files (docs/BETA7_MODULAR_PLAN.md): styles, costumes and Mario art are Theme
Pack downloads. For every release file (zip, apk, pak, exe), every file inside it, also inside the MVRPACK1 data packs
(appended to the exe, the 3DS / Wii / Wii U .pak, the Android mvr.pack asset), is checked:
  1. by path: a pack holds only Base/... and Ours/... (plus data_folders.txt). In Base only the CandyArcade / Stickman
     styles, the CandyNights stages, our sounds and neoarc's four menu songs; in Ours no Demo 2.1 ability cards
     (AbilityCard*.png) and no world map art (WorldMap/Art: they come with MarioCore).
  2. by content: no picture or sound in it may equal one from the play folder's original data (Data/...), compared by
     bytes and, for PNGs, by pixels (make_pack's lossless PNG optimisation changes the bytes, not the picture). The
     fan-made built-in parts above are the only ones allowed.
Also: every file must be under 2 GB (GitHub's limit per release file). --sums writes SHA256SUMS.txt (sha256sum format).
Exit 1 and a list of what was found when anything fails.
"""
import argparse
import hashlib
import io
import json
import os
import struct
import sys
import zipfile
import zlib

# Every kind of game media the original Data holds (review: .bmp, .szs, .msbt and .aseprite too), checked by content.
MEDIA = ('.png', '.ogg', '.mp3', '.wav', '.sf2', '.bmp', '.szs', '.msbt', '.aseprite')
GITHUB_MAX = 2 * 1024 ** 3
NEOARC_MENU_SONGS = {'title.ogg', 'title.bgm', 'characterselect.ogg', 'characterselect.bgm', 'stagelist.ogg',
                     'stagelist.bgm', 'creditsmenu.mp3', 'creditsmenu.bgm'}
BASE_STYLES = {'candyarcade', 'stickman'}
BASE_STAGES = {'candynights'}


def allowed_original(rel):
    """Files of the original data that the base game may hold: the fan-made built-in style / stages, neoarc's menu songs."""
    p = rel.replace('\\', '/').lower().split('/')
    if len(p) >= 3 and p[1] in ('styles', 'styles.disabled') and p[2].replace(' demo2', '') in BASE_STYLES:
        return True
    if 'gamethemes' in p and p.index('gamethemes') + 1 < len(p) and p[p.index('gamethemes') + 1] in BASE_STYLES:
        return True
    if 'map' in p and p.index('map') + 1 < len(p) and p[p.index('map') + 1] in BASE_STAGES:
        return True
    return len(p) >= 2 and p[-2] == 'bgm' and p[-1] in NEOARC_MENU_SONGS


def _style_stage_problem(p, low):
    """The built-in style / stage rule, for Base/ and Ours/ alike: no other style's or stage pack's folder."""
    if 'gamethemes' in low:
        i = low.index('gamethemes')
        if i + 1 < len(low) - 1 and low[i + 1] not in BASE_STYLES:
            return 'a style that is not built in (%s)' % p.split('/')[i + 1]
    if len(low) >= 3 and low[1] in ('styles', 'styles.disabled') and low[2].replace(' demo2', '') not in BASE_STYLES:
        return 'a style that is not built in (%s)' % p.split('/')[2]
    if 'map' in low:
        i = low.index('map')
        if i + 1 < len(low) - 1 and low[i + 1] not in BASE_STAGES:
            return 'stages that are not built in (%s)' % p.split('/')[i + 1]
    return None


def path_problem(rel):
    """Why a path inside a base data pack is not allowed, or None. Ours/ gets the same style / stage rule as Base/ (review:
    no path under Ours/ goes unchecked), and every media file in either is content-checked (check_media)."""
    p = rel.replace('\\', '/')
    low = p.lower().split('/')
    if len(low) == 1:
        return None
    if low[0] == 'ours':
        if low[-1].startswith('abilitycard') and low[-1].endswith('.png'):
            return 'Demo 2.1 ability card art (ships in MarioCore)'
        if 'worldmap' in low and 'art' in low[low.index('worldmap'):]:
            return 'world map art (ships in MarioCore)'
        return _style_stage_problem(p, low)
    if low[0] != 'base':
        return 'outside Base/ and Ours/ (an original data folder?)'
    return _style_stage_problem(p, low)


def pixel_hash(data):
    try:
        from PIL import Image
        im = Image.open(io.BytesIO(data)).convert('RGBA')
        return hashlib.sha1(struct.pack('<II', *im.size) + im.tobytes()).hexdigest()
    except Exception:
        return None


def original_hashes(play, cache_path):
    """sha1 of bytes (and of pixels for PNGs) of every picture / sound in the play folder's Data, minus the allowed parts."""
    cache = {}
    if cache_path and os.path.isfile(cache_path):
        try:
            cache = json.load(open(cache_path, encoding='utf-8'))
        except Exception:
            cache = {}
    out, ok, new = set(), set(), {}
    data = os.path.join(play, 'Data')
    for dp, dn, fn in os.walk(data):
        dn.sort()
        for f in fn:
            if not f.lower().endswith(MEDIA):
                continue
            full = os.path.join(dp, f)
            rel = os.path.relpath(full, play)
            st = os.stat(full)
            key = '%s|%d|%d' % (rel, st.st_size, int(st.st_mtime))
            h = cache.get(key)
            if h is None:
                b = open(full, 'rb').read()
                h = [hashlib.sha1(b).hexdigest(), pixel_hash(b) if f.lower().endswith('.png') else None]
            new[key] = h
            (ok if allowed_original(rel) else out).update(x for x in h if x)
    if cache_path:
        os.makedirs(os.path.dirname(cache_path) or '.', exist_ok=True)
        with open(cache_path, 'w', encoding='utf-8') as fh:
            json.dump(new, fh)
    # A file of the approved base parts is fine wherever else it also lies (the same style under another folder name,
    # CandyArcade DEMO2 / Candy; neoarc's menu songs inside a style's BGM).
    return out - ok


def read_pack(blob):
    """Entries of an MVRPACK1 pack at the end of `blob`: [(path, bytes)], or None when it has no pack."""
    if len(blob) < 32 or blob[-8:] != b'MVRPACK1':
        return None
    start, index_off, index_len = struct.unpack('<QQQ', blob[-32:-8])
    idx = blob[index_off:index_off + index_len]
    n = struct.unpack_from('<I', idx, 0)[0]
    pos, entries, by_path = 4, [], {}
    for _ in range(n):
        ln = struct.unpack_from('<H', idx, pos)[0]
        path = idx[pos + 2:pos + 2 + ln].decode('utf-8')
        off, stored, raw, method = struct.unpack_from('<QQQB', idx, pos + 2 + ln)
        pos += 2 + ln + 25
        b = blob[start + off:start + off + stored]
        if method == 1:
            b = zlib.decompress(b)
        elif method == 2:  # a link to another file of the pack
            b = None
        entries.append((path, b))
        by_path[path] = b
    return entries


def check_blob(name, blob, originals, problems, in_pack=False, depth=0):
    pack = read_pack(blob)
    if pack is not None:
        for path, b in pack:
            why = path_problem(path)
            if why:
                problems.append('%s :: %s: %s' % (name, path, why))
            if b is not None:
                check_media(name + ' :: ' + path, path, b, originals, problems)
        return
    if depth < 2 and blob[:4] == b'PK\x03\x04':
        try:
            z = zipfile.ZipFile(io.BytesIO(blob))
        except zipfile.BadZipFile:
            return
        for info in z.infolist():
            if info.is_dir():
                continue
            b = z.read(info)
            check_blob(name + ' :: ' + info.filename, b, originals, problems, depth=depth + 1)
        return
    check_media(name, name, blob, originals, problems)


def check_media(label, path, b, originals, problems):
    if not path.lower().endswith(MEDIA):
        return
    if hashlib.sha1(b).hexdigest() in originals:
        problems.append('%s: the same file as one in the original data' % label)
    elif path.lower().endswith('.png') and pixel_hash(b) in originals:
        problems.append('%s: the same picture as one in the original data' % label)


def main():
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('--play', required=True)
    ap.add_argument('--sums')
    ap.add_argument('--cache')
    ap.add_argument('files', nargs='+')
    a = ap.parse_args()
    problems = []
    for f in a.files:
        if os.path.getsize(f) >= GITHUB_MAX:
            problems.append('%s: %.2f GB, GitHub takes files under 2 GB' % (f, os.path.getsize(f) / 1024 ** 3))
    originals = original_hashes(a.play, a.cache)
    print('original data: %d media hashes' % len(originals))
    for f in a.files:
        check_blob(os.path.basename(f), open(f, 'rb').read(), originals, problems)
    if a.sums:
        with open(a.sums, 'w', encoding='utf-8', newline='\n') as fh:
            for f in a.files:
                h = hashlib.sha256()
                with open(f, 'rb') as src:
                    for chunk in iter(lambda: src.read(1 << 20), b''):
                        h.update(chunk)
                fh.write('%s  %s\n' % (h.hexdigest(), os.path.basename(f)))
        print('wrote', a.sums)
    if problems:
        print('BASE RELEASE CHECK FAILED: %d problem(s)' % len(problems))
        for p in problems[:200]:
            print('  ' + p)
        sys.exit(1)
    print('base release check: %d file(s) OK, no original data inside' % len(a.files))


if __name__ == '__main__':
    main()
