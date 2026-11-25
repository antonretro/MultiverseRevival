"""Prepare songs for the Multiverse Revival music library (engine/audio/MusicLibrary.h).

Usage: python -I tools/music/prepare_library.py <Music folder> [--force]

For every song under <Music folder>/<Game>/:
  * .wav / .aif / .aiff -> .ogg (Vorbis q5, ffmpeg); the original is removed from the library folder.
  * songs without loop points (no .bgm sidecar, no LOOPSTART tag, not a MIDI) get a .bgm sidecar with a loop found the
    same way the game finds one (MusicLibrary.cpp findLoop: 8-band log energy per 50 ms hop, the best-matching pair of
    8 s stretches at least 10 s apart that ends late, then a sample-exact end by cross-correlation), marked "Auto".
Prints one line per song: loop and quality (1 = the two stretches match exactly; < 0.25 = no loop found).
Needs ffmpeg on PATH, numpy and scipy. The game does the same search itself for songs that lack loop points, but
songs packed into the one-file game cannot save the result, so bundled songs are prepared here.
"""
import json
import os
import subprocess
import sys

import numpy as np
from scipy.signal import lfilter

RATE = 44100
AUDIO = ('.ogg', '.mp3', '.wav', '.aif', '.aiff')


def decode(path):
    raw = subprocess.run(['ffmpeg', '-v', 'error', '-i', path, '-f', 's16le', '-ac', '2', '-ar', str(RATE), '-'],
                         check=True, capture_output=True).stdout
    return np.frombuffer(raw, dtype=np.int16).reshape(-1, 2)


def find_loop(pcm, rate=RATE):
    frames = len(pcm)
    if frames < rate * 20:
        return None
    hop = max(rate // 20, frames // 6000)
    n = frames // hop
    x = pcm[: n * hop].astype(np.float64).mean(axis=1) / 32768.0
    cuts = [100, 200, 400, 800, 1600, 3200, 6400]
    lps = []
    for c in cuts:
        a = 1.0 - np.exp(-2 * np.pi * c / rate)
        lps.append(lfilter([a], [1, -(1 - a)], x))
    bands = [lps[0]] + [lps[i] - lps[i - 1] for i in range(1, len(lps))] + [x - lps[-1]]
    e = np.stack([(b.reshape(n, hop) ** 2).sum(axis=1) for b in bands], axis=1)
    loud = e.sum(axis=1) / hop
    feat = np.log10(1e-9 + e / hop).astype(np.float32)
    idx = np.arange(0, n, 7)
    typ = []
    for i in idx:
        js = np.arange(i + n // 3, n, 997)
        if len(js):
            typ.append(np.abs(feat[js] - feat[i]).sum(axis=1))
    typical = float(np.concatenate(typ).mean()) if typ else 1.0
    quiet = loud.max() * 1e-3
    hop_sec = hop / rate
    w = min(int(8.0 / hop_sec), n // 4)
    min_lag = max(int(10.0 / hop_sec), w)
    best = (1e30, -1, -1)
    q = (loud < quiet).astype(np.int32)
    qc = np.concatenate([[0], np.cumsum(q)])
    for lag in range(min_lag, n - w + 1):
        m = n - lag
        d = np.abs(feat[:m] - feat[lag:]).sum(axis=1)
        c = np.concatenate([[0.0], np.cumsum(d)])
        sums = c[w:m + 1] - c[: m - w + 1]
        quiet_cnt = qc[w:m + 1] - qc[: m - w + 1]
        i = np.arange(m - w + 1)
        b = i + lag
        score = sums / w * (1.0 + 0.25 * (1.0 - b / n) + 0.05 * i / n)
        score[quiet_cnt > w // 4] = 1e30
        k = int(np.argmin(score))
        if score[k] < best[0]:
            best = (float(score[k]), k, k + lag)
    score, a, b = best
    if a < 0:
        return None
    quality = max(0.0, min(1.0, 1.0 - score / typical))
    if quality < 0.25:
        return None, None, quality
    mono = pcm.astype(np.float64).mean(axis=1)
    a0 = a * hop
    length = min(rate // 2, frames - b * hop - hop - 1)
    if length < rate // 10:
        return None, None, quality
    ref = mono[a0:a0 + length]

    def corr(off, stride):
        y = mono[off:off + length:stride]
        xx = ref[::stride]
        den = np.sqrt((xx * xx).sum() * (y * y).sum())
        return (xx * y).sum() / den if den > 0 else 0.0

    best_off, best_c = b * hop, -2.0
    for off in range(max(a0 + 1, b * hop - hop), min(b * hop + hop, frames - length - 1) + 1, 8):
        cc = corr(off, 4)
        if cc > best_c:
            best_c, best_off = cc, off
    for off in range(best_off - 8, best_off + 9):
        if off <= a0 or off + length >= frames:
            continue
        cc = corr(off, 1)
        if cc > best_c:
            best_c, best_off = cc, off
    return a0, best_off, quality


def ogg_has_loop_tag(path):
    with open(path, 'rb') as f:
        head = f.read(1 << 16).upper()
    return b'LOOPSTART=' in head


def main():
    if len(sys.argv) < 2:
        print(__doc__)
        return 2
    root = sys.argv[1]
    force = '--force' in sys.argv
    for game in sorted(os.listdir(root)):
        gdir = os.path.join(root, game)
        if not os.path.isdir(gdir) or game.lower() == 'soundfonts':
            continue
        for name in sorted(os.listdir(gdir)):
            path = os.path.join(gdir, name)
            stem, ext = os.path.splitext(name)
            ext = ext.lower()
            if ext in ('.wav', '.aif', '.aiff'):
                out = os.path.join(gdir, stem + '.ogg')
                subprocess.run(['ffmpeg', '-v', 'error', '-y', '-i', path, '-vn', '-c:a', 'libvorbis', '-q:a', '5', out],
                               check=True)
                os.remove(path)
                print(f'{game}/{name}: converted to OGG ({os.path.getsize(out) // 1024} KB)')
                path, ext = out, '.ogg'
            if ext not in AUDIO:
                continue
            side = os.path.join(gdir, stem + '.bgm')
            if not force and (os.path.exists(side) or (ext == '.ogg' and ogg_has_loop_tag(path))):
                continue
            pcm = decode(path)
            res = find_loop(pcm)
            meta = {}
            if os.path.exists(side):
                with open(side, encoding='utf-8') as f:
                    meta = json.load(f)
            if res and res[0] is not None:
                a, b, quality = res
                meta.update({'LoopBegin': int(a * 1000 // RATE), 'LoopEnd': int(b * 1000 // RATE), 'Auto': True})
                with open(side, 'w', encoding='utf-8') as f:
                    json.dump(meta, f, indent=1)
                print(f'{game}/{stem}: loop {a / RATE:.2f}..{b / RATE:.2f} s of {len(pcm) / RATE:.1f} s, quality {quality:.2f}')
            else:
                q = res[2] if res else 0.0
                print(f'{game}/{stem}: no good loop (quality {q:.2f}); the whole song loops')
    return 0


if __name__ == '__main__':
    sys.exit(main())
