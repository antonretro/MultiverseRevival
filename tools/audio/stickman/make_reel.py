"""Listening reel for batch 1: Overworld (26 s + loop-seam demo), Underground (24 s + seam demo), LevelComplete,
Die, then each SFX with 0.5 s gaps. -> out/stickman_batch1_reel.mp3"""
import os, subprocess, sys
import numpy as np
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from snesmusic import decode, read_wav, write_wav, SR

OUTD = os.path.join(os.path.dirname(HERE), "out")
G = os.path.join(OUTD, "GameThemes", "Stickman")
gap = lambda s: np.zeros((int(s * SR), 2))


def fade(x, a=0.0, b=1.0):
    x = x.copy()
    if a: n = int(a * SR); x[:n] *= np.linspace(0, 1, n)[:, None]
    if b: n = int(b * SR); x[-n:] *= np.linspace(1, 0, n)[:, None]
    return x


def loop_demo(x, begin_ms, end_ms, pre=5.0, post=5.0):
    b, e = int(begin_ms * SR / 1000), int(end_ms * SR / 1000)
    return fade(np.concatenate([x[e - int(pre * SR):e], x[b:b + int(post * SR)]]), 0.5, 1.0)


parts = []
ow = decode(os.path.join(G, "BGM", "Overworld.ogg"))
parts += [fade(ow[:int(26 * SR)]), gap(0.6), loop_demo(ow, 3200, 67200), gap(1.0)]
ug = decode(os.path.join(G, "BGM", "Underground.ogg"))
parts += [fade(ug[:int(24 * SR)]), gap(0.6), loop_demo(ug, 3750, 63750), gap(1.0)]
parts += [decode(os.path.join(G, "BGM", "LevelComplete.ogg")), gap(1.0)]
die, _ = read_wav(os.path.join(G, "Sound", "Die.wav"))
parts += [die, gap(1.0)]
for n in ["JumpSmall", "JumpBig", "Pressed", "Coin", "PowerUp", "1UP", "PipeEnter"]:
    x, r = read_wav(os.path.join(G, "Sound", n + ".wav"))
    assert r == SR
    if x.shape[1] == 1: x = np.repeat(x, 2, 1) * 0.6   # SFX at a game-like level next to the music
    parts += [x, gap(0.5)]
reel = np.concatenate(parts)
tmp = os.path.join(OUTD, "_reel.wav")
write_wav(tmp, reel)
mp3 = os.path.join(OUTD, "stickman_batch1_reel.mp3")
subprocess.run(["ffmpeg", "-hide_banner", "-loglevel", "error", "-y", "-i", tmp, "-ar", "44100", "-b:a", "192k",
                "-metadata", "title=Stickman style - batch 1 (SNES style)", mp3], check=True)
os.remove(tmp)
print(mp3, round(len(reel) / SR, 1), "s")
