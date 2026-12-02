# Builds our Paintra costume (Anthony's own art from his GameMaker game "Paintra") in the Multiverse costume layout:
# data/ours/Resources/Sprite/Costumes/Costume1000.png + .sprite. Source is read-only.
# One shared crop box (union of every used frame's visible pixels) so frames stay aligned; feet at its bottom-centre.
import json, re, os, sys
from PIL import Image
SRC = r"C:\Users\Anthony\GameMakerProjects\Paintra\sprites"
OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "data", "ours", "Resources", "Sprite", "Costumes")
ID = 1000
def frames(name):
    t = open(os.path.join(SRC, name, name + ".yy"), encoding="utf-8-sig").read()
    j = json.loads(re.sub(r",(\s*[}\]])", r"\1", t))
    return [Image.open(os.path.join(SRC, name, k["Channels"]["0"]["Id"]["name"] + ".png")).convert("RGBA")
            for k in j["sequence"]["tracks"][0]["keyframes"]["Keyframes"]]
anims = {n: frames("spr_anim_" + n) for n in ("idle", "run", "jump", "fall", "climb", "skid")}
allf = [f for fs in anims.values() for f in fs]
bx = [f.getchannel("A").point(lambda a: 255 if a > 0 else 0).getbbox() for f in allf]
box = (min(b[0] for b in bx), min(b[1] for b in bx), max(b[2] for b in bx), max(b[3] for b in bx))
w, h = box[2] - box[0], box[3] - box[1]
scale = 1
if h > 40:
    scale = -(-h // 32)  # integer shrink to ~32 tall
cw, ch = -(-w // scale), -(-h // scale)
order = []  # (animation, frame image)
def add(n, key):
    idx = []
    for f in anims[key]:
        c = f.crop(box)
        if scale > 1: c = c.resize((cw, ch), Image.NEAREST)
        idx.append(len(order)); order.append(c)
    return idx
A = {"Idle": add("Idle", "idle"), "Run": add("Run", "run"), "Jump": add("Jump", "jump"),
     "Fall": add("Fall", "fall"), "Climb": add("Climb", "climb"), "Skid": add("Skid", "skid")}
cols = 6
rows = -(-len(order) // cols)
sheet = Image.new("RGBA", (cols * (cw + 1) - 1, rows * (ch + 1) - 1), (0, 0, 0, 0))
fr = []
for i, c in enumerate(order):
    x, y = (i % cols) * (cw + 1), (i // cols) * (ch + 1)
    sheet.paste(c, (x, y))
    fr.append({"Offset": f"{cw // 2}.0 {ch}.0", "Rect": f"{x} {y} {x + cw} {y + ch}"})
na = []
def anim(name, idx): na.append({"Frames": ",".join(map(str, idx)), "Name": name})
anim("Idle", A["Idle"]); anim("Crouch", A["Idle"][:1]); anim("Walk", A["Run"]); anim("Run", A["Run"])
anim("Skid", A["Skid"]); anim("Jump", A["Jump"]); anim("JumpDown", A["Fall"])
anim("Climb", A["Climb"]); anim("ClimbIdle", A["Climb"][:1]); anim("Swim", A["Fall"]); anim("SwimIdle", A["Fall"])
anim("Victory", A["Jump"]); anim("Head", A["Idle"][:1])
os.makedirs(OUT, exist_ok=True)
sheet.save(os.path.join(OUT, f"Costume{ID:03d}.png"))
json.dump({"Frames": fr, "NamedAnimations": na, "SubPositions": "", "Version": "Neoarc's Sprite v2.0"},
          open(os.path.join(OUT, f"Costume{ID:03d}.sprite"), "w", newline="\n"), indent="\t")
print(f"box {box} -> {w}x{h}, scale 1/{scale}, frame {cw}x{ch}, {len(order)} frames")
