"""The built-in stages for the levels server (Beta 7, Anthony Dec 14: "I don't want all those levels in the game anymore.
They will all be uploaded to the levels server"). Prepares files only; nothing is sent anywhere.

  python -I tools/make_level_upload.py --play "<play folder>" --out E:\\mvr_levels_upload [--tool build\\mvr_level_codes.exe]

Collects every level of Demo 2.1 / v7.25 / v7.8 / Classic 2019 Resources/Map (stage pack folders + the loose 2.1 demo
stages; .AutoSave skipped), merges byte-identical copies (one level, every source version listed), and writes:
  levels.jsonl        one line per level: collection, order, file name, sources, sha1, bytes, and (with --tool) the
                      level code made by the game's own writer (tools/cpp/level_codes.cpp) plus title/creator/style/theme
  collections.json    each stage pack: id, name, creator (its StagePack file), first stage, level count, sources
  summary.txt         counts and sizes (raw files, zlib estimate, level codes)
The server side imports levels.jsonl with `admin.py import-official` (server/admin.py): approved, credited to the file's
own creator, tagged with collection + source, no clear proof (they are the game's own stages).
"""
import argparse
import hashlib
import json
import os
import re
import subprocess
import sys
import zlib

FOLDERS = [('Data/Demo 2.1', 'Demo 2.1'), ('Data/v7.25', 'v7.25'), ('Data/v7.8', 'v7.8'), ('Data/Classic 2019', '2019')]
LEVEL_EXT = ('.map', '.sfmb_map')


def stagepack_info(folder):
    for name in ('StagePack.sfmb_stagepack', 'StagePack.json'):
        p = os.path.join(folder, name)
        if os.path.isfile(p):
            b = open(p, 'rb').read()
            try:
                sys.path.insert(0, os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), 'recovery', 'tools'))
                import sfmb_json
                if sfmb_json.is_encrypted(b):
                    b = sfmb_json.decrypt(b)
            except Exception:
                pass
            try:
                return json.loads(b.decode('utf-8-sig'))
            except Exception:
                return {}
    return {}


# When each level was made (Anthony, Dec 16: "their dates from when they were created"). The play folder's file dates are
# copy dates and the level files hold no date, so, in order: a date in the file name (DevelopmentShowcase161019 =
# 2016-10-19), the earliest date in its stage pack's readme / text files, else the build date (PE link time, confirmed
# from recovery/bin, docs/credits_and_trivia.md) of the earliest version that shipped it, marked approximate.
SOURCE_BUILT = {'2019': '2019-11-17', 'v7.8': '2021-08-21', 'v7.25': '2023-01-01', 'Demo 2.1': '2025-08-31'}
_DATE_PATTERNS = [
    (re.compile(r'(?<!\d)(20[12]\d)[-./](0[1-9]|1[0-2])[-./](0[1-9]|[12]\d|3[01])(?!\d)'), (0, 1, 2)),  # 2020-04-15
    (re.compile(r'(?<!\d)(0[1-9]|[12]\d|3[01])[-./](0[1-9]|1[0-2])[-./](20[12]\d)(?!\d)'), (2, 1, 0)),  # 15/04/2020
]


def _valid(y, m, d):
    import datetime
    try:
        return datetime.date(int(y), int(m), int(d)).isoformat()
    except ValueError:
        return None


def text_dates(folder):
    """Every date written in a stage pack's readme / text files."""
    out = []
    for f in sorted(os.listdir(folder)) if os.path.isdir(folder) else []:
        if not f.lower().endswith(('.txt', '.md', '.json')):
            continue
        try:
            t = open(os.path.join(folder, f), encoding='utf-8', errors='replace').read()
        except OSError:
            continue
        for rx, order in _DATE_PATTERNS:
            for m in rx.finditer(t):
                g = m.groups()
                d = _valid(g[order[0]], g[order[1]], g[order[2]])
                if d:
                    out.append(d)
    return out


def created_for(row, pack_dates):
    """(date 'YYYY-MM-DD', how, approximate)."""
    m = re.search(r'(?<!\d)(\d{2})(\d{2})(\d{2})(?!\d)', os.path.splitext(row['file'])[0])
    if m:
        d = _valid(2000 + int(m.group(1)), m.group(2), m.group(3))
        if d and '2016-06-17' <= d <= SOURCE_BUILT[min(row['sources'], key=lambda s: SOURCE_BUILT[s])]:
            return d, 'file name', False
    if pack_dates.get(row['collection']):
        return min(pack_dates[row['collection']]), 'stage pack readme', False
    first = min(row['sources'], key=lambda s: SOURCE_BUILT[s])
    return SOURCE_BUILT[first], 'build date of ' + first, True


def natural(s):
    import re
    return [int(t) if t.isdigit() else t.lower() for t in re.split(r'(\d+)', s)]


# Stage packs built into the base game (Anthony, Dec 14: Candy Nights is "our core theme"): never uploaded as well.
BUILT_IN = {'CandyNights'}


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--play', required=True)
    ap.add_argument('--out', required=True)
    ap.add_argument('--tool', help='mvr_level_codes.exe: adds level codes + title/creator/style/theme')
    a = ap.parse_args()
    os.makedirs(a.out, exist_ok=True)
    levels = {}  # sha1 -> row
    collections = {}
    pack_dates = {}  # stage pack id -> dates in its readme / text files
    for rel, source in FOLDERS:
        mroot = os.path.join(a.play, rel, 'Resources', 'Map')
        if not os.path.isdir(mroot):
            continue
        for entry in sorted(os.listdir(mroot), key=natural):
            p = os.path.join(mroot, entry)
            if entry.startswith('.') or entry in BUILT_IN:
                continue
            if os.path.isdir(p):
                cid, files = entry, [os.path.join(p, f) for f in sorted(os.listdir(p), key=natural) if f.lower().endswith(LEVEL_EXT)]
                info = stagepack_info(p)
                pack_dates.setdefault(entry, []).extend(text_dates(p))
            elif entry.lower().endswith(LEVEL_EXT):
                cid, files, info = 'Demo levels (' + source + ')', [p], {'Name': 'Demo levels', 'Creator': 'various'}
            else:
                continue
            c = collections.setdefault(cid, {'id': cid, 'name': info.get('Name') or cid, 'creator': info.get('Creator') or '',
                                             'first_stage': info.get('InitialStage') or '', 'sources': [], 'levels': 0})
            if source not in c['sources']:
                c['sources'].append(source)
            for f in files:
                b = open(f, 'rb').read()
                h = hashlib.sha1(b).hexdigest()
                # One row per level: the same stage in another version's copy of the collection (same name, edited or
                # converted bytes) is the same level; the newest source wins (2.1 first, then 7.25, 7.8, 2019).
                stem = os.path.splitext(os.path.basename(f))[0].lower()
                key = (cid.lower(), stem) if os.path.isdir(p) else h
                row = levels.get(key)
                if row is None:
                    c['levels'] += 1
                    row = levels[key] = {'sha1': h, 'collection': cid, 'order': c['levels'], 'file': os.path.basename(f),
                                       'path': f, 'bytes': len(b), 'zlib_bytes': len(zlib.compress(b, 9)), 'sources': []}
                if source not in row['sources']:
                    row['sources'].append(source)
    rows = sorted(levels.values(), key=lambda r: (r['collection'].lower(), r['order']))
    for r in rows:
        r['created'], r['created_how'], r['created_approx'] = created_for(r, pack_dates)
    if a.tool:
        lst = os.path.join(a.out, 'paths.txt')
        with open(lst, 'w', encoding='utf-8', newline='\n') as fh:
            fh.writelines(r['path'] + '\n' for r in rows)
        res = subprocess.run([a.tool, '@' + lst], capture_output=True)
        by_path = {}
        for line in res.stdout.decode('utf-8', 'replace').splitlines():
            try:
                j = json.loads(line)
                by_path[j['path']] = j
            except Exception:
                pass
        for r in rows:
            j = by_path.get(r['path'], {'ok': False, 'error': 'no answer from the tool'})
            r['ok'] = bool(j.get('ok'))
            for k in ('code', 'title', 'creator', 'style', 'theme', 'error', 'next'):
                if k in j:
                    r[k] = j[k]
            if r['ok'] and not (r.get('style') or '').strip():
                r['style'] = 'SMB'  # no GameTheme: the game plays it as SMB (LevelLibrary.cpp); the server's set-meta agrees
        # Play order (the stage pack's order on the server): from InitialStage along each stage's NextStageName, the way the
        # game plays a pack (PlayModes.cpp nextStage); stages off the chain follow in file-name order.
        by_col = {}
        for r in rows:
            by_col.setdefault(r['collection'], []).append(r)
        for cid, rs in by_col.items():
            stem = {os.path.splitext(r['file'])[0]: r for r in rs}
            first = collections.get(cid, {}).get('first_stage') or ''
            chain, cur = [], stem.get(first) or (rs[0] if rs else None)
            while cur is not None and cur not in chain:
                chain.append(cur)
                cur = stem.get(cur.get('next') or '')
            for i, r in enumerate(chain + [r for r in rs if r not in chain], 1):
                r['order'] = i
        rows.sort(key=lambda r: (r['collection'].lower(), r['order']))
    with open(os.path.join(a.out, 'levels.jsonl'), 'w', encoding='utf-8', newline='\n') as fh:
        for r in rows:
            fh.write(json.dumps(r, ensure_ascii=False) + '\n')
    with open(os.path.join(a.out, 'collections.json'), 'w', encoding='utf-8', newline='\n') as fh:
        json.dump(sorted(collections.values(), key=lambda c: c['id'].lower()), fh, indent=1, ensure_ascii=False)
    raw = sum(r['bytes'] for r in rows)
    zl = sum(r['zlib_bytes'] for r in rows)
    codes = sum(len(r.get('code', '')) for r in rows)
    failed = [r for r in rows if a.tool and not r.get('ok')]
    lines = [f'{len(rows)} unique levels in {len(collections)} collections',
             f'raw files: {raw / 1e6:.1f} MB; zlib -9: {zl / 1e6:.1f} MB' + (f'; level codes: {codes / 1e6:.1f} MB' if a.tool else ''),
             f'failed to convert: {len(failed)}' if a.tool else 'level codes: not made yet (needs --tool)', '']
    for c in sorted(collections.values(), key=lambda c: c['id'].lower()):
        lines.append(f"{c['id']:32s} {c['levels']:4d} levels  creator {c['creator']!r:22s} sources {', '.join(c['sources'])}")
    for r in failed[:20]:
        lines.append(f"FAILED {r['path']}: {r.get('error')}")
    open(os.path.join(a.out, 'summary.txt'), 'w', encoding='utf-8', newline='\n').write('\n'.join(lines) + '\n')
    print('\n'.join(lines))


if __name__ == '__main__':
    main()
