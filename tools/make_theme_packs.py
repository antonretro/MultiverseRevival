"""Build the Beta 7 theme packs (docs/BETA7_MODULAR_PLAN.md sections 1-3b): one .mvrpack per style, MarioCore, Music,
plus icons/ and packs.json, ready to upload to themes.antonretro.com (only with Anthony's OK).

Usage:
  python -I tools/make_theme_packs.py --play "<play folder>" --out E:\\mvr_theme_packs [--only SMB3 MarioCore ...]
         [--dry-run] [--version 1.0] [--game-version "1.0 Beta 7"] [--drive-ids drive_ids.json] [--no-png-opt]
         [--base CandyArcade]

<play folder> is a play copy (data_folders.txt + Data\\..., Music\\), e.g. %USERPROFILE%\\Downloads\\Multiverse Revival.

Packs (paths inside stay relative to the game folder, like MultiverseRevival.Wonder.pak, so a mounted pack lays its folders
over the base data with no new loader; its manifest is ThemePacks/<id>/pack.json):
  MarioCore   every Nintendo data folder's shared Resources (Sprite, Sound, BGM, Soundfont, Map, Font, Text...) and the SMB
              style (+ SMB1E). Every Mario pack requires it.
  <Style>     an official style from Demo 2.1 / v7.25 / v7.8 / Classic 2019: all its copies, its E add-on, its "<Style> DEMO2"
              twin and the fan packs folded into it (SML2 Up-To-Date -> SML2, SMM -> MegaSMM, SMWE DEMO2 -> SMW). The game's
              StyleCatalog::winnerOf still picks the best copy at run time (the fan pack authors' "best version wins").
  Wonder, SM64, SML1, SML2Color   our ROM-built data folders, each whole.
  <fan pack>  every other Data\\Styles\\<folder> (Canvas, DELTARUNE, Construct SMW, Candy, ...).
  Music       the Music library folder.
  --base      styles that go in the base game instead (default CandyArcade): not built as packs.

Shrinking (section 3b), exact - nothing the game reads changes:
  - only file types the game reads go in (KEEP_EXT); everything else (.psd .szs .rar .aseprite ...) is listed in the report.
  - a file whose bytes equal a MarioCore file becomes a LINK entry (index method 2: its bytes are the MarioCore path). The
    game mounts it as that file under its own path (engine/platform/Vfs.cpp), so listings, sizes and lookups are as before.
  - identical files inside one pack are stored once; PNGs are losslessly optimized (tools/make_pack.py optimize_png).

Pak layout = tools/make_pack.py's MVRPACK1 with no exe in front: blobs, index (u32 count; per file u16 len, utf-8 path,
u64 offset, u64 stored, u64 raw, u8 method), footer (u64 pack start, u64 index offset, u64 index size, b"MVRPACK1").
Method 0 stored, 1 zlib, 2 link.
"""
import argparse
import hashlib
import json
import os
import re
import struct
import sys
import zlib

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(HERE)
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(REPO, 'recovery', 'tools'))

NINTENDO_FOLDERS = ['Data/Demo 2.1', 'Data/v7.25', 'Data/v7.8', 'Data/Classic 2019']  # newest first (data_folders order)
OWN_DATA_PACKS = {'Wonder': 'Data/Wonder', 'SM64': 'Data/SM64', 'SML1': 'Data/SML1', 'SML2Color': 'Data/SML2Color'}
KEEP_EXT = {'.png', '.sprite', '.wav', '.ogg', '.mp3', '.bgm', '.sf2', '.sfmb_theme', '.json', '.map', '.sfmb_map',
            '.sfmb_stagepack', '.bmp', '.jpg', '.mid', '.txt', '.otf', '.ttf', '.mvb3', '.ui'}
STORE_EXT = {'.png', '.ogg', '.mp3', '.jpg'}
HIDDEN_STYLES = {'SMB2v3', 'SMB3v3', 'SMASv3', 'SML2v3', 'SMWv3', 'MegaSMMv3'}  # 2019 copies the game hides
ADDONS = {'SMB1E': 'SMB', 'SMB2E': 'SMB2', 'SMB3E': 'SMB3', 'SMASE': 'SMAS', 'SMWE': 'SMW'}
FOLDED_FAN = {'SML2 Up-To-Date': 'SML2', 'SMM': 'MegaSMM', 'SMWE DEMO2': 'SMW'}  # fan packs folded into an official style
FULL_NAMES = {  # = StyleCatalog::fullName
    'SMB': 'Super Mario Bros.', 'SMB2': 'Super Mario Bros. 2', 'SMB3': 'Super Mario Bros. 3',
    'SMBLL': 'Super Mario Bros.: The Lost Levels', 'SMBS': 'Super Mario Bros. Special', 'SMAS': 'Super Mario All-Stars',
    'SMA4': 'Super Mario Advance 4', 'SMW': 'Super Mario World', 'YoshiIsland': "Yoshi's Island",
    'NSMB': 'New Super Mario Bros.', 'NSMBWii': 'New Super Mario Bros. Wii', 'NSMBU': 'New Super Mario Bros. U',
    'SM64': 'Super Mario 64', 'SMO': 'Super Mario Odyssey', 'SML1': 'Super Mario Land', 'SML2': 'Super Mario Land 2',
    'SMEW': 'Super Mario Eternal World', 'WL2': 'Wario Land 2', 'WarioLand': 'Wario Land', 'MegaSMM': 'Mega Super Mario Maker',
    'MarioArcade': 'Mario Bros. Arcade', 'MarioInKA': 'Mario in Kaizo Land', 'CandyArcade': 'Candy Arcade', 'City': 'City',
    'ASMB': 'All-Stars SMB', 'Wonder': 'Super Mario Bros. Wonder', 'SML2Color': 'Super Mario Land 2 Color',
    'MarioCore': 'Mario Core (shared sounds, music and SMB)', 'Music': 'Music library',
}
ID_OK = re.compile(r'^[A-Za-z0-9 ._+-]{1,48}$')


def safe_id(name):
    s = re.sub(r'[^A-Za-z0-9 ._+-]', '', name).strip(' .')
    return s[:48] or 'Pack'


def game_version():
    try:
        with open(os.path.join(REPO, 'app', 'Version.h'), encoding='utf-8') as fh:
            m = re.search(r'#define MVR_VERSION "([^"]+)"', fh.read())
            return m.group(1) if m else ''
    except OSError:
        return ''


def read_theme_settings(folder):
    """ThemeSettings (.json or the encrypted .sfmb_theme) as a dict, {} when unreadable."""
    for name in ('ThemeSettings.json', 'ThemeSettings.sfmb_theme'):
        p = os.path.join(folder, name)
        if not os.path.isfile(p):
            continue
        try:
            import sfmb_json
            b = open(p, 'rb').read()
            if sfmb_json.is_encrypted(b):
                b = sfmb_json.decrypt(b)
            j = json.loads(b.decode('utf-8-sig'))
            return j if isinstance(j, dict) else {}
        except Exception:
            return {}
    return {}


def walk(root, rel_root):
    """(relative path with '/', absolute path) for every file under root, sorted."""
    out = []
    for dp, dn, fn in os.walk(root):
        dn.sort()
        for f in sorted(fn):
            p = os.path.join(dp, f)
            out.append(((rel_root + '/' + os.path.relpath(p, root).replace('\\', '/')).strip('/'), p))
    return out


class Group:
    def __init__(self, pid, kind, name, folders, styles, credits, description=''):
        self.id, self.kind, self.name = pid, kind, name
        self.folders = folders      # relative folders (to the play folder) whose files go in
        self.styles = styles
        self.credits = credits
        self.description = description


def credits_of(folder, extra=()):
    ts = read_theme_settings(folder)
    out = list(extra)
    for key in ('Manager', 'Contributors'):
        for n in re.split(r'[,;/]|\band\b', str(ts.get(key) or '')):
            n = n.strip()
            if n and n not in out:
                out.append(n)
    pj = os.path.join(folder, 'pack.json')
    if os.path.isfile(pj):
        try:
            a = json.load(open(pj, encoding='utf-8-sig')).get('author', '')
            if a and a not in out:
                out.append(a)
        except Exception:
            pass
    return out


def plan_groups(play, base_styles):
    def exists(rel):
        return os.path.isdir(os.path.join(play, rel))
    groups = []
    core = []
    for f in NINTENDO_FOLDERS:
        res = f + '/Resources'
        if not exists(res):
            continue
        for top in sorted(os.listdir(os.path.join(play, res))):
            if top != 'GameThemes':
                core.append(res + '/' + top)
        for s in ('SMB', 'SMB1E'):
            if exists(res + '/GameThemes/' + s):
                core.append(res + '/GameThemes/' + s)
    groups.append(Group('MarioCore', 'core', FULL_NAMES['MarioCore'], core, ['SMB'], ['neoarc']))

    styles_dir = os.path.join(play, 'Data', 'Styles')
    fan = sorted(os.listdir(styles_dir)) if os.path.isdir(styles_dir) else []
    official = []
    for f in NINTENDO_FOLDERS:
        gt = os.path.join(play, f, 'Resources', 'GameThemes')
        if os.path.isdir(gt):
            official += [s for s in os.listdir(gt) if os.path.isdir(os.path.join(gt, s))]
    official = sorted(set(official) - HIDDEN_STYLES - set(ADDONS) - {'SMB'} - set(OWN_DATA_PACKS))
    used_fan = set()
    for s in official:
        if s in base_styles:
            continue
        folders = [f + '/Resources/GameThemes/' + s for f in NINTENDO_FOLDERS if exists(f + '/Resources/GameThemes/' + s)]
        for addon, b in ADDONS.items():
            if b == s and addon != 'SMB1E':
                folders += [f + '/Resources/GameThemes/' + addon for f in NINTENDO_FOLDERS if exists(f + '/Resources/GameThemes/' + addon)]
        extra = []
        for fp in fan:
            if fp == s + ' DEMO2' or FOLDED_FAN.get(fp) == s:
                folders.append('Data/Styles/' + fp)
                used_fan.add(fp)
                extra += credits_of(os.path.join(play, 'Data', 'Styles', fp))
        creds = ['neoarc'] + credits_of(os.path.join(play, folders[0]))
        for c in extra:
            if c not in creds:
                creds.append(c)
        groups.append(Group(s, 'style', FULL_NAMES.get(s, s), folders, [s], creds))
    for pid, rel in OWN_DATA_PACKS.items():
        if exists(rel) and pid not in base_styles:
            groups.append(Group(pid, 'style', FULL_NAMES.get(pid, pid), [rel], [pid], ['Anthony (AntonRetro)']))
    for fp in fan:
        if fp in used_fan or fp.endswith(' DEMO2') or fp in base_styles or not os.path.isdir(os.path.join(styles_dir, fp)):
            continue
        folder = os.path.join(styles_dir, fp)
        meta = {}
        try:
            meta = json.load(open(os.path.join(folder, 'pack.json'), encoding='utf-8-sig'))
        except Exception:
            pass
        style = meta.get('style') or fp
        groups.append(Group(safe_id(fp), 'style', meta.get('name') or fp, ['Data/Styles/' + fp], [style], credits_of(folder),
                            meta.get('description', '')))
    if exists('Music'):
        groups.append(Group('Music', 'music', FULL_NAMES['Music'], ['Music'], [], []))
    return groups


def pak_bytes(entries):
    """entries: list of (path, method, stored bytes, raw size). Returns the whole .mvrpack."""
    blobs = bytearray()
    index = bytearray(struct.pack('<I', len(entries)))
    offsets = {}
    for path, method, data, raw in entries:
        key = (method, hashlib.sha1(data).digest())
        if key not in offsets:
            offsets[key] = len(blobs)
            blobs += data
        p = path.encode('utf-8')
        index += struct.pack('<H', len(p)) + p + struct.pack('<QQQB', offsets[key], len(data), raw, method)
    index_off = len(blobs)
    return bytes(blobs) + bytes(index) + struct.pack('<QQQ', 0, index_off, len(index)) + b'MVRPACK1'


def build(play, g, core_links, args, png_cache, report):
    entries, dropped, links, seen_paths = [], [], 0, set()
    for rel_folder in g.folders:
        for rel, absp in walk(os.path.join(play, rel_folder), rel_folder):
            ext = os.path.splitext(rel)[1].lower()
            if ext not in KEEP_EXT or os.path.basename(rel).lower() in ('thumbs.db', 'desktop.ini'):
                dropped.append(rel)
                continue
            if rel.lower() in seen_paths:
                continue
            seen_paths.add(rel.lower())
            data = open(absp, 'rb').read()
            h = hashlib.sha1(data).hexdigest()
            if g.id != 'MarioCore' and h in core_links:
                target = core_links[h].encode('utf-8')
                entries.append((rel, 2, target, 0))
                links += 1
                continue
            if g.id == 'MarioCore':
                core_links.setdefault(h, rel)
            if ext == '.png' and not args.no_png_opt:
                from make_pack import optimize_png
                data = optimize_png(data, png_cache)
            if ext in STORE_EXT:
                entries.append((rel, 0, data, len(data)))
            else:
                z = zlib.compress(data, 9)
                entries.append((rel, 1, z, len(data)) if len(z) < len(data) else (rel, 0, data, len(data)))
    manifest = {
        'format': 1, 'id': g.id, 'kind': g.kind, 'name': g.name, 'version': args.version,
        'gameVersion': args.game_version, 'styles': g.styles,
        # MarioCore: every pack that links into it, and every Mario style (their art falls back to SMB's). Our ROM-built
        # data folders and Music need it only when they link.
        'requires': [] if g.id == 'MarioCore' else ['MarioCore'] if links or (g.kind == 'style' and g.id not in OWN_DATA_PACKS) else [],
        'credits': g.credits, 'description': g.description,
    }
    icon = os.path.join(args.out, 'icons', g.id + '.png')
    if os.path.isfile(icon):
        manifest['icon'] = 'icon.png'
        entries.append(('ThemePacks/%s/icon.png' % g.id, 0, open(icon, 'rb').read(), os.path.getsize(icon)))
    mj = json.dumps(manifest, indent=1, ensure_ascii=False).encode('utf-8')
    entries.insert(0, ('ThemePacks/%s/pack.json' % g.id, 0, mj, len(mj)))
    report.append((g.id, len(entries), links, len(dropped), dropped[:5]))
    return manifest, pak_bytes(entries)


def main():
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('--play', required=True)
    ap.add_argument('--out', required=True)
    ap.add_argument('--only', nargs='*', default=[])
    ap.add_argument('--base', nargs='*', default=['CandyArcade'])
    ap.add_argument('--version', default='1.0')
    # Link entries (method 2) need a Beta 7 game: an older one would read the link's path as the file. Version.h may
    # still say Beta 6 while Beta 7 is being made.
    ap.add_argument('--game-version', default='1.0 Beta 7')
    ap.add_argument('--drive-ids', help='json {"<id>": "<Google Drive file id>"}: adds a Drive url after the site url')
    ap.add_argument('--drive-only-over', type=float, default=200.0, help='MB: bigger packs list only their Drive url')
    ap.add_argument('--no-png-opt', action='store_true')
    ap.add_argument('--dry-run', action='store_true', help='list the packs and their folders, write nothing')
    args = ap.parse_args()
    if not ID_OK.match('MarioCore'):
        sys.exit('bad id rule')
    groups = plan_groups(args.play, set(args.base))
    if args.dry_run:
        for g in groups:
            print(f'{g.id:24s} {g.kind:6s} {len(g.folders):2d} folder(s)  {", ".join(g.folders)[:150]}')
        return
    os.makedirs(os.path.join(args.out, 'packs'), exist_ok=True)
    os.makedirs(os.path.join(args.out, 'icons'), exist_ok=True)
    png_cache = os.path.join(args.out, '.png_cache')
    drive = json.load(open(args.drive_ids, encoding='utf-8')) if args.drive_ids else {}
    listing_path = os.path.join(args.out, 'packs.json')
    listing = {'format': 1, 'packs': []}
    if os.path.isfile(listing_path):
        try:
            listing = json.load(open(listing_path, encoding='utf-8'))
        except Exception:
            pass
    old = {p['id']: p for p in listing.get('packs', [])}
    core_links, report = {}, []
    # MarioCore always first (its files are what links point at), even when --only skips writing it.
    ordered = sorted(groups, key=lambda g: g.id != 'MarioCore')
    for g in ordered:
        write = not args.only or g.id in args.only
        if g.id != 'MarioCore' and not write:
            continue
        man, blob = build(args.play, g, core_links, args, png_cache, report)
        if not write:
            continue
        name = '%s-%s.mvrpack' % (g.id, args.version)
        out = os.path.join(args.out, 'packs', name)
        with open(out + '.part', 'wb') as fh:
            fh.write(blob)
        os.replace(out + '.part', out)
        size = len(blob)
        entry = {k: man[k] for k in ('id', 'kind', 'name', 'version', 'gameVersion', 'requires', 'styles', 'credits', 'description')}
        entry['size'] = size
        entry['sha256'] = hashlib.sha256(blob).hexdigest()
        if os.path.isfile(os.path.join(args.out, 'icons', g.id + '.png')):
            entry['icon'] = 'icons/%s.png' % g.id
        urls = [] if size > args.drive_only_over * 1e6 and g.id in drive else ['packs/' + name]
        if g.id in drive:
            urls.append('https://drive.usercontent.google.com/download?id=%s&export=download&confirm=t' % drive[g.id])
        entry['urls'] = urls
        old[g.id] = entry
        print(f'{g.id:24s} {size / 1e6:8.1f} MB  {name}', flush=True)
    for pid, n, links, ndrop, ex in report:
        if ndrop or links:
            print(f'  {pid}: {n} entries, {links} linked to MarioCore, {ndrop} non-game files left out {ex}')
    import datetime
    listing = {'format': 1, 'updated': datetime.date.today().isoformat(),
               'packs': sorted(old.values(), key=lambda p: (p['kind'] != 'core', p['id'].lower()))}
    with open(listing_path + '.part', 'w', encoding='utf-8') as fh:
        json.dump(listing, fh, indent=1, ensure_ascii=False)
    os.replace(listing_path + '.part', listing_path)
    print('packs.json:', len(listing['packs']), 'packs')


if __name__ == '__main__':
    main()
