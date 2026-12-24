#!/usr/bin/env python3
"""Wonder's own enemies as the game's E_*.png sheets, rendered from YOUR OWN dump's models and clips (actors.py). Each sheet keeps the
New Super Mario Bros. U sheet's frame numbers, animation names, delays and feet, so behaviour and hitboxes stay the same; only the
pictures are Wonder's. Before this, these enemies borrowed the NSMBU pictures in the Wonder style.

    python -I make_wonder_enemies.py <out dir> [Name ...]       # RAW: cache/raw (switch_romfs.py extract ... 'Model/Enemy*')
"""
import json
import sys
from pathlib import Path

import numpy as np
from PIL import Image

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import actors  # noqa: E402
import bfres_mesh  # noqa: E402
import bntx  # noqa: E402

actors.RAW = HERE / "cache" / "raw"
NSMBU = Path.home() / "Downloads" / "Multiverse Revival" / "Data" / "v7.8" / "Resources" / "GameThemes" / "NSMBU" / "Sprite"
HDK = 4
SPIN = "spin"
SHELL = "shell"         # the shell alone (the model without its skin and eyes)
# name: model, yaw, {animation: (clip, first frame, last frame)} (fractions of the clip; SPIN: the clip's first frame turned round),
# how the model sits: "feet" (bottom of the borrowed picture) or "mid" (its centre: flyers)
ENEMIES = {
    "Bobomb": ("Bombhei", 0, {"Idle": ("Walk", 0, 1), "Walk": ("Walk", 0, 1), "Damaged": ("Fall", 0, 0), "DamagedIgnite1": ("Fall", 0, 0),
                               "DamagedIgnite2": ("Fall", 0, 0, "red"), "WalkIgnite1": ("Walk", 0, 1), "WalkIgnite2": ("Walk", 0, 1, "red")}, "feet"),
    "Boo": ("Teresa", 0, {"Idle": ("Move", 0, 1), "Shy": ("Shy", 0.5, 0.5, "covered")}, "mid"),
    "BulletBill": ("Killer", 0, {"Idle": ("Fly", 0, 1)}, "mid"),
    "BuzzyBeetle": ("Met", 0, {"Idle": ("Walk", 0, 1), "Walk": ("Walk", 0, 1), "Die": ("ShellMode", 0, 0), "ShellIdle": ("ShellMode", 0, 0),
                                "ShellSpin": ("ShellMode", 0, 0, SPIN), "EmptyShellSpin": ("ShellMode", 0, 0, SPIN)}, "feet"),
    "RedCheepCheep": ("Pukupuku", 0, {"Idle": ("Swim", 0, 1)}, "mid"),
    "CheepCheep": ("Pukupuku", 0, {"Idle": ("Swim", 0, 1), "Die": ("Swim", 0, 0)}, "mid"),   # the name the game asks for (types 3011, 3012)
    "DryBone": ("Karon", 0, {"Idle": ("Walk", 0, 1), "Walk": ("Walk", 0, 1), "Stomped": ("Stamp", 0, 1), "Falter": ("Stamp", 0, 1)}, "feet"),
    "HammerBros": ("Bros", 0, {"Idle": ("Move", 0, 1), "AimWeapon": ("Throw", 0, 1), "Die": ("Stamp", 0, 0)}, "feet"),
    "Lakitu": ("Jugemu", 0, {"Idle": ("Wait", 0, 0), "Die": ("Wait", 0, 0), "Hide": ("Wait", 0.5, 0.5)}, "feet"),
    "Muncher": ("PackunBlack", 0, {"Idle": ("Wait", 0, 1)}, "feet"),
    "Podoboo": ("Bubble", 0, {"Idle": ("Jump", 0, 1), "Fly1": ("Jump", 0, 1), "Fly2": ("Jump", 0, 1)}, "mid"),
    "Spiny": ("Togezo", 0, {"Idle": ("Walk", 0, 1), "Walk": ("Walk", 0, 1), "Fly": ("Walk", 0, 0), "Die": ("Walk", 0, 0, SHELL),
                             "ShellAwake": ("Walk", 0, 0, SHELL), "ShellSpin": ("Walk", 0, 0, SPIN + SHELL),
                             "EmptyShellSpin": ("Walk", 0, 0, SPIN + SHELL), "Egg": ("PaipoFall", 0, 1)}, "feet"),
    "Thwomp": ("Dossun", 0, {"Idle": ("Wait", 0, 0), "Near": ("PreAttack", 1, 1), "Anger": ("Attack", 1, 1), "HorzNear": ("PreAttack", 1, 1),
                             "HorzAnger": ("Attack", 1, 1)}, "feet"),
    # Bowser has one clip in the game's files (his wait); Kamek only has the map's scenes, which fly him about: each picture is
    # drawn round his body, standing (see STAY)
    "Bowser": ("BossKoopa", 62, {"Idle": ("Wait", 0, 1), "AimFire": ("Wait", 0, 1), "Die": ("Wait", 0, 0)}, "feet"),
    "MagiKoopa": ("EnemyKameck", 55, {"Idle": ("SummonKoopaSenkanStWM", 0, 0.1), "Laugh": ("SummonKoopaSenkanStWM", 0.2, 0.42),
                                 "Teleport": ("SummonKoopaSenkanStWM", 0, 0), "Aim": ("SummonKoopaSenkanStWM", 0.5, 0.8),
                                 "Fall": ("SummonKoopaSenkanStWM", 0, 0), "FindTarget": ("SummonKoopaSenkanStWM", 0, 0.1),
                                 "ThrowMagicBlast": ("SummonKoopaSenkanWM", 0, 1)}, "feet"),
    "Wiggler": ("EnemyHanachan", 42, {"Head": ("Wait", 0, 1), "AngerHead": ("Dash", 0, 1, "red"), "Body": ("BodyWait", 0, 1, "body"),
                                      "AngerBody": ("BodyDash", 0, 1, "body red")}, "feet"),
}
STAY = {"MagiKoopa": "Body_Model"}          # name: the piece kept in the middle, whatever the clip does with it
BIG = {"Bowser": (112, 96, 56, 84)}        # name: cell size and anchor (the others: 72 x 72, 36, 48)
MAX_PHASES = 12
from make_wonder_library import LOOK  # noqa: E402  (one light for all of them; unturned: see there)


def build(name, out):
    model, yaw, anims, sit = ENEMIES[name]
    full = model if model.startswith(("Boss", "Enemy")) else "Enemy" + model
    a = actors.Actor(full, yaw=yaw, pitch=1)
    a.look = LOOK
    meta = json.loads((NSMBU / f"E_{name}.sprite").read_text(encoding="utf-8-sig"))
    src = np.asarray(Image.open(NSMBU / f"E_{name}.png").convert("RGBA"))[..., 3] > 40
    names = {n["Name"]: [int(v) for v in str(n["Frames"]).split(",")] for n in meta["NamedAnimations"]}

    def box(i):                                            # the borrowed picture's drawn area, relative to its anchor
        x0, y0, x1, y1 = map(int, meta["Frames"][i]["Rect"].split())
        ox, oy = map(float, meta["Frames"][i]["Offset"].split())
        yy, xx = np.nonzero(src[y0:y1, x0:x1])
        return xx.min() - ox, yy.min() - oy, xx.max() + 1 - ox, yy.max() + 1 - oy
    idle = names.get("Idle") or names.get("Head") or [0]
    b0 = np.median([box(i) for i in idle], 0)
    first = next(iter(anims.values()))
    clips = a.anim.by_name if a.anim else {}

    def pts(clip, f):
        return np.concatenate([q[0] for q in a.parts(a.pose(clip, f))[0]])
    p0 = pts(first[0], 0)
    ppu = (b0[3] - b0[1]) / (p0[:, 1].max() - p0[:, 1].min())
    cell_w, cell_h, ax, ay = BIG.get(name, (72, 72, 36, 48))
    pics, frame_cell = [], {}
    head = (a, clips, p0, ppu, b0)
    for anim, spec in anims.items():
        a, clips, p0, ppu, b0 = head
        if len(spec) > 3 and "body" in spec[3]:                # Wiggler's body is a model of its own: one of its four parts
            a = actors.Actor(full + "Body", yaw=yaw, pitch=1)
            a.look = LOOK
            a.shapes = [m for m in a.shapes if m["model"] == "HanachanBody0"]
            clips = a.anim.by_name
            p0 = np.concatenate([q[0] for q in a.parts(a.pose(spec[0], 0))[0]])
            b0 = np.median([box(i) for i in names[anim]], 0)
            ppu = (b0[3] - b0[1]) / (p0[:, 1].max() - p0[:, 1].min())
        if anim not in names or spec[0] not in clips:
            print(f"  ! {name}.{anim}: no clip {spec[0]}" if spec[0] not in clips else f"  ! {name}: no animation {anim}")
            continue
        ids, n, mode = names[anim], a.frames(spec[0]) - 1, spec[3] if len(spec) > 3 else ""
        phases = 1 if spec[1] == spec[2] and SPIN not in mode else min(len(ids), MAX_PHASES)
        cells, every = [], a.shapes
        if mode == "covered":                                  # Boo hiding: the file's second body (hands over the face) and its eyelids
            a.shapes = [m for m in bfres_mesh.meshes(bntx.load(actors.RAW / "Model" / f"{full}.bfres.zs"))
                        if m["shape"].startswith(("Tail", "BodyB", "ShyEyelid"))]
        if SHELL in mode:
            a.shapes = [m for m in every if not any(t in m["material"] for t in ("Skin", "Eye", "Body"))]
        for k in range(phases):
            t = k / phases if anim not in ("Stomped", "Falter", "AimWeapon") else k / max(phases - 1, 1)
            f = n * (spec[1] + (spec[2] - spec[1]) * t)
            b = b0 if anim not in ("Egg",) else np.array(box(ids[0]), float)
            base = b[3] if sit == "feet" else None
            lo_y = p0[:, 1].min() if sit == "feet" else (p0[:, 1].min() + p0[:, 1].max()) / 2
            y_px = base if sit == "feet" else (b[1] + b[3]) / 2       # where that model height sits, px below the anchor
            cx, mx = (b[0] + b[2]) / 2, 0.0
            if anim == "Egg":                                  # a rolled-up ball: its own middle in the middle, never past the ground
                q = pts(spec[0], f)
                lo_y, y_px, mx = (q[:, 1].min() + q[:, 1].max()) / 2, (b[1] + b[3]) / 2, (q[:, 0].min() + q[:, 0].max()) / 2
            if name in STAY:
                q = a.parts(a.pose(spec[0], f))[0]
                body = np.concatenate([v[0] for v, m in zip(q, a.shapes) if m["shape"].startswith(STAY[name])])
                lo_y, mx = np.concatenate([v[0] for v in q])[:, 1].min(), (body[:, 0].min() + body[:, 0].max()) / 2
            top = lo_y + (y_px + ay) / ppu
            bx = (mx - (ax + cx) / ppu, top - cell_h / ppu, mx + (cell_w - ax - cx) / ppu, top)
            hd = a.shot(spec[0], f, bx, ppu * HDK, yaw=yaw + 360 * k / phases if SPIN in mode else None).convert("RGBA")
            hd = hd.resize((cell_w * HDK, cell_h * HDK), Image.LANCZOS)
            if "red" in mode:
                arr = np.asarray(hd).astype(float)
                arr[..., 0] = arr[..., 0] * 0.5 + 127
                arr[..., 1:3] *= 0.6
                hd = Image.fromarray(arr.clip(0, 255).astype(np.uint8), "RGBA")
            if name == "Podoboo" and anim.startswith("Fly"):   # Wonder's own wings (ObjectWing) at its sides, one beat up, one down
                wing = actors.Actor("ObjectWing", yaw=0, pitch=0)
                back = Image.new("RGBA", hd.size)
                for side, turn in ((-1, 90), (1, -90)):
                    w = wing.shot(None, 0, (-0.5, -0.1, 0.5, 0.9), 17 * HDK, yaw=turn).convert("RGBA").resize((17 * HDK, 17 * HDK), Image.LANCZOS)
                    w = w.rotate(side * (20 if anim == "Fly1" else 75) * -1, Image.BICUBIC, expand=True)
                    x = (ax + cx + side * 9.5) * HDK - w.width / 2
                    y = (ay + y_px - (5 if anim == "Fly1" else 0)) * HDK - w.height / 2
                    back.alpha_composite(w, (max(0, int(x)), max(0, int(y))))
                back.alpha_composite(hd)
                hd = back
            cells.append(len(pics))
            pics.append(hd)
        a.shapes = every
        for j, i in enumerate(ids):
            frame_cell.setdefault(i, cells[min(j * phases // len(ids), phases - 1)])
    if name == "Lakitu":                                   # the cloud is its own model
        c = actors.Actor("EnemyJugemuCloud", yaw=0, pitch=1)
        ids = names["Cloud"]
        b = np.median([box(i) for i in ids], 0)
        q = np.concatenate([v[0] for v in c.parts({})[0]])
        s = (b[2] - b[0]) / (q[:, 0].max() - q[:, 0].min())
        mx, my = (q[:, 0].max() + q[:, 0].min()) / 2, (q[:, 1].max() + q[:, 1].min()) / 2
        left, top = mx - (ax + (b[0] + b[2]) / 2) / s, my + (ay + (b[1] + b[3]) / 2) / s
        pics.append(c.shot(None, 0, (left, top - cell_h / s, left + cell_w / s, top), s * HDK).convert("RGBA").resize((cell_w * HDK, cell_h * HDK), Image.LANCZOS))
        for i in ids:
            frame_cell[i] = len(pics) - 1
    cols = 8
    rows = -(-len(pics) // cols)
    hd = Image.new("RGBA", (cols * (cell_w + 1) * HDK, rows * (cell_h + 1) * HDK))
    px = Image.new("RGBA", (cols * (cell_w + 1), rows * (cell_h + 1)))
    for k, pic in enumerate(pics):
        x, y = k % cols * (cell_w + 1), k // cols * (cell_h + 1)
        hd.paste(pic, (x * HDK, y * HDK))
        px.paste(pic.resize((cell_w, cell_h), Image.BOX), (x, y))
    for i, fr in enumerate(meta["Frames"]):
        k = frame_cell.get(i, 0)
        x, y = k % cols * (cell_w + 1), k // cols * (cell_h + 1)
        fr["Rect"], fr["Offset"] = f"{x} {y} {x + cell_w} {y + cell_h}", f"{ax}.0 {ay}.0"
    px.save(out / f"E_{name}.png", optimize=True)
    hd.save(out / f"E_{name}@2x.png")
    (out / f"E_{name}.sprite").write_text(json.dumps(meta, indent="\t"), encoding="utf-8")
    print(f"  E_{name}: {len(meta['Frames'])} frames, {len(pics)} pictures, idle {b0.round(1).tolist()}, clips {[c for c in clips][:14] if name == 'HammerBros' else ''}")


if __name__ == "__main__":
    out = Path(sys.argv[1])
    out.mkdir(parents=True, exist_ok=True)
    for n in sys.argv[2:] or ENEMIES:
        build(n, out)
