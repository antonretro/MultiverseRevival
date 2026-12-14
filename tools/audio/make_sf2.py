"""Multiverse Revival's base default.SF2: our own NES / Sunsoft-style SoundFont, synthesised from scratch.

This is Anthony's own "Paintra NES" font (Paintra repo: tools/soundfont/make_paintra_sf2.py, Oct 2026), brought over
unchanged in its sounds: every sample is generated here from math (pulse/triangle/noise waveforms, an LFSR, and a
Sunsoft/Gimmick-style bass synthesised additively and passed through NES-style 1-bit delta encoding). Nothing is
ripped from any game. With the Paintra INFO the original script rebuilds Paintra_NES.sf2 byte for byte
(md5 c2f2c27a9640233ee5824eb42d044d41), which is how it was confirmed to be ours.

Changes for Multiverse Revival (sounds unchanged):
  * INFO names Multiverse Revival + credit / licence lines (INAM, IENG, ICOP).
  * The drum kit's 7 sounds are also mapped onto the other common GM drum keys (35 kick, 40 snare, 44 pedal hat,
    41/43/47/50 toms, 51/52/55/57/59 cymbals, ...) so any MIDI's drums play instead of falling silent.

    python -I tools/audio/make_sf2.py [out.sf2]          (default E:/mvr_audio/default.SF2)
    python -I tools/audio/make_sf2.py --check file.sf2   (parse back + structure checks)

Bank 0 = General MIDI (all 128 programs mapped to NES voices), bank 1 = named presets,
bank 128 preset 0 = drum kit (General MIDI drum keys).
"""
import math
import os
import struct
import sys

import numpy as np

OUT = r"E:\mvr_audio\default.SF2"
INSTANT = -12000          # timecents for "instant"


def tc(seconds):
    """Seconds -> SoundFont timecents."""
    return INSTANT if seconds <= 0.001 else int(round(1200 * math.log2(seconds)))


def to16(x, gain=0.8):
    x = np.clip(np.asarray(x, dtype=np.float64) * gain, -1, 1)
    return (x * 32767).astype("<i2")


# ---------------------------------------------------------------- waveforms
def pulse_cycle(duty, n=128):
    hi = int(round(n * duty))
    c = np.full(n, -1.0)
    c[:hi] = 1.0
    return c - c.mean()                     # remove DC so loops sit centred


def nes_triangle_cycle(n=128):
    """The NES triangle: 32 steps of a 4-bit (0-15) staircase, each held n/32 samples."""
    steps = list(range(15, -1, -1)) + list(range(0, 16))
    hold = n // 32
    c = np.repeat(np.array(steps, dtype=np.float64), hold)
    return (c / 7.5) - 1.0


def nes_noise(length, short_mode=False, hold=2):
    """15-bit LFSR like the NES noise channel (short mode = metallic 93-step loop)."""
    reg = 1
    tap = 6 if short_mode else 1
    out = np.empty(length)
    v = 0.0
    for i in range(length):
        if i % hold == 0:
            bit = (reg ^ (reg >> tap)) & 1
            reg = (reg >> 1) | (bit << 14)
            v = 1.0 if (reg & 1) == 0 else -1.0
        out[i] = v
    return out


def dpcm_encode(sig, rate_out):
    """NES DPCM: a 7-bit level that can only move +/-2 per step. Tracking a smooth signal this
    way is what gives NES sampled bass its gritty, punchy edge."""
    level = 64
    out = np.empty(len(sig))
    target = (np.asarray(sig) * 0.5 + 0.5) * 127
    for i, t in enumerate(target):
        if t > level and level <= 125:
            level += 2
        elif t < level and level >= 2:
            level -= 2
        out[i] = level
    return (out / 63.5) - 1.0


def lowpass2(x, rate, cutoff):
    """Two cascaded one-pole low-passes (12 dB/oct), like a console's output smoothing."""
    a = 1 - math.exp(-2 * math.pi * cutoff / rate)
    y = np.empty(len(x)); s1 = s2 = 0.0
    for i, v in enumerate(x):
        s1 += a * (v - s1); s2 += a * (s1 - s2); y[i] = s2
    return y


def paintra_bass_smooth(rate=33144, root_hz=130.813, seconds=0.9):
    """Original Sunsoft-STYLE bass (C3), additive synthesis to that sound's measured traits (no
    sample data used): flat loudness (punch comes from short notes), instant attack, strong
    2nd-4th harmonics softening over ~0.2 s, a slow ~8 Hz 'growl' wobble, NES-style 1-bit
    delta encoding, then low-passed so the stepping texture is felt but there is no
    high-frequency fizz (almost all of the energy stays under 1 kHz). Loops on the tail."""
    n = int(rate * seconds)
    t = np.arange(n) / rate
    early = [1.0, 0.45, 0.32, 0.30, 0.22, 0.26, 0.17, 0.12]
    late  = [1.0, 0.40, 0.17, 0.14, 0.05, 0.03, 0.03, 0.02]
    phase = [0.0, 0.9, 1.7, 0.4, 2.3, 1.1, 2.9, 0.6]
    y = np.zeros(n)
    for k in range(8):
        amp = late[k] + (early[k] - late[k]) * np.exp(-t / 0.08)
        y += amp * np.sin(2 * math.pi * root_hz * (k + 1) * t + phase[k])
    y *= 1.0 + 0.14 * np.sin(2 * math.pi * 8.0 * t)            # the slow "gurr" wobble
    y = y * np.minimum(1.0, t / 0.0008)
    y = y / max(1e-9, np.max(np.abs(y))) * 0.92
    enc = dpcm_encode(y, rate)
    enc = lowpass2(enc - np.mean(enc), rate, 1250)
    enc = enc / max(1e-9, np.max(np.abs(enc))) * 0.98 / 0.8   # full level (to16 applies 0.8)
    period = rate / root_hz
    loop_len = int(round(rate / 8.0 * 2))                       # 2 wobble cycles = seamless loop
    loop_len = int(round(loop_len / period) * period)
    loop_end = n - 16
    return enc, rate, 48, loop_end - loop_len, loop_end


def paintra_bass(rate=33144, root_hz=65.406, seconds=0.9):
    """Original synthesized bass (C2): saw + square body with a fast filter sweep and a punchy
    attack, then DPCM-encoded. Loopable steady tail."""
    n = int(rate * seconds)
    t = np.arange(n) / rate
    ph = (t * root_hz) % 1.0
    saw = 2 * ph - 1
    sq = np.where(ph < 0.5, 1.0, -1.0)
    body = 0.7 * saw + 0.35 * sq
    # one-pole low-pass whose cutoff sweeps down (bright pluck -> round tail)
    cutoff = 300 + 2600 * np.exp(-t * 18)
    y = np.empty(n)
    acc = 0.0
    for i in range(n):
        a = 1 - math.exp(-2 * math.pi * cutoff[i] / rate)
        acc += a * (body[i] - acc)
        y[i] = acc
    env = np.minimum(1.0, t / 0.004) * (0.65 + 0.35 * np.exp(-t * 7))
    y = y * env
    y = y / max(1e-9, np.max(np.abs(y))) * 0.95
    enc = dpcm_encode(y, rate)
    period = rate / root_hz
    loop_len = int(round(period * 6))
    loop_end = n - 16
    loop_start = loop_end - loop_len
    return enc, rate, 36, loop_start, loop_end


# ---------------------------------------------------------------- drums
def drum_kick(rate=44100):
    n = int(rate * 0.35)
    t = np.arange(n) / rate
    f = 45 + 110 * np.exp(-t * 28)                 # pitch drop
    ph = np.cumsum(f / rate)
    tri = 2 * np.abs(2 * (ph % 1.0) - 1) - 1
    tri = np.round(tri * 7.5) / 7.5                # 4-bit steps, like the NES triangle
    return tri * np.exp(-t * 9)


def drum_snare(rate=44100):
    n = int(rate * 0.25)
    t = np.arange(n) / rate
    nz = nes_noise(n, hold=3)
    tone = np.where(((t * 190) % 1.0) < 0.5, 1.0, -1.0)
    return 0.8 * nz * np.exp(-t * 16) + 0.35 * tone * np.exp(-t * 30)


def drum_hat(rate=44100, open_=False):
    n = int(rate * (0.35 if open_ else 0.06))
    t = np.arange(n) / rate
    return nes_noise(n, short_mode=True, hold=1) * np.exp(-t * (7 if open_ else 55))


def drum_tom(rate=44100, base=110):
    n = int(rate * 0.3)
    t = np.arange(n) / rate
    f = base + base * 0.8 * np.exp(-t * 20)
    ph = np.cumsum(f / rate)
    tri = 2 * np.abs(2 * (ph % 1.0) - 1) - 1
    return np.round(tri * 7.5) / 7.5 * np.exp(-t * 8)


def drum_crash(rate=44100):
    n = int(rate * 1.4)
    t = np.arange(n) / rate
    return nes_noise(n, hold=1) * np.exp(-t * 2.6)


# ---------------------------------------------------------------- SF2 writer
class SF2:
    def __init__(self):
        self.samples = []      # (name, int16 array, rate, root, loop_start, loop_end)
        self.instruments = []  # (name, [zone gens list])
        self.presets = []      # (name, program, bank, [zone gens list])

    def add_sample(self, name, data, rate, root, loop_start=0, loop_end=0):
        self.samples.append((name, to16(data), rate, root, loop_start, loop_end))
        return len(self.samples) - 1

    def add_instrument(self, name, zones):
        self.instruments.append((name, zones))
        return len(self.instruments) - 1

    def add_preset(self, name, program, bank, instrument):
        self.presets.append((name, program, bank, [[(41, instrument)]]))

    @staticmethod
    def _name(s):
        return s.encode("ascii")[:19].ljust(20, b"\0")

    @staticmethod
    def _gen(oper, amount):
        if oper in (43, 44):                     # ranges: lo, hi bytes
            return struct.pack("<HBB", oper, amount[0], amount[1])
        if amount < 0:
            return struct.pack("<Hh", oper, amount)
        return struct.pack("<HH", oper, amount)

    def write(self, path):
        smpl = b""
        shdr = b""
        pos = 0
        for name, data, rate, root, ls, le in self.samples:
            start = pos
            end = pos + len(data)
            smpl += data.tobytes() + b"\0\0" * 46
            loop_s = start + (ls if le else 0)
            loop_e = start + (le if le else len(data) - 1)
            shdr += self._name(name) + struct.pack("<IIIIIBbHH", start, end, loop_s, loop_e, rate, root, 0, 0, 1)
            pos = end + 46
        shdr += self._name("EOS") + b"\0" * 26

        inst = ibag = igen = b""
        bag_i = gen_i = 0
        for name, zones in self.instruments:
            inst += self._name(name) + struct.pack("<H", bag_i)
            for z in zones:
                ibag += struct.pack("<HH", gen_i, 0)
                for oper, amount in z:
                    igen += self._gen(oper, amount)
                    gen_i += 1
                bag_i += 1
        inst += self._name("EOI") + struct.pack("<H", bag_i)
        ibag += struct.pack("<HH", gen_i, 0)
        igen += b"\0\0\0\0"
        imod = b"\0" * 10

        phdr = pbag = pgen = b""
        bag_p = gen_p = 0
        for name, prog, bank, zones in self.presets:
            phdr += self._name(name) + struct.pack("<HHHIII", prog, bank, bag_p, 0, 0, 0)
            for z in zones:
                pbag += struct.pack("<HH", gen_p, 0)
                for oper, amount in z:
                    pgen += self._gen(oper, amount)
                    gen_p += 1
                bag_p += 1
        phdr += self._name("EOP") + struct.pack("<HHHIII", 0, 0, bag_p, 0, 0, 0)
        pbag += struct.pack("<HH", gen_p, 0)
        pgen += b"\0\0\0\0"
        pmod = b"\0" * 10

        def chunk(cid, data):
            pad = b"\0" if len(data) % 2 else b""
            return cid + struct.pack("<I", len(data)) + data + pad

        def lst(lid, body):
            return chunk(b"LIST", lid + body)

        info = lst(b"INFO", chunk(b"ifil", struct.pack("<HH", 2, 1))
                   + chunk(b"isng", b"EMU8000\0")
                   + chunk(b"INAM", b"Multiverse Revival NES\0")
                   + chunk(b"IENG", b"Multiverse Revival (AntonRetro)\0")
                   + chunk(b"ICOP", b"Free to use in Multiverse Revival (and its levels, songs and videos). Made by AntonRetro.\0")
                   + chunk(b"ICMT", b"Paintra NES instruments by AntonRetro. All samples synthesized from math; no ripped audio.\0")
                   + chunk(b"ISFT", b"make_sf2.py (from make_paintra_sf2.py)\0"))
        sdta = lst(b"sdta", chunk(b"smpl", smpl))
        pdta = lst(b"pdta", chunk(b"phdr", phdr) + chunk(b"pbag", pbag) + chunk(b"pmod", pmod)
                   + chunk(b"pgen", pgen) + chunk(b"inst", inst) + chunk(b"ibag", ibag)
                   + chunk(b"imod", imod) + chunk(b"igen", igen) + chunk(b"shdr", shdr))
        body = b"sfbk" + info + sdta + pdta
        with open(path, "wb") as f:
            f.write(b"RIFF" + struct.pack("<I", len(body)) + body)


def env(attack=0.0, hold=0.0, decay=0.0, sustain_db=0.0, release=0.08):
    """Volume envelope generators. sustain_db = attenuation in dB while held."""
    return [(34, tc(attack)), (35, tc(hold)), (36, tc(decay) if decay else INSTANT),
            (37, int(sustain_db * 10)), (38, tc(release))]


def looped(sample, root, extra=()):
    return [(43, (0, 127))] + list(extra) + [(54, 1), (58, root), (53, sample)]


def build(out=OUT):
    sf = SF2()
    CYC = 128
    # single-cycle loops: rate chosen so one cycle = A4 (440 Hz) at root key 69
    rate_cyc = 440 * CYC
    s_p12 = sf.add_sample("Pulse12", pulse_cycle(0.125, CYC), rate_cyc, 69, 0, CYC)
    s_p25 = sf.add_sample("Pulse25", pulse_cycle(0.25, CYC), rate_cyc, 69, 0, CYC)
    s_p50 = sf.add_sample("Pulse50", pulse_cycle(0.5, CYC), rate_cyc, 69, 0, CYC)
    s_tri = sf.add_sample("Triangle", nes_triangle_cycle(CYC), rate_cyc, 69, 0, CYC)
    nl = nes_noise(32767, hold=1)
    s_nl = sf.add_sample("NoiseLong", nl, 44100, 60, 0, len(nl))
    ns = nes_noise(93 * 4, short_mode=True, hold=1)
    s_ns = sf.add_sample("NoiseShort", ns, 44100, 60, 0, len(ns))
    bass, b_rate, b_root, b_ls, b_le = paintra_bass_smooth()
    s_bass = sf.add_sample("PaintraBass", bass, b_rate, b_root, b_ls, b_le)
    grit, g_rate, g_root, g_ls, g_le = paintra_bass()
    s_grit = sf.add_sample("PaintraBassGrit", grit, g_rate, g_root, g_ls, g_le)

    lead = env(release=0.06)
    I = {}
    I["p12"] = sf.add_instrument("Pulse 12.5%", [looped(s_p12, 69, lead)])
    I["p25"] = sf.add_instrument("Pulse 25%", [looped(s_p25, 69, lead)])
    I["p50"] = sf.add_instrument("Pulse 50%", [looped(s_p50, 69, lead)])
    I["tri"] = sf.add_instrument("Triangle", [looped(s_tri, 69, env(release=0.03))])
    I["nl"] = sf.add_instrument("Noise Long", [looped(s_nl, 60, lead)])
    I["ns"] = sf.add_instrument("Noise Metallic", [looped(s_ns, 60, lead)])
    I["bass"] = sf.add_instrument("Paintra Bass", [looped(s_bass, b_root, env(release=0.05))])
    I["grit"] = sf.add_instrument("Paintra Bass Grit", [looped(s_grit, g_root, env(release=0.05))])
    vib = [(6, 22), (23, tc(0.18)), (24, 400)]          # vibLfoToPitch 22c, delay 0.18s, ~5.5 Hz
    I["vib"] = sf.add_instrument("Pulse 25% Vibrato", [looped(s_p25, 69, lead + vib)])
    I["pluck"] = sf.add_instrument("Pulse 12.5% Pluck", [looped(s_p12, 69, env(decay=0.35, sustain_db=60, release=0.05))])
    I["bell"] = sf.add_instrument("Paintra Bell", [looped(s_p50, 69, env(decay=0.9, sustain_db=70, release=0.4) + [(51, 12)])])
    I["tbass"] = sf.add_instrument("Triangle Bass", [looped(s_tri, 69, env(release=0.02) + [(51, -12)])])

    # drums: one-shot samples on their GM keys
    kit = [(36, "Kick", drum_kick()), (38, "Snare", drum_snare()), (42, "HatClosed", drum_hat()),
           (46, "HatOpen", drum_hat(open_=True)), (45, "TomLow", drum_tom(base=95)),
           (48, "TomHigh", drum_tom(base=150)), (49, "Crash", drum_crash())]
    zones = []
    sid = {}
    for key, name, data in kit:
        s = sf.add_sample(name, data, 44100, key)
        sid[key] = s
        zones.append([(43, (key, key)), (38, tc(0.3)), (58, key), (53, s)])
    # Multiverse Revival: the other common GM drum keys reuse the same 7 sounds. Toms are pitched by their key
    # distance from the source tom (a spread like a real kit); everything else plays the source unchanged.
    extra = {35: 36, 37: 38, 39: 38, 40: 38, 41: 45, 43: 45, 44: 42, 47: 45, 50: 48,
             51: 46, 52: 49, 53: 46, 54: 42, 55: 49, 57: 49, 59: 46}
    toms = {41, 43, 47, 50}
    for key, src in sorted(extra.items()):
        zones.append([(43, (key, key)), (38, tc(0.3)), (58, src if key in toms else key), (53, sid[src])])
    I["kit"] = sf.add_instrument("Paintra Kit", zones)

    # BANK 0 = GENERAL MIDI. Every GM program number points at an NES voice, so any MIDI file
    # (e.g. bass on program 33) plays the right instrument in any SF2 player. Same mapping as
    # tools/soundfont/render_midi.py gm_voice().
    def gm_voice(prog):
        if prog < 8:   return "p25", "Piano"
        if prog < 16:  return "bell", "Chromatic"
        if prog < 24:  return "p50", "Organ"
        if prog < 32:  return "pluck", "Guitar"
        if prog < 40:  return "bass", "Bass"
        if prog < 56:  return "tri", "Strings"
        if prog < 64:  return "p50", "Brass"
        if prog < 80:  return "vib", "Reed/Pipe"
        if prog < 88:  return "p12", "Synth Lead"
        if prog < 104: return "tri", "Pad/FX"
        return "pluck", "Ethnic/SFX"
    for prog in range(128):
        key, fam = gm_voice(prog)
        sf.add_preset(f"GM{prog:03d} {fam}", prog, 0, I[key])
    # BANK 1 = the named presets, to pick by hand.
    for prog, key, name in [(0, "p12", "Pulse 12.5%"), (1, "p25", "Pulse 25%"), (2, "p50", "Pulse 50%"),
                            (3, "tri", "Triangle"), (4, "nl", "Noise Long"), (5, "ns", "Noise Metallic"),
                            (6, "bass", "Paintra Bass"), (7, "vib", "Pulse 25% Vibrato"),
                            (8, "pluck", "Pulse 12.5% Pluck"), (9, "bell", "Paintra Bell"),
                            (10, "tbass", "Triangle Bass"), (11, "grit", "Paintra Bass Grit")]:
        sf.add_preset(name, prog, 1, I[key])
    sf.add_preset("Paintra Kit", 0, 128, I["kit"])
    os.makedirs(os.path.dirname(os.path.abspath(out)), exist_ok=True)
    sf.write(out)
    return out


# ---------------------------------------------------------------- checker (parse back, structure rules of SF2 2.01)
def check(path):
    b = open(path, "rb").read()
    assert b[:4] == b"RIFF" and b[8:12] == b"sfbk", "not sfbk"
    assert struct.unpack("<I", b[4:8])[0] + 8 == len(b), "RIFF size mismatch"
    p, ck = 12, {}
    info = {}
    while p < len(b):
        cid, sz = b[p:p + 4], struct.unpack("<I", b[p + 4:p + 8])[0]
        assert cid == b"LIST", cid
        kind = b[p + 8:p + 12]
        q, end = p + 12, p + 8 + sz
        while q < end:
            sid, s2 = b[q:q + 4].decode(), struct.unpack("<I", b[q + 4:q + 8])[0]
            data = b[q + 8:q + 8 + s2]
            if kind == b"INFO":
                info[sid] = data.split(b"\0")[0].decode("ascii", "replace") if sid != "ifil" else struct.unpack("<HH", data)
            ck[sid] = data
            q += 8 + s2 + (s2 & 1)
        assert q == end, f"sub-chunks overrun in {kind}"
        p = end + (sz & 1)
    sizes = {"phdr": 38, "pbag": 4, "pmod": 10, "pgen": 4, "inst": 22, "ibag": 4, "imod": 10, "igen": 4, "shdr": 46}
    for k, s in sizes.items():
        assert k in ck and len(ck[k]) % s == 0, f"{k} size"
    n = {k: len(ck[k]) // s for k, s in sizes.items()}
    nsmpl = len(ck["smpl"]) // 2
    phdr = [struct.unpack("<20sHHHIII", ck["phdr"][i * 38:(i + 1) * 38]) for i in range(n["phdr"])]
    inst = [struct.unpack("<20sH", ck["inst"][i * 22:(i + 1) * 22]) for i in range(n["inst"])]
    shdr = [struct.unpack("<20sIIIIIBbHH", ck["shdr"][i * 46:(i + 1) * 46]) for i in range(n["shdr"])]
    pbag = [struct.unpack("<HH", ck["pbag"][i * 4:(i + 1) * 4]) for i in range(n["pbag"])]
    ibag = [struct.unpack("<HH", ck["ibag"][i * 4:(i + 1) * 4]) for i in range(n["ibag"])]
    pgen = [struct.unpack("<Hh", ck["pgen"][i * 4:(i + 1) * 4]) for i in range(n["pgen"])]
    igen = [struct.unpack("<Hh", ck["igen"][i * 4:(i + 1) * 4]) for i in range(n["igen"])]
    assert phdr[-1][0].rstrip(b"\0") == b"EOP" and inst[-1][0].rstrip(b"\0") == b"EOI" and shdr[-1][0].rstrip(b"\0") == b"EOS"
    for i in range(len(phdr) - 1):
        assert phdr[i][3] <= phdr[i + 1][3] < len(pbag)
    for i in range(len(inst) - 1):
        assert inst[i][1] <= inst[i + 1][1] < len(ibag)
    for i in range(len(pbag) - 1):
        assert pbag[i][0] <= pbag[i + 1][0] < len(pgen) + 1
    for i in range(len(ibag) - 1):
        assert ibag[i][0] <= ibag[i + 1][0] <= len(igen)
    for g in pgen[:-1]:
        if g[0] == 41:
            assert 0 <= g[1] < len(inst) - 1
    for g in igen[:-1]:
        if g[0] == 53:
            assert 0 <= g[1] < len(shdr) - 1
    for s in shdr[:-1]:
        nm, st, en, ls, le = s[0], s[1], s[2], s[3], s[4]
        assert 0 <= st < en <= nsmpl, nm
        assert st <= ls < le <= en, nm
    progs = sorted((p[2], p[1]) for p in phdr[:-1])
    print(f"{path}: {len(b):,} bytes, INFO {info}")
    print(f"  presets {len(phdr) - 1} (bank0 {sum(1 for b_, _ in progs if b_ == 0)}, bank128 {sum(1 for b_, _ in progs if b_ == 128)}),"
          f" instruments {len(inst) - 1}, samples {len(shdr) - 1}, sample frames {nsmpl:,}")
    return True


if __name__ == "__main__":
    if len(sys.argv) > 2 and sys.argv[1] == "--check":
        check(sys.argv[2])
    else:
        path = build(sys.argv[1] if len(sys.argv) > 1 else OUT)
        print("wrote", path, os.path.getsize(path), "bytes")
        check(path)

