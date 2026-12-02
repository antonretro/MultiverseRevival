#!/usr/bin/env python3
"""Wonder Mario (big / small / fire), Goomba and items as game sprite sheets, rendered from YOUR OWN Super Mario Bros.
Wonder dump's 3D models and skeletal animations (actors.py). Written into the Wonder style's art cache (git-ignored):

    MarioBig / MarioSmall / MarioFire .png + @2x.png + .sprite   the kit's named animations (Idle, Walk, Run, Jump, ...)
    E_Goomba.png + @2x.png + .sprite                             Idle / Walk / Stomped / Die
    Item.sprite + ItemOverworld.png + @2x.png                    NSMBU's item sheet with Wonder's coin (1, 13, 14),
                                                                 Super Mushroom (2), 1-Up (3) and Fire Flower (4-7)

Cells and timing follow the SM64 style's Mario (tools/sm64/make_sm64_style.py): 48 x 48 cells, feet at (24, 46),
the HD partner at 4x. Wonder clip -> game animation (clip lengths from the curves, 60 fps): Wait -> Idle, Run -> Walk,
Dash -> Run, Jump / Fall -> Jump / JumpDown, Turn -> Skid, Crouch, HipDrop -> GroundPound, JumpSpin -> SpinJump,
*Carry clips -> Carry*, Down -> Die (small). Missing Wonder clips borrow the nearest one (listed in CLIPS).
"""
from __future__ import annotations

import json
import os
import sys
from pathlib import Path

import numpy as np
from PIL import Image

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import actors  # noqa: E402

actors.RAW = HERE / "cache" / "raw"
OUT = Path(os.environ.get("WONDER_OUT", HERE / "cache" / "Wonder")) / "Sprite"
NSMBU = Path(os.environ.get("WONDER_NSMBU", Path(os.environ.get("USERPROFILE", "")) / "Downloads" / "Multiverse Revival"
                            / "Data" / "v7.8" / "Resources" / "GameThemes" / "NSMBU" / "Sprite"))
HDK = 4
FW, FH, FEET = 48, 48, (24, 46)
BIG_PX, SMALL_PX, GOOMBA_PX = 32, 18, 18      # idle heights at 1x (big = the game's MarioBig; ours for the rest)
# Camera (Anthony 2026-12-01: "rotated towards the camera a bit like he is in the game"): Wonder shows characters
# about 35-40 deg toward the camera and looks slightly down. Matched by eye to W1-1 screenshots (guess, not read from
# the course camera): Mario yaw -5 (his clips already turn him side-on), pitch 8.
MARIO_YAW, GOOMBA_YAW, PITCH = -5, -20, 1   # pitch 8 -> 1 (Anthony: "Mario tilted downwards"; Wonder looks level)
# Goomba: Anthony preferred the first sample's front-ish view (2026-12-01: "the Goombas need to be the old version"):
# yaw -20, no pitch.

# game animation -> (Wonder clip, frames, delay) ; frames = how many pictures across the clip (None = one at `at`)
CLIPS = {
    "Idle": ("Wait", 8, 6), "Walk": ("Run", 8, 3), "Run": ("Dash", 8, 2), "RunMax": ("Dash", 8, 2),
    "Jump": ("Jump", [0, 5, 10, 15], 3), "JumpDown": ("Fall", [0, 7, 14], 4), "Skid": ("Turn", [8], 0),
    "WallSlide": ("Turn", [8], 0), "Crouch": ("Crouch", [0], 0), "LookUp": ("Wait", [0], 0), "Kick": ("Throw", [6], 0),
    "Climb": ("WallClimb", [0], 0), "ClimbIdle": ("WallClimb", [0], 0), "ClimbBack": ("WallClimb", 4, 4),
    "ClimbBackIdle": ("WallClimb", [0], 0), "Swim": ("Fall", 4, 4), "SwimIdle": ("Fall", 2, 8),
    "CarryIdle": ("WaitCarry", 6, 6), "CarryRun": ("RunCarry", 8, 3), "CarryJump": ("JumpCarry", [10], 0),
    "CarryCrouch": ("CrouchCarry", [0], 0), "CarryLookUp": ("WaitCarry", [0], 0), "CarrySwim": ("FallCarry", 4, 4),
    "SpinJump": ("JumpSpin", 4, 2), "AirSpin": ("AirSpin", 4, 2), "GroundPound": ("HipDrop", 4, 2),
    "Head": ("Wait", [0], 0), "Ride": ("Crouch", [0], 0), "RideCommand": ("Wait", [0], 0), "ToGiant": ("Wait", [0], 0),
}
SMALL_ONLY = {"Die": ("Down", 6, 3), "DieFreeze": ("Down", [0], 0)}


def cellbox(ppu, fw=FW, fh=FH, feet=FEET):
    return (-feet[0] / ppu, -(fh - feet[1]) / ppu, (fw - feet[0]) / ppu, feet[1] / ppu)


class Sheet:
    def __init__(self, fw=FW, fh=FH, feet=FEET):
        self.fw, self.fh, self.feet = fw, fh, feet
        self.frames, self.hd, self.names, self.delays = [], [], {}, {}

    def add(self, name, pics, delay=0):
        self.names[name] = []
        for px, hd in pics:
            self.names[name].append(len(self.frames))
            self.frames.append(px)
            self.hd.append(hd)
        if delay:
            self.delays[name] = delay

    def save(self, stem: str):
        cols = 12
        rows = -(-len(self.frames) // cols)
        sheet = Image.new("RGBA", (cols * (self.fw + 1), rows * (self.fh + 1)), (0, 0, 0, 0))
        hd = Image.new("RGBA", (sheet.width * HDK, sheet.height * HDK), (0, 0, 0, 0))
        fr = []
        for i, (f, h) in enumerate(zip(self.frames, self.hd)):
            x, y = (i % cols) * (self.fw + 1), (i // cols) * (self.fh + 1)
            sheet.alpha_composite(f, (x, y))
            hd.alpha_composite(h, (x * HDK, y * HDK))
            fr.append({"Offset": f"{self.feet[0]} {self.feet[1]}", "Rect": f"{x} {y} {x + self.fw} {y + self.fh}"})
        na = []
        for k, v in sorted(self.names.items()):
            e = {"Frames": ",".join(map(str, v)), "Name": k}
            if self.delays.get(k):
                e["Delay"] = self.delays[k]
            na.append(e)
        meta = {"Frames": fr, "NamedAnimations": na, "SubPositions": "", "Version": "Neoarc's Sprite v2.0"}
        sheet.save(OUT / f"{stem}.png", optimize=True)
        hd.save(OUT / f"{stem}@2x.png", optimize=True)
        (OUT / f"{stem}.sprite").write_text(json.dumps(meta, indent="\t"), encoding="utf-8")
        return sheet


def shot(actor, clip, f, ppu, sheet: Sheet, **kw):
    hd = actor.shot(clip, f, cellbox(ppu, sheet.fw, sheet.fh, sheet.feet), ppu * HDK, **kw)
    return hd.resize((sheet.fw, sheet.fh), Image.BOX), hd


def clip_frames(actor, clip, spec):
    if clip not in (actor.anim.by_name if actor.anim else {}):
        clip = "Wait"
    n = actor.frames(clip)
    if isinstance(spec, list):
        return clip, [min(f, n - 1) for f in spec]
    return clip, [i * n / spec for i in range(spec)]


def mario(model: str, stem: str, px: int, variant=0, small=False, ppu=None):
    """A player sheet. ppu None: the model's idle height becomes px; else a fixed scale (Luigi / Toad / Peach use
    Mario's, so they keep their own heights next to him)."""
    a = actors.Actor(model, variant=variant, yaw=MARIO_YAW, pitch=PITCH)
    if ppu is None:
        h, _ = a.height()
        ppu = px / h
    s = Sheet()
    table = dict(CLIPS, **(SMALL_ONLY if small else {}))
    for name, (clip, spec, delay) in table.items():
        c, fs = clip_frames(a, clip, spec)
        yaw = -30 if name.startswith("Die") else None
        s.add(name, [shot(a, c, f, ppu, s, yaw=yaw) for f in fs], delay)
    s.save(stem)
    print(f"  {stem}: {len(s.frames)} frames")


def goomba():
    a = actors.Actor("EnemyKuribo", yaw=GOOMBA_YAW, pitch=0)
    h, _ = a.height("Walk")
    ppu = GOOMBA_PX / h
    s = Sheet(32, 28, (16, 26))
    c, fs = clip_frames(a, "Walk", 8)
    s.add("Walk", [shot(a, c, f, ppu, s) for f in fs], 3)
    s.names["Idle"], s.delays["Idle"] = list(s.names["Walk"]), 3
    st = a.frames("Stamp")
    s.add("Stomped", [shot(a, "Stamp", st - 1, ppu, s)])
    s.add("Die", [shot(a, "Walk", 0, ppu, s)])           # the game flips it upside down
    s.save("E_Goomba")
    print(f"  E_Goomba: {len(s.frames)} frames")


def items():
    """NSMBU's Item.sprite rects, its pictures for every other item, Wonder's for coin / mushroom / 1-up / flower."""
    meta = json.loads((NSMBU / "Item.sprite").read_text(encoding="utf-8-sig"))
    rects = [tuple(map(int, f["Rect"].split())) for f in meta["Frames"]]
    px = Image.open(NSMBU / "ItemOverworld.png").convert("RGBA")
    hd_src = NSMBU / "ItemOverworld@2x.png"
    hd = Image.open(hd_src).convert("RGBA").resize((px.width * HDK, px.height * HDK), Image.LANCZOS) \
        if hd_src.exists() else px.resize((px.width * HDK, px.height * HDK), Image.NEAREST)
    coin = actors.item("ObjectCoin", yaw=0, pitch=PITCH)
    kinoko = actors.item("ItemKinoko", yaw=0, pitch=PITCH)          # faces the camera (Anthony: like the Goombas)
    oneup = actors.item("ItemKinoko", yaw=0, variant=1, pitch=PITCH)
    flower = actors.item("ItemFireFlower", yaw=0, pitch=PITCH)
    jobs = {1: (coin, "Wait", 0, 0), 13: (coin, "Wait", 0, 45), 14: (coin, "Wait", 0, 75),
            2: (kinoko, "Wait", 0, None), 3: (oneup, "Wait", 0, None)}
    for i, f in enumerate((4, 5, 6, 7)):
        jobs[f] = (flower, "Wait", i * 6, None)
    for f, (a, clip, fr, yaw) in jobs.items():
        x0, y0, x1, y1 = rects[f]
        w, h = x1 - x0, y1 - y0
        hh, _ = a.height(clip)
        ppu = (h - 1) / hh
        hdim = a.shot(clip, fr, (-(w / 2) / ppu, -1 / ppu, (w / 2) / ppu, (h - 1) / ppu), ppu * HDK, yaw=yaw)
        hd.paste((0, 0, 0, 0), (x0 * HDK, y0 * HDK, x1 * HDK, y1 * HDK))
        hd.alpha_composite(hdim, (x0 * HDK, y0 * HDK))
        px.paste((0, 0, 0, 0), (x0, y0, x1, y1))
        px.alpha_composite(hdim.resize((w, h), Image.BOX), (x0, y0))
    px.save(OUT / "ItemOverworld.png", optimize=True)
    hd.save(OUT / "ItemOverworld@2x.png", optimize=True)
    (OUT / "Item.sprite").write_text(json.dumps(meta, indent="\t"), encoding="utf-8")
    print(f"  items: {sorted(jobs)}")


def main() -> int:
    OUT.mkdir(parents=True, exist_ok=True)
    mario("PlayerMarioSuper", "MarioBig", BIG_PX)
    mario("PlayerMarioSuper", "MarioFire", BIG_PX, variant=1)
    mario("PlayerMarioChibi", "MarioSmall", SMALL_PX, small=True)
    goomba()
    items()
    main_more()
    return partners()


# ---------------------------------------------------------------------------------------------- more 1-1 objects
# 2026-12-01 (coordinator relay): Koopa, Piranha Plant, Wonder Flower, Wonder Seed, goal pole. Our mapping (logged):
#   Koopa / Red Koopa -> E_Koopa / E_RedKoopa (EnemyNokonoko, shell EnemyNokonokoShell; red = texture variant .1)
#   Piranha Plant     -> E_PiranhaPlant (EnemyPackun "Wait")
#   Super Star        -> item frames 8-10 (Wonder's ItemStar; the Wonder Flower becomes its own object later)
#   Wonder Seed       -> the 3UP Moon frame 80 (the rare collectible)
#   goal pole / flag  -> MapObject frames 0 (pole), 1 (top), 2 (flag; Mario's flag = GoalFlagMat variant 2)
KOOPA_YAW = 20            # faces right like Mario (Goomba keeps the front view Anthony picked)


def koopa(stem: str, variant: int = 0):
    a = actors.Actor("EnemyNokonoko", yaw=KOOPA_YAW, pitch=PITCH, variant=variant)
    shell = actors.Actor("EnemyNokonokoShell", yaw=0, pitch=PITCH, variant=variant)
    h, _ = a.height("Walk")
    ppu = 26 / h
    s = Sheet(32, 36, (16, 34))
    c, fs = clip_frames(a, "Walk", 8)
    s.add("Walk", [shot(a, c, f, ppu, s) for f in fs], 3)
    s.names["Idle"], s.delays["Idle"] = list(s.names["Walk"]), 3
    spin = [shot(shell, "Roll", 0, ppu, s, yaw=y) for y in (0, 90, 180, 270)]
    s.add("ShellSpin", spin, 2)
    s.names["EmptyShellSpin"], s.delays["EmptyShellSpin"] = list(s.names["ShellSpin"]), 2
    s.add("ShellAwake", [shot(shell, "Wait", 0, ppu, s)])
    s.names["Die"] = [s.names["ShellAwake"][0]]
    s.save(stem)
    print(f"  {stem}: {len(s.frames)} frames")


def piranha():
    a = actors.Actor("EnemyPackun", yaw=-20, pitch=PITCH)
    h, _ = a.height("Wait")
    ppu = 26 / h
    s = Sheet(32, 36, (16, 34))
    c, fs = clip_frames(a, "Wait", 8)
    s.add("Idle", [shot(a, c, f, ppu, s) for f in fs], 3)
    s.names["Die"] = [s.names["Idle"][0]]
    s.save("E_PiranhaPlant")
    print(f"  E_PiranhaPlant: {len(s.frames)} frames")


def _paint_frames(sheet_png, hd, meta_rects, jobs):
    """jobs: frame -> (actor, clip, frame, yaw); each picture fitted to its rect (feet on the rect's bottom)."""
    for f, (a, clip, fr, yaw) in jobs.items():
        x0, y0, x1, y1 = meta_rects[f]
        w, h = x1 - x0, y1 - y0
        hh, _ = a.height(clip if (a.anim and clip in a.anim.by_name) else "Wait")
        ppu = (h - 1) / max(hh, 1e-3)
        pic = a.shot(clip, fr, (-(w / 2) / ppu, -1 / ppu, (w / 2) / ppu, (h - 1) / ppu), ppu * HDK, yaw=yaw)
        hd.paste((0, 0, 0, 0), (x0 * HDK, y0 * HDK, x1 * HDK, y1 * HDK))
        hd.alpha_composite(pic, (x0 * HDK, y0 * HDK))
        sheet_png.paste((0, 0, 0, 0), (x0, y0, x1, y1))
        sheet_png.alpha_composite(pic.resize((w, h), Image.BOX), (x0, y0))


def more_items():
    meta = json.loads((OUT / "Item.sprite").read_text(encoding="utf-8"))
    rects = [tuple(map(int, f["Rect"].split())) for f in meta["Frames"]]
    px = Image.open(OUT / "ItemOverworld.png").convert("RGBA")
    hd = Image.open(OUT / "ItemOverworld@2x.png").convert("RGBA")
    # Super Star (frames 8-10): Wonder's own Super Star (ItemStar), facing the camera, a little turn between frames.
    # (The Wonder Flower is its own object, not a Star stand-in: relay 2026-12-01.)
    star = actors.item("ItemStar", yaw=0, pitch=PITCH)
    ws = actors.item("ItemWonderSeed", "WaitWonder", yaw=0, pitch=PITCH)
    jobs = {8: (star, "Wait", 0, 0), 9: (star, "Wait", 0, 15), 10: (star, "Wait", 0, -15)}
    if len(rects) > 80:
        jobs[80] = (ws, "WaitWonder", 0, 0)
    _paint_frames(px, hd, rects, jobs)
    px.save(OUT / "ItemOverworld.png", optimize=True)
    hd.save(OUT / "ItemOverworld@2x.png", optimize=True)
    print(f"  items (Super Star / Seed): {sorted(jobs)}")


def goal():
    meta = json.loads((NSMBU / "MapObject.sprite").read_text(encoding="utf-8-sig"))
    rects = [tuple(map(int, f["Rect"].split())) for f in meta["Frames"]]
    px = Image.open(NSMBU / "MapObject.png").convert("RGBA")
    hd_src = NSMBU / "MapObject@2x.png"
    hd = Image.open(hd_src).convert("RGBA").resize((px.width * HDK, px.height * HDK), Image.LANCZOS)
    pole = actors.Actor("ObjectGoalPole", yaw=0)
    seg = actors.Actor("ObjectGoalPole", yaw=0, hide=("GoalPoleT", "GolePoleB"))
    top = actors.Actor("ObjectGoalPole", yaw=0, hide=("GoalPoleM", "GolePoleB"))
    flag = actors.Actor("ObjectGoalFlag", yaw=0, variant=2)
    flag.shapes = [m for m in flag.shapes if m["model"] == "GoalFlagPlayer"]
    for f, a in ((0, seg), (1, top), (2, flag)):
        x0, y0, x1, y1 = rects[f]
        w, h = x1 - x0, y1 - y0
        p = np.concatenate([q[0] for q in a.parts(a.pose("Wait", 0))[0]])
        lo, hi = p.min(0), p.max(0)
        box = (lo[0], lo[1], hi[0], hi[1])             # the pole segment: the whole shaft, stretched to the tile
        pic = a.shot("Wait", 0, box, max(w, h) * HDK / max(box[2] - box[0], box[3] - box[1]))
        pic = pic.resize((w * HDK, h * HDK), Image.LANCZOS)
        hd.paste((0, 0, 0, 0), (x0 * HDK, y0 * HDK, x1 * HDK, y1 * HDK))
        hd.alpha_composite(pic, (x0 * HDK, y0 * HDK))
        px.paste((0, 0, 0, 0), (x0, y0, x1, y1))
        px.alpha_composite(pic.resize((w, h), Image.BOX), (x0, y0))
    # the goal building (MapObject 0x51): W1-1's goal is the Poplin house (ObjectGoalToride file, model
    # ObjectGoalNPCHouse; the course map's ObjectGoalPoleFort). Anthony: "the castles in Mario Wonder are like those
    # Poplin things". Fitted into the castle's 80 x 80 rect, standing on its bottom.
    house = actors.Actor("ObjectGoalToride", yaw=0, pitch=PITCH)
    house.shapes = [m for m in house.shapes if m["model"] == "ObjectGoalNPCHouse"]
    x0, y0, x1, y1 = rects[0x51]
    w, h = x1 - x0, y1 - y0
    pts = np.concatenate([q[0] for q in house.parts({})[0]])
    lo, hi = pts.min(0), pts.max(0)
    span = max((hi[0] - lo[0]) / w, (hi[1] - lo[1]) / h)
    cx = (lo[0] + hi[0]) / 2
    box = (cx - span * w / 2, lo[1], cx + span * w / 2, lo[1] + span * h)
    pic = house.shot(None, 0, box, HDK / span)
    hd.paste((0, 0, 0, 0), (x0 * HDK, y0 * HDK, x1 * HDK, y1 * HDK))
    hd.alpha_composite(pic.resize((w * HDK, h * HDK), Image.LANCZOS), (x0 * HDK, y0 * HDK))
    px.paste((0, 0, 0, 0), (x0, y0, x1, y1))
    px.alpha_composite(pic.resize((w, h), Image.BOX), (x0, y0))
    px.save(OUT / "MapObject.png", optimize=True)
    hd.save(OUT / "MapObject@2x.png", optimize=True)
    (OUT / "MapObject.sprite").write_text(json.dumps(meta, indent="\t"), encoding="utf-8")
    print("  goal pole / flag / Poplin house: MapObject 0-2, 0x51")


# The other playable characters (Wonder's own models and clips; the game's sheet names Luigi* / Toad* / Peach*).
PARTNERS = (("Luigi", "PlayerLuigiSuper", "PlayerLuigiChibi"), ("Toad", "PlayerKinopioSuper", "PlayerKinopioChibi"),
            ("Peach", "PlayerPeachSuper", "PlayerPeachChibi"))


def partners() -> int:
    big_ppu = BIG_PX / actors.Actor("PlayerMarioSuper", yaw=MARIO_YAW, pitch=PITCH).height()[0]
    small_ppu = SMALL_PX / actors.Actor("PlayerMarioChibi", yaw=MARIO_YAW, pitch=PITCH).height()[0]
    for name, sup, chibi in PARTNERS:
        if not (actors.RAW / "Model" / f"{sup}.bfres.zs").exists():
            continue
        mario(sup, f"{name}Big", BIG_PX, ppu=big_ppu)
        mario(sup, f"{name}Fire", BIG_PX, variant=1, ppu=big_ppu)
        mario(chibi, f"{name}Small", SMALL_PX, small=True, ppu=small_ppu)
    return 0


def main_more() -> int:
    koopa("E_Koopa")
    koopa("E_RedKoopa", variant=1)
    piranha()
    more_items()
    goal()
    import make_wonder_objects                             # gizmos on top of the goal frames (same sheet)
    make_wonder_objects.build()
    return 0


if __name__ == "__main__":
    raise SystemExit(partners() if "--partners" in sys.argv else main_more() if "--more" in sys.argv else main())
