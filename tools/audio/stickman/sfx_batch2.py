"""Stickman style, batch 2 sound effects (numpy synthesis, same tools and mastering as sfx_batch1.py).
32 kHz mono 16-bit, -1 dBTP. Paper / ink / rubber flavour, none modelled on Mario's own sounds."""
import os, sys
import numpy as np
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from sfx_batch1 import (t_, env, osc, pulse, fm_bell, noise_band, lowpass, echo, finish, rng, SR)


def place(total, *parts):
    """parts: (start_s, signal, gain)"""
    x = np.zeros(int(total * SR))
    for st, sig, g in parts:
        o = int(st * SR)
        n = min(len(sig), len(x) - o)
        x[o:o + n] += sig[:n] * g
    return x


def item_pop():           # rising rubbery 'bloop' + pluck
    d = 0.28; t = t_(d)
    f = 260 * (820 / 260) ** np.clip(t / 0.09, 0, 1)
    tone = (0.7 * osc(f) + 0.3 * pulse(f, 0.4, 4)) * env(len(t), 0.002, 0.07)
    return place(0.3, (0, tone, 1.0), (0.07, fm_bell(1244.5, 0.2, 1.2, 2.0, 0.06), 0.35))


def power_down():         # three sagging FM 'wah' notes, each bending down
    def wah(f, d):
        t = t_(d)
        ff = f * (1 - 0.07 * t / d)
        ph = 2 * np.pi * np.cumsum(ff) / SR
        idx = 1.6 * np.clip(t / 0.05, 0, 1) * (1 - 0.6 * t / d)
        return np.sin(ph + idx * np.sin(ph)) * env(len(t), 0.01, None, 1.0)
    return echo(place(0.78, (0, wah(659.3, 0.17), 1), (0.19, wah(523.3, 0.17), 1), (0.38, wah(415.3, 0.36), 1)),
                90, 0.25, 0.15, 2)


def kicked():             # paper 'thwack'
    d = 0.14; t = t_(d)
    f = 220 * (80 / 220) ** np.clip(t / 0.05, 0, 1)
    return osc(f) * env(len(t), 0.001, 0.035) + noise_band(d, 1200, 4500) * env(len(t), 0.001, 0.02) * 0.8


def hit_block():          # hollow wooden bonk: two damped modes + tick
    d = 0.2; t = t_(d)
    x = np.sin(2 * np.pi * 330 * t) * np.exp(-t / 0.05) + 0.6 * np.sin(2 * np.pi * 787 * t) * np.exp(-t / 0.03)
    x += 0.4 * np.sin(2 * np.pi * 1490 * t) * np.exp(-t / 0.012)
    x += noise_band(d, 2000, 6000) * np.exp(-t / 0.004) * 0.5
    return x


def break_block():        # paper crumple: many tiny noise grains + low thump
    d = 0.42
    x = np.zeros(int(d * SR))
    for k in range(26):
        st = rng.uniform(0, 0.28) * (k / 26) ** 0.6
        g = noise_band(0.02, rng.uniform(1500, 3500), rng.uniform(4500, 9000)) * np.hanning(int(0.02 * SR))
        o = int(st * SR)
        x[o:o + len(g)] += g * rng.uniform(0.4, 1.0) * (1 - st / 0.35)
    t = t_(0.15)
    thump = osc(140 * (60 / 140) ** (t / 0.15)) * env(len(t), 0.001, 0.04)
    return place(d, (0, x, 1.0), (0, thump, 0.9))


def throw_fireball():     # ink flick: noise sweep up + short pitched 'fwip'
    d = 0.16; t = t_(d)
    lo = 700 * (3500 / 700) ** (t / d)
    n = rng.standard_normal(len(t))
    # moving band: sum of three fixed bands crossfaded along the sweep
    bands = [noise_band(d, a, b) for a, b in [(600, 1500), (1500, 3200), (3200, 7000)]]
    w = np.clip(np.stack([1 - t / d * 2, 1 - np.abs(t / d - 0.5) * 2, t / d * 2 - 1]), 0, 1)
    sweep = sum(b * wi for b, wi in zip(bands, w)) * env(len(t), 0.005, None, 1.5)
    tone = osc(lo * 0.5) * env(len(t), 0.002, 0.03) * 0.4
    return sweep + tone


def vine():               # growing stalk: wobbling up-glide + leafy shaker ticks
    d = 0.95; t = t_(d)
    f = 330 * (1320 / 330) ** (t / d) * (1 + 0.05 * np.sin(2 * np.pi * 11 * t))
    tone = (0.6 * osc(f) + 0.4 * pulse(f, 0.3, 4)) * np.clip(t / 0.04, 0, 1) * env(len(t), 0.001, None, 0.6)
    ticks = np.zeros(len(t))
    for k in range(9):
        o = int((0.05 + k * 0.1) * SR)
        g = noise_band(0.015, 4000, 9000) * np.hanning(int(0.015 * SR))
        ticks[o:o + len(g)] += g * 0.4
    return tone * 0.8 + ticks


def swim_jump():          # three quick bubbles
    def bub(f0, f1, d=0.035):
        t = t_(d)
        return osc(f0 * (f1 / f0) ** (t / d)) * np.sin(np.pi * t / d) ** 2
    return place(0.2, (0, bub(380, 880), 1), (0.05, bub(500, 1100), 0.8), (0.1, bub(440, 1000), 0.6))


def jump_spin():          # whirl: tremolo noise + rising tone
    d = 0.36; t = t_(d)
    am = 0.5 + 0.5 * np.sin(2 * np.pi * 26 * t)
    air = noise_band(d, 1200, 5000) * am * env(len(t), 0.01, None, 1.3) * 0.7
    f = 500 * (1000 / 500) ** (t / d)
    tone = osc(f) * am * env(len(t), 0.005, None, 1.6) * 0.5
    return air + tone


def pause():              # 'tink-tonk' down a fourth
    return place(0.5, (0, fm_bell(1396.9, 0.3, 1.5, 3.5, 0.08), 1.0), (0.09, fm_bell(1046.5, 0.38, 1.5, 3.5, 0.11), 1.0))


def check_point():        # 'ding-ding' + high sparkle
    return echo(place(0.95, (0, fm_bell(1760, 0.4, 2.0, 3.5, 0.12), 0.8), (0.12, fm_bell(1760, 0.6, 2.0, 3.5, 0.16), 0.9),
                      (0.24, fm_bell(2637, 0.6, 1.4, 4.0, 0.16), 0.6)), 85, 0.3, 0.2, 2)


def door_open():          # paper-hinge creak + soft thunk
    d = 0.5; t = t_(d)
    f = (115 + 45 * t / d) * (1 + 0.03 * rng.standard_normal(len(t)).cumsum() / np.sqrt(np.arange(1, len(t) + 1)))
    saw = (2 * ((np.cumsum(f) / SR) % 1) - 1)
    creak = lowpass(saw * (0.5 + 0.5 * np.abs(np.sin(2 * np.pi * 9 * t))), 2500) * env(len(t), 0.02, None, 0.8) * 0.6
    tt = t_(0.12)
    thunk = osc(160 * (90 / 160) ** (tt / 0.12)) * env(len(tt), 0.001, 0.03)
    return place(0.58, (0, creak, 1), (0.44, thunk, 0.8))


def door_close():         # thunk + latch click
    tt = t_(0.16)
    thunk = osc(130 * (70 / 130) ** (tt / 0.16)) * env(len(tt), 0.001, 0.045) + noise_band(0.16, 300, 1500) * env(len(tt), 0.001, 0.015) * 0.5
    click = hit_block()[:int(0.05 * SR)] * np.hanning(int(0.1 * SR))[int(0.05 * SR):]
    return place(0.28, (0, thunk, 1), (0.09, click, 0.5))


def cannon():             # cartoon 'pomf' boom
    d = 0.7; t = t_(d)
    boom = osc(95 * (38 / 95) ** np.clip(t / 0.25, 0, 1)) * env(len(t), 0.002, 0.14)
    blast = lowpass(rng.standard_normal(len(t)), 900) * env(len(t), 0.001, 0.08) * 1.2
    pop = noise_band(d, 1500, 5000) * env(len(t), 0.001, 0.01) * 0.5
    return boom + blast + pop


def flag_down():          # slide-down whistle with ratchet ticks
    d = 1.0; t = t_(d)
    f = 1500 * (330 / 1500) ** (t / d) * (1 + 0.01 * np.sin(2 * np.pi * 6 * t))
    whistle = (0.85 * osc(f) + 0.15 * osc(2 * f)) * np.clip(t / 0.03, 0, 1) * env(len(t), 0.001, None, 0.5) * 0.7
    ticks = np.zeros(len(t))
    for k in range(22):
        o = int(k * 0.045 * SR)
        g = hit_block()[:int(0.02 * SR)] * np.hanning(int(0.04 * SR))[int(0.02 * SR):]
        ticks[o:o + len(g)] += g * 0.35
    return whistle + ticks


def clock():              # quick 'tick' (time pickup), like the original's 0.09 s
    d = 0.11; t = t_(d)
    return np.sin(2 * np.pi * 2400 * t) * np.exp(-t / 0.012) + 0.5 * np.sin(2 * np.pi * 3600 * t) * np.exp(-t / 0.008) \
        + noise_band(d, 3000, 8000) * np.exp(-t / 0.003) * 0.4


if __name__ == "__main__":
    res = [finish(n, f()) for n, f in [("ItemPop", item_pop), ("PowerDown", power_down), ("Kicked", kicked),
                                        ("HitBlock", hit_block), ("BreakBlock", break_block),
                                        ("ThrowFireball", throw_fireball), ("Vine", vine), ("SwimJump", swim_jump),
                                        ("JumpSpin", jump_spin), ("Pause", pause), ("CheckPoint", check_point),
                                        ("DoorOpen", door_open), ("DoorClose", door_close), ("Cannon", cannon),
                                        ("FlagDown", flag_down), ("Clock", clock)]]
    for n, d, tp in res:
        print(f"{n:14s} {d:5.2f} s  {tp:5.2f} dBTP")
