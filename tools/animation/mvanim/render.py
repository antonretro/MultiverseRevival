"""Mixes an episode's sound + music and renders frames to an MP4 through ffmpeg."""
import os, subprocess, sys, time, wave
from functools import lru_cache
import numpy as np

SR = 44100


@lru_cache(maxsize=None)
def decode(path):
    """Any audio file -> float32 stereo array at 44.1 kHz."""
    raw = subprocess.run(['ffmpeg', '-v', 'error', '-i', path, '-f', 'f32le', '-ac', '2', '-ar', str(SR), '-'],
                         capture_output=True, check=True).stdout
    return np.frombuffer(raw, dtype=np.float32).reshape(-1, 2)


def duration(path):
    return len(decode(path)) / SR


def voice_end(ep):
    """When the last voice line that is actually heard finishes (speech on camera + voices in ep.sounds)."""
    ends = [t + duration(p) for t, who, p, v in getattr(ep, 'speech', []) if ep.on_camera(who, t + 0.05)]
    ends += [s[0] + duration(s[1]) for s in ep.sounds
             if os.sep + 'voices' + os.sep in os.path.normpath(s[1]) and not (len(s) > 3 and s[3])]
    return max(ends, default=0.0)


def full_length(ep):
    """Rule: a voice line is never cut off by the end of the video - the last frame holds until it finishes."""
    end = voice_end(ep)
    return max(ep.length, end + 0.3) if end > ep.length - 0.3 else ep.length


def mix(ep, length):
    n = int(length * SR) + SR
    buf = np.zeros((n, 2), dtype=np.float32)
    # music: each key plays until the next key (looping), with short fades so cuts don't click
    keys = ep.music_keys + [(length, None, 0, 0)]
    for (t, path, vol, off), (t_next, *_) in zip(keys, keys[1:]):
        if not path or t_next <= t:
            continue
        src = decode(path)
        if len(src) == 0:
            continue
        a, b = int(t * SR), min(n, int(t_next * SR))
        need = b - a
        start = int(off * SR) % len(src)
        reps = (start + need) // len(src) + 1
        seg = np.tile(src, (reps, 1))[start:start + need].copy()
        f = min(len(seg), int(0.012 * SR))
        if f > 0:
            ramp = np.linspace(0, 1, f, dtype=np.float32)[:, None]
            seg[:f] *= ramp
            seg[-f:] *= ramp[::-1]
        buf[a:b] += seg * vol
    fade = getattr(ep, 'music_fade_end', 0)         # end screen: music fades out instead of stopping dead (Anthony)
    if fade:
        e = int(length * SR)
        f = min(e, int(fade * SR))
        buf[e - f:e] *= np.linspace(1, 0, f, dtype=np.float32)[:, None]
        buf[e:] = 0
    heard =[(t, p, v) for t, who, p, v in getattr(ep, 'speech', []) if ep.on_camera(who, t + 0.05)]
    for snd in list(ep.sounds) + heard:
        t, path, vol = snd[:3]
        src = decode(path)
        if len(snd) > 3 and snd[3]:              # cut short with a quick fade (death jingles)
            src = src[:int(snd[3] * SR)].copy()
            f = min(len(src), int(0.15 * SR))
            if f:
                src[-f:] *= np.linspace(1, 0, f, dtype=np.float32)[:, None]
        a = int(max(0, t) * SR)
        b = min(n, a + len(src))
        buf[a:b] += src[:b - a] * vol
    buf = np.tanh(buf * 1.1) * 0.92
    return buf[:int(length * SR)]


def write_wav(path, data):
    pcm = (np.clip(data, -1, 1) * 32767).astype('<i2')
    with wave.open(path, 'wb') as w:
        w.setnchannels(2); w.setsampwidth(2); w.setframerate(SR)
        w.writeframes(pcm.tobytes())


def _finish(p, out_path):
    """Close ffmpeg and FAIL LOUDLY if it broke (e.g. disk full): delete the half-written file so a broken video can
    never be copied anywhere, and stop the script with a clear message."""
    try:
        p.stdin.close()
    except OSError:
        pass
    code = p.wait()
    ok = code == 0 and os.path.exists(out_path) and os.path.getsize(out_path) > 100_000
    if not ok:
        if os.path.exists(out_path):
            os.remove(out_path)
        import shutil
        free = shutil.disk_usage(os.path.dirname(os.path.abspath(out_path))).free / 2 ** 20
        raise SystemExit(f'RENDER FAILED for {os.path.basename(out_path)} (ffmpeg exit {code}, {free:.0f} MB free on the drive). '
                         'Nothing was kept. Free disk space and run it again.')


def _qa(ep, out_path):
    from . import check
    probs = check.report(ep, quiet=True)
    with open(out_path[:-4] + '_glitches.txt', 'w', encoding='utf-8') as f:
        for t0, t1, k, w in probs:
            f.write(f'{t0:6.1f}-{t1:5.1f}s  {k:16s} {w}' + chr(10))
    from . import assets
    lost = assets.unreachable_voices()
    if lost:
        raise SystemExit('VOICE FILES NOT FOUND BY THEIR OWN NAME (would play as blips): ' + ', '.join(lost))
    if getattr(ep, 'missing_voices', None):
        print('  voice clips not supplied yet (silent): ' + ', '.join(sorted(ep.missing_voices)), file=sys.stderr)
    print(f'  glitch check: {len(probs)} problem(s)' + (f' -> {out_path[:-4]}_glitches.txt' if probs else ''), file=sys.stderr)
    return probs


def render(ep, out_path, length=None, start=0.0, end=None, fps=None, preview_scale=1.0):
    _qa(ep, out_path)
    fps = fps or ep.fps
    length = length or full_length(ep)
    end = length if end is None else end
    os.makedirs(os.path.dirname(out_path) or '.', exist_ok=True)
    wav = out_path[:-4] + '.wav'
    audio = mix(ep, length)
    write_wav(wav, audio[int(start * SR):int(end * SR)])
    W, H = ep.out
    ow, oh = int(W * preview_scale) // 2 * 2, int(H * preview_scale) // 2 * 2
    cmd = ['ffmpeg', '-y', '-v', 'error', '-f', 'rawvideo', '-pix_fmt', 'rgb24', '-s', f'{W}x{H}', '-r', str(fps), '-i', '-',
           '-i', wav, '-vf', f'scale={ow}:{oh}:flags=neighbor' if preview_scale != 1 else 'null',
           '-c:v', 'libx264', '-preset', 'medium', '-crf', '18', '-pix_fmt', 'yuv420p',
           '-af', 'loudnorm=I=-14:TP=-1.5:LRA=11', '-ar', '48000', '-c:a', 'aac', '-b:a', '192k', '-shortest', '-movflags', '+faststart', out_path]
    p = subprocess.Popen(cmd, stdin=subprocess.PIPE)
    frames = int((end - start) * fps)
    t0 = time.time()
    for i in range(frames):
        t = start + i / fps
        img = ep.frame(t).convert('RGB')
        try:
            p.stdin.write(img.tobytes())
        except (BrokenPipeError, OSError):
            break
        if i % (fps * 10) == 0:
            el = time.time() - t0
            print(f'  {out_path}: {t:6.1f}s / {end:.1f}s  ({el:.0f}s elapsed)', file=sys.stderr, flush=True)
    _finish(p, out_path)
    return out_path


def render_cut(ep, segments, out_path, length=None, extra=None, fps=None):
    """Render a cut made of (t0, t1) pieces of the episode back to back (used for the Shorts version).
    extra(img, t_cut, t_src) can draw on top of every frame (e.g. a fixed title banner)."""
    _qa(ep, out_path)
    fps = fps or ep.fps
    length = length or full_length(ep)
    audio = mix(ep, length)
    pieces = []
    for a, b in segments:
        seg = audio[int(a * SR):int(b * SR)].copy()
        f = min(len(seg), int(0.015 * SR))
        if f:
            r = np.linspace(0, 1, f, dtype=np.float32)[:, None]
            seg[:f] *= r; seg[-f:] *= r[::-1]
        pieces.append(seg)
    wav = out_path[:-4] + '.wav'
    write_wav(wav, np.concatenate(pieces))
    W, H = ep.out
    cmd = ['ffmpeg', '-y', '-v', 'error', '-f', 'rawvideo', '-pix_fmt', 'rgb24', '-s', f'{W}x{H}', '-r', str(fps), '-i', '-',
           '-i', wav, '-c:v', 'libx264', '-preset', 'medium', '-crf', '18', '-pix_fmt', 'yuv420p',
           '-af', 'loudnorm=I=-14:TP=-1.5:LRA=11', '-ar', '48000', '-c:a', 'aac', '-b:a', '192k', '-shortest', '-movflags', '+faststart', out_path]
    p = subprocess.Popen(cmd, stdin=subprocess.PIPE)
    tc = 0.0
    for a, b in segments:
        n = int(round((b - a) * fps))
        for i in range(n):
            ts = a + i / fps
            img = ep.frame(ts)
            if extra:
                extra(img, tc + i / fps, ts)
            try:
                p.stdin.write(img.convert('RGB').tobytes())
            except (BrokenPipeError, OSError):
                break
        tc += n / fps
        print(f'  {out_path}: cut at {tc:.1f}s', file=sys.stderr, flush=True)
    _finish(p, out_path)
    return out_path


def stills(ep, times, out_dir, prefix='still'):
    os.makedirs(out_dir, exist_ok=True)
    paths = []
    for t in times:
        p = os.path.join(out_dir, f'{prefix}_{t:07.2f}.png')
        ep.frame(t).convert('RGB').save(p)
        paths.append(p)
    return paths


def contact(ep, times, out_path, cols=4, w=480):
    from . import check
    check.auto_look(ep)
    from PIL import Image, ImageDraw
    W, H = ep.out
    h = int(w * H / W)
    rows = (len(times) + cols - 1) // cols
    sheet = Image.new('RGB', (cols * w, rows * (h + 18)), (20, 20, 20))
    d = ImageDraw.Draw(sheet)
    for i, t in enumerate(times):
        im = ep.frame(t).convert('RGB').resize((w, h), Image.BILINEAR)
        x, y = (i % cols) * w, (i // cols) * (h + 18)
        sheet.paste(im, (x, y + 18))
        d.text((x + 4, y + 3), f'{t:.2f}s', fill=(255, 255, 0))
    sheet.save(out_path)
    return out_path
