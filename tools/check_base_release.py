"""Beta 7 base release check (tools/make_release.ps1 -Base runs it; a failure stops the release).

  python -I tools/check_base_release.py --play "%USERPROFILE%\\Downloads\\Multiverse Revival" [--sums SHA256SUMS.txt]
         [--ref DIR_OR_ZIP_OR_MVRPACK]... [--allow tools/base_audit_allow.txt] [--cache C:\\mvr_tmp\\base_check_cache.json]
         FILE_OR_FOLDER...

The base game ships with NO Nintendo-derived files (docs/BETA7_MODULAR_PLAN.md): styles, costumes and Mario art are Theme
Pack downloads. For every release file (zip, apk, pak, exe) or base folder, every file inside it, also inside the MVRPACK1
data packs (appended to the exe, the 3DS / Wii / Wii U .pak, the Android mvr.pack asset), is checked:
  1. by path: a pack holds only Base/... and Ours/... (plus data_folders.txt). In Base only the CandyArcade / Stickman
     styles, the CandyNights stages, our sounds and neoarc's four menu songs; in Ours no Demo 2.1 ability cards
     (AbilityCard*.png) and no world map art (WorldMap/Art: they come with MarioCore).
  2. by type: no Nintendo / console file format anywhere (.szs .msbt .bfres .bcstm ..., ROM images .nes .sfc .gba ...).
  3. by content, against the original data: the play folder's Data (Demo 2.1, 2019, v7.x, SML, SM64, Wonder, the
     community styles) plus every --ref (a folder, a zip, a .mvrpack: the theme archive zips, the built theme packs, the
     decomp's recovered data). No picture or sound may equal one of them:
       - the same bytes (sha1),
       - the same pixels (make_pack's lossless PNG optimisation changes the bytes, not the picture),
       - a picture that looks the same (perceptual dHash, horizontal + vertical, at the same size or 2x / half: a
         recoloured, re-saved or upscaled copy),
       - a sound that sounds the same (band-energy fingerprint: re-encoded, louder / quieter, another sample rate).
     The fan-made built-in parts (CandyArcade, Stickman, CandyNights, neoarc's menu songs) are allowed, except a file of
     theirs that equals a file elsewhere in the original data (a CandyArcade jingle that is SMB's own): that is a row too.
  4. by name: a picture or sound under Base/ whose path (from Resources/ on) is a path of the original data that is not
     an allowed part, with other content: our replacement sounds keep the original names on purpose, so each such file
     must be listed in --allow (reviewed: "made by tools/audio/...").
--allow: one path pattern per line (fnmatch, "#" comments), the reason after " # ". A "named like" row whose base path
matches is shown as allowed, not counted; a line starting "content:" excuses every kind of row (a reviewed exception). Also: every file must be under 2 GB (GitHub's limit per release file). --sums writes
SHA256SUMS.txt (sha256sum format). Exit 1 and a list of what was found when anything fails (gate: 0 rows).
"""
import argparse
import fnmatch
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
IMAGES = ('.png', '.bmp')
AUDIO = ('.ogg', '.mp3', '.wav')
# Nintendo / console formats and ROM images: never in a base package, whatever they hold. (Our own release formats, .cia
# .3dsx .rpx .wuhb .dol, are the packages themselves and are not looked for inside.)
NINTENDO_EXT = ('.szs', '.sarc', '.msbt', '.msbp', '.bfres', '.bntx', '.bflyt', '.bflan', '.bflim', '.bclim', '.bcstm',
                '.bfstm', '.brstm', '.bcwav', '.bfwav', '.bwav', '.bwar', '.bars', '.byml', '.byaml', '.bcsv', '.bcmdl',
                '.nsp', '.xci', '.nca', '.nds', '.3ds', '.nes', '.fds', '.smc', '.sfc', '.gb', '.gbc', '.gba', '.n64',
                '.z64', '.v64', '.wad', '.wbfs', '.rvz', '.gcm', '.iso')
GITHUB_MAX = 2 * 1024 ** 3
NEOARC_MENU_SONGS = {'title.ogg', 'title.bgm', 'characterselect.ogg', 'characterselect.bgm', 'stagelist.ogg',
                     'stagelist.bgm', 'creditsmenu.mp3', 'creditsmenu.bgm'}
BASE_STYLES = {'candyarcade', 'stickman'}
BASE_STAGES = {'candynights'}
CACHE_VERSION = 2
DHASH_MAX = 4      # of 64 bits, each direction: a re-saved / recoloured copy is 0-3, other art is far off
AUDIO_BER = 0.15   # bit error rate of the fingerprints: a re-encode is ~0.05, two different sounds 0.35-0.55 (two
                   # synthesized noise bursts can come near 0.2)
AUDIO_LEN = 0.06   # seconds (or 2 %) the lengths may differ: a copy keeps its length, encoder padding aside
AUDIO_SR = 11025
AUDIO_SECONDS = 20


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


def neoarc_song(rel):
    p = rel.replace('\\', '/').lower().split('/')
    return len(p) >= 2 and p[-2] == 'bgm' and p[-1] in NEOARC_MENU_SONGS


def resources_path(rel):
    """The path from Resources/ on, lower case ('resources/sound/jump.wav'), or None."""
    p = rel.replace('\\', '/').lower().split('/')
    return '/'.join(p[p.index('resources'):]) if 'resources' in p else None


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
    if low[-1].endswith(NINTENDO_EXT):
        return 'a Nintendo / console file format (%s)' % os.path.splitext(low[-1])[1]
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


# ---------------------------------------------------------------------------------------------------------------- hashes

def archive_problem(rel):
    """Check game data below platform wrappers without treating APK resources or app binaries as data."""
    parts = rel.replace('\\', '/').split('/')
    for i, part in enumerate(parts[:-1]):
        key = part.lower()
        if key in ('base', 'ours', 'data'):
            return path_problem('/'.join(parts[i:]))
        if key in ('gamethemes', 'styles', 'styles.disabled', 'map'):
            return path_problem('Base/' + '/'.join(parts[i:]))
    return path_problem(parts[-1])


def _image(data):
    try:
        from PIL import Image
        im = Image.open(io.BytesIO(data))
        im.load()
        return im.convert('RGBA')
    except Exception:
        return None


def pixel_hash_of(im):
    return hashlib.sha1(struct.pack('<II', *im.size) + im.tobytes()).hexdigest()


def pixel_hash(data):
    im = _image(data)
    return pixel_hash_of(im) if im is not None else None


def dhashes(im):
    """(horizontal, vertical) 64-bit difference hashes of the picture's luminance over a mid-grey backdrop (transparent
    pixels count as grey), or None for pictures too small or too flat to say anything (a one-colour tile)."""
    import numpy as np
    from PIL import Image
    w, h = im.size
    if w < 8 or h < 8:
        return None
    a = np.asarray(im, dtype=np.float32)
    alpha = a[..., 3:4] / 255.0
    rgb = a[..., :3] * alpha + 128.0 * (1.0 - alpha)
    lum = (rgb[..., 0] * 0.299 + rgb[..., 1] * 0.587 + rgb[..., 2] * 0.114).astype(np.uint8)
    g = Image.fromarray(lum)
    hx = np.asarray(g.resize((9, 8), Image.BILINEAR), dtype=np.int16)
    hy = np.asarray(g.resize((8, 9), Image.BILINEAR), dtype=np.int16)
    if hx.std() < 6.0:
        return None
    bx = (hx[:, 1:] > hx[:, :-1]).flatten()
    by = (hy[1:, :] > hy[:-1, :]).flatten()
    return (int(''.join('1' if v else '0' for v in bx), 2), int(''.join('1' if v else '0' for v in by), 2))


def audio_fingerprint(data):
    """(seconds, hex of 16-bit frame words) of a sound: log band-energy differences across frequency, frame by frame, of
    the first 20 s, mono. Loudness, encoder and sample rate do not change it. None when unreadable, silent or under 4
    frames."""
    try:
        import numpy as np
        import soundfile as sf
        x, sr = sf.read(io.BytesIO(data), dtype='float32', always_2d=True)
    except Exception:
        return None
    if not len(x):
        return None
    seconds = len(x) / float(sr)
    x = x.mean(axis=1)[: int(sr * AUDIO_SECONDS)]
    if float(np.sqrt(np.mean(x * x))) < 1e-4:
        return None
    # Frames of the same length in time (~93 ms, half overlapping) at the file's own rate, bands in Hz: no resampling
    # (which would fold the harmonics above the new Nyquist into the bands).
    frame = max(64, int(round(sr * 1024.0 / AUDIO_SR)))
    hop = frame // 2
    if len(x) < frame + 4 * hop:
        return None
    win = np.hanning(frame).astype(np.float32)
    nfr = 1 + (len(x) - frame) // hop
    frames = np.stack([x[i * hop:i * hop + frame] * win for i in range(nfr)])
    spec = np.abs(np.fft.rfft(frames, axis=1)) ** 2
    freqs = np.fft.rfftfreq(frame, 1.0 / sr)
    edges = np.geomspace(300.0, 5000.0, 18)
    bands = np.stack([spec[:, (freqs >= edges[i]) & (freqs < edges[i + 1])].sum(axis=1) for i in range(17)], axis=1)
    # Each frame's spectral slope, band by band (log energy, floored so empty bands compare equal): one 16-bit word a
    # frame. Re-encoded / resampled / louder copies differ in ~5 % of the bits, different sounds in 35-55 %.
    logb = np.log(bands + bands.max() * 1e-4 + 1e-12)
    bits = logb[:, :-1] > logb[:, 1:]
    words = (bits * (1 << np.arange(16))).sum(axis=1).astype(np.uint16)
    return [round(seconds, 3), words.tobytes().hex()]


def audio_match(fp, refs_by_tenth):
    """The reference path whose fingerprint is within AUDIO_BER of `fp` at a length within AUDIO_LEN (or 2 %), or None."""
    import numpy as np
    sec, hexw = fp
    a = np.frombuffer(bytes.fromhex(hexw), dtype=np.uint16)
    tenth = int(round(sec * 10))
    tol = max(AUDIO_LEN, 0.02 * sec)
    span = int(tol * 10) + 1
    best = None
    for t in range(tenth - span, tenth + span + 1):
        for rsec, rw, rel in refs_by_tenth.get(t, ()):
            n = min(len(a), len(rw))
            if n < 4 or abs(rsec - sec) > tol:
                continue
            diff = np.bitwise_xor(a[:n], rw[:n])
            ber = np.unpackbits(diff.view(np.uint8)).sum() / (16.0 * n)
            if ber < AUDIO_BER and (best is None or ber < best[0]):
                best = (ber, rel)
    return best


def media_record(name, b):
    """[sha1, pixel hash, dhx, dhy, w, h, audio fingerprint] of one media file (None where it does not apply)."""
    low = name.lower()
    rec = [hashlib.sha1(b).hexdigest(), None, None, None, None, None, None]
    if low.endswith(IMAGES):
        im = _image(b)
        if im is not None:
            rec[1] = pixel_hash_of(im)
            dh = dhashes(im)
            if dh:
                rec[2], rec[3] = '%016x' % dh[0], '%016x' % dh[1]
            rec[4], rec[5] = im.size
    elif low.endswith(AUDIO):
        rec[6] = audio_fingerprint(b)
    return rec


# ------------------------------------------------------------------------------------------------------------ references

def iter_container(path, blob=None):
    """(entry path, bytes) of the media in a zip or MVRPACK1 file."""
    if blob is None:
        blob = open(path, 'rb').read()
    pack = read_pack(blob)
    if pack is not None:
        for p, b in pack:
            if b is not None and p.lower().endswith(MEDIA):
                yield p, b
        return
    if blob[:4] == b'PK\x03\x04':
        try:
            z = zipfile.ZipFile(io.BytesIO(blob))
        except zipfile.BadZipFile:
            return
        for info in z.infolist():
            if not info.is_dir() and info.filename.lower().endswith(MEDIA):
                yield info.filename, z.read(info)


def iter_references(play, refs):
    """(rel, cache key or container stamp, is a container, loader) of every original media file: play/Data, then each --ref (folder, zip, .mvrpack)."""
    roots = [(os.path.join(play, 'Data'), os.path.normpath(play))] if play else []
    for r in refs:
        roots.append((r, os.path.dirname(os.path.normpath(r))))
    for root, base in roots:
        if os.path.isfile(root):
            files = [root]
        else:
            files = []
            for dp, dn, fn in os.walk(root):
                dn.sort()
                files += [os.path.join(dp, f) for f in sorted(fn)]
        for full in files:
            low = full.lower()
            rel = os.path.relpath(full, base).replace('\\', '/')
            st = os.stat(full)
            stamp = '%d|%d' % (st.st_size, int(st.st_mtime))
            if low.endswith(MEDIA):
                yield rel, rel + '|' + stamp, False, (lambda f=full: open(f, 'rb').read())
            elif low.endswith(('.zip', '.mvrpack', '.pak')):
                # A container: its entries are cached under the container's stamp, read once on a cache miss.
                yield rel, stamp, True, (lambda f=full, r=rel, s=stamp: [(r + '::' + p, r + '::' + p + '|' + s, b)
                                                                         for p, b in iter_container(f)])


class Originals:
    """Every original media file's hashes, with the path of one copy for the report."""

    def __init__(self):
        self.out = {}      # sha1 / pixel hash -> a path that is not an allowed part (Nintendo)
        self.ok = {}       # the same for allowed parts (the fan-made built-in style / stages, neoarc's songs)
        self.names = {}    # resources path -> a non-allowed path that has it
        self.dh = {}       # (w, h) -> [(dhx, dhy, path)] of non-allowed pictures
        self.audio = {}    # tenths of a second -> [(seconds, words, path)] of non-allowed sounds
        self.count = 0

    def add(self, rel, rec):
        self.count += 1
        allowed = allowed_original(rel)
        table = self.ok if allowed else self.out
        for h in rec[:2]:
            if h:
                table.setdefault(h, rel)
        if allowed:
            return
        rp = resources_path(rel)
        if rp:
            self.names.setdefault(rp, rel)
        if rec[2]:
            self.dh.setdefault((rec[4], rec[5]), []).append((int(rec[2], 16), int(rec[3], 16), rel))
        if rec[6]:
            import numpy as np
            self.audio.setdefault(int(round(rec[6][0] * 10)), []).append(
                (rec[6][0], np.frombuffer(bytes.fromhex(rec[6][1]), dtype=np.uint16), rel))

    def finish(self):
        import numpy as np
        packed = {}
        for size, lst in self.dh.items():
            packed[size] = (np.array([x[0] for x in lst], dtype=np.uint64), np.array([x[1] for x in lst], dtype=np.uint64),
                            [x[2] for x in lst])
        self.dh = packed

    def looks_like(self, rec):
        """A non-allowed picture that looks the same (same size, 2x or half), or None."""
        import numpy as np
        if not rec[2]:
            return None
        hx, hy, w, h = np.uint64(int(rec[2], 16)), np.uint64(int(rec[3], 16)), rec[4], rec[5]
        best = None
        for size in ((w, h), (w * 2, h * 2), (w // 2, h // 2) if w % 2 == 0 and h % 2 == 0 else None):
            if size is None or size not in self.dh:
                continue
            ax, ay, rels = self.dh[size]
            dx = np.unpackbits(np.bitwise_xor(ax, hx).view(np.uint8).reshape(-1, 8), axis=1).sum(axis=1)
            dy = np.unpackbits(np.bitwise_xor(ay, hy).view(np.uint8).reshape(-1, 8), axis=1).sum(axis=1)
            good = np.nonzero((dx <= DHASH_MAX) & (dy <= DHASH_MAX))[0]
            for i in good:
                d = int(dx[i] + dy[i])
                if best is None or d < best[0]:
                    best = (d, rels[i])
        return best


def load_originals(play, refs, cache_path):
    cache = {}
    if cache_path and os.path.isfile(cache_path):
        try:
            c = json.load(open(cache_path, encoding='utf-8'))
            cache = c.get('files', {}) if c.get('version') == CACHE_VERSION else {}
        except Exception:
            cache = {}
    new, orig = {}, Originals()
    for rel, key, container, load in iter_references(play, refs):
        if not container:
            rec = cache.get(key)
            if rec is None:
                rec = media_record(rel, load())
            new[key] = rec
            orig.add(rel, rec)
            continue
        # A container: use the cache when every entry of this container stamp is there (prefix match), else read it.
        stamp_keys = [k for k in cache if k.startswith(rel + '::') and k.endswith('|' + key)]
        if stamp_keys:
            for k in stamp_keys:
                new[k] = cache[k]
                orig.add(k.rsplit('|', 2)[0], cache[k])
            continue
        for erel, ekey, b in load():
            rec = media_record(erel, b)
            new[ekey] = rec
            orig.add(erel, rec)
    if cache_path:
        os.makedirs(os.path.dirname(cache_path) or '.', exist_ok=True)
        with open(cache_path, 'w', encoding='utf-8') as fh:
            json.dump({'version': CACHE_VERSION, 'files': new}, fh)
    orig.finish()
    return orig


# ------------------------------------------------------------------------------------------------------------ the check

def read_pack(blob):
    """Entries of an MVRPACK1 pack at the end of `blob`: [(path, bytes)], or None when it has no pack."""
    if len(blob) < 32 or blob[-8:] != b'MVRPACK1':
        return None
    start, index_off, index_len = struct.unpack('<QQQ', blob[-32:-8])
    idx = blob[index_off:index_off + index_len]
    n = struct.unpack_from('<I', idx, 0)[0]
    pos, entries = 4, []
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
    return entries


class Check:
    def __init__(self, orig, allow):
        self.orig, self.allow = orig, allow
        self.problems, self.allowed = [], []

    def row(self, label, path, why, name_only=False):
        p = path.replace('\\', '/')
        for pat, reason, content in self.allow:
            if (name_only or content) and fnmatch.fnmatch(p.lower(), pat):
                self.allowed.append('%s: %s (allowed: %s)' % (label, why, reason))
                return
        self.problems.append('%s: %s' % (label, why))

    def blob(self, name, blob, depth=0, member=None):
        pack = read_pack(blob)
        if pack is not None:
            for path, b in pack:
                why = path_problem(path)
                if why:
                    self.row(name + ' :: ' + path, path, why)
                if b is not None:
                    self.media(name + ' :: ' + path, path, b)
            return
        if blob[:4] == b'PK\x03\x04':
            if depth >= 4:
                self.problems.append(name + ': archive nesting too deep to audit')
                return
            try:
                z = zipfile.ZipFile(io.BytesIO(blob))
            except zipfile.BadZipFile:
                self.problems.append(name + ': unreadable archive')
                return
            for info in z.infolist():
                if info.is_dir():
                    continue
                label = name + ' :: ' + info.filename
                why = archive_problem(info.filename)
                if why:
                    self.row(label, info.filename, why)
                self.blob(label, z.read(info), depth + 1, info.filename)
            return
        self.media(name, member or name, blob)

    def folder(self, root):
        """A base play folder (what -Base unpacks to): every file by its path from the folder, packs inside read too."""
        for dp, dn, fn in os.walk(root):
            dn.sort()
            for f in sorted(fn):
                full = os.path.join(dp, f)
                rel = os.path.relpath(full, root).replace('\\', '/')
                why = path_problem(rel)
                if why:
                    self.row(os.path.basename(root) + ' :: ' + rel, rel, why)
                b = open(full, 'rb').read()
                if read_pack(b) is not None or b[:4] == b'PK\x03\x04':
                    self.blob(os.path.basename(root) + ' :: ' + rel, b)
                else:
                    self.media(os.path.basename(root) + ' :: ' + rel, rel, b)

    def media(self, label, path, b):
        if not path.lower().endswith(MEDIA):
            return
        o = self.orig
        rec = media_record(path, b)
        for h, what in ((rec[0], 'the same file as'), (rec[1], 'the same picture as')):
            if h and h in o.out:
                also = (' (also the allowed %s)' % o.ok[h]) if h in o.ok else ''
                if h in o.ok and neoarc_song(o.ok[h]):
                    return  # neoarc's own menu song, copied into a style's BGM somewhere
                self.row(label, path, '%s %s%s' % (what, o.out[h], also))
                return
        if (rec[0] in o.ok) or (rec[1] and rec[1] in o.ok):
            return  # an allowed part, byte or pixel exact: its look-alikes are itself
        m = o.looks_like(rec)
        if m:
            self.row(label, path, 'looks like %s (dHash distance %d)' % (m[1], m[0]))
            return
        if rec[6]:
            a = audio_match(rec[6], o.audio)
            if a:
                self.row(label, path, 'sounds like %s (fingerprint bit errors %.0f %%)' % (a[1], a[0] * 100))
                return
        rp = resources_path(path)
        low = path.replace('\\', '/').lower()
        if rp and low.startswith('base/') and rp in o.names and path.lower().endswith(IMAGES + AUDIO):
            self.row(label, path, 'named like %s (other content: list it in --allow once reviewed)' % o.names[rp],
                     name_only=True)


def read_allow(path):
    out = []
    if not path or not os.path.isfile(path):
        return out
    with open(path, encoding='utf-8') as fh:
        for ln in fh:
            ln = ln.rstrip('\n')
            if not ln.strip() or ln.lstrip().startswith('#'):
                continue
            pat, _, reason = ln.partition(' # ')
            pat = pat.strip()
            content = pat.lower().startswith('content:')  # also excuses content / path rows, not only "named like"
            if content:
                pat = pat[len('content:'):].strip()
            out.append((pat.replace('\\', '/').lower(), reason.strip() or 'reviewed', content))
    return out


def main():
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('--play', required=True, help="the play folder: its Data is the original data")
    ap.add_argument('--ref', action='append', default=[], help='more original data: a folder, zip or .mvrpack (repeat)')
    ap.add_argument('--allow', default=os.path.join(os.path.dirname(os.path.abspath(__file__)), 'base_audit_allow.txt'))
    ap.add_argument('--sums')
    ap.add_argument('--cache')
    ap.add_argument('files', nargs='+')
    a = ap.parse_args()
    problems_pre = []
    for f in a.files:
        if os.path.isfile(f) and os.path.getsize(f) >= GITHUB_MAX:
            problems_pre.append('%s: %.2f GB, GitHub takes files under 2 GB' % (f, os.path.getsize(f) / 1024 ** 3))
    refs = [r for r in a.ref if os.path.exists(r)]
    for r in a.ref:
        if r not in refs:
            print('note: no reference at %s (skipped)' % r)
    orig = load_originals(a.play, refs, a.cache)
    print('original data: %d media files (play folder + %d extra reference(s)), %d look-alike pictures, %d sounds'
          % (orig.count, len(refs), sum(len(v[2]) for v in orig.dh.values()), sum(len(v) for v in orig.audio.values())))
    chk = Check(orig, read_allow(a.allow))
    chk.problems += problems_pre
    for f in a.files:
        if os.path.isdir(f):
            chk.folder(f)
        else:
            why = archive_problem(os.path.basename(f))
            if why:
                chk.row(f, os.path.basename(f), why)
            chk.blob(os.path.basename(f), open(f, 'rb').read())
    if a.sums:
        with open(a.sums, 'w', encoding='utf-8', newline='\n') as fh:
            for f in a.files:
                if not os.path.isfile(f):
                    continue
                h = hashlib.sha256()
                with open(f, 'rb') as src:
                    for chunk in iter(lambda: src.read(1 << 20), b''):
                        h.update(chunk)
                fh.write('%s  %s\n' % (h.hexdigest(), os.path.basename(f)))
        print('wrote', a.sums)
    if chk.allowed:
        print('%d allowed row(s) (%s)' % (len(chk.allowed), a.allow))
    if chk.problems:
        print('BASE RELEASE CHECK FAILED: %d problem(s)' % len(chk.problems))
        for p in chk.problems[:300]:
            print('  ' + p)
        if len(chk.problems) > 300:
            print('  ... %d more' % (len(chk.problems) - 300))
        sys.exit(1)
    print('base release check: %d item(s) OK, no original data inside' % len(a.files))


if __name__ == '__main__':
    main()
