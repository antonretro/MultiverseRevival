"""SM64 sound samples straight from the user's ROM: walk the sound bank (ctl) to find every sample in the sample
table (tbl), number them like the decomp's tools/disassemble_sound.py (assets.json "sound/samples/...": ["@sound", N]),
and decode N64 VADPCM to 16-bit WAV (algorithm as the decomp's tools/aifc_decode.c). Our own code; no decomp tool runs.

    sample_wav('sound/samples/sfx_mario/04_mario_yahoo.aiff', path)
"""
import json, os, struct, wave
from functools import lru_cache
import numpy as np
import rom


def _seqfile(data, magic):
    m, n = struct.unpack('>HH', data[:4])
    assert m == magic
    return [struct.unpack('>II', data[4 + i * 8:12 + i * 8]) for i in range(n)]


class Sample:
    def __init__(self, data, book, rate, loop=None):
        self.data, self.book, self.rate, self.loop = data, book, rate, loop   # loop: (start, end) in frames or None


@lru_cache(maxsize=None)
def samples():
    """-> list of Sample in the decomp's '@sound' index order."""
    return _parse()[0]


@lru_cache(maxsize=None)
def instruments():
    """-> {(ctl bank index, instrument index): (lo, med, hi, range_lo, range_hi)}, each sound = (sample index, tuning)."""
    return _parse()[1]


@lru_cache(maxsize=None)
def _parse():
    am = json.load(open(os.path.join(rom.DECOMP, 'assets.json'), encoding='utf-8'))   # incl. the '@sound' rows
    csize, cloc = am['@sound ctl us'][0], am['@sound ctl us'][1]['us'][0]
    tsize, tloc = am['@sound tbl us'][0], am['@sound tbl us'][1]['us'][0]
    r = rom.rom()
    ctl, tbl = r[cloc:cloc + csize], r[tloc:tloc + tsize]
    ctl_e, tbl_e = _seqfile(ctl, 1), _seqfile(tbl, 2)
    banks = {}                                # tbl offset -> {sample offset: [bytes, book, tunings, loop]}
    order = []
    inst_raw, bank_of = {}, []
    for (co, cl), (to, tl) in zip(ctl_e, tbl_e):
        if to not in banks:
            banks[to] = {}; order.append(to)
        bank_data = tbl[to:to + tl]
        entries = banks[to]
        d = ctl[co + 16:co + cl]
        n_inst, n_drum, _ = struct.unpack('>III', ctl[co:co + 12])
        sounds = []                           # (sample struct addr, tuning)
        for i in range(n_inst):
            a = struct.unpack('>I', d[4 + i * 4:8 + i * 4])[0]
            if a:
                _, rlo, rhi = struct.unpack('>BBB', d[a:a + 3])
                snd = []
                for k in range(3):
                    sa, tun = struct.unpack('>If', d[a + 8 + k * 8:a + 16 + k * 8])
                    if sa:
                        sounds.append((sa, tun))
                    snd.append((sa, tun) if sa else None)
                inst_raw[(len(bank_of), i)] = (to, d, snd, rlo, rhi)
        if n_drum:
            base = struct.unpack('>I', d[:4])[0]
            for i in range(n_drum):
                a = struct.unpack('>I', d[base + i * 4:base + i * 4 + 4])[0]
                sa, tun = struct.unpack('>If', d[a + 4:a + 12])
                sounds.append((sa, tun))
        for sa, tun in sounds:
            _, addr, loop, book, size = struct.unpack('>IIIII', d[sa:sa + 20])
            if size % 9:
                size -= 1
            order_, npred = struct.unpack('>ii', d[book:book + 8])
            table = struct.unpack(f'>{8 * order_ * npred}h', d[book + 8:book + 8 + 16 * order_ * npred])
            ls, le, lc = struct.unpack('>IIi', d[loop:loop + 12])
            e = entries.setdefault(addr, [bank_data[addr:addr + size], (order_, npred, table), [],
                                          (ls, le) if lc != 0 else None])
            e[2].append(tun)
        bank_of.append(to)
    out, index = [], {}
    for to in order:
        for addr in sorted(banks[to]):
            data, book, tun, loop = banks[to][addr]
            t = set(tun)
            rate = 32000 * tun[0] if len(t) == 1 else (16000 if min(tun) <= 0.5 <= max(tun) else 32000)
            index[(to, addr)] = len(out)
            out.append(Sample(data, book, int(round(rate)), loop))
    insts = {}
    for key, (to, d, snd, rlo, rhi) in inst_raw.items():
        res = []
        for x in snd:
            if x is None:
                res.append(None); continue
            sa, tun = x
            addr = struct.unpack('>I', d[sa + 4:sa + 8])[0]
            res.append((index[(to, addr)], tun))
        insts[key] = (res[0], res[1], res[2], rlo, rhi)
    return out, insts, index


def _envelope(d, off):
    """An AdsrEnvelope at ctl offset off -> [(delay, arg)] (s16 pairs) up to and including the first command
    (delay <= 0: 0 disable, -1 hang, -2 goto arg, -3 restart)."""
    env = []
    for i in range(32):
        dl, arg = struct.unpack('>hh', d[off + i * 4:off + i * 4 + 4])
        env.append((dl, arg))
        if dl <= 0 and dl != -2:
            break
        if dl == -2:
            break
    return tuple(env)


@lru_cache(maxsize=None)
def banks():
    """Everything the music player needs from each ctl bank (index = bank id, as gCtlEntries):
    {'inst': [None | {'lo','med','hi': (sample index, tuning) | None, 'rlo','rhi','release','env'}],
     'drums': [None | {'release','pan','sound': (sample index, tuning),'env'}]}.
    Struct layouts as the decomp's include/PR/... AudioBank: Instrument {loaded, normalRangeLo, normalRangeHi,
    releaseRate, envelope*, low/normal/high AudioBankSound}; Drum {releaseRate, pan, loaded, pad, sound, envelope*}."""
    _, _, index = _parse()
    am = json.load(open(os.path.join(rom.DECOMP, 'assets.json'), encoding='utf-8'))
    csize, cloc = am['@sound ctl us'][0], am['@sound ctl us'][1]['us'][0]
    tsize, tloc = am['@sound tbl us'][0], am['@sound tbl us'][1]['us'][0]
    r = rom.rom()
    ctl, tbl = r[cloc:cloc + csize], r[tloc:tloc + tsize]
    out = []
    for (co, cl), (to, tl) in zip(_seqfile(ctl, 1), _seqfile(tbl, 2)):
        d = ctl[co + 16:co + cl]
        n_inst, n_drum, _ = struct.unpack('>III', ctl[co:co + 12])

        def snd(sa, tun):
            if not sa:
                return None
            return (index[(to, struct.unpack('>I', d[sa + 4:sa + 8])[0])], tun)

        insts = []
        for i in range(n_inst):
            a = struct.unpack('>I', d[4 + i * 4:8 + i * 4])[0]
            if not a:
                insts.append(None); continue
            _, rlo, rhi, rel, env = struct.unpack('>BBBBI', d[a:a + 8])
            sounds = [snd(*struct.unpack('>If', d[a + 8 + k * 8:a + 16 + k * 8])) for k in range(3)]
            insts.append({'lo': sounds[0], 'med': sounds[1], 'hi': sounds[2], 'rlo': rlo, 'rhi': rhi,
                          'release': rel, 'env': _envelope(d, env)})
        drums = []
        if n_drum:
            base = struct.unpack('>I', d[:4])[0]
            for i in range(n_drum):
                a = struct.unpack('>I', d[base + i * 4:base + i * 4 + 4])[0]
                if not a:
                    drums.append(None); continue
                rel, pan = d[a], d[a + 1]
                sa, tun, env = struct.unpack('>IfI', d[a + 4:a + 16])
                drums.append({'release': rel, 'pan': pan, 'sound': snd(sa, tun), 'env': _envelope(d, env)})
        out.append({'inst': insts, 'drums': drums})
    return out


def _codebook(order, npred, table):
    """aifc_decode.c readaifccodebook: per predictor 8 rows of (order + 8) coefficients."""
    cb = np.zeros((npred, 8, order + 8), np.int64)
    t = np.array(table, np.int64).reshape(npred, order, 8)
    for p in range(npred):
        for j in range(order):
            cb[p, :, j] = t[p, j]
        for k in range(1, 8):
            cb[p, k, order] = cb[p, k - 1, order - 1]
        cb[p, 0, order] = 1 << 11
        for k in range(1, 8):
            for j in range(k, 8):
                cb[p, j, k + order] = cb[p, j - k, order]
    return cb


def decode(s):
    order, npred, table = s.book
    cb = _codebook(order, npred, table)
    state = [0] * 16
    out = []
    data = s.data
    for f in range(0, len(data) - 8, 9):
        hdr = data[f]
        scale = 1 << (hdr >> 4)
        p = hdr & 15
        ix = []
        for b in data[f + 1:f + 9]:
            for v in (b >> 4, b & 15):
                ix.append((v - 16 if v >= 8 else v) * scale)
        for j in range(2):
            src = state[16 - order:16] if j == 0 else state[8 - order:8]
            vec = list(src)
            for i in range(8):
                ind = j * 8 + i
                vec.append(ix[ind])
                acc = sum(int(cb[p][i][k]) * vec[k] for k in range(order + i))
                dv = int(acc / 2048)              # C division truncates toward zero, then rounds down
                if acc - dv * 2048 < 0:
                    dv -= 1
                state[ind] = dv + ix[ind]
        out.extend(state)
    return np.clip(np.array(out, np.int64), -32768, 32767).astype('<i2')


def sample_index(name):
    return rom.asset_map()[name][-1]['us'][1]


def sample_wav(name, path, gain=1.0):
    s = samples()[sample_index(name)]
    pcm = decode(s)
    if gain != 1.0:
        pcm = np.clip(pcm.astype(float) * gain, -32768, 32767).astype('<i2')
    with wave.open(path, 'wb') as w:
        w.setnchannels(1); w.setsampwidth(2); w.setframerate(s.rate)
        w.writeframes(pcm.tobytes())
    return path


# ------------------------------------------------------------------------------------------- sound-effect programs
# SM64's coin, 1-UP, stomp, landing... are not recordings: sound/sequences/00_sound_player.s plays an instrument at a
# few pitches. sfx_program('sound_general_coin') renders one of those programs with a minimal player (notes,
# transpose, delay, call/jump/loop; portamento, envelopes and effects ignored). 120 bpm x 48 ticks/beat = 96 ticks/s;
# pitch = instrument tuning x 2^((note - 39) / 12) at the 32 kHz output rate.
OUT_RATE = 32000
TICK = 1 / 96.0


@lru_cache(maxsize=None)
def _program():
    lines = open(os.path.join(rom.DECOMP, 'sound', 'sequences', '00_sound_player.s'), encoding='utf-8').read().splitlines()
    lines = [l.split('#')[0].strip() for l in lines]
    labels = {l[1:-1]: i for i, l in enumerate(lines) if l.startswith('.') and l.endswith(':')}
    banks = json.load(open(os.path.join(rom.DECOMP, 'sound', 'sequences.json'), encoding='utf-8'))['00_sound_player']
    return lines, labels, banks


@lru_cache(maxsize=None)
def _pcm(idx):
    return decode(samples()[idx]).astype(np.float32) / 32768.0


def _args(line):
    return [int(v, 0) if not v.strip().startswith('.') else v.strip()[1:]
            for v in line.split(None, 1)[1].split(',')] if ' ' in line else []


def _layer_notes(label, start_tick=0):
    """-> [(tick, note, ticks, velocity, instr override or None)] for a layer starting at label."""
    lines, labels, _ = _program()
    notes, stack, loops = [], [], []
    i = labels[label] + 1
    tick, transpose, instr = start_tick, 0, None
    for _ in range(5000):
        l = lines[i]
        op = l.split(None, 1)[0] if l else ''
        a = _args(l) if l and not l.startswith('.') else []
        if op == 'layer_end':
            if not stack:
                break
            i = stack.pop(); continue
        if op in ('layer_note0', 'layer_note1'):
            notes.append((tick, a[0] + transpose, a[1], a[2], instr)); tick += a[1]
        elif op == 'layer_note2':
            notes.append((tick, a[0] + transpose, a[1], a[2], instr)); tick += a[1]
        elif op == 'layer_delay':
            tick += a[0]
        elif op == 'layer_transpose':
            transpose = a[0]
        elif op == 'layer_setinstr':
            instr = a[0]
        elif op == 'layer_call':
            stack.append(i + 1); i = labels[a[0]] + 1; continue
        elif op == 'layer_jump':
            i = labels[a[0]] + 1; continue
        elif op == 'layer_loop':
            loops.append([i + 1, a[0]])
        elif op == 'layer_loopend':
            if loops and loops[-1][1] > 1:
                loops[-1][1] -= 1; i = loops[-1][0]; continue
            if loops:
                loops.pop()
        i += 1
    return notes


def _voice(bank, inst, note, ticks, vel):
    lo, med, hi, rlo, rhi = instruments()[(bank, inst)]
    snd = lo if (lo and note < rlo) else hi if (hi and note > rhi) else med
    if snd is None:
        return np.zeros(1, np.float32)
    idx, tun = snd
    src = _pcm(idx)
    s = samples()[idx]
    step = tun * 2 ** ((note - 39) / 12.0)
    n_out = int((ticks * TICK + 0.06) * OUT_RATE)
    pos = np.arange(n_out) * step
    if s.loop:
        ls, le = s.loop
        le = min(le, len(src))
        over = pos >= le
        if le > ls:
            pos[over] = ls + (pos[over] - ls) % (le - ls)
    else:
        n_out = min(n_out, int(len(src) / step))
        pos = pos[:n_out]
    if n_out <= 0:
        return np.zeros(1, np.float32)
    out = np.interp(pos, np.arange(len(src)), src).astype(np.float32)
    rel = int(0.04 * OUT_RATE)
    gate = int(ticks * TICK * OUT_RATE)
    env = np.ones(len(out), np.float32)
    if len(out) > gate:
        tail = len(out) - gate
        env[gate:] = np.linspace(1, 0, tail, dtype=np.float32) if tail < rel * 3 else np.r_[np.linspace(1, 0, rel), np.zeros(tail - rel)]
    return out * env * (vel / 127.0)


def sfx_program(label):
    """Render .<label> of the sound player (a channel program) -> float32 mono at 32 kHz."""
    lines, labels, banks = _program()
    i = labels[label] + 1
    bank, inst, layers = 0, 0, []
    while i < len(lines):
        l = lines[i]
        op = l.split(None, 1)[0] if l else ''
        if op in ('chan_end', 'chan_jump') or (l.startswith('.') and op != ''):
            break
        a = _args(l)
        if op == 'chan_setbank':
            bank = int(banks[a[0]][:2], 16)
        elif op == 'chan_setinstr':
            inst = a[0]
        elif op == 'chan_setlayer':
            layers.append((a[1], bank, inst))
        i += 1
    notes = []
    for lab, b, ins in layers:
        for tick, note, ticks, vel, over in _layer_notes(lab):
            notes.append((tick, b, over if over is not None else ins, note, ticks, vel))
    if not notes:
        return np.zeros(1, np.float32)
    end = max(int(t * TICK * OUT_RATE) + int((d * TICK + 0.06) * OUT_RATE) for t, _, _, _, d, _ in notes)
    mix = np.zeros(end + 1, np.float32)
    for tick, b, ins, note, ticks, vel in notes:
        v = _voice(b, ins, note, ticks, vel)
        o = int(tick * TICK * OUT_RATE)
        mix[o:o + len(v)] += v[:len(mix) - o]
    return mix


def write_wav(path, pcm, rate=OUT_RATE, gain=0.9):
    pk = float(np.abs(pcm).max()) or 1.0
    data = np.clip(pcm / pk * gain * 32767, -32768, 32767).astype('<i2')
    with wave.open(path, 'wb') as w:
        w.setnchannels(1); w.setsampwidth(2); w.setframerate(rate)
        w.writeframes(data.tobytes())
    return path
