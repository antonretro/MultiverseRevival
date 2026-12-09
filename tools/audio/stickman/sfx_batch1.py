"""Stickman style, batch 1 sound effects, synthesised from scratch (numpy). 32 kHz mono 16-bit, -1 dBTP.

  JumpSmall / JumpBig  rubber 'boing' up-glide with a pencil swish
  Pressed (+ Stomp)    paper-squash thump
  Coin                 two-strike FM bell, up a fifth
  PowerUp              tremolo swell into a bell chord
  1UP                  'ta-daa' FM horn, up a fourth, sparkle on top
  PipeEnter            tube slide: smooth wobbling down-glide
"""
import os, sys
import numpy as np
from scipy import signal
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from snesmusic import write_wav, true_peak_db, SR

OUT = os.path.join(os.path.dirname(HERE), "out", "GameThemes", "Stickman", "Sound")
os.makedirs(OUT, exist_ok=True)
rng = np.random.default_rng(7)


def t_(dur):
    return np.arange(int(dur * SR)) / SR


def env(n, a=0.003, d=None, curve=4.0):
    """attack (s) then exponential-ish decay to 0 at the end"""
    a_n = max(1, int(a * SR))
    e = np.ones(n)
    e[:a_n] = np.linspace(0, 1, a_n)
    tail = np.linspace(1, 0, n - a_n) ** curve if d is None else np.exp(-np.arange(n - a_n) / (d * SR))
    e[a_n:] = tail
    return e


def osc(freq):
    """phase-accumulating sine for a frequency curve"""
    return np.sin(2 * np.pi * np.cumsum(freq) / SR)


def pulse(freq, width=0.3, bright=6):
    """band-limited-ish pulse: soft clipped sum of a few harmonics"""
    ph = 2 * np.pi * np.cumsum(freq) / SR
    x = sum(np.sin(k * ph) * (np.sin(np.pi * k * width) / k) for k in range(1, bright + 1))
    return x / np.abs(x).max()


def fm_bell(f, dur, index=2.2, ratio=3.5, decay=0.18):
    t = t_(dur)
    mod = np.sin(2 * np.pi * f * ratio * t) * index * np.exp(-t / (decay * 0.6))
    return np.sin(2 * np.pi * f * t + mod) * env(len(t), 0.001, decay)


def noise_band(dur, lo, hi):
    n = rng.standard_normal(int(dur * SR))
    b, a = signal.butter(2, [lo / (SR / 2), hi / (SR / 2)], "band")
    return signal.lfilter(b, a, n)


def lowpass(x, fc):
    b, a = signal.butter(2, fc / (SR / 2))
    return signal.lfilter(b, a, x)


def echo(x, ms=70, fb=0.25, wet=0.3, taps=3):
    D = int(ms / 1000 * SR)
    y = np.concatenate([x, np.zeros(D * taps)])
    out = y.copy()
    for k in range(1, taps + 1):
        out[D * k:] += y[:len(y) - D * k] * wet * fb ** (k - 1)
    return out


def finish(name, x, fade=0.01):
    x = lowpass(x, 13500)
    n = int(fade * SR)
    x[-n:] *= np.linspace(1, 0, n)
    x = x - np.mean(x[:64]) * 0  # keep DC-free shapes (all sources are zero-mean)
    tp = true_peak_db(x[:, None])
    x = x * 10 ** ((-1.0 - tp) / 20)
    write_wav(os.path.join(OUT, name + ".wav"), x)
    return name, len(x) / SR, true_peak_db(x[:, None])


def jump(f0, f1, dur):
    t = t_(dur)
    k = np.clip(t / (dur * 0.55), 0, 1)
    f = f0 * (f1 / f0) ** (1 - (1 - k) ** 2)          # fast up-glide that eases out
    f = f * (1 - 0.06 * np.clip((t - dur * 0.55) / (dur * 0.45), 0, 1))   # small droop at the end: 'boing'
    f = f * (1 + 0.02 * np.sin(2 * np.pi * 22 * t))   # rubbery wobble
    tone = 0.75 * pulse(f, 0.42, 5) + 0.5 * osc(f)
    tone *= env(len(t), 0.002, None, 1.6)
    swish = noise_band(dur, 2500, 7000) * env(len(t), 0.001, 0.025) * 0.35
    return tone + swish


def pressed():
    dur = 0.2
    t = t_(dur)
    f = 170 * (55 / 170) ** np.clip(t / 0.09, 0, 1)
    thump = osc(f) * env(len(t), 0.001, 0.06)
    squish = noise_band(dur, 900, 2600) * env(len(t), 0.002, 0.03) * 0.6
    squeak_f = 1400 * (700 / 1400) ** np.clip(t / 0.05, 0, 1)
    squeak = pulse(squeak_f, 0.5, 4) * env(len(t), 0.001, 0.018) * 0.35
    click = np.zeros(len(t)); click[:40] = np.hanning(80)[:40][::-1] * 0.8
    return thump + squish + squeak + click


def coin():
    a = fm_bell(1318.5, 0.06, 1.8, 3.0, 0.05)             # E6 tick
    b = fm_bell(1975.5, 0.42, 2.4, 3.5, 0.16)             # B6 ring
    b2 = fm_bell(1975.5 * 2.003, 0.3, 0.8, 2.0, 0.07) * 0.25
    x = np.zeros(int(0.48 * SR))
    x[:len(a)] += a * 0.8
    s = int(0.055 * SR)
    x[s:s + len(b)] += b
    x[s:s + len(b2)] += b2
    return echo(x, 64, 0.3, 0.18, 2)


def power_up():
    dur = 0.62
    t = t_(dur)
    f = 260 * (1050 / 260) ** (t / dur) ** 0.8
    trem = 0.6 + 0.4 * np.sin(2 * np.pi * 16 * t)
    swell = (0.6 * pulse(f, 0.25, 6) + 0.4 * osc(f * 1.5)) * trem * np.clip(t / 0.05, 0, 1)
    swell *= np.linspace(0.5, 1, len(t))
    x = np.zeros(int(1.15 * SR))
    x[:len(swell)] += swell * 0.6
    s = int(0.6 * SR)
    for fr, g in [(1046.5, 0.7), (1568.0, 0.55), (2637.0, 0.4)]:   # C6 + G6 + E7 struck together
        bell = fm_bell(fr, 0.55, 1.6, 3.5, 0.2) * g
        x[s:s + len(bell)] += bell
    return echo(x, 90, 0.3, 0.2, 2)


def one_up():
    def horn(f, dur, vib=0.0):
        t = t_(dur)
        ff = f * (1 + vib * np.sin(2 * np.pi * 6 * t) * np.clip((t - 0.08) / 0.1, 0, 1))
        ph = 2 * np.pi * np.cumsum(ff) / SR
        idx = 2.0 * env(len(t), 0.02, 0.15) + 0.6
        return np.sin(ph + idx * np.sin(ph)) * env(len(t), 0.008, None, 1.2)
    a = horn(783.99, 0.11)            # G5
    b = horn(1046.5, 0.5, 0.012)      # C6
    x = np.zeros(int(0.85 * SR))
    x[:len(a)] += a * 0.85
    s = int(0.1 * SR)
    x[s:s + len(b)] += b
    for k, fr in enumerate([2093.0, 3136.0, 2637.0]):  # sparkle C7 G7 E7 (falling, short)
        bell = fm_bell(fr, 0.25, 1.2, 4.0, 0.07) * 0.3
        o = int((0.14 + 0.05 * k) * SR)
        x[o:o + len(bell)] += bell
    return echo(x, 80, 0.3, 0.2, 2)


def pipe():
    dur = 0.5
    t = t_(dur)
    f = 880 * (130 / 880) ** (t / dur) ** 0.7
    wob = 1 + 0.08 * np.sin(2 * np.pi * 28 * t)
    tone = (0.7 * osc(f * wob) + 0.3 * pulse(f * wob, 0.5, 3)) * env(len(t), 0.004, None, 1.3)
    air = lowpass(noise_band(dur, 300, 3000), 2000) * env(len(t), 0.01, None, 2.0) * 0.4
    return tone + air


if __name__ == "__main__":
    res = [finish("JumpSmall", jump(420, 900, 0.21)),
           finish("JumpBig", jump(300, 660, 0.26)),
           finish("Pressed", pressed()),
           finish("Stomp", pressed()),
           finish("Coin", coin()),
           finish("PowerUp", power_up()),
           finish("1UP", one_up()),
           finish("PipeEnter", pipe())]
    for n, d, tp in res:
        print(f"{n:10s} {d:5.2f} s  {tp:5.2f} dBTP")
