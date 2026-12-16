"""Seeded test of tools/check_base_release.py (the Beta 7 base audit): a fake play folder with "original" pictures and
sounds, a base folder with one planted copy of each kind (bytes, pixels, a look-alike, a 2x upscale, a re-encoded louder
sound, a Nintendo file type, a style that is not built in, a same-named file) and clean files of our own. Every planted
file must be a row, no clean file may be one, an --allow line must move its row to "allowed", a .mvrpack --ref counts.

  python -I tests/check_base_release_test.py      (exit 0 = passed)
"""
import io
import os
import struct
import subprocess
import sys
import tempfile
import zlib

import numpy as np
import soundfile as sf
from PIL import Image

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
TOOL = os.path.join(REPO, 'tools', 'check_base_release.py')
rng = np.random.default_rng(7)


def sprite(seed, size=(32, 32)):
    r = np.random.default_rng(seed)
    a = np.zeros((size[1], size[0], 4), np.uint8)
    blocks = r.integers(0, 255, (size[1] // 4, size[0] // 4, 3), dtype=np.uint8)
    a[..., :3] = np.kron(blocks, np.ones((4, 4, 1), np.uint8))
    a[..., 3] = 255
    return Image.fromarray(a, 'RGBA')


def png_bytes(im, **kw):
    b = io.BytesIO()
    im.save(b, 'PNG', **kw)
    return b.getvalue()


def tune(seed, seconds=1.5, sr=22050):
    r = np.random.default_rng(seed)
    t = np.arange(int(seconds * sr)) / sr
    notes = r.choice([262, 294, 330, 349, 392, 440, 494, 523], 12)
    seg = len(t) // len(notes)
    x = np.zeros_like(t)
    for i, f in enumerate(notes):
        s = slice(i * seg, (i + 1) * seg)
        x[s] = 0.4 * np.sign(np.sin(2 * np.pi * f * t[s]))  # a square-wave chiptune
    return x.astype(np.float32), sr


def wav_bytes(x, sr, fmt='WAV', subtype=None):
    b = io.BytesIO()
    sf.write(b, x, sr, format=fmt, subtype=subtype)
    return b.getvalue()


def write(path, data):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, 'wb') as fh:
        fh.write(data)


def write_pack(path, entries):
    """A stored MVRPACK1 file (tools/make_pack.py layout) of {path: bytes}."""
    body, index = b'', struct.pack('<I', len(entries))
    for p, b in entries.items():
        pb = p.encode('utf-8')
        index += struct.pack('<H', len(pb)) + pb + struct.pack('<QQQB', len(body), len(b), len(b), 0)
        body += b
    start = 0
    blob = body + index
    blob += struct.pack('<QQQ', start, len(body), len(index)) + b'MVRPACK1'
    write(path, blob)


def main():
    tmp = tempfile.mkdtemp(prefix='mvr_base_audit_')
    play = os.path.join(tmp, 'play')
    nin = os.path.join(play, 'Data', 'Demo 2.1', 'Resources')
    goomba, block, coin = sprite(1), sprite(2), sprite(3, (16, 16))
    write(os.path.join(nin, 'Sprite', 'Goomba.png'), png_bytes(goomba))
    write(os.path.join(nin, 'Sprite', 'Block.png'), png_bytes(block))
    write(os.path.join(nin, 'Sprite', 'Coin.png'), png_bytes(coin))
    jump, jsr = tune(11)
    write(os.path.join(nin, 'Sound', 'Jump.wav'), wav_bytes(jump, jsr))
    star, ssr = tune(12, 3.0)
    write(os.path.join(nin, 'BGM', 'Starman.ogg'), wav_bytes(star, ssr, 'OGG', 'VORBIS'))
    # The allowed fan style, with one jingle that is a Nintendo sound (the coordinator's CandyArcade rule).
    ca = os.path.join(play, 'Data', 'v7.8', 'Resources', 'GameThemes', 'CandyArcade')
    gato = sprite(20)
    write(os.path.join(ca, 'Sprite', 'Gato.png'), png_bytes(gato))
    write(os.path.join(ca, 'Sound', 'Jump.wav'), wav_bytes(jump, jsr))
    # An extra reference: a built theme pack holding one more Nintendo picture.
    shell = sprite(30)
    refpack = os.path.join(tmp, 'packs', 'SMB3-1.0.mvrpack')
    write_pack(refpack, {'Data/v7.8/Resources/GameThemes/SMB3/Sprite/Shell.png': png_bytes(shell)})

    base = os.path.join(tmp, 'base')
    R = os.path.join(base, 'Base', 'Resources')
    planted = {
        'Base/Resources/Sprite/a_bytes.png': png_bytes(goomba),
        'Base/Resources/Sprite/b_pixels.png': png_bytes(block, optimize=True, compress_level=9),
        'Base/Resources/Sprite/c_lookalike.png': None,
        'Base/Resources/Sprite/d_upscaled.png': png_bytes(goomba.resize((64, 64), Image.NEAREST)),
        'Base/Resources/Sound/e_louder.ogg': wav_bytes(np.clip(jump * 1.6, -1, 1), jsr, 'OGG', 'VORBIS'),
        'Base/Resources/BGM/f_resampled.wav': None,
        'Ours/Resources/Sprite/g_from_pack.png': png_bytes(shell),
        'Base/Resources/GameThemes/CandyArcade/Sound/h_candy_jump.wav': wav_bytes(jump, jsr),
        'Base/Resources/Misc/i_model.szs': b'Yaz0' + b'\0' * 12,
        'Base/Resources/GameThemes/SMB3/Sprite/j_style.png': png_bytes(sprite(40)),
        'Base/Resources/Sprite/Coin.png': png_bytes(sprite(41, (16, 16))),   # k: named like the original
    }
    look = np.asarray(block).copy()
    look[..., 0] = np.clip(look[..., 0].astype(int) + 18, 0, 255)          # recoloured
    look[3, 5, :3] = [255, 0, 255]                                       # and one pixel touched
    planted['Base/Resources/Sprite/c_lookalike.png'] = png_bytes(Image.fromarray(look, 'RGBA'))
    x44 = np.interp(np.linspace(0, len(star) - 1, len(star) * 2), np.arange(len(star)), star).astype(np.float32)
    planted['Base/Resources/BGM/f_resampled.wav'] = wav_bytes(x44 * 0.5, ssr * 2)
    clean = {
        'Base/Resources/Sprite/ours_hero.png': png_bytes(sprite(50)),
        'Base/Resources/Sprite/ours_tile.png': png_bytes(sprite(51, (16, 16))),
        'Base/Resources/Sound/ours_pop.wav': wav_bytes(tune(52)[0], 22050),
        'Base/Resources/BGM/ours_song.ogg': wav_bytes(tune(53, 3.0)[0], 22050, 'OGG', 'VORBIS'),
        'Base/Resources/GameThemes/CandyArcade/Sprite/Gato.png': png_bytes(gato),
        'Base/Resources/Sprite/flat.png': png_bytes(Image.new('RGBA', (16, 16), (90, 140, 200, 255))),
        'data_folders.txt': b'Base\n',
    }
    for rel, b in list(planted.items()) + list(clean.items()):
        write(os.path.join(base, rel), b)

    allow = os.path.join(tmp, 'allow.txt')
    with open(allow, 'w', encoding='utf-8') as fh:
        fh.write('# test\nbase/resources/sprite/coin.png # our own coin, made by the test\n'
                 'base/resources/sprite/a_bytes.png # a plain line never excuses a content match\n')

    def run(extra):
        p = subprocess.run([sys.executable, '-I', TOOL, '--play', play, '--ref', refpack,
                            '--cache', os.path.join(tmp, 'cache.json')] + extra + [base],
                           capture_output=True, text=True)
        return p.returncode, p.stdout + p.stderr

    fails = 0
    for attempt in ('cold', 'cached'):
        code, out = run(['--allow', os.path.join(tmp, 'none.txt')])
        rows = [ln.strip() for ln in out.splitlines() if ln.startswith('  ')]
        if code != 1:
            print('FAIL (%s): exit %d, expected 1\n%s' % (attempt, code, out))
            fails += 1
        for rel in planted:
            if not any((':: ' + rel + ':') in r for r in rows):
                print('FAIL (%s): no row for planted %s' % (attempt, rel))
                fails += 1
        for rel in clean:
            hit = [r for r in rows if (':: ' + rel + ':') in r]
            if hit:
                print('FAIL (%s): clean file flagged: %s' % (attempt, hit[0]))
                fails += 1
        if attempt == 'cold':
            print('\n'.join(rows))
    code, out = run(['--allow', allow])
    rows = ''.join(ln for ln in out.splitlines() if ln.startswith('  '))
    if 'Sprite/Coin.png' in rows or '1 allowed row' not in out:
        print('FAIL: the --allow line did not move Coin.png to allowed\n' + out)
        fails += 1
    if 'Sprite/a_bytes.png' not in rows:
        print('FAIL: a plain --allow line excused a content match (a_bytes.png)\n' + out)
        fails += 1
    # A clean base passes (exit 0).
    cleanbase = os.path.join(tmp, 'cleanbase')
    for rel, b in clean.items():
        write(os.path.join(cleanbase, rel), b)
    p = subprocess.run([sys.executable, '-I', TOOL, '--play', play, '--ref', refpack, '--allow', allow, cleanbase],
                       capture_output=True, text=True)
    if p.returncode != 0:
        print('FAIL: clean base did not pass\n' + p.stdout + p.stderr)
        fails += 1
    print('base audit test: %s (%d planted, %d clean)' % ('passed' if not fails else '%d FAIL' % fails, len(planted),
                                                          len(clean)))
    sys.exit(1 if fails else 0)


if __name__ == '__main__':
    main()
