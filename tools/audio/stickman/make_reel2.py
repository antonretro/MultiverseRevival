"""Listening reel for batch 2 -> out/stickman_batch2_reel.mp3 (loops: excerpt + loop-seam demo; jingles; 16 SFX, 0.5 s gaps)"""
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
for name, secs, (b, e) in [("Castle", 24, (3840, 65280)), ("Underwater", 24, (2400, 60000)),
                           ("Starman", 14, (1500, 25500)), ("PSwitch", 14.4, (1600, 14400))]:
    x = decode(os.path.join(G, "BGM", name + ".ogg"))
    parts += [fade(x[:int(secs * SR)]), gap(0.6), loop_demo(x, b, e, 4.0, 4.0), gap(1.0)]
for name in ["HurryUp", "HitGoalPost", "HitGoalBox", "HitGoalOrb", "CastleComplete", "GameOver"]:
    parts += [decode(os.path.join(G, "BGM", name + ".ogg")), gap(1.0)]
for n in ["ItemPop", "PowerDown", "Kicked", "HitBlock", "BreakBlock", "ThrowFireball", "Vine", "SwimJump", "JumpSpin",
          "Pause", "CheckPoint", "DoorOpen", "DoorClose", "Cannon", "FlagDown", "Clock"]:
    x, r = read_wav(os.path.join(G, "Sound", n + ".wav"))
    parts += [np.repeat(x, 2, 1) * 0.6, gap(0.5)]
reel = np.concatenate(parts)
tmp = os.path.join(OUTD, "_reel2.wav")
write_wav(tmp, reel)
mp3 = os.path.join(OUTD, "stickman_batch2_reel.mp3")
subprocess.run(["ffmpeg", "-hide_banner", "-loglevel", "error", "-y", "-i", tmp, "-ar", "44100", "-b:a", "192k",
                "-metadata", "title=Stickman style - batch 2 (SNES style)", mp3], check=True)
os.remove(tmp)
print(mp3, round(len(reel) / SR, 1), "s")
