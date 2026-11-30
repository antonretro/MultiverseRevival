# Builds the Hotel Mario costume (ours, id 167) from YOUR OWN Hotel Mario (CD-i) disc:
#   data/ours/Resources/Sprite/Costumes/Costume167.png + .sprite
# The art and the PNG it makes are never committed (asset rule); only this tool is.
#
# Why this is not a plain "read the sprites out of a file": on the CD-i Mario is not a picture. Every frame is a *compiled
# sprite*, 68000 code made of move.l/move.w stores that paints the pixels (HotelMario-Decomp docs/TECHNICAL.md), inside
# streamed modules. So the tool lets the decomp's own port (hotel.exe, built from the player's disc) run the game's attract
# demo and dump the background plane, where Mario is drawn into the stage picture, then cuts Mario out:
#   1. --capture runs `hotel.exe --headless --dump-every 100` (about 4 minutes, a few hundred 322 KB frames; the tool
#      deletes what it does not need while it runs, so it stays under ~100 MB) into a scratch folder. Or pass --frames
#      with plane-B dumps you already have (files named <ms>_B.rgb, 384x280 RGB).
#   2. The demo is on one stage screen between 118 s and 134 s. The per-pixel median of those frames is the empty
#      stage (Mario keeps moving); anything that differs from it near his red cap is Mario. Holes are filled, so his
#      dark outline survives. Frames are cut, de-duplicated and numbered the same way every time (see --preview).
#   3. PICKS below names the cut numbers used. The game flips Mario for left, so left-walking cuts are mirrored
#      back to face right (Multiverse sheets face right).
# If your capture gives different numbers (the demo timing can shift by a few frames), run with --preview, look at
# the numbered sheet, and edit PICKS.
import argparse, glob, json, os, re, subprocess, sys, threading, time
import numpy as np
from PIL import Image, ImageDraw
from scipy import ndimage

ID = 167
OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "data", "ours", "Resources", "Sprite", "Costumes")
W_, H_ = 384, 280
SEG = (118000, 134000)          # ms: the attract demo's stage-2 screen
KEEP = (117000, 165000)

# cut number -> (mirror?)   (numbers as printed by --preview for the reference capture)
PICKS = {
    "stand": [62],
    "walk": [62, 63, 64, 65, 66, "73m", "77m"],
    "air": [7],
    "fall": [11],
}


def capture(exe, game, dest):
    os.makedirs(dest, exist_ok=True)
    stop = threading.Event()

    def clean():  # keep only plane B inside KEEP
        while not stop.is_set():
            time.sleep(1)
            for f in os.listdir(dest):
                m = re.fullmatch(r"(\d{6})(_A|_B)?\.rgb", f)
                if m and (m.group(2) != "_B" or not KEEP[0] <= int(m.group(1)) <= KEEP[1]):
                    try:
                        os.remove(os.path.join(dest, f))
                    except OSError:
                        pass
    t = threading.Thread(target=clean, daemon=True)
    t.start()
    p = subprocess.Popen([os.path.abspath(exe), "--headless", "--dump-every", "100", "--quit-at", "170000", game],
                         cwd=os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(dest)))))  # the port writes build/port/frames under its cwd
    try:
        p.wait(timeout=420)
    except subprocess.TimeoutExpired:
        p.kill()
    stop.set()
    time.sleep(1.5)


def load(frames):
    fs = sorted(glob.glob(os.path.join(frames, "*_B.rgb")))
    seg = [f for f in fs if SEG[0] <= int(os.path.basename(f)[:6]) <= SEG[1]]
    if len(seg) < 100:
        sys.exit(f"only {len(seg)} plane-B frames between {SEG[0]} and {SEG[1]} ms in {frames}; need ~160")
    return np.stack([np.frombuffer(open(f, "rb").read(), np.uint8).reshape(H_, W_, 3) for f in seg])


def cut(A):
    med = np.median(A, axis=0).astype(int)
    D = np.abs(A.astype(int) - med).sum(axis=3) > 45
    D[:, :, :10] = False; D[:, :, -10:] = False; D[:, :40, :] = False   # animated leaves at the left edge; the HUD rows
    R = (A[..., 0] > 150) & (A[..., 1] < 80) & (A[..., 2] < 80) & D     # the red cap
    cuts, seen = [], set()
    for i in range(len(A)):
        ys, xs = np.where(R[i])
        if len(ys) < 6:
            continue
        cx, cy = int(np.median(xs)), int(np.median(ys))
        win = np.zeros_like(D[i]); win[max(0, cy - 14):cy + 30, max(0, cx - 18):cx + 18] = True
        m = ndimage.binary_closing(D[i] & win, iterations=1)
        lab, n = ndimage.label(m)
        k = lab[cy, cx] or int(np.argmax(ndimage.sum(m, lab, range(1, n + 1)))) + 1
        comp = ndimage.binary_fill_holes(lab == k)
        ys2, xs2 = np.where(comp)
        b = (xs2.min(), ys2.min(), xs2.max() + 1, ys2.max() + 1)
        patch = A[i][b[1]:b[3], b[0]:b[2]].copy()
        mk = comp[b[1]:b[3], b[0]:b[2]]
        key = (patch * mk[..., None]).tobytes()
        if key not in seen:
            seen.add(key)
            cuts.append(Image.fromarray(np.dstack([patch, (mk * 255).astype(np.uint8)]), "RGBA"))
    return cuts


def pick(cuts, p):
    mirror = isinstance(p, str)
    im = cuts[int(str(p).rstrip("m"))]
    return im.transpose(Image.FLIP_LEFT_RIGHT) if mirror else im


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--capture", nargs=2, metavar=("HOTEL_EXE", "GAME_FOLDER"), help="run the port to dump frames first")
    ap.add_argument("--frames", help="folder of <ms>_B.rgb dumps (default: the capture folder)")
    ap.add_argument("--preview", help="write every numbered cut to this PNG")
    a = ap.parse_args()
    frames = a.frames or os.path.join(os.environ.get("TEMP", "."), "hotelmario_frames", "build", "port", "frames")
    if a.capture:
        capture(a.capture[0], a.capture[1], frames)
    cuts = cut(load(frames))
    print(f"{len(cuts)} distinct Mario cuts")
    if a.preview:
        Wd = 44
        pv = Image.new("RGB", (14 * Wd, ((len(cuts) + 13) // 14) * Wd), (255, 0, 255)); d = ImageDraw.Draw(pv)
        for j, im in enumerate(cuts):
            x, y = (j % 14) * Wd, (j // 14) * Wd
            pv.paste(im, (x + 2, y + Wd - 2 - im.height), im); d.text((x + 2, y + 1), str(j), fill=(255, 255, 255))
        pv.resize((pv.width * 2, pv.height * 2), Image.NEAREST).save(a.preview)
        print("preview:", a.preview)
    used = []
    for v in PICKS.values():
        for p in v:
            if p not in used:
                used.append(p)
    ims = {p: pick(cuts, p) for p in used}
    # One shared box, feet (bottom of the cut) on the anchor row, centred on the anchor column so he flips in place.
    half = max(max(im.width for im in ims.values()) // 2 + 1, 12)
    H = max(im.height for im in ims.values()) + 1
    Wd = half * 2
    cols = 4
    rows = -(-len(used) // cols)
    sheet = Image.new("RGBA", (cols * (Wd + 1) - 1, rows * (H + 1) - 1), (0, 0, 0, 0))
    frames_out = []
    for i, p in enumerate(used):
        im = ims[p]
        x, y = (i % cols) * (Wd + 1), (i // cols) * (H + 1)
        sheet.alpha_composite(im, (x + half - im.width // 2, y + H - im.height))
        frames_out.append({"Offset": f"{half}.0 {H}.0", "Rect": f"{x} {y} {x + Wd} {y + H}"})
    slot = {p: i for i, p in enumerate(used)}
    na = []

    def anim(name, key):
        na.append({"Frames": ",".join(str(slot[p]) for p in PICKS[key]), "Name": name})
    anim("Idle", "stand"); anim("Crouch", "stand"); anim("Walk", "walk"); anim("Run", "walk")
    anim("Skid", "stand"); anim("Jump", "air"); anim("JumpDown", "fall")
    anim("Climb", "walk"); anim("ClimbIdle", "stand"); anim("Swim", "air"); anim("SwimIdle", "air")
    anim("Victory", "air"); anim("Head", "stand")
    os.makedirs(OUT, exist_ok=True)
    sheet.save(os.path.join(OUT, f"Costume{ID:03d}.png"))
    json.dump({"Frames": frames_out, "NamedAnimations": na, "SubPositions": "", "Version": "Neoarc's Sprite v2.0"},
              open(os.path.join(OUT, f"Costume{ID:03d}.sprite"), "w", newline="\n"), indent="\t")
    print(f"wrote Costume{ID:03d}.png/.sprite: {len(used)} frames {Wd}x{H}, feet at ({half},{H})")


if __name__ == "__main__":
    main()
