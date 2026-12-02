"""Wonder art for the MapObject sheet's gizmos (on top of make_wonder_actors.goal(), which made the goal frames).
Each frame is filled from Wonder's own model, front view at the actors' level pitch, fitted into the frame's rect
standing on its bottom (aspect kept), so the in-game object and its palette icon (drawn from the same frame) match.
  54 / 55 P-Switch          ObjectSwitch (+ a white "P" in Wonder's UI font: the model's P decal isn't drawn)
  56 pressed P-Switch       the same, squashed flat
  74 POW Block              ObjectBlockPow
  57-59 wooden door         ObjectDoor: closed, then swinging open in front of a dark doorway
  60-63 key (locked) door   ObjectDoorColor DoorRed: closed, opening
  121-123 / 125-128 P doors ObjectDoorColor DoorBlue: closed, opening (125 = the blue locked door)
  64 / 65 arrow sign        ObjectYajirushi (its Ground variant drew a bare white board)
  116 lift                  ObjectLiftNormal
Kept NSMBU: the checkpoint flags (Wonder's FlagMiddle model is the pole only), dotted-outline doors (120 / 124: the
editor's "hidden door" marks), axes, castle bits. Status: frame meanings read off the NSMBU sheet (ours)."""
import json
import sys
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import actors  # noqa: E402

RAW = HERE / "cache" / "raw"
OUT = HERE / "cache" / "Wonder" / "Sprite"
HDK = 4                                                   # render scale (as make_wonder_actors)
PITCH = 1


def _actor(model, part=None, yaw=0):
    a = actors.Actor(model, yaw=yaw, pitch=PITCH)
    if part:
        a.shapes = [s for s in a.shapes if s["model"] == part]
    return a


def _render(a, w, h, squash=1.0):
    """The model fitted into w x h (px at 1x), standing on the bottom, centred; returned at HDK scale."""
    p = np.concatenate([q[0] for q in a.parts({})[0]])
    lo, hi = p.min(0), p.max(0)
    span = max((hi[0] - lo[0]) / w, (hi[1] - lo[1]) * squash / h)
    cx = (lo[0] + hi[0]) / 2
    box = (cx - span * w / 2, lo[1], cx + span * w / 2, lo[1] + span * h / squash)
    pic = a.shot(None, 0, box, HDK / span)
    pic = pic.convert("RGBA").resize((w * HDK, h * HDK), Image.LANCZOS)
    return pic


def _p_mark(pic):
    from make_wonder_hud import text
    p = text("P", 60, (255, 255, 255), (220, 236, 255), stroke=6)
    bb = pic.getbbox() or (0, 0, pic.width, pic.height)
    side = int((bb[3] - bb[1]) * 0.62)
    p.thumbnail((side, side), Image.LANCZOS)
    pic.alpha_composite(p, ((bb[0] + bb[2] - p.width) // 2, bb[1] + int((bb[3] - bb[1]) * 0.16)))
    return pic


def _door_open(closed, frac):
    """A door swinging open on its left hinge: a dark doorway, the door narrowed to cos(angle)."""
    w, h = closed.size
    bb = closed.getbbox() or (0, 0, w, h)
    out = Image.new("RGBA", (w, h))
    d = ImageDraw.Draw(out)
    inset = int((bb[2] - bb[0]) * 0.1)
    d.rounded_rectangle((bb[0] + inset, bb[1] + inset, bb[2] - inset, bb[3]), radius=inset * 2, fill=(18, 16, 30, 255))
    door = closed.crop(bb)
    nw = max(2, int(door.width * frac))
    door = door.resize((nw, door.height), Image.LANCZOS)
    out.alpha_composite(door, (bb[0], bb[1]))
    return out


def build():
    meta = json.loads((OUT / "MapObject.sprite").read_text(encoding="utf-8"))
    rects = [tuple(map(int, f["Rect"].split())) for f in meta["Frames"]]
    px = Image.open(OUT / "MapObject.png").convert("RGBA")
    hd = Image.open(OUT / "MapObject@2x.png").convert("RGBA")
    k2 = hd.width // px.width
    art = {}

    def size(i):
        x0, y0, x1, y1 = rects[i]
        return x1 - x0, y1 - y0

    sw = _actor("ObjectSwitch")
    for i in (54, 55):
        art[i] = _p_mark(_render(sw, *size(i)))
    art[56] = _render(sw, *size(56), squash=0.3)
    art[74] = _render(_actor("ObjectBlockPow"), *size(74))
    doors = ((_actor("ObjectDoor"), (57, 58, 59)), (_actor("ObjectDoorColor", "DoorRed"), (60, 61, 62, 63)),
             (_actor("ObjectDoorColor", "DoorBlue"), (121, 122, 123)), (_actor("ObjectDoorColor", "DoorBlue"), (125, 126, 127, 128)))
    for a, frames in doors:
        closed = _render(a, *size(frames[0]))
        art[frames[0]] = closed
        steps = (0.55, 0.15) if len(frames) == 3 else (0.8, 0.45, 0.12)
        for f, frac in zip(frames[1:], steps):
            art[f] = _door_open(_render(a, *size(f)), frac)
    art[64] = _render(_actor("ObjectYajirushi", "ObjectYajirushi"), *size(64))   # the Ground variant drew a bare white board
    art[65] = _render(_actor("ObjectYajirushi", "ObjectYajirushi"), *size(65))
    art[116] = _render(_actor("ObjectLiftNormal"), *size(116))
    for i, pic in art.items():
        x0, y0, x1, y1 = rects[i]
        w, h = x1 - x0, y1 - y0
        hd.paste((0, 0, 0, 0), (x0 * k2, y0 * k2, x1 * k2, y1 * k2))
        hd.alpha_composite(pic.resize((w * k2, h * k2), Image.LANCZOS), (x0 * k2, y0 * k2))
        px.paste((0, 0, 0, 0), (x0, y0, x1, y1))
        px.alpha_composite(pic.resize((w, h), Image.BOX), (x0, y0))
    px.save(OUT / "MapObject.png", optimize=True)
    hd.save(OUT / "MapObject@2x.png", optimize=True)
    print(f"  gizmos: {len(art)} MapObject frames from Wonder models")


if __name__ == "__main__":
    actors.RAW = RAW
    build()
