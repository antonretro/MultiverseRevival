"""Small SNES-flavoured music kit for the Stickman style (Multiverse Revival).

Write notes in bar strings, build a MIDI (mido), render it with FluidSynth (LMMS's DLL) + GeneralUser GS at
32 kHz, then shape it like a SNES SPC: gentle low-pass, light 'BRR' grit, an echo with 8-tap FIR feedback, narrow
stereo. Loops are rendered intro + body x3 so the cut body already carries its own echo / release tails, and the
end of the file blends into the samples that steady-state precede the loop start (click-free seam).

All melodies are original (see similarity_check.py).
"""
import ctypes, json, os, re, subprocess, wave
import numpy as np
import mido
from scipy import signal

SF2 = r"C:\Users\Anthony\Documents\Default Project\skating-web\soundfonts\GeneralUser-GS.sf2"
FS_DIR = r"C:\Program Files\LMMS"
SR = 32000
PPQ = 480

NOTE = {"C": 0, "D": 2, "E": 4, "F": 5, "G": 7, "A": 9, "B": 11}


def pitch(name):
    m = re.fullmatch(r"([A-G])([#b]?)(-?\d)", name)
    if not m:
        raise ValueError(name)
    p = NOTE[m.group(1)] + {"#": 1, "b": -1, "": 0}[m.group(2)]
    return 12 * (int(m.group(3)) + 1) + p


CHORD_Q = {"": (0, 4, 7), "m": (0, 3, 7), "7": (0, 4, 7, 10), "m7": (0, 3, 7, 10), "maj7": (0, 4, 7, 11),
           "6": (0, 4, 7, 9), "m6": (0, 3, 7, 9), "sus": (0, 5, 7), "7sus": (0, 5, 7, 10), "dim": (0, 3, 6),
           "add9": (0, 4, 7, 14), "9": (0, 4, 7, 10, 14), "m9": (0, 3, 7, 10, 14), "aug": (0, 4, 8)}


def chord(sym):
    """'Bbmaj7' -> (root pitch class, intervals, bass pc)"""
    bass = None
    if "/" in sym:
        sym, b = sym.split("/")
        bass = (NOTE[b[0]] + (1 if b[1:] == "#" else -1 if b[1:] == "b" else 0)) % 12
    m = re.fullmatch(r"([A-G])([#b]?)(.*)", sym)
    root = (NOTE[m.group(1)] + {"#": 1, "b": -1, "": 0}[m.group(2)]) % 12
    return root, CHORD_Q[m.group(3)], root if bass is None else bass


class Song:
    """Beats are quarter notes. Notes: (start_beat, dur_beats, pitch, velocity) per channel."""

    def __init__(self, bpm, swing=0.5, beats_per_bar=4):
        self.bpm, self.swing, self.bpb = bpm, swing, beats_per_bar
        self.ch = {}          # channel -> dict(program, vol, pan, notes)
        self.ctrl = []        # (beat, channel, cc, value)

    def channel(self, ch, program, vol=100, pan=64, bank=0):
        self.ch[ch] = {"program": program, "vol": vol, "pan": pan, "bank": bank, "notes": [], "progs": []}

    def program_at(self, ch, beat, program):
        self.ch[ch]["progs"].append((beat, program))

    def warp(self, beat):
        """swing: the off-beat 8th moves from .5 to `swing` of the beat"""
        whole = np.floor(beat + 1e-9)
        f = beat - whole
        s = self.swing
        f2 = f / 0.5 * s if f <= 0.5 else s + (f - 0.5) / 0.5 * (1 - s)
        return whole + f2

    def note(self, ch, beat, dur, p, vel=96):
        a, b = self.warp(beat), self.warp(beat + dur)
        self.ch[ch]["notes"].append((a, max(0.03, b - a), p, int(max(1, min(127, vel)))))

    def line(self, ch, bar0, bars, vel=96, legato=0.92, accent=8, octave=0, vel_fn=None):
        """bars: list of strings of 'C5:2 r:1 ~:1' tokens, durations in 8th notes (8 per 4/4 bar)."""
        last = None
        for i, s in enumerate(bars):
            pos = 0.0
            for tok in s.split():
                n, d = tok.split(":")
                d = float(d)
                beat = (bar0 + i) * self.bpb + pos / 2.0
                if n == "r":
                    last = None
                elif n == "~":
                    if last is not None:
                        a, dd, p, v = self.ch[ch]["notes"][last]
                        self.ch[ch]["notes"][last] = (a, self.warp(beat + d / 2.0 * legato) - a, p, v)
                else:
                    v = vel + (accent if pos % 4 == 0 else 0)
                    if vel_fn:
                        v = vel_fn(bar0 + i, pos, v)
                    self.note(ch, beat, d / 2.0 * legato, pitch(n) + 12 * octave, v)
                    last = len(self.ch[ch]["notes"]) - 1
                pos += d
            if abs(pos - 2 * self.bpb) > 1e-6:
                raise ValueError(f"bar {bar0 + i} ch{ch} has {pos} eighths: {s}")

    def drums(self, bar0, nbars, pattern, vel=None):
        """pattern: {drum_note: 16-char string per 4/4 bar ('x' loud, 'o' soft, '.' none)}"""
        vel = vel or {}
        for i in range(nbars):
            for dn, pat in pattern.items():
                if isinstance(pat, list):
                    pat = pat[i % len(pat)]
                for k, c in enumerate(pat):
                    if c in "xo":
                        v = vel.get(dn, 90) - (28 if c == "o" else 0)
                        self.note(9, (bar0 + i) * self.bpb + k / 4.0, 0.1, dn, v)

    def cc(self, beat, ch, cc, value):
        self.ctrl.append((self.warp(beat), ch, cc, value))

    def shifted(self, beats):
        """copy of all events moved by `beats` (used to repeat the loop body)"""
        out = {c: [(a + beats, d, p, v) for (a, d, p, v) in info["notes"]] for c, info in self.ch.items()}
        return out

    # ---------------------------------------------------------------- MIDI
    def to_midi(self, path, length_beats, copies=None):
        """copies: list of (src_from_beat, src_to_beat, dst_beat) repeats of note ranges (the loop body)."""
        mf = mido.MidiFile(ticks_per_beat=PPQ, type=1)
        cond = mido.MidiTrack()
        cond.append(mido.MetaMessage("set_tempo", tempo=round(60e6 / self.bpm), time=0))
        cond.append(mido.MetaMessage("time_signature", numerator=self.bpb, denominator=4, time=0))
        mf.tracks.append(cond)
        T = lambda b: int(round(b * PPQ))
        for c, info in sorted(self.ch.items()):
            tr = mido.MidiTrack()
            ev = []
            if c != 9:
                ev.append((0, 0, mido.Message("control_change", channel=c, control=0, value=info["bank"])))
                ev.append((0, 1, mido.Message("program_change", channel=c, program=info["program"])))
            ev.append((0, 1, mido.Message("control_change", channel=c, control=7, value=info["vol"])))
            ev.append((0, 1, mido.Message("control_change", channel=c, control=10, value=info["pan"])))
            ev.append((0, 1, mido.Message("control_change", channel=c, control=91, value=0)))
            ev.append((0, 1, mido.Message("control_change", channel=c, control=93, value=0)))
            notes = list(info["notes"])
            progs = list(info["progs"])
            ctrls = [(b, cc, v) for (b, ch, cc, v) in self.ctrl if ch == c]
            for (s0, s1, dst) in (copies or []):
                notes += [(a - s0 + dst, d, p, v) for (a, d, p, v) in info["notes"] if s0 - 1e-6 <= a < s1 - 1e-6]
                progs += [(b - s0 + dst, pr) for (b, pr) in info["progs"] if s0 - 1e-6 <= b < s1 - 1e-6]
                ctrls += [(b - s0 + dst, cc, v) for (b, cc, v) in ctrls if s0 - 1e-6 <= b < s1 - 1e-6]
            for b, pr in progs:
                ev.append((T(b), 1, mido.Message("program_change", channel=c, program=pr)))
            for b, cc, v in ctrls:
                ev.append((T(b), 1, mido.Message("control_change", channel=c, control=cc, value=v)))
            for a, d, p, v in notes:
                if a >= length_beats:
                    continue
                ev.append((T(a), 2, mido.Message("note_on", channel=c, note=p, velocity=v)))
                ev.append((T(a + d), 0, mido.Message("note_off", channel=c, note=p, velocity=0)))
            ev.sort(key=lambda e: (e[0], e[1]))
            last = 0
            for t, _, m in ev:
                m.time = t - last
                last = t
                tr.append(m)
            mf.tracks.append(tr)
        mf.save(path)
        return path


# -------------------------------------------------------------------- FluidSynth render
_fs = None


def _lib():
    global _fs
    if _fs is None:
        os.add_dll_directory(FS_DIR)
        fs = ctypes.CDLL(os.path.join(FS_DIR, "libfluidsynth.dll"))
        vp, ci, cd, cs = ctypes.c_void_p, ctypes.c_int, ctypes.c_double, ctypes.c_char_p
        fs.new_fluid_settings.restype = vp
        fs.new_fluid_synth.restype = vp
        fs.new_fluid_synth.argtypes = [vp]
        fs.delete_fluid_synth.argtypes = [vp]
        fs.delete_fluid_settings.argtypes = [vp]
        fs.fluid_settings_setnum.argtypes = [vp, cs, cd]
        fs.fluid_settings_setint.argtypes = [vp, cs, ci]
        fs.fluid_synth_sfload.argtypes = [vp, cs, ci]
        fs.fluid_synth_noteon.argtypes = [vp, ci, ci, ci]
        fs.fluid_synth_noteoff.argtypes = [vp, ci, ci]
        fs.fluid_synth_cc.argtypes = [vp, ci, ci, ci]
        fs.fluid_synth_program_change.argtypes = [vp, ci, ci]
        fs.fluid_synth_set_reverb_on.argtypes = [vp, ci]
        fs.fluid_synth_set_chorus_on.argtypes = [vp, ci]
        FP = ctypes.POINTER(ctypes.c_float)
        fs.fluid_synth_write_float.argtypes = [vp, ci, FP, ci, ci, FP, ci, ci]
        _fs = fs
    return _fs


def render_midi(path, seconds):
    fs = _lib()
    FP = ctypes.POINTER(ctypes.c_float)
    st = fs.new_fluid_settings()
    fs.fluid_settings_setnum(st, b"synth.sample-rate", float(SR))
    fs.fluid_settings_setnum(st, b"synth.gain", 0.5)
    fs.fluid_settings_setint(st, b"synth.polyphony", 256)
    syn = fs.new_fluid_synth(st)
    assert fs.fluid_synth_sfload(syn, SF2.encode(), 1) >= 0
    fs.fluid_synth_set_reverb_on(syn, 0)
    fs.fluid_synth_set_chorus_on(syn, 0)
    total = int(seconds * SR)
    L = np.zeros(total, np.float32)
    R = np.zeros(total, np.float32)
    pos = 0

    def to(sample):
        nonlocal pos
        sample = min(sample, total)
        while pos < sample:
            k = min(4096, sample - pos)
            fs.fluid_synth_write_float(syn, k, L[pos:].ctypes.data_as(FP), 0, 1, R[pos:].ctypes.data_as(FP), 0, 1)
            pos += k

    cur = 0.0
    for msg in mido.MidiFile(path):
        cur += msg.time
        to(int(round(cur * SR)))
        if msg.is_meta:
            continue
        if msg.type == "note_on" and msg.velocity > 0:
            fs.fluid_synth_noteon(syn, msg.channel, msg.note, msg.velocity)
        elif msg.type in ("note_off", "note_on"):
            fs.fluid_synth_noteoff(syn, msg.channel, msg.note)
        elif msg.type == "control_change":
            fs.fluid_synth_cc(syn, msg.channel, msg.control, msg.value)
        elif msg.type == "program_change":
            fs.fluid_synth_program_change(syn, msg.channel, msg.program)
    to(total)
    fs.delete_fluid_synth(syn)
    fs.delete_fluid_settings(st)
    return np.stack([L, R], 1).astype(np.float64)


# -------------------------------------------------------------------- SNES shaping
def snes_shape(x, echo_ms=176, feedback=0.38, wet=0.26, width=0.55, cutoff=14500, grit=True):
    """x: (n, 2) float. SNES-like: low-pass, slight 'BRR' grit, FIR-filtered feedback echo (ping-pong-ish), narrow."""
    b, a = signal.butter(4, cutoff / (SR / 2))
    y = signal.lfilter(b, a, x, axis=0)
    if grit:  # 4-bit-ADPCM-ish grit: a whisper of quantisation noise shaped by the music (very subtle)
        q = 1.0 / 2048
        y = y + (np.round(y / q) * q - y) * 0.6
    # echo: y_e[n] = x[n-D] + fb * FIR(y_e[n-D]) ; blockwise over D samples (exact for a pure delay line)
    D = int(round(echo_ms / 1000 * SR))
    fir = np.array([0.15, 0.25, 0.25, 0.15, 0.10, 0.05, 0.03, 0.02])   # soft low-pass like SNES EFB FIR
    fir = fir / fir.sum()
    n = len(y)
    e = np.zeros_like(y)
    for s in range(D, n, D):
        k = min(D, n - s)
        prev = e[s - D:s - D + k]
        src = y[s - D:s - D + k]
        filt = np.stack([np.convolve(prev[:, c], fir)[:k] for c in (0, 1)], 1)
        e[s:s + k] = src + feedback * filt
    # cross the echo channels a little (SNES echoes often panned wider than the dry mix)
    e = np.stack([0.7 * e[:, 0] + 0.3 * e[:, 1], 0.3 * e[:, 0] + 0.7 * e[:, 1]], 1)
    out = y + wet * e
    mid = (out[:, 0] + out[:, 1]) / 2
    side = (out[:, 0] - out[:, 1]) / 2 * width
    return np.stack([mid + side, mid - side], 1)


# -------------------------------------------------------------------- loudness / peaks / files
def write_wav(path, x, rate=SR):
    x = np.asarray(x)
    if x.ndim == 1:
        x = x[:, None]
    pcm = np.clip(np.round(x * 32767), -32768, 32767).astype("<i2")
    with wave.open(path, "wb") as w:
        w.setnchannels(x.shape[1]); w.setsampwidth(2); w.setframerate(rate)
        w.writeframes(pcm.tobytes())


def read_wav(path):
    with wave.open(path, "rb") as w:
        n, c, r = w.getnframes(), w.getnchannels(), w.getframerate()
        d = np.frombuffer(w.readframes(n), "<i2").astype(np.float64) / 32768
    return d.reshape(-1, c), r


def lufs(path):
    r = subprocess.run(["ffmpeg", "-hide_banner", "-nostats", "-i", path, "-af", "loudnorm=print_format=json",
                        "-f", "null", "-"], capture_output=True, text=True)
    j = json.loads(r.stderr[r.stderr.rindex("{"):r.stderr.rindex("}") + 1])
    return float(j["input_i"]), float(j["input_tp"])


def true_peak_db(x):
    up = signal.resample_poly(x, 4, 1, axis=0)
    return 20 * np.log10(max(np.abs(up).max(), 1e-9))


def master_to(x, tmp_wav, target=-15.0, tp_max=-1.2, measure=None):
    """gain so `measure` (or x) hits `target` LUFS, capped by true peak; returns (y, lufs, tp)."""
    m = x if measure is None else measure
    write_wav(tmp_wav, np.clip(m * 0.5, -1, 1))
    li, _ = lufs(tmp_wav)
    li += 20 * np.log10(2)
    g = 10 ** ((target - li) / 20)
    y = x * g
    tp = true_peak_db(y)
    if tp > tp_max:  # gentle soft-knee limiter on the few hottest peaks instead of turning everything down
        thr = 10 ** ((tp_max - 0.3) / 20)
        knee = thr * 0.85
        a = np.abs(y)
        over = a > knee
        y[over] = np.sign(y[over]) * (knee + (thr - knee) * np.tanh((a[over] - knee) / (thr - knee)))
    os.remove(tmp_wav)
    return y


def write_ogg(wav_path, ogg_path, loop_start=None, loop_len=None, title=""):
    cmd = ["ffmpeg", "-hide_banner", "-loglevel", "error", "-y", "-i", wav_path, "-c:a", "libvorbis", "-q:a", "6"]
    if loop_start is not None:
        cmd += ["-metadata", f"LOOPSTART={loop_start}", "-metadata", f"LOOPLENGTH={loop_len}"]
    if title:
        cmd += ["-metadata", f"TITLE={title}", "-metadata", "ARTIST=Multiverse Revival (original)"]
    subprocess.run(cmd + [ogg_path], check=True)


def decode(path):
    r = subprocess.run(["ffmpeg", "-hide_banner", "-loglevel", "error", "-i", path, "-f", "s16le", "-ac", "2", "-ar",
                        str(SR), "-"], capture_output=True, check=True)
    return np.frombuffer(r.stdout, "<i2").astype(np.float64).reshape(-1, 2) / 32768


def seam_report(x, begin, end):
    """compare the jump end-1 -> begin with ordinary neighbouring sample steps"""
    jump = np.abs(x[begin] - x[end - 1]).max()
    steps = np.abs(np.diff(x[begin:end], axis=0)).max(1)
    return {"jump": float(jump), "step_p99": float(np.percentile(steps, 99)), "step_max": float(steps.max())}


def make_loop(song, name, intro_beats, body_beats, out_dir, src_dir, title, target=-15.0):
    """Render intro + body x3, shape, cut intro + steady-state body, write ogg + .bgm. Returns info dict."""
    spb = 60.0 / song.bpm
    I = int(round(intro_beats * spb * SR))
    L = int(round(body_beats * spb * SR))
    assert abs(intro_beats * spb * 1000 - round(intro_beats * spb * 1000)) < 1e-6, "intro not whole ms"
    assert abs(body_beats * spb * 1000 - round(body_beats * spb * 1000)) < 1e-6, "body not whole ms"
    s0, s1 = intro_beats, intro_beats + body_beats
    copies = [(s0, s1, s0 + body_beats), (s0, s1, s0 + 2 * body_beats)]
    total_beats = intro_beats + 3 * body_beats
    mid = song.to_midi(os.path.join(src_dir, name + ".mid"), total_beats, copies)
    # the delivered MIDI (intro + one body) for reference/editing
    song.to_midi(os.path.join(src_dir, name + "_loop1x.mid"), s1)
    raw = render_midi(mid, total_beats * spb + 1.0)
    y = snes_shape(raw)
    n = 640  # 20 ms blends
    out = np.concatenate([y[:I], y[I + 2 * L:I + 3 * L]])
    r = np.linspace(0, 1, n)[:, None]
    out[I - n:I] = y[I - n:I] * (1 - r) + y[I + 2 * L - n:I + 2 * L] * r            # intro -> steady body
    out[I + L - n:I + L] = y[I + 3 * L - n:I + 3 * L] * (1 - r) + y[I + 2 * L - n:I + 2 * L] * r  # end -> what precedes begin
    out = master_to(out, os.path.join(out_dir, "_m.wav"), target, measure=out[I:])
    wav = os.path.join(src_dir, name + "_master.wav")
    write_wav(wav, out)
    ogg = os.path.join(out_dir, name + ".ogg")
    write_ogg(wav, ogg, I, L, title)
    begin_ms, end_ms = round(I / SR * 1000), round((I + L) / SR * 1000)
    with open(os.path.join(out_dir, name + ".bgm"), "w", newline="\r\n") as f:
        f.write('{\n\t"LoopBegin" : %d,\n\t"LoopEnd" : %d\n}\n' % (begin_ms, end_ms))
    dec = decode(ogg)
    li, tp = lufs(ogg)
    return {"name": name, "len_s": len(dec) / SR, "loop_ms": (begin_ms, end_ms), "lufs": li, "tp": tp,
            "seam_wav": seam_report(out, I, I + L), "seam_ogg": seam_report(dec, I, I + L), "decoded_frames": len(dec),
            "expected_frames": I + L}


def make_jingle(song, name, beats, tail_s, out_dir, src_dir, title, target=-15.0, as_sound=False):
    spb = 60.0 / song.bpm
    mid = song.to_midi(os.path.join(src_dir, name + ".mid"), beats)
    raw = render_midi(mid, beats * spb + tail_s)
    y = snes_shape(raw)
    nf = int(0.25 * SR)
    y[-nf:] *= np.linspace(1, 0, nf)[:, None] ** 2
    y = master_to(y, os.path.join(out_dir, "_m.wav"), target)
    if as_sound:  # SE: peak-normalise to -1 dBFS, keep stereo like the original Die.wav
        y = y / np.abs(y).max() * 10 ** (-1.05 / 20)
        path = os.path.join(out_dir, name + ".wav")
        write_wav(path, y)
        li, tp = lufs(path)
        return {"name": name, "len_s": len(y) / SR, "lufs": li, "tp": tp}
    wav = os.path.join(src_dir, name + "_master.wav")
    write_wav(wav, y)
    ogg = os.path.join(out_dir, name + ".ogg")
    write_ogg(wav, ogg, title=title)
    li, tp = lufs(ogg)
    return {"name": name, "len_s": len(y) / SR, "lufs": li, "tp": tp}
