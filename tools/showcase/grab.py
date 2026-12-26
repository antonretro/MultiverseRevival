# Read the 1080p showcase video and write native game-pixel frames (block-centre mean of each 4x4 block) as .npy stack.
import subprocess, sys, numpy as np
V = r"E:\mvr_tmp\showcase_stages\video\showcase_2025-02-03.mp4"
def frames(t0, dur, fps):
    cmd = ["ffmpeg", "-v", "error", "-ss", str(t0), "-i", V, "-t", str(dur), "-vf", f"fps={fps}", "-f", "rawvideo", "-pix_fmt", "rgb24", "-"]
    p = subprocess.Popen(cmd, stdout=subprocess.PIPE)
    n = 1920 * 1080 * 3
    while True:
        b = p.stdout.read(n)
        if len(b) < n: break
        yield np.frombuffer(b, np.uint8).reshape(1080, 1920, 3)
def phase_check(f):
    out = []
    for ph in range(4):
        a = f[ph:ph + 1076, ph:ph + 1916].astype(float).reshape(269, 4, 479, 4, 3)
        out.append(a.std(axis=(1, 3)).mean())
    return out
CX=[int(round(4.5*k+1.75)) for k in range(426)]; CY=[int(round(4.5*k+1.75)) for k in range(240)]
import numpy as _np
_cx=_np.array(CX); _cy=_np.array(CY)
def native45(f):
    a=f.astype(_np.float32)
    return (a[_cy][:,_cx]+a[_cy+1][:,_cx]+a[_cy][:,_cx+1]+a[_cy+1][:,_cx+1])/4
def native(f, ph=0):
    a = f[ph:ph + 1076 if ph else 1080, ph:ph + 1916 if ph else 1920].astype(np.float32)
    h, w = a.shape[0] // 4, a.shape[1] // 4
    a = a[:h * 4, :w * 4].reshape(h, 4, w, 4, 3)
    return a[:, 1:3, :, 1:3].mean(axis=(1, 3))
if __name__ == "__main__":
    t0, dur, fps, out = float(sys.argv[1]), float(sys.argv[2]), float(sys.argv[3]), sys.argv[4]
    fr = []
    for i, f in enumerate(frames(t0, dur, fps)):
        if i == 0: print("phase std", phase_check(f))
        fr.append(native45(f).astype(np.uint8))
    np.save(out, np.stack(fr)); print(len(fr))
