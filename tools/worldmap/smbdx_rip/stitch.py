# Per world: the map picture = the BG strip (160 x 64) of the world's first node (nothing cleared) -> world<N>.png; of its
# last node (3 levels cleared) -> world<N>_done.png. Each screen view is the picture rolled left by s (the game loops it);
# s is found by matching, then Mario's sprite spot gives the node's spot on the picture.
import json
from PIL import Image
R = r"C:\mvr_tmp\smbdx\rip"
info = json.load(open(R + r"\info.json"))
def bgstrip(v):
    bg = Image.open(rf"{R}\bg_{v:02d}.png").convert("RGB"); y0 = (info[v]["scy"] + 32) % 256
    return bg.crop((0, y0, 160, y0 + 64))
def screenstrip(v): return Image.open(rf"{R}\screen_{v:02d}.png").convert("RGB").crop((0, 32, 160, 96))
def roll(img, s):
    s %= 160; out = Image.new("RGB", (160, 64)); out.paste(img.crop((s, 0, 160, 64)), (0, 0)); out.paste(img.crop((0, 0, s, 64)), (160 - s, 0)); return out
def match(a, b):
    pa, pb = a.tobytes(), b.tobytes(); return sum(1 for i in range(0, len(pa), 3) if pa[i:i+3] == pb[i:i+3]) / (len(pa) // 3)
out = []
for w in range(8):
    img = bgstrip(w * 4); done = bgstrip(w * 4 + 3)
    img.save(rf"C:\mvr_tmp\smbdx\world{w+1}.png"); done.save(rf"C:\mvr_tmp\smbdx\world{w+1}_done.png")
    nodes = []
    for k in range(4):
        v = w * 4 + k; scr = screenstrip(v); pic = bgstrip(v)
        s = max(range(160), key=lambda s: match(roll(pic, s), scr))
        mario = [p for p in info[v]["sprites"] if 32 <= p[1] < 96]
        mx = min(p[0] for p in mario) + 8; my = max(p[1] for p in mario) + 8 - 32
        nodes.append([(mx + s) % 160, my, s, round(match(roll(pic, s), scr), 3)])
    print(w + 1, nodes)
    out.append({"world": w + 1, "nodes": [n[:2] for n in nodes]})
json.dump(out, open(r"C:\mvr_tmp\smbdx\stitch.json", "w"), indent=1)
