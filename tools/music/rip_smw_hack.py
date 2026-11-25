"""rip_smw_hack.py - render dumped AddmusicK .spc files to looping OGG files.

Pipeline per song (see README.md):
  1. spcrender.exe renders the .spc to a 32 kHz WAV and logs every voice key-on (time, voice, regs).
  2. The loop is found from the key-on log: the smallest period P (in events) whose events, from
     some start index to the end of the render, repeat exactly (same voice + voice/global regs) with
     a constant time shift D (samples). The start is then refined on the audio (first point from which
     x[t] ~= x[t + D]) plus a 100 ms margin so the seam check window lies inside the loop.
     Songs whose key-ons stop (jingles) are cut after the music decays to silence (LoopEnd 0).
  3. Intro + exactly one loop body are resampled to 44.1 kHz stereo and encoded with ffmpeg
     (libvorbis q5) with LOOPSTART / LOOPLENGTH (samples @ 44.1 kHz) + TITLE/ARTIST/ALBUM comments,
     and a <name>.bgm sidecar {"LoopBegin": ms, "LoopEnd": ms}.

Usage:
  python rip_smw_hack.py --spcdir E:/mvr_music/spc/Snowfall --out "E:/mvr_music/out/Snowfall" \
      --album "Super Mario World - Snowfall" --names names.json [--jobs 6] [--only 15,17]
names.json: {"15": {"title": "Title", "artist": "...", "original": "...", "porter": "..."}, ...}
"""
import argparse, json, os, subprocess, sys, math
from concurrent.futures import ProcessPoolExecutor
import numpy as np
import soundfile as sf
from scipy.signal import resample_poly

HERE = os.path.dirname(os.path.abspath(__file__))
RENDER = os.path.join(HERE, "spcrender.exe")
SR = 32000
OUT_SR = 44100


def render(spc, wav, ev, seconds):
    subprocess.run([RENDER, spc, wav, str(seconds), ev], check=True)


def load_events(ev):
    times, keys = [], []
    with open(ev) as f:
        for line in f:
            p = line.split()
            if len(p) < 3:
                continue
            times.append(int(p[0]))
            keys.append(" ".join(p[1:]))
    return np.array(times, dtype=np.int64), keys


def find_event_loop(times, keys, tol=400, min_len=SR * 2):
    """Return (start_index, period_events, period_samples) or None.

    Key-on events must repeat with identical keys; their time shift may jitter by up to `tol`
    samples (AddmusicK's tempo accumulator makes tick boundaries wobble by a few ms)."""
    n = len(times)
    if n < 8:
        return None
    best = None  # (start_idx, p, D)
    ids = {}
    k = np.array([ids.setdefault(x, len(ids)) for x in keys], dtype=np.int64)
    for p in range(1, n // 2 + 1):
        j = n - 1 - p
        if k[j] != k[j + p]:
            continue
        D = times[j + p] - times[j]
        if D <= min_len:
            continue
        i = j
        while i >= 0 and k[i] == k[i + p] and abs((times[i + p] - times[i]) - D) <= tol:
            i -= 1
        start = i + 1
        L = j - start + 1
        if L < p:          # need at least one fully verified repetition
            continue
        D = int(np.median(times[start + p:j + p + 1] - times[start:j + 1]))
        if best is None or start < best[0] - 2:
            best = (start, p, D)
        if start == 0:
            break
    if best is None and min_len > SR // 2:
        return find_event_loop(times, keys, tol, SR // 2)
    return best


def rms(a):
    return float(np.sqrt(np.mean(a.astype(np.float64) ** 2))) if len(a) else 0.0


HOP = 256
JIT = 6   # frames (48 ms) of tempo jitter tolerated when matching passes
NFFT = 1024


def band_spec(mono):
    """Log band energies (32 log-spaced bands, 60 Hz - 14 kHz), one row per 8 ms frame."""
    n = (len(mono) - NFFT) // HOP
    if n <= 0:
        return np.zeros((0, 32), np.float32)
    idx = np.arange(NFFT)[None, :] + HOP * np.arange(n)[:, None]
    win = np.hanning(NFFT).astype(np.float32)
    out = []
    edges = np.geomspace(60, 14000, 33)
    freqs = np.fft.rfftfreq(NFFT, 1 / SR)
    bands = [(freqs >= edges[i]) & (freqs < edges[i + 1]) for i in range(32)]
    for c in range(0, n, 4096):
        fr = mono[idx[c:c + 4096]] * win
        P = np.abs(np.fft.rfft(fr, axis=1)) ** 2
        out.append(np.stack([P[:, b].sum(axis=1) for b in bands], axis=1))
    P = np.concatenate(out)
    return (10 * np.log10(P + 1e-7)).astype(np.float32)


def spec_dist(B, f1, f2, nfr, jit=2):
    """Mean dB distance between frame ranges, allowing +-jit frames of jitter."""
    best = 1e9
    for j in range(-jit, jit + 1):
        a = B[f1:f1 + nfr]
        b = B[f2 + j:f2 + j + nfr]
        if len(a) != nfr or len(b) != nfr:
            continue
        best = min(best, float(np.mean(np.abs(a - b))))
    return best


def refine_start(B, s0, D, thresh=2.5):
    """Earliest point near s0 from which the next second sounds the same one loop later."""
    Df = int(round(D / HOP))
    sec = SR // HOP
    f = max(0, s0 // HOP - 2 * sec)
    end = min(len(B) - Df - 4 * sec - 3, s0 // HOP + max(Df // 2, 6 * sec))
    f = max(f, 8)
    while f < end:
        # the 64 ms before the candidate start and the second after it must both repeat one loop later,
        # so the seam (end of loop body -> loop start) joins matching audio on both sides
        if spec_dist(B, f - 8, f - 8 + Df, sec + 8, JIT) < thresh and spec_dist(B, f, f + Df, 4 * sec, JIT) < thresh:
            # inside the matching stretch, put the seam where the audio around it matches best
            # (key-on attacks land with a few ms of tempo jitter, so avoid cutting right on one)
            cands = range(f, min(f + 4 * sec, len(B) - Df - 8))
            best = min(cands, key=lambda g: spec_dist(B, g - 6, g - 6 + Df, 12, JIT))
            return best * HOP
        f += 4
    return None


def silence_end(x, after):
    mono = np.abs(x).max(axis=1)
    W = SR // 10
    pos = after
    while pos + W < len(mono):
        if mono[pos:pos + SR].max() < 10 ** (-66 / 20):
            return pos + W
        pos += W
    return len(mono)


def process(job):
    num, spc, outdir, album, meta = job
    title = meta.get("title") or f"Song {num}"
    fname = meta.get("file") or f"{num} {title}"
    tmp = os.path.join(outdir, "_tmp")
    os.makedirs(tmp, exist_ok=True)
    wav = os.path.join(tmp, f"{num}.wav")
    ev = os.path.join(tmp, f"{num}.ev")
    result = {"num": num, "file": fname + ".ogg", "title": title}
    seconds = 420
    loop = None
    for attempt in range(2):
        render(spc, wav, ev, seconds)
        times, keys = load_events(ev)
        if len(times) == 0:
            result["error"] = "no key-ons (silent)"
            return result
        last = times[-1]
        loop = find_event_loop(times, keys)
        if loop is None or loop[2] > 200 * SR:
            # slow AMK tempos wobble more than 400 samples between passes: retry with ~94 ms tolerance
            alt = find_event_loop(times, keys, tol=3000)
            if alt and (loop is None or alt[2] < loop[2] or alt[0] < loop[0]):
                loop = alt
        stopped = last < seconds * SR - 40 * SR
        if loop or stopped:
            break
        seconds = 900
    x, _ = sf.read(wav, dtype="float32")
    if loop and not (times[-1] < seconds * SR - 40 * SR and loop[2] > (times[-1] - times[loop[0]])):
        s_idx, p, D = loop
        s0 = max(0, int(times[s_idx]) - 64)   # a little before the first repeating key-on
        B = band_spec(x.mean(axis=1)[:min(len(x), s0 + 3 * D + 10 * SR)])
        ls = refine_start(B, s0, D)
        if ls is None:
            ls = refine_start(B, s0, D, thresh=4.0)
            result["note"] = "loose seam"
        if ls is None:
            ls = s0 + 2048
            result["note"] = "event loop only"
        le = ls + D
        kind = "loop"
    else:
        ls, D = 0, 0
        le = silence_end(x, int(times[-1]))
        kind = "once"
    # resample the whole render (continuation keeps the filter seamless at the loop end), then cut
    need = min(len(x), le + SR)   # only what is used, plus 1 s of continuation
    y = resample_poly(x[:need], OUT_SR, SR, axis=0).astype(np.float32)
    LS = int(round(ls * OUT_SR / SR))
    LL = int(round(D * OUT_SR / SR))
    total = LS + LL if kind == "loop" else int(round(le * OUT_SR / SR))
    out = np.clip(y[:total], -1.0, 1.0)
    peak = float(np.abs(out).max())
    # seam checks (44.1 kHz): last 50 ms of the loop body vs the 50 ms before loop start,
    # and what follows the loop end in the full render vs what playback jumps to.
    W = OUT_SR // 20
    seam = cont = None
    if kind == "loop":
        lvl = max(rms(out[LS:]), 1e-6)
        seam = rms(out[total - W:total] - out[LS - W:LS]) / lvl if LS >= W else None
        cont = rms(y[total:total + W] - y[LS:LS + W]) / lvl
        f_end, f_ls = le // HOP, ls // HOP
        result["seam_db"] = spec_dist(B, f_end - 6, f_ls - 6, 6) if f_ls >= 6 else None
        result["cont_db"] = spec_dist(B, f_end, f_ls, 6)
    # longest run of silence inside the output
    mono = np.abs(out).max(axis=1)
    blk = OUT_SR // 10
    quiet = [mono[i:i + blk].max() < 10 ** (-60 / 20) for i in range(0, len(mono) - blk, blk)]
    run = best = 0
    for q in quiet:
        run = run + 1 if q else 0
        best = max(best, run)
    pcm = np.round(out * 32767).astype(np.int16)
    ogg = os.path.join(outdir, fname + ".ogg")
    md = ["-metadata", f"TITLE={title}", "-metadata", f"ARTIST={meta.get('artist', 'unknown')}",
          "-metadata", f"ALBUM={album}", "-metadata", f"TRACKNUMBER={int(num, 16)}"]
    if kind == "loop":
        md += ["-metadata", f"LOOPSTART={LS}", "-metadata", f"LOOPLENGTH={LL}"]
    p = subprocess.run(["ffmpeg", "-y", "-loglevel", "error", "-f", "s16le", "-ar", str(OUT_SR), "-ac", "2", "-i", "-",
                        "-c:a", "libvorbis", "-q:a", "5"] + md + [ogg], input=pcm.tobytes())
    if p.returncode:
        result["error"] = "ffmpeg failed"
        return result
    bgm = {"LoopBegin": int(round(LS * 1000 / OUT_SR)) if kind == "loop" else 0,
           "LoopEnd": int(round(total * 1000 / OUT_SR)) if kind == "loop" else 0}
    with open(os.path.join(outdir, fname + ".bgm"), "w") as f:
        json.dump(bgm, f)
    result.update(kind=kind, length=total / OUT_SR, loop_start=LS / OUT_SR, loop_len=LL / OUT_SR,
                  seam=seam, cont=cont, peak=peak, longest_silence=best * 0.1)
    os.remove(wav)
    return result


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--spcdir", required=True)
    ap.add_argument("--out", required=True)
    ap.add_argument("--album", required=True)
    ap.add_argument("--names", default=None)
    ap.add_argument("--jobs", type=int, default=max(1, (os.cpu_count() or 4) - 2))
    ap.add_argument("--only", default=None)
    a = ap.parse_args()
    os.makedirs(a.out, exist_ok=True)
    names = json.load(open(a.names, encoding="utf-8")) if a.names else {}
    only = set(x.strip().upper() for x in a.only.split(",")) if a.only else None
    jobs = []
    for fn in sorted(os.listdir(a.spcdir)):
        if not fn.lower().endswith(".spc"):
            continue
        num = fn[:-4].upper()
        if only and num not in only:
            continue
        meta = names.get(num, {})
        if meta.get("skip"):
            continue
        jobs.append((num, os.path.join(a.spcdir, fn), a.out, a.album, meta))
    results = []
    with ProcessPoolExecutor(a.jobs) as ex:
        for r in ex.map(process, jobs):
            results.append(r)
            print(json.dumps(r), flush=True)
    rep = os.path.join(a.out, "_tmp", "report.json")
    old = []
    if os.path.exists(rep):
        old = [r for r in json.load(open(rep)) if r["num"] not in {x["num"] for x in results}]
    json.dump(sorted(old + results, key=lambda r: r["num"]), open(rep, "w"), indent=1)


if __name__ == "__main__":
    main()
