"""Beta 7 base-game audio, made by us from scratch: the 129 sound effects + 47 songs/jingles that CandyArcade used to
borrow from Demo 2.1 / v7.8 Resources (neoarc's 4 menu songs are kept and not touched here).

  * Sound effects: synthesised here, NES/chip style (polyBLEP pulse 12.5/25/50 %, 4-bit stepped triangle, 2A03-style
    LFSR noise, frame-stepped (60 Hz) volume), each shaped to its name and roughly the original's length. No melody
    of any existing game is used: pitches are our own arpeggios / sweeps.
  * Songs: original compositions from a seeded motif generator (per song: key, mode, tempo, chord progressions,
    melody motif + variations, bass / harmony / drum styles), written as MIDI, rendered through our own default.SF2
    (tools/audio/make_sf2.py) by the game's own MidiSynth (tools/audio/midi_render_cli.cpp), then encoded to OGG
    Vorbis with ffmpeg. A .bgm loop file ({"LoopBegin","LoopEnd"} in ms) is written wherever the original had one.
  * Deterministic: every random choice uses a generator seeded from the file name (zlib.crc32).

Usage:  python -I tools/audio/make_base_audio.py [--only NAME ...] [--skip-songs] [--skip-sfx] [--sheet-only]
Inputs: tools/audio/base_audio_manifest.json (names, original length / loop, purpose), E:/mvr_audio/default.SF2,
        E:/mvr_audio/bin/midi_render_cli.exe (build line in midi_render_cli.cpp), ffmpeg on PATH.
Output: E:/mvr_audio/base/Resources/{Sound,BGM}/..., E:/mvr_audio/midi/*.mid, E:/mvr_audio/listening.html,
        E:/mvr_audio/preview.mp3
"""
import json
import math
import os
import shutil
import subprocess
import sys
import zlib

import numpy as np
from scipy import signal
import soundfile as sf

HERE = os.path.dirname(os.path.abspath(__file__))
OUTROOT = r"E:\mvr_audio"
BASE = os.path.join(OUTROOT, "base", "Resources")
SF2 = os.path.join(OUTROOT, "default.SF2")
RENDER = os.path.join(OUTROOT, "bin", "midi_render_cli.exe")
MIDIDIR = os.path.join(OUTROOT, "midi")
TMP = os.path.join(OUTROOT, "tmp")
SR = 32000        # sound effects
MSR = 44100       # music
FRAME = SR // 60  # NES frame


def rng_for(name):
    return np.random.default_rng(zlib.crc32(name.encode()))


# =============================================================================================== SFX synthesis

def hz(n):
    return 440.0 * 2 ** ((n - 69) / 12)


def N(d):
    return max(1, int(round(d * SR)))


def const(f, d):
    return np.full(N(d), float(f))


def sweep(f0, f1, d, curve="exp"):
    n = N(d)
    x = np.linspace(0, 1, n)
    if curve == "exp":
        return f0 * (f1 / f0) ** x
    return f0 + (f1 - f0) * x


def seq(notes, d_each=None, gap=0.0):
    """notes: list of midi numbers (None = rest) or (midi, dur). Returns (freq, gate)."""
    fs, gs, ks = [], [], []
    for item in notes:
        m, d = (item if isinstance(item, tuple) else (item, d_each))
        n = N(d)
        fs.append(np.full(n, hz(m) if m is not None else 1.0))
        g = np.ones(n) if m is not None else np.zeros(n)
        if gap and m is not None:
            g[-N(gap):] = 0
        gs.append(g)
        ks.append(np.arange(n))
    seq.k = np.concatenate(ks)  # samples since each note started (for per-note envelopes)
    return np.concatenate(fs), np.concatenate(gs)


def _blep(t, dt):
    r = np.zeros_like(t)
    m = t < dt
    x = t[m] / dt[m]
    r[m] = x + x - x * x - 1
    m = t > 1 - dt
    x = (t[m] - 1) / dt[m]
    r[m] = x * x + x + x + 1
    return r


def pulse(freq, duty=0.5):
    dt = np.clip(freq / SR, 1e-6, 0.45)
    ph = np.cumsum(dt) % 1.0
    duty = np.broadcast_to(duty, ph.shape)
    y = np.where(ph < duty, 1.0, -1.0)
    y += _blep(ph, dt) - _blep((ph - duty) % 1.0, dt)
    return y - np.mean(y) * 0  # keep DC: the NES has it too


def tri(freq):
    ph = np.cumsum(freq / SR) % 1.0
    step = np.floor(ph * 32).astype(int)
    lvl = np.where(step < 16, 15 - step, step - 16)
    return lvl / 7.5 - 1.0


def sine(freq):
    return np.sin(2 * np.pi * np.cumsum(freq / SR))


def _lfsr(short):
    reg, tap, n = 1, (6 if short else 1), (93 if short else 32767)
    out = np.empty(n)
    for i in range(n):
        fb = (reg ^ (reg >> tap)) & 1
        reg = (reg >> 1) | (fb << 14)
        out[i] = 1.0 if (reg & 1) == 0 else -1.0
    return out


LFSR_L, LFSR_S = _lfsr(False), _lfsr(True)


def noise(rate, d=None, short=False, offset=0):
    """2A03-style noise: LFSR stepped at `rate` Hz (scalar or per-sample array)."""
    if np.isscalar(rate):
        rate = np.full(N(d), float(rate))
    steps = (np.floor(np.cumsum(rate / SR)).astype(np.int64) + offset)
    bits = LFSR_S if short else LFSR_L
    return bits[steps % len(bits)]


def env_ad(n, a=0.002, d=None, curve=2.0):
    """attack then decay to 0 at the end (power curve) or exponential (d seconds)."""
    if isinstance(n, float):
        n = N(n)
    an = min(n, max(1, int(a * SR)))
    e = np.ones(n)
    e[:an] = np.linspace(0, 1, an)
    rest = n - an
    if rest > 0:
        e[an:] = np.exp(-np.arange(rest) / (d * SR)) if d else np.linspace(1, 0, rest) ** curve
    return e


def nesq(e):
    """quantise a volume envelope to 16 levels, held per 60 Hz frame (NES feel)."""
    e = np.clip(e, 0, 1)
    if len(e) < 4 * FRAME:  # too short to step per frame: keep it smooth (a blip must start at once)
        return e
    nf = -(-len(e) // FRAME)
    pad = np.concatenate([e, np.full(nf * FRAME - len(e), e[-1])])
    m = pad.reshape(nf, FRAME).max(axis=1)  # frame level = its loudest point, so attacks are never dropped
    q = np.round(m * 15) / 15
    q[(q == 0) & (m > 0.01)] = 1 / 15
    return np.repeat(q, FRAME)[: len(e)]


def vib(freq, rate=6.0, depth=0.01, delay=0.0):
    t = np.arange(len(freq)) / SR
    amt = np.clip((t - delay) / 0.05, 0, 1) * depth
    return freq * (1 + amt * np.sin(2 * np.pi * rate * t))


def lp(x, fc, order=2):
    b, a = signal.butter(order, min(0.99, fc / (SR / 2)), "low")
    return signal.lfilter(b, a, x)


def hp(x, fc, order=2):
    b, a = signal.butter(order, min(0.99, fc / (SR / 2)), "high")
    return signal.lfilter(b, a, x)


def bp(x, lo, hi, order=2):
    b, a = signal.butter(order, [lo / (SR / 2), min(0.99, hi / (SR / 2))], "band")
    return signal.lfilter(b, a, x)


def mix(*parts):
    n = max(len(p) for p in parts)
    out = np.zeros(n)
    for p in parts:
        out[:len(p)] += p
    return out


def at(t, x):
    """delay x by t seconds"""
    return np.concatenate([np.zeros(N(t)), x])


def fit(x, d):
    n = N(d)
    if len(x) >= n:
        return x[:n]
    return np.concatenate([x, np.zeros(n - len(x))])


def loopable(x, fade=0.25):
    f = N(fade)
    r = np.linspace(0, 1, f)
    y = x[:-f].copy()
    y[:f] = y[:f] * r + x[-f:] * (1 - r)
    return y


def tone(wave, freq, e, duty=0.5, q=True):
    w = {"p": lambda: pulse(freq, duty), "t": lambda: tri(freq), "s": lambda: sine(freq)}[wave]()
    return w * (nesq(e) if q else e)


def arp(notes, d_each, wave="p", duty=0.25, decay=None, gap=0.0, level=1.0, vibd=0.0):
    f, g = seq(notes, d_each, gap)
    if vibd:
        f = vib(f, 6, vibd)
    e = g.copy()
    if decay:  # per-note decay
        e = e * np.exp(-seq.k / (decay * SR))
    return tone(wave, f, e, duty) * level


def blip(m0, m1, d, wave="p", duty=0.25, curve=2.0):
    f = sweep(hz(m0), hz(m1), d)
    return tone(wave, f, env_ad(N(d), 0.001, curve=curve), duty)


def thump(f0=180, f1=50, d=0.2):
    f = sweep(f0, f1, d)
    return tri(f) * nesq(env_ad(N(d), 0.001, curve=1.5))


def nburst(r0, r1, d, short=False, curve=2.0, a=0.001):
    r = sweep(r0, r1, d)
    return noise(r, short=short) * nesq(env_ad(N(d), a, curve=curve))


def sparkle(rng, d, lo=84, hi=100, count=10, level=0.5):
    out = np.zeros(N(d))
    for _ in range(count):
        t0 = rng.uniform(0, d * 0.8)
        m = int(rng.integers(lo, hi))
        p = blip(m, m, 0.06, "p", 0.125) * level * rng.uniform(0.5, 1)
        s = N(t0)
        out[s:s + len(p)] += p[:len(out) - s]
    return out


SFX = {}


def sfx(*names):
    def deco(fn):
        for n in names:
            SFX[n] = fn
        return fn
    return deco


# ---- recipes: f(name, D, rng) -> mono float signal. D = original length in seconds.

@sfx("1UP")
def _1up(n, D, r):
    return mix(arp([71, 74, 79, 83, 86, 91], 0.07, "p", 0.25, decay=0.08),
               at(0.42, arp([(95, 0.3)], 0.3, "p", 0.125, decay=0.12, vibd=0.01)) * 0.8)


@sfx("BigCoin")
def _bigcoin(n, D, r):
    out = []
    for i, base in enumerate((81, 84, 88)):
        out.append(at(i * 0.16, mix(arp([base, base + 7], 0.05, "p", 0.5), at(0.1, blip(base + 12, base + 12, 0.25, "p", 0.125)) * 0.6)))
    return mix(*out, sparkle(r, 0.9, 96, 108, 8, 0.3))


@sfx("BoomerangSpin")
def _boomerang(n, D, r):
    f = vib(const(700, D), 24, 0.25)
    return tone("p", f, env_ad(N(D), 0.01, curve=1.0), 0.25) * 0.8


@sfx("BowserFall")
def _bowserfall(n, D, r):
    f = vib(sweep(900, 70, D * 0.85), 10, 0.04)
    return mix(tone("p", f, env_ad(N(D * 0.85), 0.005, curve=0.7), 0.5) * 0.7,
               at(D * 0.7, nburst(3000, 400, D * 0.3, curve=1.5)) * 0.8)


@sfx("BreakBlock")
def _breakblock(n, D, r):
    debris = mix(*[at(0.06 + i * 0.07, nburst(9000 - i * 1500, 3000, 0.05, short=True)) * 0.35 for i in range(4)])
    return mix(nburst(14000, 1800, 0.3, curve=1.6), thump(200, 60, 0.18) * 0.8, debris)


@sfx("BreakBridge")
def _breakbridge(n, D, r):
    parts = [at(i * D / 9, mix(nburst(12000 - i * 700, 1500, 0.2), thump(220 - i * 15, 50, 0.15) * 0.6)) for i in range(8)]
    return mix(*parts)


@sfx("BubbleBlow")
def _bubbleblow(n, D, r):
    return tone("s", sweep(300, 1100, D), env_ad(N(D), 0.01, curve=1.0), q=False)


@sfx("BubblePop")
def _bubblepop(n, D, r):
    return mix(tone("s", sweep(1500, 350, 0.08), env_ad(N(0.08), 0.001, curve=1.0), q=False),
               nburst(20000, 8000, 0.03) * 0.3, at(0.05, tone("s", sweep(900, 1300, 0.15), env_ad(N(0.15), 0.002, d=0.04), q=False)) * 0.4)


@sfx("BurnerFlame", "Rocket")
def _burner(n, D, r):
    rate = 2500 if n == "BurnerFlame" else 1600
    x = noise(rate + 600 * np.sin(np.linspace(0, 9, N(D + 0.25))), short=False)
    x = lp(x, 2400 if n == "BurnerFlame" else 1500) * 1.4
    rumble = tri(vib(const(55 if n == "Rocket" else 80, D + 0.25), 7, 0.05)) * 0.3
    return loopable(mix(x, rumble), 0.25)


@sfx("Cannon", "CannonBig", "CannonFast", "CannonHoming")
def _cannon(n, D, r):
    big = n == "CannonBig"
    d = D * 0.9
    base = mix(nburst(6000 if not big else 4000, 500, d, curve=1.4), thump(160 if not big else 120, 35, d) * 0.9)
    if n == "CannonFast":
        base = mix(nburst(9000, 1200, d * 0.6, curve=1.6), thump(220, 60, d * 0.6))
    if n == "CannonHoming":
        base = mix(base * 0.8, at(0.05, blip(84, 96, 0.2, "p", 0.125)) * 0.5)
    return base


@sfx("ChargingChuckClap")
def _clap(n, D, r):
    c = lambda: hp(nburst(16000, 9000, 0.06), 1500)
    return mix(c(), at(0.11, c()))


@sfx("ChargingChuckHit")
def _chuckhit(n, D, r):
    return mix(thump(260, 50, 0.25), nburst(9000, 2000, 0.15) * 0.6,
               at(0.1, tone("p", vib(sweep(600, 250, 0.6), 14, 0.06), env_ad(N(0.6), 0.002, curve=1.4), 0.25)) * 0.6)


@sfx("ChargingChuckRun")
def _chuckrun(n, D, r):
    return mix(thump(140, 60, 0.05), at(0.05, thump(120, 50, 0.05)))


@sfx("CheckPoint")
def _checkpoint(n, D, r):
    return mix(arp([76, 81, 88], 0.08, "p", 0.5, decay=0.1),
               at(0.24, arp([(93, 0.45)], 0.45, "p", 0.25, decay=0.18, vibd=0.008)),
               at(0.24, arp([(81, 0.45)], 0.45, "t")) * 0.6, sparkle(r, 0.8, 96, 106, 6, 0.25))


@sfx("CircleOut")
def _circleout(n, D, r):
    return tone("p", sweep(1400, 180, D), env_ad(N(D), 0.01, curve=1.2), 0.125) * 0.7


@sfx("ClapLong")
def _claplong(n, D, r):
    out = np.zeros(N(D))
    for i in range(140):
        t0 = r.uniform(0, D - 0.06)
        c = hp(nburst(r.uniform(9000, 18000), 6000, 0.03), 1200) * r.uniform(0.2, 0.6)
        s = N(t0)
        out[s:s + len(c)] += c[:len(out) - s]
    fade = np.minimum(1, np.linspace(0, 6, len(out))) * np.minimum(1, np.linspace(5, 0, len(out)))
    return out * fade


@sfx("Clock")
def _clock(n, D, r):
    return mix(blip(96, 96, 0.02, "p", 0.125), at(0.045, blip(91, 91, 0.02, "p", 0.125)))


@sfx("Combo1", "Combo2", "Combo3", "Combo4", "Combo5", "Combo6", "Combo7")
def _combo(n, D, r):
    k = int(n[-1])
    b = 70 + 2 * k
    return mix(arp([b, b + 5, b + 12], 0.045, "p", 0.25, decay=0.06), at(0.13, blip(b + 12, b + 12, 0.14, "p", 0.125)) * 0.5)


@sfx("CrateBreakCrystal", "CrateBreakIce", "FrozenBlockBreak", "IceBallBreak")
def _icebreak(n, D, r):
    d = min(D, 1.2)
    crack = nburst(16000, 4000, 0.25, short=n == "CrateBreakIce", curve=1.5)
    pings = sparkle(r, d, 88, 108, 14 if n == "CrateBreakCrystal" else 9, 0.5)
    return mix(crack, pings, thump(300, 120, 0.1) * 0.4)


@sfx("CrateBreakMetal")
def _metal(n, D, r):
    d = min(D, 1.1)
    ring = sum(tone("s", const(f, d), env_ad(N(d), 0.001, d=0.25), q=False) * a for f, a in ((523, 0.5), (1347, 0.35), (2210, 0.25)))
    return mix(nburst(12000, 3000, 0.2, short=True), ring * 0.8, thump(200, 80, 0.12) * 0.5)


@sfx("CrateBreakPumpkin")
def _pumpkin(n, D, r):
    return mix(lp(nburst(5000, 800, 0.35, curve=1.2), 1800) * 1.5, thump(160, 70, 0.3),
               at(0.12, tone("s", sweep(500, 200, 0.3), env_ad(N(0.3), 0.005, curve=1.5), q=False)) * 0.4)


@sfx("CrateBreakWooden")
def _wood(n, D, r):
    return mix(nburst(11000, 2500, 0.18, curve=1.8), thump(320, 140, 0.12), at(0.08, thump(260, 120, 0.1)) * 0.6,
               at(0.16, nburst(8000, 3000, 0.08)) * 0.4)


@sfx("CutScene", "SceneCut")
def _whoosh(n, D, r):
    rate = sweep(1500, 14000, D) if n == "CutScene" else sweep(14000, 2000, D)
    e = np.sin(np.linspace(0, np.pi, N(D))) ** 1.5
    return lp(noise(rate), 7000) * e


@sfx("DesignToggleProperty")
def _toggle(n, D, r):
    return mix(blip(88, 88, 0.025, "p", 0.25), at(0.05, blip(93, 93, 0.04, "p", 0.25)))


@sfx("DieShort")
def _dieshort(n, D, r):
    return tone("p", sweep(hz(79), hz(55), D), env_ad(N(D), 0.002, curve=1.0), 0.5) * 0.8


@sfx("DoorClose")
def _doorclose(n, D, r):
    return mix(thump(130, 50, 0.14), nburst(5000, 1000, 0.05) * 0.4)


@sfx("DoorOpen")
def _dooropen(n, D, r):
    creak = tone("p", vib(sweep(420, 300, 0.22), 30, 0.08), env_ad(N(0.22), 0.02, curve=1.0), 0.125) * 0.35
    return mix(at(0.02, creak), thump(150, 70, 0.08) * 0.6, at(0.22, thump(110, 50, 0.08)) * 0.5)


@sfx("DoorKey")
def _doorkey(n, D, r):
    return mix(arp([88, 91, 95, 100], 0.06, "p", 0.125, decay=0.06), at(0.24, arp([(103, 0.4)], 0.4, "p", 0.125, decay=0.15)),
               sparkle(r, 0.75, 96, 110, 7, 0.25))


@sfx("DoorKeyAppear")
def _keyappear(n, D, r):
    return mix(arp([76, 81, 83, 88, 93, 95], 0.06, "p", 0.25, decay=0.08), at(0.36, arp([(100, 0.4)], 0.4, "t")) * 0.6)


@sfx("DoorKeyCoin")
def _keycoin(n, D, r):
    return arp([93, 98], 0.05, "p", 0.5, decay=0.05)


@sfx("DoorLocked")
def _locked(n, D, r):
    return mix(arp([(45, 0.08), (None, 0.03), (45, 0.1)], None, "p", 0.5) * 0.7, nburst(3000, 2000, 0.03) * 0.3)


@sfx("DoorUnlock")
def _unlock(n, D, r):
    return mix(nburst(9000, 5000, 0.03, short=True), at(0.08, nburst(7000, 4000, 0.03, short=True)),
               at(0.14, arp([84, 91], 0.07, "p", 0.25, decay=0.1)), at(0.28, blip(96, 96, 0.22, "p", 0.125)) * 0.6)


@sfx("FadeOut")
def _fadeout(n, D, r):
    return tone("t", sweep(880, 110, D), env_ad(N(D), 0.01, curve=1.3))


@sfx("FlagDown")
def _flagdown(n, D, r):
    steps = [91 - i for i in range(0, 24, 2)]
    x = arp(steps, D / len(steps), "p", 0.25, level=0.8)
    return x * nesq(env_ad(len(x), 0.001, curve=0.6))


@sfx("Freeze")
def _freeze(n, D, r):
    sh = hp(noise(sweep(4000, 16000, D), short=True), 3000) * env_ad(N(D), 0.05, curve=1.5) * 0.4
    return mix(sh, arp([84, 91, 96, 103], 0.08, "s", decay=0.1) * 0.6, at(0.32, blip(108, 100, 0.5, "s")) * 0.3)


@sfx("HelmetGuard1", "HelmetGuard2", "HelmetGuard3")
def _guard(n, D, r):
    k = int(n[-1])
    base = (1180, 980, 1420)[k - 1]
    ring = sum(tone("s", const(base * m, D), env_ad(N(D), 0.001, d=0.12 + 0.03 * k), q=False) * a
               for m, a in ((1, 0.6), (2.41, 0.3), (3.9, 0.15)))
    return mix(nburst(10000, 4000, 0.04, short=True) * 0.6, ring)


@sfx("HelmetWear")
def _helmetwear(n, D, r):
    return mix(arp([67, 72, 76, 79, 84], 0.07, "p", 0.5, decay=0.09), at(0.36, _guard("HelmetGuard2", 0.6, r)) * 0.8)


@sfx("HelmetWearSpike")
def _spike(n, D, r):
    return mix(_helmetwear(n, 1.0, r), at(0.55, arp([84, 88, 91, 96, 100, 103], 0.09, "p", 0.125, decay=0.15)),
               at(1.1, tone("p", vib(const(hz(96), 1.2), 6, 0.01), env_ad(N(1.2), 0.002, curve=1.5), 0.25)) * 0.5)


@sfx("HitBlock")
def _hitblock(n, D, r):
    return mix(thump(220, 80, D), nburst(6000, 2000, 0.03) * 0.3)


@sfx("HitGround")
def _hitground(n, D, r):
    return mix(thump(140, 40, D), nburst(4000, 600, D * 0.7, curve=1.5) * 0.7)


@sfx("HPGet")
def _hpget(n, D, r):
    return mix(arp([72, 76, 79, 84, 88], 0.08, "p", 0.25, decay=0.1),
               at(0.4, arp([(91, 0.55)], 0.55, "p", 0.125, decay=0.2, vibd=0.01)))


@sfx("HPLose")
def _hplose(n, D, r):
    return arp([(76, 0.15), (71, 0.15), (64, 0.38)], None, "p", 0.5, decay=0.15)


@sfx("HPMaxGet")
def _hpmax(n, D, r):
    trill = arp([96, 100] * 5, 0.05, "p", 0.125) * nesq(env_ad(N(0.5), 0.001, curve=1.0))
    return mix(arp([72, 76, 79, 84, 88, 91], 0.07, "p", 0.25, decay=0.1), at(0.42, trill) * 0.7)


@sfx("IceBallHittingFire")
def _sizzle(n, D, r):
    return mix(hp(noise(sweep(16000, 6000, D)), 2500) * env_ad(N(D), 0.002, curve=1.3) * 0.6,
               blip(96, 84, 0.2, "s") * 0.3)


@sfx("Item")
def _item(n, D, r):
    f = vib(sweep(hz(60), hz(84), D * 0.85), 12, 0.02)
    return tone("p", f, env_ad(N(D * 0.85), 0.01, curve=0.5), 0.25) * 0.8


@sfx("ItemPop")
def _itempop(n, D, r):
    return mix(blip(72, 91, 0.1, "p", 0.5, 1.0), at(0.08, blip(91, 91, 0.25, "p", 0.125)) * 0.4)


@sfx("ItemStackRelease")
def _stackrel(n, D, r):
    return mix(tone("p", sweep(hz(55), hz(91), 0.8), env_ad(N(0.8), 0.01, curve=0.8), 0.125) * 0.6,
               at(0.7, arp([86, 91, 95, 98], 0.08, "p", 0.25, decay=0.1)))


@sfx("ItemStackStore")
def _stackstore(n, D, r):
    return mix(tone("p", sweep(hz(91), hz(60), 0.4), env_ad(N(0.4), 0.005, curve=1.0), 0.25) * 0.7, at(0.38, thump(200, 90, 0.12)))


@sfx("JumpBumper", "JumpBumperLong", "Trampolin")
def _boing(n, D, r):
    d = D * 0.9
    f = vib(sweep(160, 640 if n != "JumpBumperLong" else 900, d), 18, 0.12)
    return tone("p", f, env_ad(N(d), 0.002, curve=1.2), 0.25) * 0.8


@sfx("JumpSpin", "JumpSpinOnce", "PropellerSpin", "PropellerFly")
def _spin(n, D, r):
    speed = {"JumpSpin": 16, "JumpSpinOnce": 16, "PropellerSpin": 22, "PropellerFly": 28}[n]
    base = {"JumpSpin": 900, "JumpSpinOnce": 900, "PropellerSpin": 700, "PropellerFly": 500}[n]
    t = np.arange(N(D)) / SR
    f = base * (1 + 0.35 * np.abs(np.sin(np.pi * speed * t)))
    whir = hp(noise(f * 6), 800) * (0.5 + 0.5 * np.abs(np.sin(np.pi * speed * t))) * 0.35
    e = env_ad(N(D), 0.01, curve=0.6) if n.startswith("Jump") else np.minimum(1, t / 0.05)
    out = mix(tone("p", f, e, 0.125) * 0.45, whir * e)
    return loopable(out, 0.08) if n.startswith("Propeller") else out


@sfx("JumpWeird")
def _jweird(n, D, r):
    return tone("t", vib(sweep(220, 880, D * 0.9), 9, 0.07), env_ad(N(D * 0.9), 0.002, curve=1.2))


@sfx("JumpWeirdTop")
def _jweirdtop(n, D, r):
    return tone("t", vib(sweep(880, 330, D * 0.9), 7, 0.06), env_ad(N(D * 0.9), 0.002, curve=1.0))


@sfx("Kicked")
def _kicked(n, D, r):
    return mix(nburst(12000, 3000, 0.07), thump(500, 200, 0.1) * 0.7)


@sfx("LineUpStop")
def _lineup(n, D, r):
    return mix(blip(84, 84, 0.03, "p", 0.5), at(0.08, blip(79, 79, 0.03, "p", 0.5)), at(0.16, blip(72, 72, 0.08, "p", 0.5)))


@sfx("MagicBlast")
def _magic(n, D, r):
    return mix(tone("p", sweep(2400, 300, D), env_ad(N(D), 0.001, curve=1.2), 0.125) * 0.6,
               nburst(15000, 4000, D * 0.6) * 0.3)


@sfx("MarimbaA", "MarimbaB", "MarimbaC", "MarimbaD", "MarimbaE", "MarimbaF", "MarimbaG")
def _marimba(n, D, r):
    note = {"C": 72, "D": 74, "E": 76, "F": 77, "G": 79, "A": 81, "B": 83}[n[-1]]
    f = const(hz(note), D)
    e = env_ad(N(D), 0.001, d=0.045)
    return sine(f) * e * 0.8 + sine(f * 4) * env_ad(N(D), 0.001, d=0.01) * 0.25 + tri(f) * e * 0.2


@sfx("MarioLetsGo")
def _letsgo(n, D, r):
    # the original is a voice line; ours is a short cheerful "go!" call-out
    return mix(arp([(74, 0.1), (None, 0.04), (79, 0.1), (86, 0.4)], None, "p", 0.25, decay=0.2, vibd=0.012),
               at(0.24, arp([(74, 0.4)], 0.4, "t")) * 0.6)


@sfx("MenuTak")
def _tak(n, D, r):
    return blip(91, 91, D, "p", 0.25)


@sfx("MenuTok")
def _tok(n, D, r):
    return blip(84, 84, D, "p", 0.5)


@sfx("MessageBlock")
def _message(n, D, r):
    return mix(arp([(81, 0.1), (88, 0.1), (93, 0.5)], None, "p", 0.25, decay=0.18), at(0.2, arp([(69, 0.5)], 0.5, "t")) * 0.5)


@sfx("NotCorrect")
def _wrong(n, D, r):
    return arp([(46, 0.1), (None, 0.03), (43, 0.13)], None, "p", 0.5) * 0.7


@sfx("OnOffSwitch")
def _onoff(n, D, r):
    return mix(nburst(9000, 4000, 0.03, short=True), at(0.04, arp([79, 86, 79, 86], 0.06, "p", 0.5, decay=0.05)),
               at(0.3, blip(91, 91, 0.25, "p", 0.125)) * 0.5)


@sfx("PassGate")
def _passgate(n, D, r):
    return mix(_whoosh("CutScene", 0.4, r) * 0.6, at(0.15, arp([86, 90, 93, 98], 0.06, "p", 0.25, decay=0.12)))


@sfx("Pause")
def _pause(n, D, r):
    return mix(arp([(88, 0.07), (81, 0.07), (88, 0.07), (93, 0.3)], None, "p", 0.5, decay=0.12),
               at(0.21, arp([(69, 0.3)], 0.3, "t")) * 0.5)


@sfx("PipeEnter", "PowerDown")
def _pipe(n, D, r):
    if n == "PipeEnter":  # sliding wobble down in 3 steps
        parts = [tone("p", vib(sweep(hz(m), hz(m - 4), 0.12), 20, 0.03), env_ad(N(0.12), 0.002, curve=0.4), 0.5) for m in (70, 64, 58)]
        return mix(*[at(i * 0.18, p) for i, p in enumerate(parts)])
    return arp([83, 78, 76, 71, 66, 64, 59], 0.08, "p", 0.25, decay=0.08)


@sfx("PowerDownHelmet")
def _pdhelmet(n, D, r):
    return mix(_guard("HelmetGuard3", 0.25, r) * 0.6, blip(79, 67, 0.2, "p", 0.5))


@sfx("PowerDownMega")
def _pdmega(n, D, r):
    return tone("p", vib(sweep(hz(84), hz(36), D * 0.95), 8, 0.03), env_ad(N(D * 0.95), 0.005, curve=0.8), 0.5) * 0.8


@sfx("PowerUp")
def _powerup(n, D, r):
    notes = [60, 64, 67, 62, 65, 69, 64, 67, 71, 65, 69, 72, 67, 71, 74, 76]
    return mix(arp(notes, 0.07, "p", 0.25, decay=0.07), at(1.12, arp([(79, 0.5)], 0.5, "p", 0.125, decay=0.2, vibd=0.01)) * 0.8)


@sfx("PowerUpMega")
def _pumega(n, D, r):
    return mix(tone("p", vib(sweep(hz(36), hz(84), D * 0.7), 8, 0.03), env_ad(N(D * 0.7), 0.01, curve=0.3), 0.5) * 0.6,
               at(D * 0.65, arp([84, 88, 91, 96], 0.08, "p", 0.25, decay=0.15)), thump(90, 40, 0.4) * 0.6)


@sfx("PowerUpSmoke")
def _smoke(n, D, r):
    return mix(lp(nburst(6000, 1500, 0.5, curve=1.0, a=0.04), 3000), at(0.15, arp([84, 88, 91], 0.06, "p", 0.125, decay=0.1)) * 0.6)


@sfx("PowerUpWeird")
def _puweird(n, D, r):
    return tone("p", vib(sweep(hz(55), hz(86), D * 0.9), 11, 0.08), env_ad(N(D * 0.9), 0.01, curve=0.5), 0.25) * 0.8


@sfx("Rain")
def _rain(n, D, r):
    x = lp(hp(noise(15000, D + 0.5), 1500), 9000) * 0.35
    drops = np.zeros(N(D + 0.5))
    for i in range(int(D * 30)):
        t0 = r.uniform(0, D + 0.4)
        d = tone("s", sweep(r.uniform(2000, 4000), 1200, 0.03), env_ad(N(0.03), 0.001, curve=2), q=False) * r.uniform(0.05, 0.2)
        s = N(t0)
        drops[s:s + len(d)] += d[:len(drops) - s]
    return loopable(x + drops, 0.5)


@sfx("ReadyToFly")
def _ready(n, D, r):
    return blip(76, 100, D, "p", 0.125, 1.0)


@sfx("RunBreak")
def _skid(n, D, r):
    return noise(sweep(9000, 5000, D), short=True) * env_ad(N(D), 0.002, curve=1.0) * 0.6


@sfx("Score")
def _score(n, D, r):
    return blip(100, 100, D, "p", 0.5)


@sfx("Scores")
def _scores(n, D, r):
    k = int(D / 0.06)
    ticks = mix(*[at(i * 0.06, blip(96 + (i % 2) * 3, 96 + (i % 2) * 3, 0.03, "p", 0.5)) for i in range(k - 4)])
    return mix(ticks * 0.7, at(D - 0.3, blip(103, 103, 0.28, "p", 0.25)))


@sfx("ShoeDead")
def _shoedead(n, D, r):
    return tone("p", sweep(800, 120, D), env_ad(N(D), 0.002, curve=0.8), 0.25) * 0.7


@sfx("ShoeStep")
def _shoestep(n, D, r):
    return mix(thump(120, 50, D), nburst(3000, 1000, 0.04) * 0.3)


@sfx("ShoeStiletto1", "ShoeStiletto2", "ShoeStiletto3")
def _stiletto(n, D, r):
    k = int(n[-1])
    return mix(hp(nburst(14000, 7000, 0.04, short=True), 2000) * 0.6, blip(91 + 2 * k, 88 + 2 * k, 0.05, "p", 0.125) * 0.4)


@sfx("StageIntroCurtainOpen")
def _curtain(n, D, r):
    return mix(_whoosh("CutScene", D * 0.8, r), at(D * 0.55, blip(91, 91, 0.2, "p", 0.125)) * 0.4)


@sfx("StageIntroTitle")
def _introtitle(n, D, r):
    return arp([(84, 0.08), (91, 0.19)], None, "p", 0.25, decay=0.08)


@sfx("SwimJump")
def _swim(n, D, r):
    return mix(tone("s", vib(sweep(400, 900, D * 0.8), 25, 0.08), env_ad(N(D * 0.8), 0.005, curve=1.2), q=False) * 0.7,
               tone("p", sweep(300, 600, D * 0.6), env_ad(N(D * 0.6), 0.002, curve=1.5), 0.125) * 0.3)


@sfx("TailAttack")
def _tail(n, D, r):
    e = np.sin(np.linspace(0, np.pi, N(D * 0.7))) ** 2
    return bp(noise(sweep(3000, 12000, D * 0.7)), 1500, 8000) * e * 1.2


@sfx("Text")
def _text(n, D, r):
    return blip(86, 86, 0.035, "p", 0.5)


@sfx("ThrowIceBall")
def _throwice(n, D, r):
    return mix(blip(88, 100, 0.12, "p", 0.125), at(0.05, hp(noise(12000, 0.25, short=True), 4000) * env_ad(N(0.25), 0.002, curve=1.5) * 0.25))


@sfx("ThunderStorm1", "ThunderStorm2", "ThunderStorm3")
def _thunder(n, D, r):
    k = int(n[-1])
    crack = hp(noise(sweep(20000, 4000, 0.3)), 1000) * env_ad(N(0.3), 0.001, d=0.08) * 0.8
    rate = 900 + 400 * np.abs(np.sin(np.linspace(0, 7 + 3 * k, N(D))))
    rumble = lp(noise(rate), 500, 3) * 3.0 * env_ad(N(D), 0.05, curve=1.3)
    return mix(at(0.05 * k, crack), rumble, at(0.6, crack * 0.3))


@sfx("Vine")
def _vine(n, D, r):
    notes = [60 + ((i * 5) % 24) for i in range(12)]
    return arp(notes, D / 12, "p", 0.125, decay=0.06) * 0.8


@sfx("Wind")
def _wind(n, D, r):
    t = np.linspace(0, 1, N(D + 0.4))
    x = noise(6000, D + 0.4)
    y = np.zeros_like(x)
    for lo, hi, ph in ((300, 900, 0), (700, 1600, 2), (1500, 3000, 4)):
        b = bp(x, lo, hi)
        y += b * (0.5 + 0.5 * np.sin(2 * np.pi * (2 * t) + ph))
    return loopable(y * 1.8, 0.4)


@sfx("YoshiDamaged")
def _ydamage(n, D, r):
    return tone("p", vib(sweep(hz(86), hz(70), D), 22, 0.05), env_ad(N(D), 0.002, curve=0.8), 0.25) * 0.8


@sfx("YoshiEggBreak")
def _egg(n, D, r):
    return mix(nburst(13000, 3500, 0.12, curve=1.5), at(0.1, blip(79, 91, 0.12, "p", 0.5)), at(0.2, sparkle(r, 0.2, 96, 104, 3, 0.3)))


@sfx("YoshiFire")
def _yfire(n, D, r):
    return mix(lp(nburst(9000, 1500, D, curve=1.2, a=0.02), 5000), tone("p", sweep(500, 150, D * 0.6), env_ad(N(D * 0.6), 0.005), 0.125) * 0.3)


@sfx("YoshiRide")
def _yride(n, D, r):
    return mix(_boing("JumpBumper", 0.25, r) * 0.7, at(0.2, arp([79, 84, 88], 0.07, "p", 0.25, decay=0.1)))


@sfx("YoshiSpit")
def _yspit(n, D, r):
    return mix(blip(60, 84, 0.08, "p", 0.5, 1.0), nburst(8000, 2000, 0.08) * 0.5)


@sfx("YoshiStomp")
def _ystomp(n, D, r):
    return mix(thump(130, 35, D * 0.8), nburst(5000, 500, D * 0.5, curve=1.5) * 0.6, blip(70, 58, 0.12, "p", 0.5) * 0.3)


@sfx("YoshiStompImmune")
def _yimmune(n, D, r):
    return mix(thump(200, 120, 0.1), _guard("HelmetGuard1", 0.2, r) * 0.4)


@sfx("YoshiSwallow")
def _yswallow(n, D, r):
    gulp = tone("p", vib(sweep(hz(72), hz(52), 0.25), 18, 0.05), env_ad(N(0.25), 0.002, curve=0.8), 0.5)
    return mix(gulp, at(0.3, blip(64, 60, 0.12, "t")) * 0.7)


@sfx("YoshiTongue")
def _ytongue(n, D, r):
    f = np.concatenate([sweep(200, 1200, 0.12), sweep(1200, 200, 0.14)])
    return tone("p", f, env_ad(len(f), 0.002, curve=0.5), 0.125) * 0.7


def finish_sfx(x, D, channels):
    x = np.asarray(x, dtype=np.float64)
    x = x - np.mean(x[: max(1, len(x))]) * 0  # NES keeps DC; the high-pass below removes it gently
    x = hp(x, 25, 1)
    pk = np.abs(x).max()
    if pk > 0:
        x = x / pk * 0.89                     # -1 dBFS peak
    fade = min(len(x), N(0.004))
    x[-fade:] *= np.linspace(1, 0, fade)
    if channels == 2:
        x = np.stack([x, x], axis=1)
    return x


def make_sfx(item):
    name = os.path.splitext(item["file"])[0]
    fn = SFX[name]
    D = item["orig_seconds"]
    x = fn(name, D, rng_for(name))
    # trim trailing silence, keep at least ~the gesture; never longer than original + 20 %
    x = x[: N(max(D * 1.2, 0.02))]
    nz = np.nonzero(np.abs(x) > 1e-4)[0]
    if len(nz):
        x = x[: nz[-1] + N(0.01)]
    y = finish_sfx(x, D, item["orig_channels"])
    out = os.path.join(BASE, "Sound", item["file"])
    sf.write(out, y, SR, subtype="PCM_16")
    return out, len(y) / SR


# =============================================================================================== music

import mido  # noqa: E402

SCALES = {
    "major": [0, 2, 4, 5, 7, 9, 11], "minor": [0, 2, 3, 5, 7, 8, 10], "dorian": [0, 2, 3, 5, 7, 9, 10],
    "mixolydian": [0, 2, 4, 5, 7, 9, 10], "lydian": [0, 2, 4, 6, 7, 9, 11], "phrygian": [0, 1, 3, 5, 7, 8, 10],
    "harmonic": [0, 2, 3, 5, 7, 8, 11], "phrygdom": [0, 1, 4, 5, 7, 8, 10],
}
PROGS = {
    "major": [[0, 3, 4, 0], [0, 5, 3, 4], [0, 3, 1, 4], [5, 3, 0, 4], [0, 2, 3, 4], [3, 4, 2, 5], [0, 4, 5, 3]],
    "minor": [[0, 5, 6, 0], [0, 3, 4, 0], [0, 6, 5, 4], [0, 5, 2, 6], [0, 3, 6, 4]],
    "dorian": [[0, 3, 0, 3], [0, 6, 3, 0], [0, 1, 3, 6]],
    "mixolydian": [[0, 6, 3, 0], [0, 3, 6, 0], [0, 4, 6, 3]],
    "lydian": [[0, 1, 0, 1], [0, 1, 4, 3], [3, 1, 0, 4]],
    "phrygian": [[0, 1, 0, 6], [0, 6, 5, 1], [0, 1, 5, 1]],
    "harmonic": [[0, 5, 4, 0], [0, 3, 4, 4], [0, 6, 4, 0]],
    "phrygdom": [[0, 1, 0, 6], [0, 6, 5, 1], [0, 1, 6, 0]],
}

# bank 1 presets of default.SF2 (named): 0 P12, 1 P25, 2 P50, 3 Tri, 4 NoiseL, 5 NoiseS, 6 SunsoftBass, 7 P25vib,
# 8 P12 pluck, 9 Bell, 10 Tri bass, 11 Bass grit
LEAD = {"p12": 0, "p25": 1, "p50": 2, "tri": 3, "vib": 7, "bell": 9, "pluck": 8}
BASS = {"sun": 6, "tri": 10, "grit": 11, "trihi": 3}

# name: mood(scale), bpm, key root, lead, harmony style, bass style, drum style, extra
SONGS = {
    "100MarioMap": ("mixolydian", 132, 62, "p25", "arp8", "sun", "march"),
    "10MarioMap": ("major", 126, 65, "p50", "stab", "sun", "march"),
    "Airship": ("minor", 150, 57, "p50", "stab", "grit", "drive"),
    "AirshipNight": ("dorian", 138, 55, "vib", "arp16", "sun", "drive"),
    "AppUpdate": ("major", 100, 60, "bell", "arp8", "tri", "half"),
    "Athletic": ("major", 160, 67, "p25", "arp16", "sun", "drive"),
    "Autumn": ("dorian", 110, 62, "vib", "arp8", "sun", "rock"),
    "AvatarPaint": ("major", 120, 65, "p12", "arp8", "tri", "rock"),
    "AvatarPaint2": ("lydian", 116, 60, "bell", "arp8", "tri", "half"),
    "Beach": ("mixolydian", 112, 64, "vib", "stab", "sun", "shuffle"),
    "Bonus": ("major", 170, 69, "p12", "arp16", "sun", "drive"),
    "Boss": ("minor", 168, 52, "p50", "arp16", "grit", "boss"),
    "Challenge": ("dorian", 150, 62, "p25", "arp16", "sun", "drive"),
    "ChallengeEasy": ("major", 140, 64, "p25", "arp8", "sun", "rock"),
    "ChallengeHard": ("minor", 164, 57, "p50", "arp16", "grit", "drive"),
    "ChallengeHell": ("phrygian", 180, 52, "p12", "arp16", "grit", "boss"),
    "ChallengeNormal": ("mixolydian", 152, 60, "p25", "stab", "sun", "drive"),
    "ChallengeSummary": ("major", 100, 65, "bell", "arp8", "tri", "half"),
    "ChallengeSummary2": ("dorian", 108, 62, "vib", "arp8", "sun", "shuffle"),
    "Desert": ("phrygdom", 120, 62, "vib", "arp8", "sun", "rock"),
    "DesertCave": ("phrygdom", 100, 57, "tri", "arp16", "tri", "sparse"),
    "FinalBoss": ("harmonic", 176, 52, "p50", "arp16", "grit", "boss"),
    "Forest": ("major", 104, 67, "p25", "arp16", "tri", "half"),
    "GhostHouse": ("harmonic", 84, 57, "tri", "arp8", "tri", "none"),
    "Giant": ("minor", 100, 48, "p50", "stab", "grit", "half"),
    "IceCave": ("minor", 96, 64, "bell", "arp16", "tri", "sparse"),
    "Mountain": ("mixolydian", 128, 62, "p25", "arp8", "sun", "rock"),
    "ProfileMenu": ("major", 104, 62, "bell", "arp8", "tri", "half"),
    "PSwitch": ("major", 180, 60, "p12", "arp16", "sun", "drive"),
    "Sewer": ("dorian", 108, 57, "p50", "stab", "sun", "shuffle"),
    "SkyLand": ("lydian", 136, 65, "vib", "arp16", "sun", "rock"),
    "SnowNight": ("minor", 90, 62, "bell", "arp8", "tri", "sparse"),
    "Space": ("lydian", 92, 60, "tri", "arp16", "tri", "sparse"),
    "Starman": ("major", 150, 67, "p25", "arp16", "sun", "drive"),
    "SunkenShip": ("dorian", 96, 55, "vib", "arp8", "sun", "half"),
    "Tower": ("minor", 132, 57, "p50", "arp16", "grit", "rock"),
    "Volcano": ("phrygian", 144, 52, "p50", "stab", "grit", "drive"),
    "VolcanoCave": ("phrygian", 112, 50, "tri", "arp16", "grit", "half"),
}
JINGLES = {  # name: (scale, bpm, key, kind)
    "CastleComplete": ("major", 112, 60, "castle"),
    "Death": ("minor", 120, 60, "death"),
    "Ending": ("major", 84, 62, "ending"),
    "HitGoalBox": ("major", 140, 67, "short"),
    "HitGoalOrb": ("lydian", 130, 65, "orb"),
    "HitGoalPost": ("major", 132, 62, "long"),
    "HurryUp": ("minor", 180, 64, "hurry"),
    "LevelComplete": ("major", 136, 64, "clear"),
}
TPB = 480
S16 = TPB // 4

RHYTHMS = [  # one bar in 16ths; negative = rest
    [4, 4, 4, 4], [2, 2, 4, 2, 2, 4], [6, 2, 4, 4], [3, 3, 2, 4, 4], [2, 2, 2, 2, 4, 4], [8, 4, 4], [4, 2, 2, 8],
    [2, 4, 2, 4, 4], [4, -2, 2, 4, 4], [3, 3, 4, 2, 2, 2], [4, 4, 2, 2, 4], [2, 2, 4, 8], [-4, 2, 2, 4, 4],
    [6, 6, 4], [4, 4, 8], [2, 2, 2, 2, 2, 2, 4],
]


class Song:
    def __init__(self, name):
        self.name = name
        self.r = rng_for(name)
        self.ev = {i: [] for i in range(16)}  # channel -> (tick, kind, a, b)
        self.markers = []

    def note(self, ch, tick, dur, n, vel=100):
        if n is None:
            return
        n = int(n)
        while n < 24:
            n += 12
        while n > 108:
            n -= 12
        self.ev[ch].append((tick, 1, n, vel))
        self.ev[ch].append((tick + max(1, dur - 8), 0, n, 0))

    def save(self, path, bpm, setup, end_tick):
        mf = mido.MidiFile(ticks_per_beat=TPB)
        meta = mido.MidiTrack()
        mf.tracks.append(meta)
        meta.append(mido.MetaMessage("set_tempo", tempo=int(60_000_000 / bpm), time=0))
        meta.append(mido.MetaMessage("time_signature", numerator=4, denominator=4, time=0))
        last = 0
        for t, text in sorted(self.markers):
            meta.append(mido.MetaMessage("marker", text=text, time=t - last))
            last = t
        meta.append(mido.MetaMessage("end_of_track", time=max(0, end_tick - last)))
        for ch, (bank, prog, vol, pan) in setup.items():
            tr = mido.MidiTrack()
            mf.tracks.append(tr)
            if ch != 9:
                tr.append(mido.Message("control_change", channel=ch, control=0, value=bank, time=0))
                tr.append(mido.Message("program_change", channel=ch, program=prog, time=0))
            tr.append(mido.Message("control_change", channel=ch, control=7, value=vol, time=0))
            tr.append(mido.Message("control_change", channel=ch, control=10, value=pan, time=0))
            # note-ons at/after the end are dropped; their note-offs too. Offs past the end are moved onto the end.
            evs = [e for e in self.ev[ch] if (e[1] == 1 and e[0] < end_tick) or e[1] == 0]
            evs = sorted(evs, key=lambda e: (min(e[0], end_tick), e[1]))
            last = 0
            for t, kind, n, v in evs:
                t = min(t, end_tick)
                tr.append(mido.Message("note_on" if kind else "note_off", channel=ch, note=n, velocity=v, time=t - last))
                last = t
            tr.append(mido.MetaMessage("end_of_track", time=max(0, end_tick - last)))
        mf.save(path)


def chord_tones(key, scale, deg, octave=0):
    sc = SCALES[scale]
    out = []
    for k in (0, 2, 4):
        d = deg + k
        out.append(key + sc[d % 7] + 12 * (d // 7) + 12 * octave)
    return out


def scale_note(key, scale, idx):
    sc = SCALES[scale]
    return key + sc[idx % 7] + 12 * (idx // 7)


def nearest_idx(key, scale, midi):
    best, bi = 1e9, 0
    for i in range(-14, 35):
        d = abs(scale_note(key, scale, i) - midi)
        if d < best:
            best, bi = d, i
    return bi


def make_motif(r):
    rh = [list(RHYTHMS[r.integers(len(RHYTHMS))]) for _ in range(2)]
    contour = [int(x) for x in r.choice([-2, -1, -1, 1, 1, 2, 0, 3, -3], size=16)]
    return rh, contour


def melody_bar(song, ch, tick, key, scale, deg, rhythm, contour, state, lo, hi, vel=100, cadence=False):
    pos = 0
    ct = chord_tones(key, scale, deg, 1)
    for i, d in enumerate(rhythm):
        if d < 0:
            pos += -d
            continue
        step = contour[i % len(contour)]
        idx = state["idx"] + step
        n = scale_note(key, scale, idx)
        strong = pos in (0, 8)
        if strong or cadence:  # snap to a chord tone (any octave) near the line
            cands = [c + 12 * o for c in ct for o in (-2, -1, 0, 1)]
            n = min(cands, key=lambda c: abs(c - n))
            idx = nearest_idx(key, scale, n)
        while n < lo:
            idx += 7
            n = scale_note(key, scale, idx)
        while n > hi:
            idx -= 7
            n = scale_note(key, scale, idx)
        if n == state.get("prev") and state.get("rep", 0) >= 1 and not cadence:  # no more than two in a row
            idx += 1 if n < (lo + hi) / 2 else -1
            n = scale_note(key, scale, idx)
        state["rep"] = state.get("rep", 0) + 1 if n == state.get("prev") else 0
        state["prev"] = n
        state["idx"] = idx
        if cadence and i == len(rhythm) - 1:
            n = min([c + 12 * o for c in chord_tones(key, scale, 0, 1) for o in (-1, 0, 1)], key=lambda c: abs(c - n))
        song.note(ch, tick + pos * S16, d * S16, n, vel - (0 if strong else 12))
        pos += d


def harmony_bar(song, ch, tick, key, scale, deg, style, bars_per_chord=1, vel=70):
    ct = chord_tones(key, scale, deg, 0)  # one octave under the melody
    if style == "arp16":
        pat = [0, 1, 2, 1] if song.r.random() < 0.5 else [0, 1, 2, 3]
        notes = ct + [ct[0] + 12]
        for s in range(16):
            song.note(ch, tick + s * S16, S16, notes[pat[s % 4]], vel - (0 if s % 4 == 0 else 15))
    elif style == "arp8":
        notes = [ct[0], ct[1], ct[2], ct[0] + 12]
        for s in range(8):
            song.note(ch, tick + s * 2 * S16, 2 * S16, notes[s % 4], vel - (0 if s % 2 == 0 else 12))
    elif style == "stab":
        for s in (2, 6, 10, 14):
            for n in ct[1:]:
                song.note(ch, tick + s * S16, S16 + S16 // 2, n, vel - 10)


def bass_bar(song, ch, tick, key, scale, deg, style, vel=105, nextdeg=None):
    root = chord_tones(key, scale, deg, -2)[0]
    while root < 33:
        root += 12
    fifth = root + 7
    if style in ("sun", "grit"):
        pat = [(0, 3, 0), (3, 1, 12), (4, 2, 0), (6, 2, 7), (8, 3, 0), (11, 1, 12), (12, 2, 10 if scale != "major" else 7), (14, 2, 12)]
        for s, d, off in pat:
            song.note(ch, tick + s * S16, d * S16, root + off, vel - (0 if s % 4 == 0 else 15))
    elif style == "tri":
        for s, n in ((0, root), (4, fifth), (8, root + 12), (12, fifth)):
            song.note(ch, tick + s * S16, 4 * S16, n, vel)
    elif style == "pedal":
        song.note(ch, tick, 16 * S16, root, vel)


def drum_bar(song, tick, style, vel=96, fill=False):
    K, SN, HC, HO, CR, TL, TH = 36, 38, 42, 46, 49, 45, 48
    hits = []
    if style == "rock":
        hits = [(0, K), (8, K), (4, SN), (12, SN)] + [(s, HC) for s in range(0, 16, 2)]
    elif style == "drive":
        hits = [(0, K), (4, K), (8, K), (12, K), (4, SN), (12, SN)] + [(s, HC) for s in range(0, 16, 2)] + [(14, HO)]
    elif style == "half":
        hits = [(0, K), (8, SN), (10, K)] + [(s, HC) for s in range(0, 16, 4)]
    elif style == "march":
        hits = [(0, K), (8, K), (4, SN), (12, SN), (14, SN), (15, SN)] + [(s, HC) for s in range(0, 16, 4)]
    elif style == "shuffle":
        hits = [(0, K), (8, K), (4, SN), (12, SN)] + [(s, HC) for s in (0, 3, 4, 7, 8, 11, 12, 15)]
    elif style == "boss":
        hits = [(s, K) for s in range(0, 16, 2)] + [(4, SN), (12, SN)] + [(s, HC) for s in range(0, 16, 1) if s % 2]
    elif style == "sparse":
        hits = [(0, K), (8, HC), (12, HC)]
    if fill and style not in ("none", "sparse"):
        hits = [h for h in hits if h[0] < 8] + [(8, TH), (10, TH), (12, TL), (14, SN), (15, SN)]
    for s, k in hits:
        song.note(9, tick + s * S16, S16, k, vel if k != HC else vel - 25)


def compose_loop(name, intro_s, body_s):
    scale, bpm, key, lead, hstyle, bstyle, dstyle = SONGS[name]
    song = Song(name)
    r = song.r
    bar_s = 240.0 / bpm
    bars = max(2, int(round(body_s / bar_s / 2)) * 2)
    bars = min(bars, 40)
    intro = 0 if intro_s <= 0.05 else max(1, min(8, int(round(intro_s / bar_s))))
    progA = list(PROGS[scale][r.integers(len(PROGS[scale]))])
    progB = list(PROGS[scale][r.integers(len(PROGS[scale]))])
    if progB == progA:
        progB = progA[2:] + progA[:2]
    motifA, motifB = make_motif(r), make_motif(r)
    lo, hi = key + 9, key + 28
    state = {"idx": nearest_idx(key, scale, key + 12 + int(r.integers(0, 8)))}
    LD, HM, BS = 0, 1, 2
    # intro: bass + harmony on the tonic, a drum fill at its end
    for b in range(intro):
        t = b * 4 * TPB
        deg = progA[b % len(progA)] if intro > 2 else 0
        harmony_bar(song, HM, t, key, scale, deg, hstyle)
        bass_bar(song, BS, t, key, scale, deg, bstyle)
        drum_bar(song, t, dstyle, fill=(b == intro - 1))
    body0 = intro * 4 * TPB
    half = bars // 2 if bars >= 8 else bars
    for b in range(bars):
        t = body0 + b * 4 * TPB
        inB = bars >= 8 and b >= half
        prog = progB if inB else progA
        motif = motifB if inB else motifA
        deg = prog[b % len(prog)]
        phrase_pos = b % 4
        rh = motif[0][phrase_pos % 2]
        contour = motif[1] if phrase_pos < 2 else [-c for c in motif[1]] if phrase_pos == 2 else motif[1][::-1]
        cad = (b % (half if bars >= 8 else bars)) == (half if bars >= 8 else bars) - 1
        if cad:
            rh = [4, 4, 8] if r.random() < 0.6 else [8, 8]
        melody_bar(song, LD, t, key, scale, deg, rh, contour, state, lo, hi, cadence=cad)
        harmony_bar(song, HM, t, key, scale, deg, hstyle)
        bass_bar(song, BS, t, key, scale, deg, bstyle)
        drum_bar(song, t, dstyle, fill=(b == bars - 1 or (bars >= 8 and b == half - 1)))
    end = body0 + bars * 4 * TPB
    song.markers = [(body0, "loopStart"), (end, "loopEnd")]
    lead_bank, lead_prog = 1, LEAD[lead]
    harm_prog = {"arp16": 8, "arp8": 8 if lead != "p12" else 1, "stab": 0 if lead != "p12" else 2}[hstyle]
    setup = {LD: (1, lead_prog, 100, 64), HM: (1, harm_prog, 62, 44), BS: (1, BASS[bstyle], 108, 64), 9: (0, 0, 88, 76)}
    if lead == "tri":
        setup[LD] = (1, 3, 118, 64)
    return song, bpm, setup, end, (body0, end)


def compose_jingle(name):
    scale, bpm, key, kind = JINGLES[name]
    song = Song(name)
    r = song.r
    LD, HM, BS = 0, 1, 2
    q = TPB
    t = 0

    def run(start, notes, dur, ch=LD, vel=105):
        tt = start
        for n in notes:
            song.note(ch, tt, dur, n, vel)
            tt += dur
        return tt

    sc = lambda i: scale_note(key, scale, i)
    if kind in ("clear", "short", "long", "castle"):
        k = {"clear": 1, "short": 0, "long": 3, "castle": 1}[kind]
        if kind == "castle":  # minor-side approach (bVI - bVII) into the major tonic
            for i, (deg_notes, bass_n) in enumerate((([key + 8, key + 12, key + 15], key - 4), ([key + 10, key + 14, key + 17], key - 2))):
                for n in deg_notes:
                    song.note(HM, i * 2 * q, 2 * q, n, 70)
                song.note(BS, i * 2 * q, 2 * q, bass_n - 12, 105)
                run(i * 2 * q, [deg_notes[2] + 12, deg_notes[1] + 12, deg_notes[2] + 12, deg_notes[0] + 24], q // 2)
            t = 4 * q
        else:
            start = int(r.integers(0, 3))
            ups = [sc(start + i) + 12 for i in range(0, 7, 1)][: 4 + k]
            t = run(0, ups, q // 2)
            for rep in range(k):
                deg = [3, 4][rep % 2]
                ct = chord_tones(key, scale, deg, 1)
                for n in ct:
                    song.note(HM, t, q, n, 70)
                song.note(BS, t, q, ct[0] - 24, 105)
                t = run(t, [ct[0] + 12, ct[1] + 12, ct[2] + 12, ct[1] + 12], q // 2)
        fin = chord_tones(key, scale, 0, 1)
        hold = {"clear": 6, "short": 4, "long": 6, "castle": 6}[kind] * q
        song.note(LD, t, hold, fin[0] + 24, 110)
        song.note(LD + 3, t, hold, fin[2] + 12, 90)
        for n in fin:
            song.note(HM, t, hold, n, 72)
        song.note(BS, t, hold, fin[0] - 24, 110)
        song.note(9, t, q, 49, 100)
        song.note(9, t, q, 36, 100)
        for s in range(0, max(1, t // (q // 2))):
            song.note(9, s * (q // 2), q // 4, 38 if s % 2 else 42, 70)
        end = t + hold
    elif kind == "orb":
        t = run(0, [sc(i) + 24 for i in (0, 2, 4, 7, 9, 11, 14)], q // 2, vel=95)
        fin = chord_tones(key, scale, 0, 1)
        for n in fin + [fin[0] + 12]:
            song.note(HM, t, 4 * q, n + 12, 75)
        song.note(LD, t, 4 * q, fin[0] + 24, 100)
        song.note(BS, t, 4 * q, fin[0] - 24, 100)
        song.note(9, t, q, 49, 90)
        end = t + 4 * q
    elif kind == "death":
        t = q // 2
        notes = [key + 19, key + 18, key + 17, key + 16]
        t = run(t, notes, q // 3)
        t += q // 3
        t = run(t, [key + 12, key + 8, key + 7], q // 2)
        song.note(LD, t, 2 * q, key + 3, 100)
        song.note(BS, t, 2 * q, key - 21, 110)
        song.note(9, t, q, 36, 100)
        end = t + 2 * q
    elif kind == "hurry":
        for rep in range(4):
            base = key + 12 + rep * 2
            song.note(BS, t, 3 * (q // 2), key - 24 + rep * 2, 105)
            song.note(9, t, q // 4, 38, 90)
            t = run(t, [base, base + 3, base + 7], q // 2)
        song.note(LD, t, q + q // 2, key + 26, 110)
        song.note(9, t, q, 49, 90)
        end = t + q + q // 2
    elif kind == "ending":
        for i, deg in enumerate((3, 4, 0)):
            ct = chord_tones(key, scale, deg, 1)
            hold = 2 * q if i < 2 else 4 * q
            for n in ct:
                song.note(HM, i * 2 * q, hold, n, 70)
            song.note(BS, i * 2 * q, hold, ct[0] - 24, 100)
            mel = [ct[2] + 12, ct[1] + 12] if i < 2 else [ct[0] + 24]
            run(i * 2 * q, mel, q if i < 2 else 4 * q, vel=95)
        end = 8 * q
    setup = {LD: (1, 1, 104, 64), LD + 3: (1, 9, 70, 84), HM: (1, 8, 64, 44), BS: (1, 10, 110, 64), 9: (0, 0, 88, 76)}
    if kind in ("orb", "ending"):
        setup[LD] = (1, 9, 104, 64)
    return song, bpm, setup, end


def render_midi(mid, wav):
    out = subprocess.run([RENDER, mid, SF2, wav, str(MSR)], capture_output=True, text=True, check=True).stdout
    d = dict(kv.split("=") for kv in out.split())
    return {k: int(v) for k, v in d.items()}


def clean_whole_loop_start(song, bpm, setup, end, x, name, fade_s=0.04):
    """A song that loops as a whole file has the notes ringing past its end spliced over its start (MidiSynth's seam),
    so the FIRST play began with about 4 s of the ending's tails (Dec 14). Render the same song without loop markers
    (no seam), take the tails as the difference, and keep only their first fade_s at the start: the loop still joins
    (sample 0 is unchanged) and the tails die out quickly instead of ringing over the opening."""
    markers = song.markers
    song.markers = []
    mid = os.path.join(TMP, name + "_plain.mid")
    wav = os.path.join(TMP, name + "_plain.wav")
    try:
        song.save(mid, bpm, setup, end)
        render_midi(mid, wav)
    finally:
        song.markers = markers
    c, _ = sf.read(wav)
    n = min(len(x), len(c), int(10 * MSR))
    tail = x[:n] - c[:n]
    hot = np.nonzero(np.abs(tail).max(axis=1) > 3 / 32768)[0]
    if not len(hot):
        return x
    s = hot[-1] + 1
    f = min(s, int(fade_s * MSR))
    w = np.zeros(s)
    w[:f] = np.linspace(1, 0, f)
    y = x.copy()
    y[:s] = c[:s] + tail[:s] * w[:, None]
    return y


def encode_ogg(wav, ogg):
    subprocess.run(["ffmpeg", "-y", "-v", "error", "-i", wav, "-map_metadata", "-1", "-fflags", "+bitexact",
                    "-flags:a", "+bitexact", "-c:a", "libvorbis", "-q:a", "4", ogg], check=True)


def make_song(item):
    name = os.path.splitext(item["file"])[0]
    os.makedirs(MIDIDIR, exist_ok=True)
    os.makedirs(TMP, exist_ok=True)
    ogg = os.path.join(BASE, "BGM", item["file"])
    bgm = os.path.splitext(ogg)[0] + ".bgm"
    D = item["orig_seconds"]
    loop = item["orig_loop"]
    if name == "Mute":
        x = np.zeros((int(D * MSR), 2))
        wav = os.path.join(TMP, name + ".wav")
        sf.write(wav, x, MSR, subtype="PCM_16")
        encode_ogg(wav, ogg)
        return ogg, D, None
    mid = os.path.join(MIDIDIR, name + ".mid")
    if name in JINGLES:
        song, bpm, setup, end = compose_jingle(name)
        song.save(mid, bpm, setup, end)
    else:
        if loop and "LoopBegin" in loop:
            lb, le = loop["LoopBegin"] / 1000.0, min(loop["LoopEnd"] / 1000.0, D)
            intro, body = lb, max(4.0, le - lb)
        else:
            intro, body = 0.0, D
        song, bpm, setup, end, _ = compose_loop(name, intro, body)
        song.save(mid, bpm, setup, end)
    wav = os.path.join(TMP, name + ".wav")
    info = render_midi(mid, wav)
    if not info["loopEnd"]:  # the renderer reports 0 when the loop ends at the end of the file
        info["loopEnd"] = info["frames"]
    x, rate = sf.read(wav)
    if name in JINGLES:  # one-shot: trim the release tail once it is silent
        env = np.abs(x).max(axis=1)
        nz = np.nonzero(env > 10 ** (-60 / 20))[0]
        x = x[: (nz[-1] + int(0.05 * MSR)) if len(nz) else len(x)]
        f = min(len(x), int(0.03 * MSR))
        x[-f:] *= np.linspace(1, 0, f)[:, None]
        # Silence up to the original's length (Dec 14): HurryUp's end brings the level music back (LevelViewer
        # bgmFinished), so it keeps the original timing; the other jingles run on frame timers, padding changes nothing.
        if len(x) < int(D * MSR):
            x = np.concatenate([x, np.zeros((int(D * MSR) - len(x), x.shape[1]))])
    else:
        assert info["markers"] == 1 and info["loopEnd"] == len(x), (name, info, len(x))
        if info["loopBegin"] == 0:
            x = clean_whole_loop_start(song, bpm, setup, end, x, name)
    # level: about -15 dBFS RMS, peak at most -1 dBFS (gain only, keeps the loop seamless)
    rms = math.sqrt(float(np.mean(x ** 2))) or 1e-9
    g = min(10 ** (-15 / 20) / rms, 0.89 / max(1e-9, np.abs(x).max()))
    x = x * g
    sf.write(wav, x, MSR, subtype="PCM_16")
    encode_ogg(wav, ogg)
    loop_out = None
    if name not in JINGLES:
        lb_ms = round(info["loopBegin"] / MSR * 1000)
        le_ms = round(info["loopEnd"] / MSR * 1000)
        loop_out = {"LoopBegin": lb_ms, "LoopEnd": le_ms}
        if loop:  # the original had a loop file -> write ours
            with open(bgm, "w", encoding="utf-8", newline="\n") as f:
                f.write('{ "LoopBegin" : %d, "LoopEnd" : %d }\n' % (lb_ms, le_ms))
    return ogg, len(x) / MSR, loop_out


# =============================================================================================== sheet + preview

PREVIEW = ["Sound/1UP.wav", "Sound/HitBlock.wav", "Sound/BreakBlock.wav", "Sound/Item.wav", "Sound/PowerUp.wav",
           "Sound/PipeEnter.wav", "Sound/PowerDown.wav", "Sound/CheckPoint.wav", "Sound/Kicked.wav", "Sound/Pause.wav",
           "Sound/Text.wav", "Sound/DoorKey.wav", "Sound/JumpSpin.wav", "Sound/MessageBlock.wav",
           "BGM/Death.ogg", "BGM/LevelComplete.ogg", "BGM/CastleComplete.ogg", "BGM/HitGoalPost.ogg", "BGM/HurryUp.ogg",
           "BGM/Athletic.ogg", "BGM/Desert.ogg", "BGM/GhostHouse.ogg", "BGM/Airship.ogg", "BGM/Starman.ogg"]


def build_preview(results):
    parts = []
    for rel in PREVIEW:
        p = os.path.join(BASE, rel.replace("/", os.sep))
        if not os.path.exists(p):
            continue
        x, rate = sf.read(p, always_2d=True)
        if rate != MSR:
            x = signal.resample_poly(x, MSR, rate, axis=0)
        if x.shape[1] == 1:
            x = np.repeat(x, 2, axis=1)
        if rel.startswith("BGM/") and os.path.splitext(os.path.basename(rel))[0] in SONGS:
            x = x[: int(20 * MSR)]
            f = int(1.5 * MSR)
            x[-f:] *= np.linspace(1, 0, f)[:, None]
        parts.append(x)
        parts.append(np.zeros((int(0.45 * MSR), 2)))
    y = np.concatenate(parts) * 0.9
    wav = os.path.join(TMP, "preview.wav")
    sf.write(wav, y, MSR, subtype="PCM_16")
    mp3 = os.path.join(OUTROOT, "preview.mp3")
    subprocess.run(["ffmpeg", "-y", "-v", "error", "-i", wav, "-map_metadata", "-1", "-c:a", "libmp3lame", "-b:a", "160k", mp3], check=True)
    return mp3, len(y) / MSR


def build_sheet(manifest, results):
    rows = []
    for it in manifest:
        sub = "Sound" if it["kind"] == "Sound" else "BGM"
        rel = f"base/Resources/{sub}/{it['file']}"
        res = results.get(it["file"], {})
        loop = res.get("loop")
        lp_txt = ""
        if it["orig_loop"]:
            lp_txt = f"orig {it['orig_loop'].get('LoopBegin')}-{it['orig_loop'].get('LoopEnd')} ms; ours {loop['LoopBegin']}-{loop['LoopEnd']} ms (.bgm)" if loop else ""
        elif loop:
            lp_txt = "whole file loops"
        rows.append(f"<tr><td>{it['kind']}</td><td>{it['file']}</td><td>{it['used_for'].replace('<', '&lt;')}</td>"
                    f"<td>{it['orig_seconds']:.2f}</td><td>{res.get('seconds', 0):.2f}</td><td>{lp_txt}</td>"
                    f"<td><audio controls preload=\"none\" src=\"{rel}\"></audio></td></tr>")
    html = ("<!DOCTYPE html><html><head><meta charset=\"utf-8\"><title>Multiverse Revival Beta 7 base audio (ours)</title>"
            "<style>body{font-family:sans-serif;margin:16px}table{border-collapse:collapse}td,th{border:1px solid #ccc;"
            "padding:3px 6px;font-size:13px}th{background:#eee;position:sticky;top:0}audio{height:28px}</style></head><body>"
            "<h1>Beta 7 base audio, made from scratch</h1><p>176 files replacing the borrowed Demo 2.1 / v7.8 audio "
            "(neoarc's Title, CharacterSelect, StageList, CreditsMenu are kept and not listed). Sound effects: synthesised "
            "by tools/audio/make_base_audio.py. Songs: our own compositions rendered through our default.SF2 "
            "(Multiverse Revival NES / Paintra NES) by the game's MidiSynth. <a href=\"preview.mp3\">Preview montage</a>.</p>"
            "<table><tr><th>Kind</th><th>File</th><th>Used for</th><th>Orig s</th><th>Ours s</th><th>Loop</th><th>Listen</th></tr>"
            + "\n".join(rows) + "</table></body></html>")
    p = os.path.join(OUTROOT, "listening.html")
    with open(p, "w", encoding="utf-8") as f:
        f.write(html)
    return p


def main():
    args = sys.argv[1:]
    only = set()
    if "--only" in args:
        only = set(args[args.index("--only") + 1:])
    manifest = json.load(open(os.path.join(HERE, "base_audio_manifest.json"), encoding="utf-8"))
    for sub in ("Sound", "BGM"):
        os.makedirs(os.path.join(BASE, sub), exist_ok=True)
    os.makedirs(TMP, exist_ok=True)
    res_path = os.path.join(OUTROOT, "results.json")
    results = json.load(open(res_path)) if os.path.exists(res_path) else {}
    if "--sheet-only" not in args:
        for it in manifest:
            name = os.path.splitext(it["file"])[0]
            if only and name not in only:
                continue
            if it["kind"] == "Sound" and "--skip-sfx" not in args:
                p, secs = make_sfx(it)
                results[it["file"]] = {"seconds": round(secs, 3)}
            elif it["kind"] == "BGM" and "--skip-songs" not in args:
                p, secs, loop = make_song(it)
                results[it["file"]] = {"seconds": round(secs, 3), "loop": loop}
                print(f"{it['file']}: {secs:.1f}s loop={loop}", flush=True)
        with open(res_path, "w") as f:
            json.dump(results, f, indent=1)
    print("sheet:", build_sheet(manifest, results))
    print("preview:", build_preview(results))


if __name__ == "__main__":
    main()
