#!/usr/bin/env python3
"""Wonder's own enemies (the ones the game has no type for) as ready-made Custom Enemies: one library file each, rendered from YOUR OWN
dump's models and clips (actors.py), with the speeds and body sizes of the enemy's own actor pack.

    python -I make_wonder_library.py <GameThemes/Wonder folder> [Name ...]
    # needs: switch_romfs.py extract <dump> cache/raw 'Model/Enemy*.bfres.zs'

Writes <folder>/EnemyLibrary/<Name>.json ({"Maker", "Templates", "Texture"}, the editor's "My library" format, so a level that uses one
carries it and opens in the original game) and <folder>/Sprite/W_<Name>.png, the same pictures four times as sharp. A Texture entry's
"MVR_HD" ("sheet x y w h") points there; the original ignores it, and without the sheet the level's own small picture is drawn.
"MVR_3D" ("model clip frame yaw scale") says what the picture shows, for a later version that draws the model itself; nothing reads it yet.

Sources: speeds [C] from the pack's SpeedSetParam / <Enemy>Param in squares a second (1.875 = the game's 0.5 px a tick), boxes [C] from its
sensor shape. What starts a state (how near Mario is, how long it lasts) is run by AI graphs we do not read: those numbers are GUESS.
English names: Message/Name_Enemy [C]; the ones it does not list come from public lists, or are plain descriptions (NOT_OFFICIAL).
"""
import base64
import json
import sys
import zlib
from pathlib import Path

import numpy as np
from PIL import Image, ImageFilter

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import actors  # noqa: E402

actors.RAW = HERE / "cache" / "raw"
S = 16 / 60            # squares a second -> pixels a tick
HDK = 4
STAND, WALK, FLY, STATIC = 1, 2, 3, 0
STUPID, NOFALL, CHASE, SMOOTH = 0, 1, 2, 3
HOP, BOUNCE, COPY = 1, 2, 7                                   # JumpStyle: Goomba, Koopa, Copy player
STRAIGHT, WAVE, HORZ, ROUGH, CHASEFLY, HOMING, PATROL = 1, 2, 3, 4, 5, 6, 7
HURT, PARA, SQUASH, DAMAGE, FLIP = 1, 2, 3, 4, 6              # OnStomp
IMMUNE = 3
AFTER_HP, AFTER, NEAR, FAR, FACE = 1, 2, 3, 4, 5              # TransformCondition
NOT_OFFICIAL = {"Stone Slider", "Spike-Ball", "Skeleton Trottin' Piranha"}


def st(clips, box, model=None, yaw=None, hide="", close=None, **keys):
    """One state: clips = {"": standing, "Walk": .., "Jump": .., "Throw": ..} (PixelArtID lists), box = width, height in squares.
    hide: leaves out the materials with that word. close = (a, b): the squares between heights a and b are taken out (the game closes the
    Sproing's spring and stacks a Mumsy as high as the course says, in code; the model file only has the longest one)."""
    return {"clips": clips, "box": box, "model": model, "yaw": yaw, "hide": hide, "close": close, "keys": keys}


# The turn toward the camera is in the game's own clips (every walk clip's root bone), so the models stand unturned: checked against
# footage of the real Hoppo, 23 December. Light: smooth and warm like there, but from the front, because the game mirrors the pictures.
LOOK = dict(ambient=.55, diffuse=.68, rim=.12, spec=.12, shininess=12, bands=0, outline_px=0, key=(0, .5, .85), tone=(1.12, 1.1, .93))


def jelly(im, face):
    """The Wubba's skin comes out of the renderer as a fine dot pattern (hashed alpha over its inside): the colours are evened out.
    face: the same picture with only the eyes, which stay sharp, like the outline."""
    a = np.asarray(im).astype(np.float32)
    whole = lambda m, f: np.asarray(Image.fromarray(m.astype(np.uint8) * 255).filter(f)) > 0
    eyes = whole(np.asarray(face)[..., 3] > 0, ImageFilter.MaxFilter(5))
    inner = ~whole(a[..., 3] < 200, ImageFilter.MaxFilter(5))
    skin = inner & ~eyes
    def blur(v):
        for axis in (0, 1):
            q = np.pad(v, [(9, 9) if k == axis else (0, 0) for k in (0, 1)])
            v = sum(np.roll(q, d, axis) for d in range(-9, 10)).take(range(9, 9 + v.shape[axis]), axis)
        return v
    n = np.maximum(blur(skin.astype(np.float32)), 1)
    for c in range(3):
        a[..., c] = np.where(skin, blur(a[..., c] * skin) / n, a[..., c])
    return Image.fromarray(a.clip(0, 255).astype(np.uint8), "RGBA")


def walker(clip, box=(.95, .95), speed=1.875, **k):
    return st({"Walk": clip}, box, Behavior=WALK, WalkSpeed=speed * S, **k)


ANY = dict(OnHitFireBall=IMMUNE, OnHitShell=IMMUNE, OnHitBoomerang=IMMUNE, OnHitObject=IMMUNE)
# name: (model, yaw, scale, {state: st(...)}): the first state is the one that is placed
E = {
    "Rolla Koopa": ("NokonokoSkate", 0, 1, {"": walker("Walk", speed=3.75, WalkStyle=STUPID)}),                                   # GUESS speed x2
    "Hefty Goomba": ("Kuribo", 0, 2, {"": walker("Walk", (1.96, 1.95), HP=200, OnStomp=DAMAGE)}),
    "Outmaway": ("Zundoko", 0, 1, {"": walker("Walk", (.95, 1.0))}),
    "Trompette": ("Erin", 0, 1, {"": walker("WalkMiddle", (.98, 1.6))}),
    "Green Gamboo": ("Takebo", 0, 1, {"": walker("Walk")}),
    "Shova": ("Osukun", 0, 1, {"": walker("Push", (1.6, 1.6), 3.632, OnStomp=PARA)}),
    "Mechakoopa": ("MechaKoopa", 0, 1, {"": walker("Walk", OnStomp=PARA)}),
    "Baboom": ("Hanabihei", 0, 1, {"": walker("Walk", (1.0, 1.5), OnDie=2)}),
    "Trottin' Piranha Plant": ("PackunRun", 0, 1, {"": walker("Walk", (1.0, 2.0), OnStomp=HURT)}),
    "Skeleton Trottin' Piranha": ("PackunBoneRun", 0, 1, {"": walker("Walk", (1.0, 2.0), OnStomp=HURT, OnHitFireBall=IMMUNE)}),
    "Wubba": ("Slime", 0, 1, {"": walker("Walk")}),
    "Snootle": ("Korobu", 0, 1, {"": st({"": "RollingPose"}, (1.4, 1.4), Behavior=WALK, WalkSpeed=2.8 * S, RollingStyle=2, OnStomp=HURT, MVR_Middle=1)}),
    "Spike-Ball": ("GabonSchringan", 0, 1, {"": st({"": "Roll@0"}, (.95, .95), Behavior=WALK, WalkSpeed=3 * S, RollingStyle=2, OnStomp=HURT,
                                                 MVR_Middle=1, **ANY)}),
    "Spike": ("Gabon", 0, 1, {"": st({"": "Wait", "Throw": "Throw"}, (.95, 1.2), Behavior=STAND, Weapon=1, WeaponInterval=3, MVR_Shot="Ball"),
                               "Ball": st({"": "Roll@0"}, (.95, .95), "GabonSchringan", Behavior=WALK, WalkSpeed=3 * S, RollingStyle=2,
                                          OnStomp=HURT, MVR_Middle=1, **ANY)}),
    "Blewbird": ("Fukiyahei", 0, 1, {"": st({"": "Wait", "Throw": "Fire"}, (.98, 1.3), Behavior=STAND, Weapon=1, WeaponInterval=3, MVR_Shot="Beak"),
                                      "Beak": st({"": "Wait"}, (.95, .5), "Fukiya", yaw=0, Behavior=FLY, FlyStyle=STRAIGHT, FlySpeed=3.2,
                                                 CanPlayerStandOn=True, MVR_Middle=1)}),
    "Skedaddler": ("Uzapiyo", 0, 1, {"": st({"": "Wait", "Walk": "Dash", "Throw": "Shoot"}, (1.0, 2.0), Behavior=WALK, WalkSpeed=5 * S,
                                             WalkStyle=CHASE, MVR_RunAway=True, Weapon=1, WeaponInterval=2, MVR_Shot="Seed"),
                                      "Seed": st({"": "Shoot"}, (.6, .6), "UzapiyoEgg", Behavior=FLY, FlyStyle=STRAIGHT, FlySpeed=1.6,
                                                 OnStomp=HURT, MVR_Middle=1)}),
    "Hoppycat": ("JumpUni", 0, 1, {"": st({"": "Wait", "Jump": "Up"}, (.84, .84), Behavior=STAND, JumpStyle=COPY, OnStomp=HURT)}),
    "Ninji": ("Hakkun", 0, 1, {"": st({"": "Wait", "Jump": "Jumpup"}, (.95, .95), Behavior=STAND, JumpStyle=HOP, JumpSpeed=4.4)}),
    "Kerpop": ("Morocon", 0, 1, {"": walker("Walk", HP=200, OnStomp=DAMAGE, TransformCondition=AFTER_HP, TransformConditionValue=100,
                                             TransformID="Popped"),
                                  "Popped": st({"": "Pop@1", "Walk": "Pop@1", "Jump": "Pop@1"}, (.95, .95), Behavior=WALK, WalkSpeed=1.875 * S, JumpStyle=BOUNCE,
                                               JumpSpeed=5.36)}),                     # PopJumpHeight 6 squares under gravity 0.15
    "Maw-Maw": ("Anguri", 0, 1, {"": st({"Walk": "Walk"}, (1.4, .9), Behavior=WALK, WalkSpeed=1.5 * S, TransformCondition=NEAR,
                                         TransformConditionValue=64, TransformID="Chase"),
                                  "Chase": st({"Walk": "Run"}, (1.4, .9), Behavior=WALK, WalkStyle=CHASE, WalkSpeed=7 * S, AIUpdateFrequency=30,
                                              TransformCondition=FAR, TransformConditionValue=128, TransformID="")}),
    "Rrrumba": ("Gorobo", 0, 1, {"": st({"Walk": "Walk"}, (1.96, 1.95), Behavior=WALK, WalkSpeed=1.875 * S, OnStomp=PARA, HP=100,
                                         TransformCondition=NEAR, TransformConditionValue=72, TransformDelay=20, TransformID="Roll"),
                                  "Roll": st({"": "Roll@0"}, (1.96, 1.95), Behavior=WALK, WalkSpeed=7 * S, RollingStyle=2, OnStomp=HURT, MVR_Middle=1,
                                             TransformCondition=AFTER, TransformConditionValue=240, TransformID="")}),
    "Armad": ("Majiro", 0, 1, {"": st({"Walk": "Walk"}, (.95, .95), Behavior=WALK, WalkSpeed=1.875 * S, WalkStyle=NOFALL, TransformCondition=NEAR,
                                       TransformConditionValue=64, TransformDelay=15, TransformID="Roll"),
                                "Roll": st({"": "Roll@0"}, (.95, .95), Behavior=WALK, WalkSpeed=9 * S, RollingStyle=2, MVR_Middle=1,
                                           TransformCondition=AFTER, TransformConditionValue=180, TransformID="")}),
    "Bulrush": ("TosshinBig", 0, 1, {"": st({"": "Wait"}, (2.5, 2.3), Behavior=STAND, CanPlayerStandOn=True, TransformCondition=NEAR,
                                             TransformConditionValue=80, TransformDelay=20, TransformID="Dash", **ANY),
                                      "Dash": st({"Walk": "DashFast"}, (2.5, 2.3), Behavior=WALK, WalkSpeed=10 * S, CanPlayerStandOn=True,
                                                 TransformCondition=AFTER, TransformConditionValue=300, TransformID="", **ANY)}),
    "Revver": ("Chorochu", 0, 1, {"": st({"Walk": "Walk"}, (.95, .95), Behavior=WALK, WalkSpeed=1.875 * S, TransformCondition=NEAR,
                                          TransformConditionValue=64, TransformDelay=25, TransformID="Dash"),
                                   "Dash": st({"Walk": "Dash"}, (.95, .95), Behavior=WALK, WalkSpeed=12 * S, TransformCondition=AFTER,
                                              TransformConditionValue=120, TransformID="")}),
    "Noknok": ("DoorMoving", 0, 1, {"": st({"": "Wait"}, (1.0, 2.0), Behavior=STAND, OnStomp=PARA, HP=100, TransformCondition=NEAR,
                                           TransformConditionValue=40, TransformID="Chase"),
                                    "Chase": st({"Walk": "Walk", "Jump": "Jump"}, (1.0, 2.0), Behavior=WALK, WalkStyle=CHASE, WalkSpeed=3 * S, JumpStyle=HOP,
                                                JumpSpeed=3, OnStomp=PARA, TransformCondition=FAR, TransformConditionValue=160, TransformID="")}),
    "Swirlypod": ("Snail", 0, 1, {"": walker("Walk", WalkStyle=NOFALL, HP=200, OnStomp=DAMAGE, TransformCondition=AFTER_HP,
                                              TransformConditionValue=100, TransformID="Bare"),
                                   "Bare": st({"Walk": "RunSlug"}, (.95, .8), hide="Shell", Behavior=WALK, WalkSpeed=3 * S)}),
    "Serpont": ("Tsubochan", 0, 1, {"": walker("Walk", HP=200, OnStomp=DAMAGE, TransformCondition=AFTER_HP, TransformConditionValue=100,
                                                TransformID="Fast"),
                                     "Fast": st({"Walk": "Dash"}, (.95, .8), Behavior=WALK, WalkSpeed=6 * S)}),
    "Mumsy": ("Mummy", 0, 1, {"": walker("Walk", (.95, 2.9), close=(1.5, 8.7), OnStomp=PARA)}),
    "Hoppo": ("Koropon", 0, 1, {"": walker("Walk", (3.5, 3.3), CanHurtPlayer=False, OnStomp=DAMAGE, HP=100000, **ANY)}),
    "Li'l Scorcher": ("Meramera", 0, 1, {"": st({"": "Wait", "Walk": "Walk", "Throw": "Fire"}, (.95, .95), Behavior=WALK, WalkSpeed=1.875 * S,
                                                  Weapon=2, WeaponInterval=3, OnHitFireBall=IMMUNE)}),
    "Sproing": ("Biyon", 0, 1, {"": walker("Walk", (1.0, 1.5), close=(.5, 6.1), TransformCondition=AFTER, TransformConditionValue=150, TransformID="Tall"),
                                 "Tall": st({"Walk": "WalkExtend"}, (1.0, 4.0), close=(.9, 4.05), Behavior=WALK, WalkSpeed=1.875 * S, TransformCondition=AFTER,
                                            TransformConditionValue=150, TransformID="")}),
    "Raargh": ("MagumaDossun", 0, 1, {"": st({"": "Wait", "Jump": "Attack"}, (2.9, 2.9), Behavior=STAND, JumpStyle=HOP, JumpSpeed=4.8, OnStomp=HURT, **ANY)}),
    "Seeker Bullet Bill": ("MagChan", 0, 1, {"": st({"": "Wait"}, (1.0, 1.2), Behavior=STAND, TransformCondition=NEAR, TransformConditionValue=110,
                                                    TransformDelay=30, TransformID="Fire"),
                                              "Fire": st({"": "Shoot@0"}, (1.0, 1.0), Behavior=FLY, FlyStyle=HOMING, FlySpeed=2.4, OnDie=1, MVR_Middle=1)}),
    "Missile Meg": ("KillerLong", 0, 1, {"": st({"": "Fly"}, (4.6, .9), Behavior=FLY, FlyStyle=STRAIGHT, FlyAngle=180, FlySpeed=5 * S,
                                                 CanPlayerStandOn=True, MVR_Middle=1, **ANY)}),
    "Bloomp": ("KillerBalloon", 0, 1, {"": st({"": "Walk"}, (3.2, 3.0), Behavior=FLY, FlyStyle=STRAIGHT, FlyAngle=180, FlySpeed=1.875 * S, OnStomp=DAMAGE, HP=300,
                                              MVR_Middle=1)}),
    "Condart": ("Merikondoru", 0, 1, {"": st({"": "FlySide"}, (1.0, .9), Behavior=FLY, FlyStyle=WAVE, FlySpeed=0.0, FlyWaveAmount=3, FlyWaveFrequency=1,
                                              TransformCondition=NEAR, TransformConditionValue=72, TransformDelay=20, TransformID="Dive", MVR_Middle=1),
                                       "Dive": st({"": "FlySide"}, (1.0, .9), Behavior=FLY, FlyStyle=STRAIGHT, FlyAngle=180, FlySpeed=5, MVR_Middle=1)}),
    "Condrop": ("Hakondoru", 0, 1, {"": st({"": "Fly"}, (1.0, 1.0), Behavior=FLY, FlyStyle=STRAIGHT, FlyAngle=180, FlySpeed=5 * S, MVR_Middle=1)}),
    "Robbird": ("Kawasemi", 0, 1, {"": st({"": "Fly"}, (.95, .95), Behavior=FLY, FlyStyle=PATROL, FlySpeed=3 * S, FlyDistance=64, TransformCondition=NEAR,
                                           TransformConditionValue=80, TransformID="Dive", MVR_Middle=1),
                                    "Dive": st({"": "Dive"}, (.95, .95), Behavior=FLY, FlyStyle=HOMING, FlySpeed=7.2 * S, MVR_Middle=1,
                                               TransformCondition=AFTER, TransformConditionValue=240, TransformID="")}),
    "Whohoo": ("Houhou", 0, 1, {"": st({"": "Fly"}, (.98, .98), Behavior=FLY, FlyStyle=CHASEFLY, FlySpeed=4 * S, MVR_Middle=1)}),
    "Smogrin": ("Mokumokumo", 0, 1, {"": st({"": "Move"}, (1.3, 1.3), Behavior=FLY, FlyStyle=PATROL, FlySpeed=3 * S, FlyDistance=80, MVR_Middle=1)}),
    "Flying Mechakoopa": ("MechaKoopaMk2", 0, 1, {"": st({"": "MoveSide"}, (.95, .95), Behavior=FLY, FlyStyle=PATROL, FlySpeed=1.875 * S, FlyDistance=64,
                                                          MVR_Middle=1)}),
    "Sugarstar": ("Konpei", 0, 1, {"": st({"": "Move"}, (1.2, 1.2), Behavior=FLY, FlyStyle=STRAIGHT, FlyAngle=180, FlySpeed=4 * S, OnStomp=HURT, MVR_Middle=1,
                                          **ANY)}),
    "Gnawsher": ("Taberukun", 0, 1, {"": st({"": "Move"}, (.94, .94), Behavior=FLY, FlyStyle=PATROL, FlySpeed=2 * S, FlyDistance=48, TransformCondition=NEAR,
                                             TransformConditionValue=96, TransformID="Chase", MVR_Middle=1),
                                      "Chase": st({"": "Chase"}, (.94, .94), Behavior=FLY, FlyStyle=CHASEFLY, FlySpeed=5 * S, MVR_Middle=1,
                                                  TransformCondition=FAR, TransformConditionValue=176, TransformID="")}),
    "Anglefish": ("Aimy", 0, 1, {"": st({"": "FlyStay"}, (1.0, 1.5), Behavior=FLY, FlyStyle=WAVE, FlySpeed=2 * S, FlyWaveAmount=24, FlyWaveFrequency=.5,
                                         FlyDistance=96, MVR_Middle=1)}),
    "Smackerel": ("Haiden", 0, 1, {"": st({"": "Move"}, (2.8, 1.6), Behavior=FLY, FlyStyle=PATROL, FlySpeed=5 * S, FlyDistance=128, MVR_Middle=1)}),
    "Snortoise": ("Uminoko", 0, 1, {"": st({"": "Swim"}, (.95, .95), Behavior=FLY, FlyStyle=PATROL, FlySpeed=5 * S, FlyDistance=128, MVR_Middle=1)}),
    "Urchin": ("Unira", 0, 1, {"": st({"": "Wait"}, (2.6, 2.6), Behavior=FLY, FlyStyle=WAVE, FlySpeed=0.0, FlyWaveAmount=3, FlyWaveFrequency=.4, OnStomp=HURT,
                                      AbleToFlip=False, MVR_Middle=1)}),
    "Yellow Konk": ("Patagon", 0, 1, {"": st({"": "Move"}, (2.86, 2.0), Behavior=STATIC, AbleToFlip=False, CanPlayerStandOn=True, TransformCondition=NEAR,
                                             TransformConditionValue=56, TransformDelay=15, TransformID="Slam", **ANY),
                                      "Slam": st({"": "Attack"}, (2.86, 2.0), Behavior=STAND, MVR_Gravity=.6, AbleToFlip=False, CanPlayerStandOn=True,
                                                 TransformCondition=AFTER, TransformConditionValue=100, TransformID="Rise", **ANY),
                                      "Rise": st({"": "Move"}, (2.86, 2.0), Behavior=FLY, FlyStyle=STRAIGHT, FlyAngle=90, FlySpeed=2 * S * 2, AbleToFlip=False,
                                                 CanPlayerStandOn=True, TransformCondition=AFTER, TransformConditionValue=96, TransformID="", **ANY)}),
    "Stone Slider": ("Slidon", 0, 1, {"": st({"Walk": "Slide"}, (2.8, 1.96), Behavior=WALK, WalkSpeed=1.875 * S, CanPlayerStandOn=True, AbleToFlip=False,
                                             **ANY)}),
}


def cut(name):
    return "".join(c for c in name if c.isalnum())


def build(name, out):
    model, yaw, scale, states = E[name]
    made, textures, pics, shows, templates, cast = {}, [], [], [], [], {}
    sid = {s: name if not s else f"{name} ({s})" for s in states}
    for s, spec in states.items():
        m = "Enemy" + (spec["model"] or model)
        turn, close = yaw if spec["yaw"] is None else spec["yaw"], spec["close"]
        look = (m, turn, spec["hide"])
        if look not in cast:
            cast[look] = actors.Actor(m, yaw=turn, pitch=1)
            cast[look].look = LOOK
            if spec["hide"]:
                cast[look].shapes = [v for v in cast[look].shapes if spec["hide"] not in v["material"]]
        a = cast[look]
        have = a.anim.by_name if a.anim else {}
        ppt = 16 * scale
        keys = dict(spec["keys"])
        middle = keys.pop("MVR_Middle", 0)
        big = spec["box"][0] * spec["box"][1] * scale * scale > 5
        t = {"ID": sid[s], "Maker": "Super Mario Bros. Wonder", "HitBoxWidth": round(spec["box"][0] * 16), "HitBoxHeight": round(spec["box"][1] * 16)}
        for slot, clip in spec["clips"].items():
            clip, _, at = clip.partition("@")
            if clip not in have:
                near = [c for c in have if clip.lower() in c.lower()] or list(have)
                print(f"  ! {name}: no clip {clip}; has {near[:60]}")
                clip, at = next((c for c in ("Walk", "Move", "Wait", "Fly", "Swim") if c in have), None), ""
            n = max(1, a.frames(clip) - 1) if clip else 1
            count = 1 if at or n < 3 else min(10 if big else 16, n)
            frames = [n * float(at)] if at else [n * k / count for k in range(count)]
            key = (look, clip, at, middle, close)
            if key not in made:
                q = [np.concatenate([p[0] for p in a.parts(a.pose(clip, f))[0]]) for f in frames]
                lo, hi = np.min([v.min(0) for v in q], 0), np.max([v.max(0) for v in q], 0)
                if middle:                                    # flyers and rollers: the first frame's middle on the box's middle
                    c = (q[0].min(0) + q[0].max(0)) / 2
                    half_h = max(hi[1] - c[1], c[1] - lo[1])
                    bottom, top, cx = c[1] - half_h, c[1] + half_h, c[0]
                    drop = half_h * scale - spec["box"][1] / 2   # squares the picture reaches below the box
                else:
                    bottom, top, cx, drop = q[0][:, 1].min(), hi[1], 0.0, 0.0
                half = max(hi[0] - cx, cx - lo[0])
                w = int(np.ceil(half * 2 * ppt / 2) * 2) + 2
                h = int(np.ceil((top - bottom) * ppt)) + 1
                ids = []
                for f in frames:
                    hd = a.shot(clip, f, (cx - w / 2 / ppt, bottom, cx + w / 2 / ppt, bottom + h / ppt), ppt * HDK).convert("RGBA")
                    hd = hd.resize((w * HDK, h * HDK), Image.LANCZOS)
                    if name == "Wubba":
                        shapes = a.shapes
                        a.shapes = [v for v in shapes if "Eye" in v["material"]]
                        face = a.shot(clip, f, (cx - w / 2 / ppt, bottom, cx + w / 2 / ppt, bottom + h / ppt), ppt * HDK).convert("RGBA")
                        a.shapes = shapes
                        hd = jelly(hd, face.resize(hd.size))
                    if close:
                        k, H = ppt * HDK, h * HDK
                        low, high = (round(H - (v - bottom) * k) for v in close)          # rows of the two heights
                        both = Image.new("RGBA", (hd.width, (high + H - low + HDK - 1) // HDK * HDK))
                        both.alpha_composite(hd.crop((0, low, hd.width, H)), (0, both.height - (H - low)))
                        both.alpha_composite(hd.crop((0, 0, hd.width, high)), (0, both.height - (H - low) - high))
                        hd = both.crop((0, both.getbbox()[1] // HDK * HDK, both.width, both.height))
                    ids.append(f"W_{cut(name)}_{len(pics)}")
                    pics.append(hd)
                    shows.append(f"{m} {clip} {f:.2f} {turn} {scale}")
                made[key] = ids, max(2, round(n / count)), round(max(0.0, drop) * 16)
            ids, delay, drop = made[key]
            t["PixelArtID" + ("-" + slot if slot else "")] = ",".join(ids)
            t.setdefault("PixelArtDelay", delay)
            if drop:
                t["MVR_PictureDrop"] = drop
        for k, v in keys.items():
            if k in ("TransformID", "MVR_Shot"):
                v = sid[v]
            t[k] = round(v, 3) if isinstance(v, float) else v
        t["AbleToFlip"] = keys.get("AbleToFlip", True)
        templates.append(t)
    # the sharp sheet: shelves up to 2048 wide
    x = y = row = 0
    at = []
    for p in pics:
        if x + p.width + 4 > 2048:
            x, y, row = 0, y + row, 0
        at.append((x + 2, y + 2))
        x, row = x + p.width + 4, max(row, p.height + 4)
    W = max(ax + p.width + 2 for (ax, _), p in zip(at, pics))
    sheet = Image.new("RGBA", (W, y + row))
    for i, ((ax, ay), p) in enumerate(zip(at, pics)):
        sheet.paste(p, (ax, ay))
        small = p.resize((p.width // HDK, p.height // HDK), Image.BOX)
        data = np.asarray(small)[::-1].tobytes()              # rows bottom to top, like the editor's own pictures
        textures.append({"ID": f"W_{cut(name)}_{i}", "Width": small.width, "Height": small.height, "DataType": "ZippedBase64",
                         "Data": base64.b64encode(zlib.compress(data, 9)).decode(), "MVR_HD": f"W_{cut(name)} {ax} {ay} {p.width} {p.height}", "MVR_3D": shows[i]})
    (out / "EnemyLibrary").mkdir(parents=True, exist_ok=True)
    sheet.save(out / "Sprite" / f"W_{cut(name)}.png")
    f = out / "EnemyLibrary" / f"{name}.json"
    f.write_text(json.dumps({"Maker": "Super Mario Bros. Wonder", "Templates": templates, "Texture": textures}), encoding="utf-8")
    print(f"{name}: {len(states)} states, {len(pics)} pictures, sheet {sheet.size}, {f.stat().st_size // 1024} KB in a level")


if __name__ == "__main__":
    for want in sys.argv[2:] or E:
        try:
            build(want, Path(sys.argv[1]))
        except Exception as e:
            print(f"  !! {want}: {e!r}")
