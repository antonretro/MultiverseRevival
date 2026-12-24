"""Make the one-file Multiverse Revival: the exe with every game data file appended as a pack.

Usage: python -I tools/make_pack.py --exe build/MultiverseRevival.exe --src "<play folder>" --out <single exe>
           [--ours data/ours]

<play folder> is a play copy (exe + data_folders.txt + its Data folders, Ours, TitleLogo.png, EditorCard.png). Packed:
data_folders.txt, every folder it lists (in its order), Ours, Music, TitleLogo.png, EditorCard.png, gamecontrollerdb.txt.
Paths are stored relative to the play folder, so the game finds them next to the exe (engine/platform/Vfs.cpp).

Layout after the exe bytes: blobs, index, footer.
  index : u32 count, then per file u16 len, utf-8 path ('/'), u64 offset from pack start, u64 stored, u64 raw, u8 method
  footer: u64 pack start, u64 index offset, u64 index size (from the file start), b"MVRPACK1"
Method 0 = stored, 1 = zlib. Pictures and compressed music are stored; identical files are stored once.
"""
import argparse
import hashlib
import os
import shutil
import struct
import sys
import zlib

STORE_EXT = {'.png', '.ogg', '.mp3', '.jpg'}  # (.sf2 / .mid / .wav compress well: zlib)


def collect(src, ours, lst=None):
    files = {}  # rel path -> absolute source
    order = []

    def add(rel, path):
        key = rel.lower()
        if key not in files:
            files[key] = (rel, path)
            order.append(key)

    def add_tree(rel_root, root):
        for dp, dn, fn in os.walk(root):
            dn.sort()
            for f in sorted(fn):
                p = os.path.join(dp, f)
                add((rel_root + '/' + os.path.relpath(p, root).replace('\\', '/')).lstrip('/'), p)

    lst = lst or os.path.join(src, 'data_folders.txt')
    folders = []
    packs_fill = False  # Beta 7 base game (tools/make_base_data.py): listed Data folders come from Theme Packs later
    with open(lst, encoding='utf-8-sig') as fh:
        for line in fh:
            line = line.strip()
            if line.startswith('# packs-fill'):
                packs_fill = True
            if line and not line.startswith('#'):
                folders.append(line.replace('\\', '/').strip('/'))
    add('data_folders.txt', lst)
    if ours and os.path.isdir(ours):
        add_tree('Ours', ours)  # the repo's costumes win over an older play-copy Ours
    for rel in folders + ['Ours']:
        d = os.path.join(src, rel)
        if os.path.isdir(d):
            add_tree(rel, d)
        elif rel != 'Ours' and not packs_fill:
            sys.exit(f'missing data folder: {d}')
    music = os.path.join(src, 'Music')  # the music library (engine/audio/MusicLibrary.h); not in git
    if os.path.isdir(music):
        add_tree('Music', music)
    for f in ('TitleLogo.png', 'EditorCard.png', 'gamecontrollerdb.txt'):
        if f == 'EditorCard.png' and 'ours/editorcard.png' in files and 'ours/menucards.png' in files:
            continue  # Don't ship an obsolete loose card alongside the complete menu set.
        p = os.path.join(src, f)
        if os.path.isfile(p):
            add(f, p)
    return [files[k] for k in order]


def optimize_png(data, cache_dir):
    """Lossless PNG recompression (Pillow, optimize=True). The new bytes are used only when smaller AND they decode to the
    same mode, palette, transparency and pixels as the original; otherwise the original bytes are kept. Results are cached
    by content hash in cache_dir (the first pack is slow, later ones are fast)."""
    h = hashlib.sha1(data).hexdigest()
    # v2 (Dec 14, Anthony: "as small as possible, same result"): max zlib, no metadata chunks (text, ICC, EXIF); pixels
    # identical or the original bytes stay. Older cache entries were made without stripping, hence the new name.
    cached = os.path.join(cache_dir, h[:2], h + '.v2.png') if cache_dir else None
    if cached and os.path.isfile(cached):
        with open(cached, 'rb') as fh:
            return fh.read()
    best = data
    try:
        import io
        from PIL import Image
        src = Image.open(io.BytesIO(data))
        src.load()
        kw = {'optimize': True, 'compress_level': 9, 'icc_profile': None, 'exif': b''}
        if 'transparency' in src.info:
            kw['transparency'] = src.info['transparency']
        buf = io.BytesIO()
        src.save(buf, 'PNG', **kw)
        new = buf.getvalue()
        if len(new) < len(data):
            chk = Image.open(io.BytesIO(new))
            chk.load()
            same = (chk.mode == src.mode and chk.size == src.size and chk.tobytes() == src.tobytes()
                    and chk.getpalette() == src.getpalette() and chk.info.get('transparency') == src.info.get('transparency')
                    and chk.convert('RGBA').tobytes() == src.convert('RGBA').tobytes())
            if same:
                best = new
    except Exception:
        best = data
    if cached:
        os.makedirs(os.path.dirname(cached), exist_ok=True)
        with open(cached, 'wb') as fh:
            fh.write(best)
    return best


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--exe', required=True)
    ap.add_argument('--src', required=True)
    ap.add_argument('--out', required=True)
    ap.add_argument('--ours')
    ap.add_argument('--list', help='data_folders.txt to use (and pack) instead of the one in --src')
    # Add-on packs (Beta 5, engine/platform/Vfs.h): the main pak leaves a folder out (--exclude-folder Data/Wonder) and
    # an add-on pak holds only that folder (--only-folder Data/Wonder -> MultiverseRevival.Wonder.pak). Both repeatable.
    ap.add_argument('--exclude-folder', action='append', default=[], metavar='REL',
                    help='leave out every file under this folder (relative, e.g. Data/Wonder)')
    ap.add_argument('--only-folder', action='append', default=[], metavar='REL',
                    help='pack only the files under this folder (an add-on pak; no data_folders.txt, Ours or logos)')
    ap.add_argument('--no-hd', action='store_true',
                    help='leave out the <name>@2x.png HD pictures (the game falls back to the normal ones; Android, 3DS)')
    ap.add_argument('--no-live3d', action='store_true',
                    help="leave out the .mvb3 live 3D worlds (a device without OpenGL ES 3 draws the same worlds' flat layers)")
    ap.add_argument('--small-ogg', metavar='DIR',
                    help='use DIR/<sha1 of the song>.ogg instead of a song when it is there (smaller copies for a full TV box)')
    ap.add_argument('--optimize-png', metavar='CACHE_DIR',
                    help='recompress PNGs losslessly (pixels checked identical), caching results in CACHE_DIR')
    a = ap.parse_args()

    entries = collect(a.src, a.ours, a.list)

    def under(rel, folders):
        r = rel.replace('\\', '/').lower()
        return any(r.startswith(f.replace('\\', '/').strip('/').lower() + '/') for f in folders)

    if a.exclude_folder:
        entries = [(rel, path) for rel, path in entries if not under(rel, a.exclude_folder)]
    if a.only_folder:
        entries = [(rel, path) for rel, path in entries if under(rel, a.only_folder)]
        if not entries:
            sys.exit(f'--only-folder {a.only_folder}: no files (is the folder listed in data_folders.txt?)')
    if a.no_hd:
        entries = [(rel, path) for rel, path in entries if '@2x.' not in os.path.basename(rel).lower()]
    if a.no_live3d:
        entries = [(rel, path) for rel, path in entries if not rel.lower().endswith('.mvb3')]
    tmp = a.out + '.tmp'
    shutil.copyfile(a.exe, tmp)
    start = os.path.getsize(tmp)
    index = []
    seen = {}  # sha1 -> (offset, stored, raw, method)
    raw_total = 0
    with open(tmp, 'ab') as out:
        pos = 0
        for rel, path in entries:
            with open(path, 'rb') as fh:
                data = fh.read()
            if a.optimize_png and rel.lower().endswith('.png'):
                data = optimize_png(data, a.optimize_png)
            if a.small_ogg and rel.lower().endswith('.ogg'):
                small = os.path.join(a.small_ogg, hashlib.sha1(data).hexdigest() + '.ogg')
                if os.path.isfile(small):
                    with open(small, 'rb') as fh:
                        data = fh.read()
            raw_total += len(data)
            h = hashlib.sha1(data).digest()
            if h in seen:
                index.append((rel,) + seen[h])
                continue
            method, blob = 0, data
            if os.path.splitext(rel)[1].lower() not in STORE_EXT and len(data) > 64:
                z = zlib.compress(data, 6)
                if len(z) < len(data) * 0.9:
                    method, blob = 1, z
            out.write(blob)
            seen[h] = (pos, len(blob), len(data), method)
            index.append((rel,) + seen[h])
            pos += len(blob)
        idx = bytearray(struct.pack('<I', len(index)))
        for rel, off, stored, raw, method in index:
            b = rel.encode('utf-8')
            idx += struct.pack('<H', len(b)) + b + struct.pack('<QQQB', off, stored, raw, method)
        index_off = start + pos
        out.write(idx)
        out.write(struct.pack('<QQQ', start, index_off, len(idx)) + b'MVRPACK1')
    os.replace(tmp, a.out)
    print(f'{len(index)} files ({raw_total / 1e6:.0f} MB raw) -> {a.out} {os.path.getsize(a.out) / 1e6:.0f} MB')


if __name__ == '__main__':
    main()
